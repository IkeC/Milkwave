#include "Lyrics.h"

#include <winsock2.h>

#include <atomic>
#include <cassert>
#include <filesystem>
#include <sstream>
#include <string>
#include <thread>

#include "song_timeline.h"

namespace {

void TestParseAndSelection() {
  const auto document = ParseLrcUtf8("[ar:bjork]\n[ti:Joga]\n[offset:500]\n[00:02.5][00:01]One\n[00:03]\xE2\x9C\x93");
  assert(document.state == LyricsDocumentState::Loaded);
  assert(document.lines.size() == 3);
  assert(document.lines[0].startMs == 1000);
  assert(document.lines[1].startMs == 2500);
  assert(document.lines[2].text == L"\x2713");
  assert(document.CurrentLine(1499) == nullptr);
  assert(document.CurrentLine(1500)->text == L"One");
  assert(document.CurrentLine(3500)->text == L"\x2713");
}

void TestDuplicateAndMalformedInput() {
  const auto document = ParseLrcUtf8("[00:01]first\n[00:01]second\n[bad]ignored\nplain");
  assert(document.state == LyricsDocumentState::Loaded);
  assert(document.CurrentLine(1000)->text == L"second");
  assert(document.plainText == L"plain");

  const auto invalid = ParseLrcUtf8("\xFF");
  assert(invalid.state == LyricsDocumentState::Invalid);
}

void TestSongTimelineClock() {
  SongTimelineClock clock;
  clock.Update(1000, 10000, 1000, 1000, 0, true, 1.0);
  assert(clock.Position(500) == 1500);

  clock.Update(1500, 10000, 1500, 1500, 500, false, 1.0);
  assert(clock.Position(1500) == 1500);
  assert(clock.Position(2500) == 1500);

  clock.Update(1500, 10000, 2500, 2500, 2500, true, 2.0);
  assert(clock.Position(3000) == 2500);
  assert(clock.Position(3500) == 3500);

  clock.Update(1200, 10000, 2000, 3000, 3500, true, 1.0);
  assert(clock.Position(3500) >= 1200);

  clock.Update(9000, 5000, 4000, 4000, 4000, true, 1.0);
  assert(clock.Position(4000) == 5000);
}

void TestLocalResolution() {
  const auto root = std::filesystem::temp_directory_path() / L"milkwave-lyrics-tests";
  std::filesystem::remove_all(root);
  const LyricsTrackIdentity track{L"Björk", L"Joga", L"Homogenic", 245000};
  const auto expected = LyricsPathForTrack(root, track);
  std::filesystem::create_directories(expected.parent_path());
  assert(SaveLyricsFileAtomic(expected, "[00:01]hello\n"));
  assert(LoadLyricsFile(expected).CurrentLine(1000)->text == L"hello");
  assert(LyricsDirectory(root) == root / L"resources" / L"lyrics");
  assert(FindLocalLyrics(root, track) == expected);
  std::filesystem::remove_all(root);
}

// Serves a canned /api/search response and 404 for everything else (the /api/get lookup), so the
// LRCLIB fallback path can be exercised without network access.
class LoopbackLyricsApi {
 public:
  explicit LoopbackLyricsApi(std::string searchBody) : searchBody_(std::move(searchBody)) {
    WSADATA data = {};
    if (WSAStartup(MAKEWORD(2, 2), &data) != 0) return;
    listener_ = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (listener_ == INVALID_SOCKET) return;
    sockaddr_in address = {};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (bind(listener_, reinterpret_cast<sockaddr*>(&address), sizeof(address)) == SOCKET_ERROR ||
        listen(listener_, SOMAXCONN) == SOCKET_ERROR) {
      closesocket(listener_);
      listener_ = INVALID_SOCKET;
      return;
    }
    int addressLength = sizeof(address);
    if (getsockname(listener_, reinterpret_cast<sockaddr*>(&address), &addressLength) == SOCKET_ERROR) {
      closesocket(listener_);
      listener_ = INVALID_SOCKET;
      return;
    }
    port_ = ntohs(address.sin_port);
    thread_ = std::thread([this] { Serve(); });
  }

  ~LoopbackLyricsApi() {
    stopping_ = true;
    if (listener_ != INVALID_SOCKET) {
      sockaddr_in address = {};
      address.sin_family = AF_INET;
      address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
      address.sin_port = htons(port_);
      SOCKET wake = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
      connect(wake, reinterpret_cast<sockaddr*>(&address), sizeof(address));
      closesocket(wake);
    }
    if (thread_.joinable()) thread_.join();
    if (listener_ != INVALID_SOCKET) closesocket(listener_);
    WSACleanup();
  }

  bool IsReady() const { return listener_ != INVALID_SOCKET; }
  std::wstring ApiUrl() const { return L"http://127.0.0.1:" + std::to_wstring(port_) + L"/api"; }

 private:
  void Serve() {
    while (!stopping_) {
      SOCKET client = accept(listener_, nullptr, nullptr);
      if (client == INVALID_SOCKET) return;
      std::string request(4096, '\0');
      const int received = recv(client, request.data(), static_cast<int>(request.size()) - 1, 0);
      request.resize(received > 0 ? static_cast<std::size_t>(received) : 0);
      const bool isSearch = request.find("GET /api/search") != std::string::npos;
      const std::string body =
          isSearch ? searchBody_
                   : R"({"message":"Failed to find specified track","name":"TrackNotFound","statusCode":404})";
      std::ostringstream response;
      response << "HTTP/1.1 " << (isSearch ? "200 OK" : "404 Not Found") << "\r\n"
               << "Content-Type: application/json\r\n"
               << "Content-Length: " << body.size() << "\r\n"
               << "Connection: close\r\n\r\n"
               << body;
      const auto payload = response.str();
      send(client, payload.data(), static_cast<int>(payload.size()), 0);
      closesocket(client);
    }
  }

  std::string searchBody_;
  SOCKET listener_ = INVALID_SOCKET;
  unsigned short port_ = 0;
  std::atomic<bool> stopping_{false};
  std::thread thread_;
};

LyricsResolution ResolveFromSearch(const std::string& searchBody, std::wstring* cachedFirstLine = nullptr) {
  LoopbackLyricsApi api(searchBody);
  assert(api.IsReady());
  const auto root = std::filesystem::temp_directory_path() / L"milkwave-lyrics-candidate-tests";
  std::filesystem::remove_all(root);
  const LyricsTrackIdentity track{L"Iron Maiden", L"Fear of the Dark", L"Fear of the Dark", 437000};
  auto result = ResolveLyrics(root, track, L"MilkwaveLyricsTests/1.0", api.ApiUrl());
  if (cachedFirstLine && result.cacheSaved) {
    const auto cached = LoadLyricsFile(result.cachePath);
    if (!cached.lines.empty()) *cachedFirstLine = cached.lines.front().text;
  }
  std::filesystem::remove_all(root);
  return result;
}

void TestSearchCandidateTierAndDuration() {
  // Ordered so that "first record with lyrics" would pick the live version, and the live version
  // is not "close" in duration while the studio version is.
  std::wstring cachedFirstLine;
  const auto result = ResolveFromSearch(
      R"json([
    {"trackName":"Fear of the Dark","artistName":"Iron Maiden","albumName":"Fear of the Dark (Live)","duration":500,"instrumental":false,"syncedLyrics":"[00:01]Live line"},
    {"trackName":"Fear of the Dark","artistName":"Iron Maiden","albumName":"Fear of the Dark","duration":437,"instrumental":false,"plainLyrics":"Plain line"},
    {"trackName":"Fear of the Dark","artistName":"Iron Maiden","albumName":"Fear of the Dark","duration":437,"instrumental":true},
    {"trackName":"Fear of the Dark","artistName":"Iron Maiden","albumName":"Fear of the Dark","duration":438,"instrumental":false,"syncedLyrics":"[00:01]Studio line"}
  ])json",
      &cachedFirstLine);
  assert(result.httpStatus == 200);
  assert(result.source == LyricsSource::Lrclib);
  assert(result.document.state == LyricsDocumentState::Loaded);
  assert(result.document.lines.size() == 1);
  assert(result.document.lines.front().text == L"Studio line");
  assert(result.cacheSaved);
  assert(cachedFirstLine == L"Studio line");
}

void TestSearchCandidateAlbumBreaksTies() {
  // Both candidates are within the duration tolerance; the matching album decides. The album
  // comparison is case-insensitive.
  const auto result = ResolveFromSearch(R"json([
    {"trackName":"Fear of the Dark","artistName":"Iron Maiden","albumName":"Best Of","duration":436,"instrumental":false,"syncedLyrics":"[00:01]Compilation line"},
    {"trackName":"Fear of the Dark","artistName":"Iron Maiden","albumName":"fear of the dark","duration":438,"instrumental":false,"syncedLyrics":"[00:01]Album line"}
  ])json");
  assert(result.document.state == LyricsDocumentState::Loaded);
  assert(result.document.lines.front().text == L"Album line");
}

void TestSearchCandidateClosestDuration() {
  // Nothing is within the tolerance and no album matches, so the closest duration wins.
  const auto result = ResolveFromSearch(R"json([
    {"trackName":"Fear of the Dark","artistName":"Iron Maiden","albumName":"Fear of the Dark","duration":300,"instrumental":false,"syncedLyrics":"[00:01]Short edit"},
    {"trackName":"Fear of the Dark","artistName":"Iron Maiden","albumName":"Fear of the Dark","duration":470,"instrumental":false,"syncedLyrics":"[00:01]Long version"}
  ])json");
  assert(result.document.lines.front().text == L"Long version");
}

void TestSearchCandidateInstrumental() {
  const auto result = ResolveFromSearch(R"json([
    {"trackName":"Fear of the Dark","artistName":"Iron Maiden","albumName":"Fear of the Dark","duration":437,"instrumental":true}
  ])json");
  assert(result.source == LyricsSource::Lrclib);
  assert(result.document.state == LyricsDocumentState::Instrumental);
}

void TestLrclibFearOfTheDark() {
  const auto root = std::filesystem::temp_directory_path() / L"milkwave-lrclib-tests";
  std::filesystem::remove_all(root);
  const LyricsTrackIdentity track{L"Iron Maiden", L"Fear of the Dark", L"Fear of the Dark", 437000};
  const auto result = ResolveLyrics(root, track, L"MilkwaveLyricsTests/1.0");
  assert(result.httpStatus == 200);
  assert(result.source == LyricsSource::Lrclib);
  assert(result.document.state == LyricsDocumentState::Loaded);
  assert(!result.document.lines.empty());
  assert(result.document.lines.front().startMs == 52520);
  assert(result.document.lines.front().text == L"I am a man who walks alone");
  assert(FindLocalLyrics(root, track).has_value());

  const auto cached = ResolveLyrics(root, track, L"MilkwaveLyricsTests/1.0");
  assert(cached.source == LyricsSource::Local);
  std::filesystem::remove_all(root);
}

}  // namespace

int main(int argc, char** argv) {
  TestParseAndSelection();
  TestDuplicateAndMalformedInput();
  TestSongTimelineClock();
  TestLocalResolution();
  TestSearchCandidateTierAndDuration();
  TestSearchCandidateAlbumBreaksTies();
  TestSearchCandidateClosestDuration();
  TestSearchCandidateInstrumental();
  if (argc > 1 && std::string(argv[1]) == "--network") TestLrclibFearOfTheDark();
  return 0;
}