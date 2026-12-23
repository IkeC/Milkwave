#include "milkwave.h"
#include "Lyrics.h"
#include <locale>
#include <codecvt>

namespace {

constexpr std::int64_t kTimelineBackwardJitterToleranceMs = 500;
constexpr std::int64_t ASSUMED_TIMELINE_START_OFFSET_MS = 500;
// How far backward the lyric position may move (SMTC timeline drift) before we
// treat it as a real seek and let the displayed line go back. Prevents the
// lyrics from briefly flickering back to a previous line.
constexpr std::int64_t kLyricsBackwardJitterToleranceMs = 1000;

// Retry policy for failed lyric lookups: LRCLIB answers 429/5xx (or not at all) often enough that
// a single failed request would leave the song without lyrics until the user re-requests them.
constexpr int kLyricsMaxRetries = 3;
constexpr std::chrono::seconds kLyricsRetryDelay{2};

// Only temporary problems are worth another attempt: a rate limit, a server error or a request
// that failed before a status code arrived. "Not found" (404) would just repeat the same answer.
bool IsTransientLyricsFailure(const LyricsResolution& resolution) {
  if (resolution.document.state == LyricsDocumentState::Loaded ||
      resolution.document.state == LyricsDocumentState::Instrumental) {
    return false;
  }
  if (resolution.source != LyricsSource::None) {
    return false;
  }
  if (resolution.httpStatus == 0) {
    return !resolution.error.empty();
  }
  return resolution.httpStatus == 408 || resolution.httpStatus == 425 || resolution.httpStatus == 429 ||
         resolution.httpStatus >= 500;
}
}  // namespace

Milkwave::Milkwave() {}

Milkwave::~Milkwave() {
  {
    std::lock_guard<std::mutex> lock(lyricsMutex);
    stopLyricsWorker = true;
  }
  lyricsCondition.notify_one();
  if (lyricsWorker.joinable()) lyricsWorker.join();
}

void Milkwave::Init(wchar_t* exePath) {
  winrt::init_apartment();  // Initialize the WinRT runtime
  winrtApartmentInitialized = true;
  start_time = std::chrono::steady_clock::now();
  timelineBaseTime = start_time;
  timelineClock.Reset();

  // Init receives the configured base directory, not the executable filename.
  std::filesystem::path exeDir = std::filesystem::path(exePath);
  if (!exeDir.empty()) logDirectory = exeDir / L"log";
  lyricsInstallDirectory = exeDir;

  // Construct the "resources/sprites/" directory path relative to the executable
  std::filesystem::path spritesDir = exeDir / "resources/sprites";
  std::filesystem::create_directories(spritesDir);
  std::filesystem::create_directories(LyricsDirectory(exeDir));
  lyricsWorker = std::thread(&Milkwave::LyricsWorkerLoop, this);

  // Construct the file path
  coverSpriteFilePath = spritesDir / "cover.png";
}

void Milkwave::SetLogDirectory(std::filesystem::path directory) {
  if (!directory.empty()) logDirectory = std::move(directory);
}

void Milkwave::Shutdown() {
  // Release the SMTC objects while the calling thread's apartment is still
  // initialized. If they are left to the global destructor, they are released
  // at process exit after the render thread (and its apartment) is gone, which
  // crashes inside winrt::impl::abi<...>::unconditional_release_ref().
  smtcSession = nullptr;
  smtcManager = nullptr;
  if (winrtApartmentInitialized) {
    winrtApartmentInitialized = false;
    try {
      winrt::uninit_apartment();
    } catch (const winrt::hresult_error&) {
      // The apartment is being torn down anyway; nothing reasonable to do here.
    }
  }
}

void Milkwave::SetLyricsAutoLoad(bool enabled) { m_bLyricsAutoLoad = enabled; }

void Milkwave::RequestLyricsNow() { RequestLyricsResolution(); }

bool Milkwave::LoadLyricsFromFile(const std::filesystem::path& path) {
  if (path.empty()) return false;
  auto document = ::LoadLyricsFile(path);
  if (document.state != LyricsDocumentState::Loaded) return false;

  std::lock_guard<std::mutex> lock(lyricsMutex);
  // Bump the generation so any in-flight auto-resolution for a stale track is
  // discarded and doesn't overwrite the manually loaded lyrics.
  ++lyricsRequestGeneration;
  pendingLyricsTrack.reset();
  lyricsDocument = std::move(document);
  currentLyricsFile = path;
  m_lastShownLyricsPositionMs = 0;
  m_hasShownLyricsPosition = false;
  LogInfo(L"Lyrics loaded from file: " + path.wstring());
  return true;
}

std::wstring Milkwave::CurrentLyricsFilePath() const {
  std::lock_guard<std::mutex> lock(lyricsMutex);
  return currentLyricsFile.wstring();
}

void Milkwave::SetLyricsApiUrl(std::wstring apiUrl) {
  if (apiUrl.empty()) apiUrl = kDefaultLyricsApiUrl;
  std::lock_guard<std::mutex> lock(lyricsMutex);
  lyricsApiUrl = std::move(apiUrl);
}

void Milkwave::UpdateCurrentPosition(std::chrono::steady_clock::time_point currentTime) {
  if (!hasTimeline || !isPlaying) return;

  if (timelineClock.IsInitialized()) {
    const auto steadyMs = std::chrono::duration_cast<std::chrono::milliseconds>(currentTime.time_since_epoch()).count();
    currentPositionMs = timelineClock.Position(steadyMs);
    currentDurationMs = timelineClock.Duration();
    return;
  }

  auto elapsedMs = std::chrono::duration_cast<std::chrono::milliseconds>(currentTime - timelineBaseTime).count();
  currentPositionMs = timelineBasePositionMs + elapsedMs;
  if (currentPositionMs < 0) currentPositionMs = 0;
  if (currentDurationMs > 0 && currentPositionMs > currentDurationMs) currentPositionMs = currentDurationMs;
}

void Milkwave::ResetTimeline() {
  // Reset the internal timeline to 0 so the lyrics restart from the beginning.
  // This is mainly for players that don't properly report a timecode: the
  // position then counts up from zero using the internal clock. Players that
  // do report a timeline will re-sync on the next poll.
  currentPositionMs = 0;
  timelineBasePositionMs = 0;
  timelineBaseTime = std::chrono::steady_clock::now();
  timelineClock.Reset();
  lastReportedPositionMs = 0;
  hasReportedPosition = false;
  m_lastShownLyricsPositionMs = 0;
  m_hasShownLyricsPosition = false;
}

bool Milkwave::EnsureMediaManager() {
  if (smtcManager) return true;

  const auto now = std::chrono::steady_clock::now();
  if (hasManagerAttempt && now - lastManagerAttempt < 2s) return false;
  hasManagerAttempt = true;
  lastManagerAttempt = now;

  try {
    smtcManager = GlobalSystemMediaTransportControlsSessionManager::RequestAsync().get();
    return static_cast<bool>(smtcManager);
  } catch (const winrt::hresult_error& e) {
    LogInfo(L"EnsureMediaManager failed: " + std::wstring(e.message().c_str()));
    return false;
  }
}

// A track is loaded when the media session reports artist or title; without one there is
// nothing to identify (and any cover would be a leftover from the previous track).
bool Milkwave::HasCurrentTrack() const {
  return !currentArtist.empty() || !currentTitle.empty();
}

void Milkwave::PollMediaInfo() {
  if (!doPoll && !doPollExplicit && !doPollCoverExplicit && !doSaveCover) return;

  try {
    auto current_time = std::chrono::steady_clock::now();
    UpdateCurrentPosition(current_time);

    if (!doPollExplicit && !doPollCoverExplicit && hasSmtcPoll && current_time - lastSmtcPoll < 1s) return;
    if (!EnsureMediaManager()) {
      doPollCoverExplicit = false;
      return;
    }

    hasSmtcPoll = true;
    lastSmtcPoll = current_time;
    auto currentSession = smtcManager.GetCurrentSession();
    updated = false;
    if (currentSession) {
      const bool sessionChanged = !smtcSession || currentSession != smtcSession;
      smtcSession = currentSession;
      auto timeline = currentSession.GetTimelineProperties();
      std::int64_t timelinePositionMs = 0;
      std::int64_t timelineDurationMs = 0;
      std::int64_t timelineUpdatedUtcMs = 0;
      bool hasReportedTimeline = false;
      if (timeline) {
        const auto timelineStartMs = timeline.StartTime().count() / 10000;
        const auto timelineEndMs = timeline.EndTime().count() / 10000;
        timelinePositionMs = timeline.Position().count() / 10000 - timelineStartMs;
        timelineDurationMs = timelineEndMs - timelineStartMs;
        hasReportedTimeline = timelineDurationMs > 0 && timelinePositionMs >= 0;
        timelineUpdatedUtcMs = timeline.LastUpdatedTime().time_since_epoch().count() / 10000;
      }
      auto playbackInfo = currentSession.GetPlaybackInfo();
      const bool hasPlaybackInfo = static_cast<bool>(playbackInfo);
      const auto playbackStatus = hasPlaybackInfo
          ? playbackInfo.PlaybackStatus()
          : (isPlaying ? GlobalSystemMediaTransportControlsSessionPlaybackStatus::Playing
                       : GlobalSystemMediaTransportControlsSessionPlaybackStatus::Paused);
      const bool nextIsPlaying = playbackStatus == GlobalSystemMediaTransportControlsSessionPlaybackStatus::Playing;
      double nextPlaybackRate = 1.0;
      if (hasPlaybackInfo) {
        const auto playbackRate = playbackInfo.PlaybackRate();
        nextPlaybackRate = playbackRate ? playbackRate.Value() : 1.0;
      }
      const bool mediaTimingAvailable = static_cast<bool>(timeline) && hasPlaybackInfo;
      if (!mediaTimingAvailable) {
        // A media player can briefly return no timeline/playback info; clear the shared
        // clock so polling never dereferences a null WinRT object or extrapolates stale data.
        timelineClock.Reset();
        hasReportedPosition = false;
      }
      const auto nowSteadyMs = std::chrono::duration_cast<std::chrono::milliseconds>(current_time.time_since_epoch()).count();
      const auto nowUtcMs = winrt::clock::now().time_since_epoch().count() / 10000;

      if (hasReportedTimeline) {
        timelineClock.Update(timelinePositionMs, timelineDurationMs, timelineUpdatedUtcMs > 0 ? timelineUpdatedUtcMs : nowUtcMs,
                             nowUtcMs, nowSteadyMs, nextIsPlaying, nextPlaybackRate);
        currentPositionMs = timelineClock.Position(nowSteadyMs);
        currentDurationMs = timelineClock.Duration();
        timelineBasePositionMs = currentPositionMs;
        timelineBaseTime = current_time;
        lastReportedPositionMs = timelinePositionMs;
        hasReportedPosition = true;
        hasTimeline = true;
        timelineApproximate = false;
      } else if (sessionChanged) {
        timelineClock.Reset();
        currentPositionMs = ASSUMED_TIMELINE_START_OFFSET_MS;
        currentDurationMs = 0;
        timelineBasePositionMs = currentPositionMs;
        timelineBaseTime = current_time;
        hasReportedPosition = false;
        hasTimeline = true;
        timelineApproximate = true;
      }

      isPlaying = nextIsPlaying;
      hasPlaybackState = true;
      // Only a playing session shows lyrics. Stopping (or pausing - Spotify and other players
      // report both as "paused") clears the line that was on screen; the track metadata stays, so
      // the song info still identifies the track.
      lyricsStopped = !nextIsPlaying;
      if (!hasReportedTimeline && hasPlaybackInfo && playbackStatus == GlobalSystemMediaTransportControlsSessionPlaybackStatus::Stopped) {
        ResetTimeline();
        hasTimeline = !currentArtist.empty() || !currentTitle.empty();
        timelineApproximate = hasTimeline;
      } else if (mediaTimingAvailable) {
        UpdateCurrentPosition(current_time);
      }

      const bool shouldPollMetadata = doPollExplicit || doPollCoverExplicit || sessionChanged || !hasMetadataPoll ||
                                      current_time - lastMetadataPoll >= 1s;
      if (shouldPollMetadata) {
        hasMetadataPoll = true;
        lastMetadataPoll = current_time;
        auto properties = currentSession.TryGetMediaPropertiesAsync().get();
        if (properties) {
          const bool metadataChanged = properties.Artist().c_str() != currentArtist || properties.Title().c_str() != currentTitle || properties.AlbumTitle().c_str() != currentAlbum;
          const bool trackChanged = sessionChanged || metadataChanged;
          if (trackChanged) {
            isSongChange = currentAlbum.length() || currentArtist.length() || currentTitle.length();
            currentArtist = properties.Artist().c_str();
            currentTitle = properties.Title().c_str();
            currentAlbum = properties.AlbumTitle().c_str();
            if (hasReportedTimeline) {
              timelineClock.Reset();
              timelineClock.Update(timelinePositionMs, timelineDurationMs, timelineUpdatedUtcMs,
                                   nowUtcMs, nowSteadyMs, nextIsPlaying, nextPlaybackRate);
              currentPositionMs = timelineClock.Position(nowSteadyMs);
              currentDurationMs = timelineClock.Duration();
              timelineBasePositionMs = currentPositionMs;
              timelineBaseTime = current_time;
            } else {
              timelineClock.Reset();
              currentPositionMs = ASSUMED_TIMELINE_START_OFFSET_MS;
              currentDurationMs = 0;
              timelineBasePositionMs = currentPositionMs;
              timelineBaseTime = current_time;
              hasReportedPosition = false;
              hasTimeline = true;
              timelineApproximate = true;
            }
            updated = true;
          }
          if ((doPollExplicit || doPollCoverExplicit || trackChanged || doSaveCover) && properties.Thumbnail())
            SaveThumbnailToFile(properties);
          if ((trackChanged || doPollExplicit) && m_bLyricsAutoLoad) RequestLyricsResolution();
          if (doPollExplicit && !trackChanged) doPollExplicit = false;
        }
        doPollCoverExplicit = false;
      }
    } else {
      doPollCoverExplicit = false;
      smtcSession = nullptr;
      hasMetadataPoll = false;
      timelineClock.Reset();
      currentPositionMs = 0;
      currentDurationMs = 0;
      hasTimeline = false;
      timelineApproximate = false;
      isPlaying = false;
      hasPlaybackState = false;
      hasReportedPosition = false;
      lyricsStopped = true;
      {
        std::lock_guard<std::mutex> lock(lyricsMutex);
        ++lyricsRequestGeneration;
        pendingLyricsTrack.reset();
        lyricsDocument = LyricsDocument{};
      }
      timelineBasePositionMs = 0;
      timelineBaseTime = current_time;
      if (currentArtist.length() || currentTitle.length() || currentAlbum.length()) {
        currentArtist = L"";
        currentTitle = L"";
        currentAlbum = L"";
        updated = true;
      }
    }

    start_time = current_time;
  } catch (const winrt::hresult_error& e) {
    doPollCoverExplicit = false;
    smtcManager = nullptr;
    smtcSession = nullptr;
    hasMetadataPoll = false;
    timelineClock.Reset();
    LogInfo(L"PollMediaInfo failed: " + std::wstring(e.message().c_str()));
  } catch (const std::exception& e) {
    doPollCoverExplicit = false;
    LogException(L"PollMediaInfo", e, false);
  }
}

std::int64_t Milkwave::EffectiveLyricsPosition(std::int64_t adjustedPositionMs) const {
  if (!m_hasShownLyricsPosition) {
    m_lastShownLyricsPositionMs = adjustedPositionMs;
    m_hasShownLyricsPosition = true;
    return adjustedPositionMs;
  }
  const auto backwardMs = m_lastShownLyricsPositionMs - adjustedPositionMs;
  if (backwardMs > kLyricsBackwardJitterToleranceMs) {
    // Genuine backward movement (user seek, track restart, or the Restart
    // button) — follow it and reset the floor.
    m_lastShownLyricsPositionMs = adjustedPositionMs;
    return adjustedPositionMs;
  }
  if (backwardMs > 0) {
    // Small backward jitter (timeline/SMTC drift) — hold the forward line so
    // the lyrics never briefly flicker back to a previous line.
    return m_lastShownLyricsPositionMs;
  }
  // Forward (or equal) movement.
  m_lastShownLyricsPositionMs = adjustedPositionMs;
  return adjustedPositionMs;
}

std::wstring Milkwave::CurrentLyricText(std::int64_t offsetMs) const {
  std::lock_guard<std::mutex> lock(lyricsMutex);
  if (lyricsStopped) return L"";  // playback stopped: clear the line that was on screen
  const auto effectivePositionMs = EffectiveLyricsPosition(currentPositionMs + offsetMs);
  const auto* line = lyricsDocument.CurrentLine(effectivePositionMs);
  return line ? line->text : L"";
}

Milkwave::LyricsVisualState Milkwave::CurrentLyricsVisualState(std::int64_t offsetMs,
                                                               float fadeSeconds) const {
  std::lock_guard<std::mutex> lock(lyricsMutex);
  if (lyricsStopped || lyricsDocument.lines.empty()) return {};
  const auto adjustedPositionMs = currentPositionMs + offsetMs;
  const auto effectivePositionMs = EffectiveLyricsPosition(adjustedPositionMs);
  const auto* currentLine = lyricsDocument.CurrentLine(effectivePositionMs);
  if (!currentLine) return {};

  float opacity = 1.0f;
  const auto duration = std::max<std::int64_t>(0, static_cast<std::int64_t>(fadeSeconds * 1000.0f));
  if (duration > 0) {
    const auto sinceStart = effectivePositionMs - currentLine->startMs;
    opacity = (std::min)(opacity, static_cast<float>(sinceStart) / static_cast<float>(duration));
    for (const auto& line : lyricsDocument.lines) {
      if (line.startMs > currentLine->startMs) {
        const auto untilNext = line.startMs - effectivePositionMs;
        if (untilNext < duration)
          opacity = (std::min)(opacity, static_cast<float>(untilNext) / static_cast<float>(duration));
        break;
      }
    }
  }
  return {currentLine->text, std::clamp(opacity, 0.0f, 1.0f), currentLine->startMs};
}

std::wstring Milkwave::LyricsMonitorText(bool enabled, std::int64_t offsetMs) const {
  // Status only — the current lyric line is exposed via CurrentLyricText().
  (void)offsetMs;
  if (!enabled) return L"Lyrics off";
  std::lock_guard<std::mutex> lock(lyricsMutex);
  if (lyricsDocument.state == LyricsDocumentState::Loading) return L"Lyrics loading";
  if (lyricsDocument.state == LyricsDocumentState::Loaded) {
    if (lyricsDocument.lines.empty() && !lyricsDocument.plainText.empty()) return L"Lyrics missing timestamps";
    return L"Lyrics loaded";
  }
  return L"Lyrics unavailable";
}

void Milkwave::RequestLyricsResolution() {
  LyricsTrackIdentity track{currentArtist, currentTitle, currentAlbum, currentDurationMs};
  std::lock_guard<std::mutex> lock(lyricsMutex);
  ++lyricsRequestGeneration;
  pendingLyricsTrack.reset();
  lyricsDocument = LyricsDocument{};
  currentLyricsFile.clear();
  m_lastShownLyricsPositionMs = 0;
  m_hasShownLyricsPosition = false;
  if (track.artist.empty() && track.title.empty()) return;
  lyricsDocument.state = LyricsDocumentState::Loading;
  pendingLyricsTrack = std::move(track);
  lyricsCondition.notify_one();
  LogDebug(L"Lyrics loading: " + currentArtist + L" - " + currentTitle);
}

void Milkwave::LyricsWorkerLoop() {
  winrt::init_apartment();
  for (;;) {
    LyricsTrackIdentity track;
    std::wstring apiUrl;
    std::uint64_t requestGeneration = 0;
    {
      std::unique_lock<std::mutex> lock(lyricsMutex);
      lyricsCondition.wait(lock, [this] { return stopLyricsWorker || pendingLyricsTrack.has_value(); });
      if (stopLyricsWorker) {
        winrt::uninit_apartment();
        return;
      }
      track = *pendingLyricsTrack;
      pendingLyricsTrack.reset();
      requestGeneration = lyricsRequestGeneration;
      apiUrl = lyricsApiUrl;
    }

    auto resolution = ResolveLyrics(lyricsInstallDirectory, track, L"Milkwave/1.0", apiUrl);

    // LRCLIB answers 429/5xx or the request fails on the network level every now and then. Without
    // a retry the song simply stays without lyrics until the user toggles lyrics off/on (which
    // issues a fresh request), so keep retrying a few times with a growing delay. A newer track
    // request during the wait supersedes the retries immediately.
    for (int attempt = 0; IsTransientLyricsFailure(resolution) && attempt < kLyricsMaxRetries; ++attempt) {
      LogInfo(L"Lyrics request failed (http=" + std::to_wstring(resolution.httpStatus) + L"), retry " +
              std::to_wstring(attempt + 1) + L"/" + std::to_wstring(kLyricsMaxRetries) + L": " + track.artist +
              L" - " + track.title);

      {
        std::unique_lock<std::mutex> lock(lyricsMutex);
        const auto delay = kLyricsRetryDelay * (attempt + 1);
        const bool superseded = lyricsCondition.wait_for(lock, delay, [this] {
          return stopLyricsWorker || pendingLyricsTrack.has_value();
        });
        if (superseded) {
          resolution = LyricsResolution{};  // a newer track is waiting; its generation check wins
          break;
        }
      }

      resolution = ResolveLyrics(lyricsInstallDirectory, track, L"Milkwave/1.0", apiUrl);
    }

    std::lock_guard<std::mutex> lock(lyricsMutex);
    if (requestGeneration == lyricsRequestGeneration) {
      const wchar_t* stateText = L"unknown";
      switch (resolution.document.state) {
        case LyricsDocumentState::Loaded:
          stateText = L"loaded";
          break;
        case LyricsDocumentState::Instrumental:
          stateText = L"instrumental";
          break;
        case LyricsDocumentState::NotFound:
          stateText = L"not found";
          break;
        case LyricsDocumentState::Invalid:
          stateText = L"invalid";
          break;
        case LyricsDocumentState::Loading:
          stateText = L"loading";
          break;
        case LyricsDocumentState::Empty:
          stateText = L"empty";
          break;
      }
      const auto lineCount = resolution.document.lines.size();
      const auto plainTextLength = resolution.document.plainText.size();
      const auto cachePath = resolution.cachePath;
      const auto cacheSaved = resolution.cacheSaved;
      const auto cacheExists = resolution.cacheExists;
      const auto cacheSaveError = resolution.cacheSaveError;
      // Remember the backing file when one actually exists on disk (a locally
      // found file, or an LRCLIB result that was cached).
      if (resolution.source == LyricsSource::Local || resolution.cacheExists) {
        currentLyricsFile = resolution.cachePath;
      } else {
        currentLyricsFile.clear();
      }
      lyricsDocument = std::move(resolution.document);
      m_lastShownLyricsPositionMs = 0;
      m_hasShownLyricsPosition = false;
      const wchar_t* sourceText = resolution.source == LyricsSource::Local ? L"local" : resolution.source == LyricsSource::Lrclib ? L"lrclib"
                                                                                                                                  : L"none";
      std::wstring message = L"Lyrics result: " + track.artist + L" - " + track.title + L" state=" + stateText +
                             L" source=" + sourceText + L" lines=" + std::to_wstring(lineCount) +
                             L" plainChars=" + std::to_wstring(plainTextLength) +
                             L" http=" + std::to_wstring(resolution.httpStatus);
      if (!cachePath.empty()) {
        message += L" cache=" + cachePath.wstring() + L" cacheSaved=" + (cacheSaved ? L"true" : L"false") +
                   L" cacheExists=" + (cacheExists ? L"true" : L"false");
      }
      if (cacheSaveError != 0) message += L" cacheSaveError=" + std::to_wstring(cacheSaveError);
      if (!resolution.error.empty()) message += L" error=" + resolution.error;
      LogInfo(std::move(message));
    } else {
      LogInfo(L"Lyrics result discarded for stale track: " + track.artist + L" - " + track.title);
    }
  }
}

bool Milkwave::SaveThumbnailToFile(const winrt::Windows::Media::Control::GlobalSystemMediaTransportControlsSessionMediaProperties& properties) {
  try {
    // Retrieve the thumbnail
    auto thumbnailRef = properties.Thumbnail();
    if (!thumbnailRef) {
      std::wcerr << L"No thumbnail available for the current media." << std::endl;
      return false;
    }

    // Open the thumbnail stream
    auto thumbnailStream = thumbnailRef.OpenReadAsync().get();
    auto decoder = winrt::Windows::Graphics::Imaging::BitmapDecoder::CreateAsync(thumbnailStream).get();

    // Encode the image as a PNG and save it to the file
    auto fileStream = winrt::Windows::Storage::Streams::InMemoryRandomAccessStream();
    auto encoder = winrt::Windows::Graphics::Imaging::BitmapEncoder::CreateAsync(
                       winrt::Windows::Graphics::Imaging::BitmapEncoder::PngEncoderId(), fileStream)
                       .get();

    encoder.SetSoftwareBitmap(decoder.GetSoftwareBitmapAsync().get());
    encoder.FlushAsync().get();

    // Write the encoded image to the file
    std::ofstream outputFile(coverSpriteFilePath, std::ios::binary);
    if (!outputFile.is_open()) {
      std::wcerr << L"Failed to open file for writing: " << coverSpriteFilePath << std::endl;
      return false;
    }

    // Use DataReader to read the stream content
    auto size = fileStream.Size();
    fileStream.Seek(0);
    auto buffer = winrt::Windows::Storage::Streams::Buffer(static_cast<uint32_t>(size));
    fileStream.ReadAsync(buffer, static_cast<uint32_t>(size), winrt::Windows::Storage::Streams::InputStreamOptions::None).get();

    outputFile.write(reinterpret_cast<const char*>(buffer.data()), buffer.Length());
    outputFile.close();

    std::wcout << L"Thumbnail saved to: " << coverSpriteFilePath.wstring() << std::endl;
    coverUpdated = true;
    return true;
  } catch (const std::exception& e) {
    LogException(L"SaveThumbnailToFile", e, false);
  }
  return false;
}

void Milkwave::LogDebug(std::wstring info) {
  if (logLevel < 3) return;
  WriteLog(L"DEBUG", info);
}

void Milkwave::LogDebug(const wchar_t* info) {
  if (logLevel < 3) return;
  WriteLog(L"DEBUG", info ? std::wstring(info) : L"");
}

void Milkwave::LogInfo(std::wstring info) {
  LogInfo(info.c_str());
}

void Milkwave::LogInfo(const wchar_t* info) {
  if (logLevel < 2) return;
  WriteLog(L"INFO", info ? std::wstring(info) : L"");
}

void Milkwave::WriteLog(const wchar_t* level, const std::wstring& message) {
  try {
    std::lock_guard<std::mutex> lock(logMutex);
    std::filesystem::path directory = logDirectory;
    if (directory.empty()) directory = std::filesystem::current_path() / L"log";
    std::filesystem::create_directories(directory);

    const auto systemNow = std::chrono::system_clock::now();
    const auto milliseconds = std::chrono::duration_cast<std::chrono::milliseconds>(systemNow.time_since_epoch()) % 1000;
    const std::time_t now = std::chrono::system_clock::to_time_t(systemNow);
    std::tm localTime{};
    localtime_s(&localTime, &now);
    wchar_t date[16] = {};
    wchar_t clockTime[32] = {};
    std::wcsftime(date, _countof(date), L"%Y-%m-%d", &localTime);
    wchar_t timeWithoutMilliseconds[16] = {};
    std::wcsftime(timeWithoutMilliseconds, _countof(timeWithoutMilliseconds), L"%H:%M:%S", &localTime);
    swprintf_s(clockTime, L"%s.%03lld", timeWithoutMilliseconds, static_cast<long long>(milliseconds.count()));

    std::wstring_convert<std::codecvt_utf8<wchar_t>> converter;
    std::ofstream logFile(directory / (std::wstring(date) + L".visualizer.log"), std::ios::app);
    if (!logFile.is_open()) return;
    logFile << converter.to_bytes(clockTime) << " - [" << converter.to_bytes(level ? level : L"LOG") << "] "
            << converter.to_bytes(message) << std::endl;
  } catch (...) {
  }
}

void Milkwave::LogException(const wchar_t* context, const std::exception& e, bool showMessage) {
  if (logLevel < 1) return;

  std::wstring_convert<std::codecvt_utf8<wchar_t>> converter;
  std::wstring exceptionMessage;
  try {
    exceptionMessage = converter.from_bytes(e.what());
  } catch (...) {
    exceptionMessage = L"<exception text conversion failed>";
  }

  std::wstring logMessage = L"caught exception: " + std::wstring(context ? context : L"unknown") + L": " + exceptionMessage;
  logMessage += L"\nStack trace:";
  HANDLE process = GetCurrentProcess();
  SymInitialize(process, NULL, TRUE);
  void* stack[64];
  USHORT frames = CaptureStackBackTrace(0, 64, stack, NULL);
  SYMBOL_INFO* symbol = (SYMBOL_INFO*)malloc(sizeof(SYMBOL_INFO) + 256 * sizeof(char));
  if (symbol != NULL) {
    symbol->MaxNameLen = 255;
    symbol->SizeOfStruct = sizeof(SYMBOL_INFO);
    for (USHORT i = 0; i < frames; i++) {
      if (!SymFromAddr(process, (DWORD64)(stack[i]), 0, symbol)) continue;
      logMessage += L"\n" + std::to_wstring(frames - i - 1) + L": ";
      try {
        logMessage += converter.from_bytes(symbol->Name);
      } catch (...) {
        logMessage += L"<unknown>";
      }
      wchar_t address[32] = {};
      swprintf_s(address, L" - 0x%llX", static_cast<unsigned long long>(symbol->Address));
      logMessage += address;
    }
    free(symbol);
  }
  SymCleanup(process);
  WriteLog(L"ERROR", logMessage);

  if (showMessage) {
    std::wstring message = L"An unexpected error occurred:\n\n";
    message += exceptionMessage;
    message += L"\n\nDetails have been written to the log directory. Please open an issue on GitHub if the problem persists.\n\nPress Ctrl+O in the Remote to restart Visualizer.";
    MessageBoxW(NULL, message.c_str(), L"Milkwave Error", MB_OK | MB_ICONERROR);
  }
}
