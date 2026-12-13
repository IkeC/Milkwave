// plugin_renderui.cpp - UI overlay rendering (MyRenderUI)
// Extracted from plugin.cpp

#include "plugin.h"
#include "plugin_internals.h"
#include "utility.h"
#include "support.h"
#include "resource.h"
#include "defines.h"
#include "shell_defines.h"
#include "wasabi.h"
#include "milkwave.h"

#define MTO_UPPER_RIGHT 0
#define MTO_UPPER_LEFT 1
#define MTO_LOWER_RIGHT 2
#define MTO_LOWER_LEFT 3

#define SelectFont(n)     \
  {                       \
    pFont = GetFont(n);   \
    h = GetFontHeight(n); \
  }

#define SelectInfoFont()            \
  {                                 \
    pFont = GetInfoMonitorFont();   \
    h = GetInfoMonitorFontHeight(); \
  }

#define MyTextOut_BGCOLOR(str, corner, bDarkBox, boxColor)                                                                                                                                                              \
  {                                                                                                                                                                                                                     \
    SetRect(&r, 0, 0, xR - xL, 2048);                                                                                                                                                                                   \
    m_text.DrawTextW(pFont, str, -1, &r, DT_NOPREFIX | ((corner == MTO_UPPER_RIGHT) ? 0 : DT_SINGLELINE) | DT_WORD_ELLIPSIS | DT_CALCRECT | ((corner == MTO_UPPER_RIGHT) ? DT_RIGHT : 0), 0xFFFFFFFF, false, boxColor); \
    int w = r.right - r.left;                                                                                                                                                                                           \
    if (corner == MTO_UPPER_LEFT)                                                                                                                                                                                       \
      SetRect(&r, xL, *upper_left_corner_y, xL + w, *upper_left_corner_y + h);                                                                                                                                          \
    else if (corner == MTO_UPPER_RIGHT)                                                                                                                                                                                 \
      SetRect(&r, xR - w, *upper_right_corner_y, xR, *upper_right_corner_y + h);                                                                                                                                        \
    else if (corner == MTO_LOWER_LEFT)                                                                                                                                                                                  \
      SetRect(&r, xL, *lower_left_corner_y - h, xL + w, *lower_left_corner_y);                                                                                                                                          \
    else if (corner == MTO_LOWER_RIGHT)                                                                                                                                                                                 \
      SetRect(&r, xR - w, *lower_right_corner_y - h, xR, *lower_right_corner_y);                                                                                                                                        \
    m_text.DrawTextW(pFont, str, -1, &r, DT_NOPREFIX | ((corner == MTO_UPPER_RIGHT) ? 0 : DT_SINGLELINE) | DT_WORD_ELLIPSIS | ((corner == MTO_UPPER_RIGHT) ? DT_RIGHT : 0), 0xFFFFFFFF, bDarkBox, boxColor);            \
    if (corner == MTO_UPPER_LEFT)                                                                                                                                                                                       \
      *upper_left_corner_y += h;                                                                                                                                                                                        \
    else if (corner == MTO_UPPER_RIGHT)                                                                                                                                                                                 \
      *upper_right_corner_y += h;                                                                                                                                                                                       \
    else if (corner == MTO_LOWER_LEFT)                                                                                                                                                                                  \
      *lower_left_corner_y -= h;                                                                                                                                                                                        \
    else if (corner == MTO_LOWER_RIGHT)                                                                                                                                                                                 \
      *lower_right_corner_y -= h;                                                                                                                                                                                       \
  }

#define MyTextOut_Color(str, corner, color)                                                                                                                                                                          \
  {                                                                                                                                                                                                                  \
    SetRect(&r, 0, 0, xR - xL, 2048);                                                                                                                                                                                \
    m_text.DrawTextW(pFont, str, -1, &r, DT_NOPREFIX | ((corner == MTO_UPPER_RIGHT) ? 0 : DT_SINGLELINE) | DT_WORD_ELLIPSIS | DT_CALCRECT | ((corner == MTO_UPPER_RIGHT) ? DT_RIGHT : 0), color, false, 0xFF000000); \
    int w = r.right - r.left;                                                                                                                                                                                        \
    if (corner == MTO_UPPER_LEFT)                                                                                                                                                                                    \
      SetRect(&r, xL, *upper_left_corner_y, xL + w, *upper_left_corner_y + h);                                                                                                                                       \
    else if (corner == MTO_UPPER_RIGHT)                                                                                                                                                                              \
      SetRect(&r, xR - w, *upper_right_corner_y, xR, *upper_right_corner_y + h);                                                                                                                                     \
    else if (corner == MTO_LOWER_LEFT)                                                                                                                                                                               \
      SetRect(&r, xL, *lower_left_corner_y - h, xL + w, *lower_left_corner_y);                                                                                                                                       \
    else if (corner == MTO_LOWER_RIGHT)                                                                                                                                                                              \
      SetRect(&r, xR - w, *lower_right_corner_y - h, xR, *lower_right_corner_y);                                                                                                                                     \
    m_text.DrawTextW(pFont, str, -1, &r, DT_NOPREFIX | ((corner == MTO_UPPER_RIGHT) ? 0 : DT_SINGLELINE) | DT_WORD_ELLIPSIS | ((corner == MTO_UPPER_RIGHT) ? DT_RIGHT : 0), color, false, 0xFF000000);               \
    if (corner == MTO_UPPER_LEFT)                                                                                                                                                                                    \
      *upper_left_corner_y += h;                                                                                                                                                                                     \
    else if (corner == MTO_UPPER_RIGHT)                                                                                                                                                                              \
      *upper_right_corner_y += h;                                                                                                                                                                                    \
    else if (corner == MTO_LOWER_LEFT)                                                                                                                                                                               \
      *lower_left_corner_y -= h;                                                                                                                                                                                     \
    else if (corner == MTO_LOWER_RIGHT)                                                                                                                                                                              \
      *lower_right_corner_y -= h;                                                                                                                                                                                    \
  }

#define MyTextOut(str, corner, bDarkBox) MyTextOut_BGCOLOR(str, corner, bDarkBox, 0xFF000000)

#define MyTextOut_Color_Box(str, corner, color)                                                                                                                                                                      \
  {                                                                                                                                                                                                                  \
    SetRect(&r, 0, 0, xR - xL, 2048);                                                                                                                                                                                \
    m_text.DrawTextW(pFont, str, -1, &r, DT_NOPREFIX | ((corner == MTO_UPPER_RIGHT) ? 0 : DT_SINGLELINE) | DT_WORD_ELLIPSIS | DT_CALCRECT | ((corner == MTO_UPPER_RIGHT) ? DT_RIGHT : 0), color, false, 0xFF000000); \
    int w = r.right - r.left;                                                                                                                                                                                        \
    if (corner == MTO_UPPER_LEFT)                                                                                                                                                                                    \
      SetRect(&r, xL, *upper_left_corner_y, xL + w, *upper_left_corner_y + h);                                                                                                                                       \
    else if (corner == MTO_UPPER_RIGHT)                                                                                                                                                                              \
      SetRect(&r, xR - w, *upper_right_corner_y, xR, *upper_right_corner_y + h);                                                                                                                                     \
    else if (corner == MTO_LOWER_LEFT)                                                                                                                                                                               \
      SetRect(&r, xL, *lower_left_corner_y - h, xL + w, *lower_left_corner_y);                                                                                                                                       \
    else if (corner == MTO_LOWER_RIGHT)                                                                                                                                                                              \
      SetRect(&r, xR - w, *lower_right_corner_y - h, xR, *lower_right_corner_y);                                                                                                                                     \
    m_text.DrawTextW(pFont, str, -1, &r, DT_NOPREFIX | ((corner == MTO_UPPER_RIGHT) ? 0 : DT_SINGLELINE) | DT_WORD_ELLIPSIS | ((corner == MTO_UPPER_RIGHT) ? DT_RIGHT : 0), color, true, 0xFF000000);                \
    if (corner == MTO_UPPER_LEFT)                                                                                                                                                                                    \
      *upper_left_corner_y += h;                                                                                                                                                                                     \
    else if (corner == MTO_UPPER_RIGHT)                                                                                                                                                                              \
      *upper_right_corner_y += h;                                                                                                                                                                                    \
    else if (corner == MTO_LOWER_LEFT)                                                                                                                                                                               \
      *lower_left_corner_y -= h;                                                                                                                                                                                     \
    else if (corner == MTO_LOWER_RIGHT)                                                                                                                                                                              \
      *lower_right_corner_y -= h;                                                                                                                                                                                    \
  }

#define MyTextOut_Shadow(str, corner)                                                                                                            \
  {                                                                                                                                              \
    /* calc rect size */                                                                                                                         \
    SetRect(&r, 0, 0, xR - xL, 2048);                                                                                                            \
    m_text.DrawTextW(pFont, (wchar_t*)str, -1, &r, DT_NOPREFIX | DT_SINGLELINE | DT_WORD_ELLIPSIS | DT_CALCRECT, 0xFFFFFFFF, false, 0xFF000000); \
    int w = r.right - r.left;                                                                                                                    \
    /* first the shadow */                                                                                                                       \
    if (corner == MTO_UPPER_LEFT)                                                                                                                \
      SetRect(&r, xL, *upper_left_corner_y, xL + w, *upper_left_corner_y + h);                                                                   \
    else if (corner == MTO_UPPER_RIGHT)                                                                                                          \
      SetRect(&r, xR - w, *upper_right_corner_y, xR, *upper_right_corner_y + h);                                                                 \
    else if (corner == MTO_LOWER_LEFT)                                                                                                           \
      SetRect(&r, xL, *lower_left_corner_y - h, xL + w, *lower_left_corner_y);                                                                   \
    else if (corner == MTO_LOWER_RIGHT)                                                                                                          \
      SetRect(&r, xR - w, *lower_right_corner_y - h, xR, *lower_right_corner_y);                                                                 \
    r.top += 1;                                                                                                                                  \
    r.left += 1;                                                                                                                                 \
    m_text.DrawTextW(pFont, (wchar_t*)str, -1, &r, DT_NOPREFIX | DT_SINGLELINE | DT_WORD_ELLIPSIS, 0xFF000000, false, 0xFF000000);               \
    /* now draw real text */                                                                                                                     \
    r.top -= 1;                                                                                                                                  \
    r.left -= 1;                                                                                                                                 \
    m_text.DrawTextW(pFont, (wchar_t*)str, -1, &r, DT_NOPREFIX | DT_SINGLELINE | DT_WORD_ELLIPSIS, 0xFFFFFFFF, false, 0xFF000000);               \
    if (corner == MTO_UPPER_LEFT)                                                                                                                \
      *upper_left_corner_y += h;                                                                                                                 \
    else if (corner == MTO_UPPER_RIGHT)                                                                                                          \
      *upper_right_corner_y += h;                                                                                                                \
    else if (corner == MTO_LOWER_LEFT)                                                                                                           \
      *lower_left_corner_y -= h;                                                                                                                 \
    else if (corner == MTO_LOWER_RIGHT)                                                                                                          \
      *lower_right_corner_y -= h;                                                                                                                \
  }

#define MyTextOut_Shadow_Color(str, corner, color)                                                                                          \
  {                                                                                                                                         \
    /* calc rect size */                                                                                                                    \
    SetRect(&r, 0, 0, xR - xL, 2048);                                                                                                       \
    m_text.DrawTextW(pFont, (wchar_t*)str, -1, &r, DT_NOPREFIX | DT_SINGLELINE | DT_WORD_ELLIPSIS | DT_CALCRECT, color, false, 0xFF000000); \
    int w = r.right - r.left;                                                                                                               \
    /* first the shadow */                                                                                                                  \
    if (corner == MTO_UPPER_LEFT)                                                                                                           \
      SetRect(&r, xL, *upper_left_corner_y, xL + w, *upper_left_corner_y + h);                                                              \
    else if (corner == MTO_UPPER_RIGHT)                                                                                                     \
      SetRect(&r, xR - w, *upper_right_corner_y, xR, *upper_right_corner_y + h);                                                            \
    else if (corner == MTO_LOWER_LEFT)                                                                                                      \
      SetRect(&r, xL, *lower_left_corner_y - h, xL + w, *lower_left_corner_y);                                                              \
    else if (corner == MTO_LOWER_RIGHT)                                                                                                     \
      SetRect(&r, xR - w, *lower_right_corner_y - h, xR, *lower_right_corner_y);                                                            \
    r.top += 1;                                                                                                                             \
    r.left += 1;                                                                                                                            \
    m_text.DrawTextW(pFont, (wchar_t*)str, -1, &r, DT_NOPREFIX | DT_SINGLELINE | DT_WORD_ELLIPSIS, 0xFF000000, false, 0xFF000000);          \
    /* now draw real text */                                                                                                                \
    r.top -= 1;                                                                                                                             \
    r.left -= 1;                                                                                                                            \
    m_text.DrawTextW(pFont, (wchar_t*)str, -1, &r, DT_NOPREFIX | DT_SINGLELINE | DT_WORD_ELLIPSIS, color, false, 0xFF000000);               \
    if (corner == MTO_UPPER_LEFT)                                                                                                           \
      *upper_left_corner_y += h;                                                                                                            \
    else if (corner == MTO_UPPER_RIGHT)                                                                                                     \
      *upper_right_corner_y += h;                                                                                                           \
    else if (corner == MTO_LOWER_LEFT)                                                                                                      \
      *lower_left_corner_y -= h;                                                                                                            \
    else if (corner == MTO_LOWER_RIGHT)                                                                                                     \
      *lower_right_corner_y -= h;                                                                                                           \
  }

void CPlugin::WrapLyricsText(const std::wstring& text, int wrapWidthPixels, LPD3DXFONT measureFont,
                             std::vector<std::wstring>& outLines) const {
  outLines.clear();
  if (text.empty() || wrapWidthPixels <= 0 || !measureFont) return;
  const auto measureWidth = [measureFont, wrapWidthPixels](const std::wstring& value) {
    RECT measure = {0, 0, wrapWidthPixels, 1000};
    measureFont->DrawTextW(NULL, value.data(), -1, &measure,
                           DT_CALCRECT | DT_SINGLELINE | DT_NOCLIP, 0xFFFFFFFF);
    return measure.right - measure.left;
  };

  std::vector<std::wstring> words;
  std::wstring fullText;
  std::size_t start = 0;
  while (start < text.size()) {
    const std::size_t wordStart = text.find_first_not_of(L' ', start);
    if (wordStart == std::wstring::npos) break;
    const std::size_t wordEnd = text.find(L' ', wordStart);
    words.push_back(text.substr(wordStart, wordEnd == std::wstring::npos ? std::wstring::npos : wordEnd - wordStart));
    if (!fullText.empty()) fullText += L' ';
    fullText += words.back();
    if (wordEnd == std::wstring::npos) break;
    start = wordEnd + 1;
  }
  if (words.empty()) return;

  std::vector<std::wstring> greedyLines;
  std::wstring current = words.front();
  for (std::size_t i = 1; i < words.size(); ++i) {
    const std::wstring candidate = current + L' ' + words[i];
    if (measureWidth(candidate) > wrapWidthPixels) {
      greedyLines.push_back(std::move(current));
      current = words[i];
    } else {
      current = candidate;
    }
  }
  greedyLines.push_back(std::move(current));
  if (greedyLines.size() == 1) {
    outLines = std::move(greedyLines);
    return;
  }

  const std::size_t wordCount = words.size();
  std::vector<std::vector<int>> widths(wordCount, std::vector<int>(wordCount));
  for (std::size_t first = 0; first < wordCount; ++first) {
    std::wstring line;
    for (std::size_t last = first; last < wordCount; ++last) {
      if (!line.empty()) line += L' ';
      line += words[last];
      widths[first][last] = measureWidth(line);
    }
  }

  const auto preferredBreak = [&words](std::size_t leftWord) {
    const auto& left = words[leftWord];
    if (!left.empty() && (left.back() == L',' || left.back() == L'!' || left.back() == L'?')) return true;
    const auto& right = words[leftWord + 1];
    return !right.empty() &&
           (right.front() == L'(' || right.front() == L'[' || right.front() == L'{');
  };

  struct Layout {
    bool valid = false;
    int punctuationBreaks = 0;
    long long balanceCost = 0;
    std::size_t previousWord = 0;
  };
  const std::size_t rowCount = greedyLines.size();
  std::vector<std::vector<Layout>> layouts(rowCount + 1, std::vector<Layout>(wordCount + 1));
  layouts[0][0].valid = true;
  const long long targetWidth = measureWidth(fullText);

  for (std::size_t rows = 1; rows <= rowCount; ++rows) {
    for (std::size_t end = rows; end <= wordCount; ++end) {
      for (std::size_t first = rows - 1; first < end; ++first) {
        const auto& previous = layouts[rows - 1][first];
        if (!previous.valid) continue;
        const int lineWidth = widths[first][end - 1];
        if (end - first > 1 && lineWidth > wrapWidthPixels) continue;

        const long long deviation = static_cast<long long>(lineWidth) * rowCount - targetWidth;
        const int punctuationBreaks =
            previous.punctuationBreaks + (end < wordCount && preferredBreak(end - 1) ? 1 : 0);
        const long long balanceCost = previous.balanceCost + deviation * deviation;
        auto& layout = layouts[rows][end];
        if (!layout.valid || punctuationBreaks > layout.punctuationBreaks ||
            (punctuationBreaks == layout.punctuationBreaks && balanceCost < layout.balanceCost)) {
          layout.valid = true;
          layout.punctuationBreaks = punctuationBreaks;
          layout.balanceCost = balanceCost;
          layout.previousWord = first;
        }
      }
    }
  }

  if (!layouts[rowCount][wordCount].valid) {
    outLines = std::move(greedyLines);
    return;
  }
  std::vector<std::wstring> wrapped(rowCount);
  std::size_t end = wordCount;
  for (std::size_t rows = rowCount; rows > 0; --rows) {
    const std::size_t first = layouts[rows][end].previousWord;
    for (std::size_t i = first; i < end; ++i) {
      if (!wrapped[rows - 1].empty()) wrapped[rows - 1] += L' ';
      wrapped[rows - 1] += words[i];
    }
    end = first;
  }
  outLines = std::move(wrapped);
}

void CPlugin::DrawActiveSongTitles(int width, int height) {
  if (width <= 0 || height <= 0)
    return;

  for (int i = 0; i < NUM_SUPERTEXTS; i++) {
    float fProgress = (GetRealTime() - m_supertexts[i].fStartTime) / m_supertexts[i].fDuration;
    if (m_supertexts[i].fStartTime >= 0 &&
        !m_supertexts[i].bRedrawSuperText && fProgress <= 1.0f) {
      ShowSongTitleAnim(width, height, min(fProgress, 0.9999f), i);
    }
  }
}

void CPlugin::RenderFullResOverlayExtras(int width, int height) {
  // Supertexts (song titles and custom messages) draw in -1..1 screen space in
  // ShowSongTitleAnim and therefore rely on the caller's projection. RenderFrame
  // calls this with the preset's projection, but the overlay pass runs after
  // PrepareFor2DDrawing_B(), whose pixel-based ortho matrix collapsed every
  // supertext into a couple of pixels at the screen center (messages and titles
  // vanished at reduced render quality). Use the screen-space projection here and
  // hand the caller's one back for the pixel-based UI texts drawn afterwards.
  LPDIRECT3DDEVICE9 lpDevice = GetDevice();
  D3DXMATRIX savedProj, savedView, savedWorld;
  if (lpDevice) {
    lpDevice->GetTransform(D3DTS_PROJECTION, &savedProj);
    lpDevice->GetTransform(D3DTS_VIEW, &savedView);
    lpDevice->GetTransform(D3DTS_WORLD, &savedWorld);

    D3DXMATRIX ortho, identity;
    D3DXMatrixOrthoLH(&ortho, 2.0f, -2.0f, 0.0f, 1.0f);  // x/y in -1..1, y=-1 is top
    D3DXMatrixIdentity(&identity);
    lpDevice->SetTransform(D3DTS_PROJECTION, &ortho);
    lpDevice->SetTransform(D3DTS_VIEW, &identity);
    lpDevice->SetTransform(D3DTS_WORLD, &identity);
  }

  // Drawn before the texts so the cover stays under the titles/lyrics, like it
  // does in the preset pass (a reduced render quality defers the cover here).
  DrawDeferredCoverSprites(SPRITE_PASS_COVER_OVERLAY);
  DrawActiveSongTitles(width, height);
  RenderLyricsOverlay(false, width, height);

  if (lpDevice) {
    lpDevice->SetTransform(D3DTS_PROJECTION, &savedProj);
    lpDevice->SetTransform(D3DTS_VIEW, &savedView);
    lpDevice->SetTransform(D3DTS_WORLD, &savedWorld);
  }
}

void CPlugin::RenderLyricsOverlay(bool burnIn, int targetWidth, int targetHeight) {
  // The burn-in pass (burnIn=true) bakes the lyrics into the visualizer
  // texture during RenderFrame; the normal pass (burnIn=false) draws the crisp
  // overlay onto the backbuffer. m_lyricsBurnType controls when/how the
  // burn-in is used:
  //   1 = (default) burn a line into the texture only when its fade-out
  //       starts; the current line is not baked while it is on screen.
  //   2 = bake the current line as it fades in (original behavior); the
  //       previous line additionally lingers for m_lyricsBurnTime.
  //   3 = burn-in only: skip the normal backbuffer overlay entirely.
  // Unlike earlier versions, burn types 1 and 2 do NOT disable the normal
  // overlay (Burn>0 must never hide the live lyrics); only type 3 does.
  if (!m_lyricsDisplayEnabled || !m_lyricsFontObject)
    return;
  if (!burnIn && m_lyricsBurnType == 3)
    return;
  if (burnIn && (m_lyricsBurnTime <= 0.0f || m_lyricsBurnType == 0))
    return;

  const auto lyricState = ::milkwave.CurrentLyricsVisualState(m_lyricsOffsetMs, m_lyricsFade);
  std::wstring lyricText = lyricState.text;
  if (lyricText.empty())
    return;

  if (m_lyricsLineClearPending) {
    m_lyricsLineClearPending = false;
    m_lyricsClearedLineStartMs = lyricState.startMs;
    m_burnLyricsActiveText.clear();
    m_burnLyricsPrevText.clear();
    m_burnLyricsPrevChangeTime = -1.0;
  }
  if (m_lyricsClearedLineStartMs >= 0) {
    if (lyricState.startMs == m_lyricsClearedLineStartMs)
      return;
    m_lyricsClearedLineStartMs = -1;
  }

  int canvasWidth = burnIn ? m_nTexSizeX : (targetWidth > 0 ? targetWidth : GetWidth());
  int canvasHeight = burnIn ? m_nTexSizeY : (targetHeight > 0 ? targetHeight : GetHeight());
  if (canvasWidth <= 0 || canvasHeight <= 0)
    return;

  // Lyrics are rasterized at full resolution; scale the quad down when the
  // target is the reduced-quality backbuffer, and 1:1 on the overlay/preset.
  const int logicalWidth = GetWidth();
  const float drawResolutionScale = logicalWidth > 0 ? (float)canvasWidth / (float)logicalWidth : 1.0f;

  float opacity = lyricState.opacity;
  if (opacity < 0.0f) opacity = 0.0f;
  if (opacity > 1.0f) opacity = 1.0f;

  // Lyrics move from their start position to the final position while fading.
  float positionX = m_lyricsPositionX * opacity + m_lyricsStartX * (1.0f - opacity);
  float positionY = m_lyricsPositionY * opacity + m_lyricsStartY * (1.0f - opacity);
  if (positionX < 0.0f) positionX = 0.0f;
  if (positionX > 1.0f) positionX = 1.0f;
  if (positionY < 0.0f) positionY = 0.0f;
  if (positionY > 1.0f) positionY = 1.0f;
  float maxWidthRatio = m_lyricsMaxWidth;
  if (maxWidthRatio < 0.05f) maxWidthRatio = 0.05f;
  if (maxWidthRatio > 1.0f) maxWidthRatio = 1.0f;

  // Target (end-of-fade) font scale. The word wrap is laid out once at this
  // scale so the line breaks always match the fully-faded rendering.
  float targetScale = 1.0f;
  const float sizePerScale = (float)m_lyricsFontSize;
  const float scaleForSize = sizePerScale > 0.0f ? sizePerScale : 1.0f;
  // Auto Scale: size the font so ~(70 - LyricsFontSize) characters fit within
  // the LyricsMaxWidth area: a larger font-size value means fewer characters
  // per line, so the glyphs render larger. The measurement is normalized by
  // the current font scale so it stays stable frame to frame.
  if (m_lyricsAutoScale) {
    int maxChars = 72 - m_lyricsFontSize;
    if (maxChars < 8) maxChars = 8;
    // Measure against the on-screen window size so the overlay pass and the
    // burn pass always agree on the target font size (otherwise the font
    // would flip between two sizes every frame when Burn is enabled).
    const int maxWidthPixels = (int)((float)GetWidth() * maxWidthRatio);
    if (maxWidthPixels > 0) {
      const std::wstring sample(static_cast<std::size_t>(maxChars), L'W');
      RECT sampleRect = {0, 0, maxWidthPixels, 1000};
      m_lyricsFontObject->DrawTextW(NULL, sample.c_str(), -1, &sampleRect,
                                    DT_CALCRECT | DT_SINGLELINE | DT_NOCLIP, 0xFFFFFFFF);
      const int sampleWidth = sampleRect.right - sampleRect.left;
      const float baseScale = m_lyricsCurrentFontScale >= 0.0f ? m_lyricsCurrentFontScale : 1.0f;
      if (sampleWidth > 0) {
        // Widths are compared in the same units (GetWidth() is the window width and the
        // sample is measured with the full-resolution font), so the resulting font size -
        // and with it the on-screen lyric size - does not depend on the render quality.
        const float desiredSize = scaleForSize * baseScale * ((float)maxWidthPixels / (float)sampleWidth);
        int targetPixels = (int)(desiredSize + 0.5f);
        if (targetPixels < 8) targetPixels = 8;
        if (targetPixels > 256) targetPixels = 256;
        targetScale = (float)targetPixels / scaleForSize;
      }
    }
  }

  // The measure font is always at the TARGET scale so wrap measurements and
  // the pre-rendered texture are exact (GDI glyph widths do not scale
  // perfectly linearly with font size). The render font is intentionally NOT
  // recreated per-frame during the zoom anymore: the text is pre-rendered into
  // a texture at this target scale and GPU-scaled each frame (message-style),
  // so the zoom animates smoothly instead of stepping through integer GDI font
  // sizes. m_lyricsFontObject is still used only for the AutoScale sample
  // measurement above and stays at a fixed scale.
  const bool measureFontScaleChanged =
      (targetScale - m_lyricsMeasureFontScale) > 0.001f || (m_lyricsMeasureFontScale - targetScale) > 0.001f;
  if (!m_lyricsMeasureFontObject || measureFontScaleChanged)
    RecreateLyricsMeasureFont(targetScale);

  const int centerX = (int)(canvasWidth * positionX);
  const int centerY = (int)(canvasHeight * positionY);

  // Remember the previous line so it can be "burned" into the texture on fadeout.
  if (burnIn && m_lyricsBurnTime > 0.0f) {
    const double now = GetRealTime();
    if (lyricText != m_burnLyricsActiveText) {
      if (!m_burnLyricsActiveText.empty()) {
        m_burnLyricsPrevText = m_burnLyricsActiveText;
        m_burnLyricsPrevChangeTime = now;
      }
      m_burnLyricsActiveText = lyricText;
    }
  }

  // Lay the text out ONCE at the target scale (exact line breaks for the
  // fully-faded rendering) and cache it, so every frame during the zoom fade
  // draws the same lines — the wrap never changes, the text is just scaled.
  const int wrapCacheWidth = (int)((float)GetWidth() * maxWidthRatio);
  const bool wrapCacheScaleChanged =
      (targetScale - m_lyricsWrapCacheScale) > 0.001f || (m_lyricsWrapCacheScale - targetScale) > 0.001f;
  if (lyricText != m_lyricsWrapCacheText || wrapCacheWidth != m_lyricsWrapCacheWidth || wrapCacheScaleChanged ||
      m_lyricsWrapCacheLines.empty()) {
    WrapLyricsText(lyricText, wrapCacheWidth, m_lyricsMeasureFontObject, m_lyricsWrapCacheLines);
    m_lyricsWrapCacheText = lyricText;
    m_lyricsWrapCacheWidth = wrapCacheWidth;
    m_lyricsWrapCacheScale = targetScale;
  }

  // Pre-render the current wrapped text into an offscreen texture at the
  // target scale (message-style). This happens only when the text, the target
  // scale or the wrap width changes — NOT every frame.
  if (!m_lyricsTexture || m_lyricsTextureCacheText != lyricText ||
      m_lyricsTextureCacheScale != targetScale || m_lyricsTextureCacheWrapWidth != wrapCacheWidth) {
    RenderLyricsTextToTexture(m_lyricsTexture, m_lyricsTextureSizeX, m_lyricsTextureSizeY,
                              m_lyricsTextureUseW, m_lyricsTextureUseH, m_lyricsTextureCacheText,
                              m_lyricsTextureCacheScale, m_lyricsTextureCacheWrapWidth,
                              lyricText, m_lyricsWrapCacheLines, wrapCacheWidth, targetScale);
  }

  // Pre-render the previous ("burned") line into its own texture while it is
  // still fading out of the visualizer texture.
  if (burnIn && m_lyricsBurnTime > 0.0f && m_burnLyricsPrevChangeTime >= 0.0 && !m_burnLyricsPrevText.empty()) {
    std::vector<std::wstring> prevLines;
    WrapLyricsText(m_burnLyricsPrevText, wrapCacheWidth, m_lyricsMeasureFontObject, prevLines);
    if (!m_lyricsBurnTexture || m_lyricsBurnTextureCacheText != m_burnLyricsPrevText ||
        m_lyricsBurnTextureCacheScale != targetScale || m_lyricsBurnTextureCacheWrapWidth != wrapCacheWidth) {
      RenderLyricsTextToTexture(m_lyricsBurnTexture, m_lyricsBurnTextureSizeX, m_lyricsBurnTextureSizeY,
                                m_lyricsBurnTextureUseW, m_lyricsBurnTextureUseH, m_lyricsBurnTextureCacheText,
                                m_lyricsBurnTextureCacheScale, m_lyricsBurnTextureCacheWrapWidth,
                                m_burnLyricsPrevText, prevLines, wrapCacheWidth, targetScale);
    }
  }

  // Continuous (GPU) zoom scale for the fade: full size at opacity 1, scaled
  // toward m_lyricsZoom at opacity 0. Because the text is pre-rendered and
  // drawn as a scaled quad, this animates smoothly (no integer font steps).
  const float zoomScale = m_lyricsZoom + (1.0f - m_lyricsZoom) * opacity;

  // Burn type 2 bakes the current line into the texture at its live fade
  // opacity. Burn type 1 only burns a line when its fade-out starts, so the
  // current line is NOT baked here while it is on screen (only the leaving
  // line is, below).
  const bool bakeCurrentLine = !(burnIn && m_lyricsBurnType == 1);
  if (bakeCurrentLine)
    DrawLyricsTextureQuad(m_lyricsTexture, m_lyricsTextureUseW, m_lyricsTextureUseH,
                          m_lyricsTextureSizeX, m_lyricsTextureSizeY,
                          canvasWidth, canvasHeight, centerX, centerY, zoomScale, opacity,
                          drawResolutionScale);

  // Burn the previous line into the texture: it fades out over
  // m_lyricsBurnTime seconds after the current line takes over. This is the
  // "fade-out starts" burn used by both burn types 1 and 2.
  if (burnIn && m_lyricsBurnTime > 0.0f && m_burnLyricsPrevChangeTime >= 0.0 && !m_burnLyricsPrevText.empty()) {
    const double elapsed = GetRealTime() - m_burnLyricsPrevChangeTime;
    if (elapsed < m_lyricsBurnTime) {
      const float burnOpacity = 1.0f - (float)(elapsed / m_lyricsBurnTime);
      DrawLyricsTextureQuad(m_lyricsBurnTexture, m_lyricsBurnTextureUseW, m_lyricsBurnTextureUseH,
                            m_lyricsBurnTextureSizeX, m_lyricsBurnTextureSizeY,
                            canvasWidth, canvasHeight, centerX, centerY, zoomScale, burnOpacity,
                            drawResolutionScale);
    } else {
      m_burnLyricsPrevText.clear();
      m_burnLyricsPrevChangeTime = -1.0;
    }
  }
}

void CPlugin::RenderLyricsTextToTexture(LPDIRECT3DTEXTURE9& tex, int& texSizeX, int& texSizeY, int& useW, int& useH,
                                        std::wstring& cacheText, float& cacheScale, int& cacheWrapWidth,
                                        const std::wstring& text, const std::vector<std::wstring>& lines,
                                        int wrapWidthPixels, float targetScale) {
  if (text.empty() || lines.empty() || !m_lyricsMeasureFontObject) {
    useW = useH = 0;
    return;
  }
  if (tex && cacheText == text && cacheScale == targetScale && cacheWrapWidth == wrapWidthPixels)
    return;  // texture already holds this text at this scale

  LPDIRECT3DDEVICE9 lpDevice = GetDevice();
  if (!lpDevice) return;

  // Measure the wrapped block at the target scale (line height + max width).
  RECT lineRect = {0, 0, 1024, 1024};
  m_lyricsMeasureFontObject->DrawTextW(NULL, L"Ag", -1, &lineRect, DT_CALCRECT | DT_SINGLELINE, 0xFFFFFFFF);
  const int lineHeight = lineRect.bottom - lineRect.top;
  if (lineHeight <= 0) return;
  int maxLineWidth = 0;
  for (const auto& l : lines) {
    RECT r = {0, 0, 1024, 1024};
    m_lyricsMeasureFontObject->DrawTextW(NULL, l.c_str(), -1, &r, DT_CALCRECT | DT_SINGLELINE, 0xFFFFFFFF);
    const int w = r.right - r.left;
    if (w > maxLineWidth) maxLineWidth = w;
  }
  const int totalHeight = static_cast<int>(lines.size()) * lineHeight;

  // Measure the actual glyph ink vertically so background boxes can apply the
  // border symmetrically. Font line boxes include leading that varies by text.
  int inkTop = 0;
  int inkBottom = totalHeight;
  if ((m_lyricsOutlineMode >= 2) && m_lyricsMeasureFontObject) {
    HDC hdc = m_lyricsMeasureFontObject->GetDC();
    if (hdc) {
      TEXTMETRICW tm = {};
      if (GetTextMetricsW(hdc, &tm)) {
        MAT2 mat = {};
        mat.eM11.value = 1;
        mat.eM22.value = 1;
        int minTop = 0;
        int maxBottom = totalHeight;
        bool haveInk = false;
        for (std::size_t i = 0; i < lines.size(); ++i) {
          const int lineOffset = static_cast<int>(i) * lineHeight;
          for (wchar_t ch : lines[i]) {
            if (ch <= L' ') continue;
            GLYPHMETRICS gm = {};
            if (GetGlyphOutlineW(hdc, static_cast<UINT>(ch), GGO_METRICS, &gm, 0, NULL, &mat) == GDI_ERROR ||
                gm.gmBlackBoxY <= 0) {
              continue;
            }
            const int top = tm.tmAscent - gm.gmptGlyphOrigin.y + lineOffset;
            const int bottom = top + static_cast<int>(gm.gmBlackBoxY);
            if (!haveInk || top < minTop) minTop = top;
            if (!haveInk || bottom > maxBottom) maxBottom = bottom;
            haveInk = true;
          }
        }
        if (haveInk) {
          inkTop = minTop;
          inkBottom = maxBottom;
        }
      }
    }
  }

  int shadow = m_lyricsShadow;
  if (shadow < 0) shadow = 0;
  if (shadow > 16) shadow = 16;
  int outlineAmount = m_lyricsOutlineAmount;
  if (outlineAmount < 0) outlineAmount = 0;
  if (outlineAmount > 16) outlineAmount = 16;
  // Keep a small side inset at low border values, but do not let high values
  // grow the box horizontally beyond a uniform border.
  const int boxHorizontalPad =
      outlineAmount == 0 ? 0 : (outlineAmount < 8 ? 8 : outlineAmount);
  const bool hasBackground = (m_lyricsOutlineMode >= 2);
  int effectPadX = 0;
  int effectPadY = 0;
  if (m_lyricsOutlineMode == 1) {
    effectPadX = outlineAmount;
    effectPadY = outlineAmount;
  } else if (hasBackground) {
    effectPadX = boxHorizontalPad;
    effectPadY = outlineAmount;
  }
  if (shadow > effectPadX) effectPadX = shadow;
  if (shadow > effectPadY) effectPadY = shadow;
  // Antialiasing + effect bleed.
  const int padX = 8 + effectPadX;
  const int padY = 8 + effectPadY;
  const int neededW = maxLineWidth + 2 * padX;
  const int neededH = totalHeight + 2 * padY;
  if (neededW <= 0 || neededH <= 0) return;

  // D3D9 render-target textures are power-of-two.
  int sizeX = 16;
  while (sizeX < neededW) sizeX *= 2;
  int sizeY = 16;
  while (sizeY < neededH) sizeY *= 2;

  if (!tex || texSizeX != sizeX || texSizeY != sizeY) {
    SafeRelease(tex);
    texSizeX = sizeX;
    texSizeY = sizeY;
    if (D3DXCreateTexture(lpDevice, sizeX, sizeY, 1, D3DUSAGE_RENDERTARGET, D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT, &tex) !=
        D3D_OK) {
      tex = NULL;
      texSizeX = texSizeY = 0;
      return;
    }
  }

  // Render the text into the texture (GDI/D3DX text needs no projection).
  IDirect3DStateBlock9* stateBlock = NULL;
  if (lpDevice->CreateStateBlock(D3DSBT_ALL, &stateBlock) != D3D_OK)
    stateBlock = NULL;
  if (stateBlock)
    stateBlock->Capture();

  IDirect3DSurface9* pOldRT = NULL;
  IDirect3DSurface9* pOldDepthStencil = NULL;
  lpDevice->GetRenderTarget(0, &pOldRT);
  lpDevice->GetDepthStencilSurface(&pOldDepthStencil);
  D3DVIEWPORT9 oldViewport;
  lpDevice->GetViewport(&oldViewport);
  IDirect3DSurface9* pTexSurface = NULL;
  bool renderedTexture = false;
  lpDevice->SetDepthStencilSurface(NULL);
  if (tex->GetSurfaceLevel(0, &pTexSurface) == D3D_OK &&
      lpDevice->SetRenderTarget(0, pTexSurface) == D3D_OK) {
    pTexSurface->Release();
    pTexSurface = NULL;

    // Keep the viewport covering the whole texture so Clear() and the text
    // rects always target the full surface regardless of the ambient viewport.
    D3DVIEWPORT9 texViewport;
    texViewport.X = texViewport.Y = 0;
    texViewport.Width = sizeX;
    texViewport.Height = sizeY;
    texViewport.MinZ = 0.0f;
    texViewport.MaxZ = 1.0f;
    lpDevice->SetViewport(&texViewport);

    DWORD oldAlphaEnable = 0, oldSrcBlend = 0, oldDestBlend = 0;
    lpDevice->GetRenderState(D3DRS_ALPHABLENDENABLE, &oldAlphaEnable);
    lpDevice->GetRenderState(D3DRS_SRCBLEND, &oldSrcBlend);
    lpDevice->GetRenderState(D3DRS_DESTBLEND, &oldDestBlend);

    // Clear to transparent black.
    lpDevice->Clear(0, NULL, D3DCLEAR_TARGET, 0x00000000, 1.0f, 0);

    lpDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
    lpDevice->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
    lpDevice->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);

    int colorR = m_lyricsColorR < 0 ? 0 : m_lyricsColorR > 255 ? 255
                                                               : m_lyricsColorR;
    int colorG = m_lyricsColorG < 0 ? 0 : m_lyricsColorG > 255 ? 255
                                                               : m_lyricsColorG;
    int colorB = m_lyricsColorB < 0 ? 0 : m_lyricsColorB > 255 ? 255
                                                               : m_lyricsColorB;
    const DWORD textColor = 0xFF000000 | ((DWORD)colorR << 16) | ((DWORD)colorG << 8) | (DWORD)colorB;
    int outlineR = m_lyricsOutlineColorR < 0 ? 0 : m_lyricsOutlineColorR > 255 ? 255
                                                                               : m_lyricsOutlineColorR;
    int outlineG = m_lyricsOutlineColorG < 0 ? 0 : m_lyricsOutlineColorG > 255 ? 255
                                                                               : m_lyricsOutlineColorG;
    int outlineB = m_lyricsOutlineColorB < 0 ? 0 : m_lyricsOutlineColorB > 255 ? 255
                                                                               : m_lyricsOutlineColorB;
    const DWORD outlineColor = 0xFF000000 | ((DWORD)outlineR << 16) | ((DWORD)outlineG << 8) | (DWORD)outlineB;

    // Block is vertically centered within the USED area [0, neededH] and each
    // line horizontally centered within [0, neededW]. Centering inside the
    // full pow2 texture instead would offset the glyphs relative to the UV
    // range [0,useW]x[0,useH] that the draw quad samples, clipping the right
    // (and bottom) of the text.
    const int startY = (neededH - totalHeight) / 2;
    const int startX = (neededW - maxLineWidth) / 2;
    const DWORD drawFlags = DT_CENTER | DT_SINGLELINE | DT_NOCLIP;
    const bool customBackdrop = (m_lyricsOutlineMode != 0);

    if (hasBackground) {
      int boxLeft = startX - boxHorizontalPad;
      int boxTop = startY + inkTop - outlineAmount;
      int boxRight = startX + maxLineWidth + boxHorizontalPad;
      int boxBottom = startY + inkBottom + outlineAmount;
      if (boxLeft < 0) boxLeft = 0;
      if (boxTop < 0) boxTop = 0;
      if (boxRight > neededW) boxRight = neededW;
      if (boxBottom > neededH) boxBottom = neededH;
      if (boxRight > boxLeft && boxBottom > boxTop) {
        DWORD boxAlpha = 0xFF000000;  // solid
        if (m_lyricsOutlineMode == 2) boxAlpha = 0x40000000;      // 25% opaque
        else if (m_lyricsOutlineMode == 3) boxAlpha = 0x80000000; // 50% opaque
        else if (m_lyricsOutlineMode == 4) boxAlpha = 0xBF000000; // 75% opaque
        const DWORD boxColor = (outlineColor & 0x00FFFFFF) | boxAlpha;
        D3DRECT boxRect = {boxLeft, boxTop, boxRight, boxBottom};
        lpDevice->Clear(1, &boxRect, D3DCLEAR_TARGET, boxColor, 1.0f, 0);
      }
    }

    for (std::size_t i = 0; i < lines.size(); ++i) {
      RECT lineTextRect = {0, startY + static_cast<int>(i) * lineHeight, neededW,
                           startY + static_cast<int>(i + 1) * lineHeight};
      if (m_lyricsOutlineMode == 1 && outlineAmount > 0) {
        // A filled disc of offset copies gives a rounded outline; the text
        // itself is drawn on top afterwards.
        for (int dy = -outlineAmount; dy <= outlineAmount; ++dy) {
          for (int dx = -outlineAmount; dx <= outlineAmount; ++dx) {
            if (dx * dx + dy * dy > outlineAmount * outlineAmount) continue;
            RECT outlineRect = lineTextRect;
            OffsetRect(&outlineRect, dx, dy);
            m_lyricsMeasureFontObject->DrawTextW(NULL, lines[i].data(), -1, &outlineRect, drawFlags,
                                                 outlineColor);
          }
        }
      } else if (!customBackdrop && shadow > 0) {
        RECT shadowRect = lineTextRect;
        OffsetRect(&shadowRect, shadow, shadow);
        m_lyricsMeasureFontObject->DrawTextW(NULL, lines[i].data(), -1, &shadowRect, drawFlags, 0xFF000000);
      }
      m_lyricsMeasureFontObject->DrawTextW(NULL, lines[i].data(), -1, &lineTextRect, drawFlags, textColor);
    }

    lpDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, oldAlphaEnable);
    lpDevice->SetRenderState(D3DRS_SRCBLEND, oldSrcBlend);
    lpDevice->SetRenderState(D3DRS_DESTBLEND, oldDestBlend);
    renderedTexture = true;

  }
  if (stateBlock)
    stateBlock->Apply();
  lpDevice->SetRenderTarget(0, pOldRT);
  lpDevice->SetDepthStencilSurface(pOldDepthStencil);
  lpDevice->SetViewport(&oldViewport);
  SafeRelease(pTexSurface);
  SafeRelease(pOldRT);
  SafeRelease(pOldDepthStencil);
  SafeRelease(stateBlock);

  if (!renderedTexture)
    return;

  useW = neededW;
  useH = neededH;
  cacheText = text;
  cacheScale = targetScale;
  cacheWrapWidth = wrapWidthPixels;
}

void CPlugin::DrawLyricsTextureQuad(LPDIRECT3DTEXTURE9 tex, int useW, int useH, int texSizeX, int texSizeY,
                                    int canvasWidth, int canvasHeight, int centerX, int centerY,
                                    float scale, float opacity, float resolutionScale) {
  if (!tex || useW <= 0 || useH <= 0 || texSizeX <= 0 || texSizeY <= 0)
    return;
  LPDIRECT3DDEVICE9 lpDevice = GetDevice();
  if (!lpDevice) return;
  if (opacity <= 0.0f) return;
  if (opacity > 1.0f) opacity = 1.0f;
  if (scale <= 0.0f) scale = 0.01f;
  if (canvasWidth <= 0 || canvasHeight <= 0) return;

  // Save the state we modify.
  D3DXMATRIX oldProj, oldView, oldWorld;
  lpDevice->GetTransform(D3DTS_PROJECTION, &oldProj);
  lpDevice->GetTransform(D3DTS_VIEW, &oldView);
  lpDevice->GetTransform(D3DTS_WORLD, &oldWorld);
  DWORD oldAlphaEnable = 0, oldSrcBlend = 0, oldDestBlend = 0;
  DWORD oldMag = 0, oldMin = 0, oldMip = 0, oldSrgbTexture = 0;
  DWORD oldColorOp = 0, oldColorArg1 = 0, oldColorArg2 = 0;
  DWORD oldAlphaOp = 0, oldAlphaArg1 = 0, oldAlphaArg2 = 0;
  DWORD oldStage1ColorOp = 0, oldStage1AlphaOp = 0;
  DWORD oldFVF = 0;
  IDirect3DBaseTexture9* oldTexture0 = NULL;
  IDirect3DBaseTexture9* oldTexture1 = NULL;
  IDirect3DVertexShader9* oldVertexShader = NULL;
  IDirect3DPixelShader9* oldPixelShader = NULL;
  lpDevice->GetRenderState(D3DRS_ALPHABLENDENABLE, &oldAlphaEnable);
  lpDevice->GetRenderState(D3DRS_SRCBLEND, &oldSrcBlend);
  lpDevice->GetRenderState(D3DRS_DESTBLEND, &oldDestBlend);
  lpDevice->GetSamplerState(0, D3DSAMP_MAGFILTER, &oldMag);
  lpDevice->GetSamplerState(0, D3DSAMP_MINFILTER, &oldMin);
  lpDevice->GetSamplerState(0, D3DSAMP_MIPFILTER, &oldMip);
  lpDevice->GetSamplerState(0, D3DSAMP_SRGBTEXTURE, &oldSrgbTexture);
  lpDevice->GetTextureStageState(0, D3DTSS_COLOROP, &oldColorOp);
  lpDevice->GetTextureStageState(0, D3DTSS_COLORARG1, &oldColorArg1);
  lpDevice->GetTextureStageState(0, D3DTSS_COLORARG2, &oldColorArg2);
  lpDevice->GetTextureStageState(0, D3DTSS_ALPHAOP, &oldAlphaOp);
  lpDevice->GetTextureStageState(0, D3DTSS_ALPHAARG1, &oldAlphaArg1);
  lpDevice->GetTextureStageState(0, D3DTSS_ALPHAARG2, &oldAlphaArg2);
  lpDevice->GetTextureStageState(1, D3DTSS_COLOROP, &oldStage1ColorOp);
  lpDevice->GetTextureStageState(1, D3DTSS_ALPHAOP, &oldStage1AlphaOp);
  lpDevice->GetFVF(&oldFVF);
  lpDevice->GetTexture(0, &oldTexture0);
  lpDevice->GetTexture(1, &oldTexture1);
  lpDevice->GetVertexShader(&oldVertexShader);
  lpDevice->GetPixelShader(&oldPixelShader);

  // 2D projection: x/y in -1..1 map to the full current render target
  // (y=-1 is top), matching how sprites and message titles are drawn.
  D3DXMATRIX ortho, identity;
  D3DXMatrixOrthoLH(&ortho, 2.0f, -2.0f, 0.0f, 1.0f);
  D3DXMatrixIdentity(&identity);
  lpDevice->SetTransform(D3DTS_PROJECTION, &ortho);
  lpDevice->SetTransform(D3DTS_VIEW, &identity);
  lpDevice->SetTransform(D3DTS_WORLD, &identity);

  lpDevice->SetVertexShader(NULL);
  lpDevice->SetPixelShader(NULL);
  lpDevice->SetFVF(SPRITEVERTEX_FORMAT);
  lpDevice->SetTexture(0, tex);

  // Alpha blend for a pre-multiplied texture; LINEAR filtering keeps the GPU
  // scaling of the zoom smooth.
  lpDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
  lpDevice->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_ONE);
  lpDevice->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
  lpDevice->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
  lpDevice->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
  lpDevice->SetSamplerState(0, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);

  // Texture stage: color = texture * diffuse, alpha = texture * diffuse.
  lpDevice->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
  lpDevice->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
  lpDevice->SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
  lpDevice->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
  lpDevice->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
  lpDevice->SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE);
  lpDevice->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
  lpDevice->SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_DISABLE);

  // Quad geometry: useW/useH is the used sub-rect inside the pow2 texture; map
  // the UVs to it and size the quad to useW*scale x useH*scale pixels so the
  // text is 1:1 at scale==1.
  if (resolutionScale <= 0.0f) resolutionScale = 1.0f;
  const float halfW = useW * scale * resolutionScale * 0.5f;
  const float halfH = useH * scale * resolutionScale * 0.5f;
  const float cx = centerX * 2.0f / canvasWidth - 1.0f;
  const float cy = centerY * 2.0f / canvasHeight - 1.0f;
  const float nxHalfW = halfW * 2.0f / canvasWidth;
  const float nxHalfH = halfH * 2.0f / canvasHeight;
  const float uMax = (float)useW / (float)texSizeX;
  const float vMax = (float)useH / (float)texSizeY;

  const DWORD a = static_cast<DWORD>(opacity * 255.0f + 0.5f);
  const DWORD diffuse = (a << 24) | (a << 16) | (a << 8) | a;  // pre-multiplied fade

  SPRITEVERTEX v[4];
  v[0].x = cx - nxHalfW; v[0].y = cy - nxHalfH; v[0].z = 0; v[0].Diffuse = diffuse; v[0].tu = 0.0f; v[0].tv = 0.0f;
  v[1].x = cx + nxHalfW; v[1].y = cy - nxHalfH; v[1].z = 0; v[1].Diffuse = diffuse; v[1].tu = uMax; v[1].tv = 0.0f;
  v[2].x = cx - nxHalfW; v[2].y = cy + nxHalfH; v[2].z = 0; v[2].Diffuse = diffuse; v[2].tu = 0.0f; v[2].tv = vMax;
  v[3].x = cx + nxHalfW; v[3].y = cy + nxHalfH; v[3].z = 0; v[3].Diffuse = diffuse; v[3].tu = uMax; v[3].tv = vMax;

  float oldPixelShaderConstants[4] = {};
  const bool hdrTextActive = m_hdr.Active();
  if (hdrTextActive) {
    lpDevice->GetPixelShaderConstantF(0, oldPixelShaderConstants, 1);
    m_hdr.BindTextShader(lpDevice, true, true);
  }
  lpDevice->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, v, sizeof(SPRITEVERTEX));
  if (hdrTextActive)
    lpDevice->SetPixelShaderConstantF(0, oldPixelShaderConstants, 1);

  // Restore the state we modified.
  lpDevice->SetTransform(D3DTS_PROJECTION, &oldProj);
  lpDevice->SetTransform(D3DTS_VIEW, &oldView);
  lpDevice->SetTransform(D3DTS_WORLD, &oldWorld);
  lpDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, oldAlphaEnable);
  lpDevice->SetRenderState(D3DRS_SRCBLEND, oldSrcBlend);
  lpDevice->SetRenderState(D3DRS_DESTBLEND, oldDestBlend);
  lpDevice->SetSamplerState(0, D3DSAMP_MAGFILTER, oldMag);
  lpDevice->SetSamplerState(0, D3DSAMP_MINFILTER, oldMin);
  lpDevice->SetSamplerState(0, D3DSAMP_MIPFILTER, oldMip);
  lpDevice->SetSamplerState(0, D3DSAMP_SRGBTEXTURE, oldSrgbTexture);
  lpDevice->SetTextureStageState(0, D3DTSS_COLOROP, oldColorOp);
  lpDevice->SetTextureStageState(0, D3DTSS_COLORARG1, oldColorArg1);
  lpDevice->SetTextureStageState(0, D3DTSS_COLORARG2, oldColorArg2);
  lpDevice->SetTextureStageState(0, D3DTSS_ALPHAOP, oldAlphaOp);
  lpDevice->SetTextureStageState(0, D3DTSS_ALPHAARG1, oldAlphaArg1);
  lpDevice->SetTextureStageState(0, D3DTSS_ALPHAARG2, oldAlphaArg2);
  lpDevice->SetTextureStageState(1, D3DTSS_COLOROP, oldStage1ColorOp);
  lpDevice->SetTextureStageState(1, D3DTSS_ALPHAOP, oldStage1AlphaOp);
  lpDevice->SetFVF(oldFVF);
  lpDevice->SetVertexShader(oldVertexShader);
  lpDevice->SetPixelShader(oldPixelShader);
  lpDevice->SetTexture(0, oldTexture0);
  lpDevice->SetTexture(1, oldTexture1);
  SafeRelease(oldTexture0);
  SafeRelease(oldTexture1);
  SafeRelease(oldVertexShader);
  SafeRelease(oldPixelShader);
}

// Returns the height of the taskbar (or another app bar) that covers the bottom edge of
// the render window, in text coordinates. Desktop Mode stretches the window across the
// whole screen, so the taskbar sits on top of texts anchored to the bottom.
int CPlugin::GetDesktopModeTaskbarHeight() {
  if (!m_bDesktopMode) {
    return 0;
  }

  HWND hwnd = GetPluginWindow();
  if (hwnd == nullptr) {
    return 0;
  }

  // The bottom texts are drawn into the bottom corner of the render window, so the
  // monitor under that corner is the one that matters.
  RECT windowRect = {0};
  if (!GetWindowRect(hwnd, &windowRect)) {
    return 0;
  }
  const POINT bottomRight = {windowRect.right - 1, windowRect.bottom - 1};
  HMONITOR monitor = MonitorFromPoint(bottomRight, MONITOR_DEFAULTTONEAREST);

  MONITORINFO monitorInfo = {0};
  monitorInfo.cbSize = sizeof(MONITORINFO);
  if (monitor == nullptr || !GetMonitorInfo(monitor, &monitorInfo)) {
    return 0;
  }

  // The work area only excludes the taskbar when it is docked at the bottom edge.
  const int taskbarHeight = monitorInfo.rcMonitor.bottom - monitorInfo.rcWork.bottom;
  if (taskbarHeight <= 0) {
    return 0;
  }

  if (m_bRenderFullResText)
    return taskbarHeight;

  // Text coordinates are scaled by the render quality.
  const float scale = GetEffectiveRenderQuality(GetWidth(), GetHeight());
  return static_cast<int>(taskbarHeight * scale + 0.5f);
}

// Same information as GetDesktopModeBottomInset(), but as a fraction of the window height
// (0..1). Sprite code uses it via the "taskbar" variable to keep covers above the taskbar in
// Desktop Mode and fit fullscreen covers into the remaining work area.
float CPlugin::GetDesktopModeBottomInset() {
  if (!m_bDesktopMode) {
    return 0.0f;
  }

  HWND hwnd = GetPluginWindow();
  if (hwnd == nullptr) {
    return 0.0f;
  }

  RECT windowRect = {0};
  if (!GetWindowRect(hwnd, &windowRect)) {
    return 0.0f;
  }
  const POINT bottomRight = {windowRect.right - 1, windowRect.bottom - 1};
  HMONITOR monitor = MonitorFromPoint(bottomRight, MONITOR_DEFAULTTONEAREST);

  MONITORINFO monitorInfo = {0};
  monitorInfo.cbSize = sizeof(MONITORINFO);
  if (monitor == nullptr || !GetMonitorInfo(monitor, &monitorInfo)) {
    return 0.0f;
  }

  const int monitorHeight = monitorInfo.rcMonitor.bottom - monitorInfo.rcMonitor.top;
  const int taskbarHeight = monitorInfo.rcMonitor.bottom - monitorInfo.rcWork.bottom;
  if (monitorHeight <= 0 || taskbarHeight <= 0) {
    return 0.0f;
  }

  const float inset = static_cast<float>(taskbarHeight) / static_cast<float>(monitorHeight);
  return inset > 0.45f ? 0.45f : inset;  // never push the sprite more than ~half a screen
}

std::wstring CPlugin::TruncateTextWithEllipsis(LPD3DXFONT font, const std::wstring& text, int maxWidth) const {
  if (!font || text.empty() || maxWidth <= 0) {
    return text;
  }

  // D3DX9 does not support DT_NOPREFIX; including it makes DrawText fail.
  const DWORD measureFlags = DT_SINGLELINE | DT_CALCRECT;
  auto measureWidth = [&](const std::wstring& value) {
    // Use a wide rect so long titles are measured in full.
    RECT r = {0, 0, 4096, 2048};
    font->DrawTextW(NULL, value.c_str(), -1, &r, measureFlags, 0xFFFFFFFF);
    return r.right - r.left;
  };
  auto isSpace = [](wchar_t c) { return c == L' ' || c == L'\t' || c == L'\r' || c == L'\n'; };

  if (measureWidth(text) <= maxWidth) {
    return text;
  }

  std::wstring visible = text;
  while (!visible.empty() && isSpace(visible.back())) {
    visible.pop_back();
  }

  const std::wstring ellipsis = L"...";
  std::size_t low = 0;
  std::size_t high = visible.size();
  while (low < high) {
    const std::size_t mid = (low + high + 1) / 2;
    if (measureWidth(visible.substr(0, mid) + ellipsis) <= maxWidth) {
      low = mid;
    } else {
      high = mid - 1;
    }
  }

  // Do not split a UTF-16 surrogate pair.
  if (low > 0 && visible[low - 1] >= 0xD800 && visible[low - 1] <= 0xDBFF) {
    --low;
  }

  std::wstring result = visible.substr(0, low);
  while (!result.empty() && isSpace(result.back())) {
    result.pop_back();
  }
  return result + ellipsis;
}

void CPlugin::MyRenderUI(
    int* upper_left_corner_y,   // increment me!
    int* upper_right_corner_y,  // increment me!
    int* lower_left_corner_y,   // decrement me!
    int* lower_right_corner_y,  // decrement me!
    int xL,
    int xR) {
  m_text.SetOutline(m_textBorder, D3DCOLOR_ARGB(255, m_textBorderColorR, m_textBorderColorG, m_textBorderColorB));

  // draw text messages directly to the back buffer.
  // when you draw text into one of the four corners,
  //   draw the text at the current 'y' value for that corner
  //   (one of the first 4 params to this function),
  //   and then adjust that y value so that the next time
  //   text is drawn in that corner, it gets drawn above/below
  //   the previous text (instead of overtop of it).
  // when drawing into the upper or lower LEFT corners,
  //   left-align your text to 'xL'.
  // when drawing into the upper or lower RIGHT corners,
  //   right-align your text to 'xR'.

  // note: try to keep the bounding rectangles on the text small;
  //   the smaller the area that has to be locked (to draw the text),
  //   the faster it will be.  (on some cards, drawing text is
  //   ferociously slow, so even if it works okay on yours, it might
  //   not work on another video card.)
  // note: if you want some text to be on the screen often, and the text
  //   won't be changing every frame, please consider the poor folks
  //   whose video cards hate that; in that case you should probably
  //   draw the text just once, to a texture, and then display the
  //   texture each frame.  This is how the help screen is done; see
  //   pluginshell.cpp for example code.

  // Desktop Mode: the window covers the whole screen, so texts anchored to the
  // bottom would end up behind the taskbar. Keep them above it.
  if (m_bDesktopMode) {
    const int taskbarHeight = GetDesktopModeTaskbarHeight();
    *lower_left_corner_y -= taskbarHeight;
    *lower_right_corner_y -= taskbarHeight;
  }

  RECT r = {0};
  wchar_t buf[512] = {0};
  LPD3DXFONT pFont = GetFont(DECORATIVE_FONT);
  int h = GetFontHeight(DECORATIVE_FONT);

  if (!pFont)
    return;

  if (!GetFont(DECORATIVE_FONT))
    return;

  // 1. render text in upper-right corner - EXCEPT USER MESSAGE - it goes last b/c it draws a box under itself
  //                                        and it should be visible over everything else (usually an error msg)
  {
    // a) preset name
    // While a preset is loading, a running flash still holds the previous preset's timer,
    // so the incoming name would pop up at full opacity and then vanish once the new flash
    // restarts on completion. Only the permanent display (F4) shows the name during a load;
    // the flash fades in once the load has finished.
    const bool presetInfoFlashing = m_nLoadingPreset == 0 && GetRealTime() < m_fShowPresetInfoUntilThisTime;
    if ((m_bShowPresetInfo || presetInfoFlashing) && !m_blackmode) {
      SelectFont(DECORATIVE_FONT);
      swprintf(
          buf,
          L"%s %s ",
          (m_bPresetLockedByUser || m_bPresetLockedByCode) && m_ShowLockSymbol ? L"\xD83D\xDD12" : L"",
          (m_nLoadingPreset != 0) ? m_pNewState->m_szDesc : m_pState->m_szDesc);

      DWORD alpha = 255;
      if (!m_bShowPresetInfo && m_PresetInfoOnChangeSeconds > 0.0f) {
        const float presetInfoStartTime = m_fShowPresetInfoUntilThisTime - m_PresetInfoOnChangeSeconds;
        const float age_rel = (GetRealTime() - presetInfoStartTime) / m_PresetInfoOnChangeSeconds;
        if (age_rel >= 0.0f && age_rel < 0.05f) {
          alpha = static_cast<DWORD>(255 * (age_rel / 0.05f));
        } else if (age_rel > 0.8f && age_rel <= 1.0f) {
          alpha = static_cast<DWORD>(255 * ((1.0f - age_rel) / 0.2f));
        }
      }
      DWORD cr = m_fontinfo[DECORATIVE_FONT].R;
      DWORD cg = m_fontinfo[DECORATIVE_FONT].G;
      DWORD cb = m_fontinfo[DECORATIVE_FONT].B;
      DWORD color = (alpha << 24) | (cr << 16) | (cg << 8) | cb;

      int presetInfoMaxWidth = xR - xL;
      if (m_textBorder > 0) {
        presetInfoMaxWidth -= m_textBorder;
      }
      if (presetInfoMaxWidth < 1) {
        presetInfoMaxWidth = 1;
      }
      std::wstring presetInfoText = TruncateTextWithEllipsis(pFont, buf, presetInfoMaxWidth);
      wcsncpy_s(buf, _countof(buf), presetInfoText.c_str(), _TRUNCATE);
      MyTextOut_Color(buf, MTO_UPPER_RIGHT, color);
      // MyTextOut_Shadow(buf, MTO_UPPER_RIGHT, color);
    }

    // b) preset rating
    if (m_bShowRating || GetRealTime() < m_fShowRatingUntilThisTime) {
      // see also: SetCurrentPresetRating() in milkdrop.cpp
      SelectFont(SIMPLE_FONT);
      swprintf(buf, L" %s: %d ", wasabiApiLangString(IDS_RATING), (int)m_pState->m_fRating);
      if (!m_bEnableRating) lstrcatW(buf, wasabiApiLangString(IDS_DISABLED));
      MyTextOut_Shadow(buf, MTO_UPPER_RIGHT);
    }

    // c) fps display
    if (m_bShowFPS) {
      SelectFont(SIMPLE_FONT);
      swprintf(buf, L"%s: %4.2f ", wasabiApiLangString(IDS_FPS), GetFps());  // leave extra space @ end, so italicized fonts don't get clipped
      MyTextOut_Shadow(buf, MTO_UPPER_RIGHT);
    }

    // d) debug information
    if (m_bShowDebugInfo) {
      SelectInfoFont();
      DWORD color = GetFontColor(SIMPLE_FONT);

      if (::milkwave.currentArtist.length() || ::milkwave.currentTitle.length()) {
        std::wstring trackText = ::milkwave.currentArtist;
        if (!trackText.empty() && !::milkwave.currentTitle.empty()) trackText += L" - ";
        trackText += ::milkwave.currentTitle;
        MyTextOut_Shadow(trackText.c_str(), MTO_UPPER_RIGHT);

        if (::milkwave.hasTimeline) {
          auto totalSeconds = ::milkwave.currentPositionMs / 1000;
          auto minutes = totalSeconds / 60;
          auto seconds = totalSeconds % 60;
          swprintf_s(buf, L"~ %02lld:%02lld", minutes, seconds);
          MyTextOut_Shadow(buf, MTO_UPPER_RIGHT);
        }

        std::wstring lyricsText = ::milkwave.LyricsMonitorText(m_lyricsDisplayEnabled, m_lyricsOffsetMs);
        MyTextOut_Shadow(lyricsText.c_str(), MTO_UPPER_RIGHT);
      }

      swprintf(buf, L"  %6.2f %s", (float)(*m_pState->var_pf_monitor), wasabiApiLangString(IDS_PF_MONITOR));
      MyTextOut_Color(buf, MTO_UPPER_LEFT, color);

      const float presetElapsed = (float)(GetTime() - m_fPresetDisplayStartTime);
      if (m_timeFactor == kDefaultTimeFactor) {
        swprintf(buf, L"  %6.2f %s", presetElapsed, L"time");
      } else {
        swprintf(buf, L"  %6.2f time (x %.2f)", presetElapsed, m_timeFactor);
      }
      MyTextOut_Color(buf, MTO_UPPER_LEFT, color);

      swprintf(buf, L"%s %6.2f %s", ((double)mysound.imm_rel[0] >= 1.3) ? L"+" : L" ", (float)(*m_pState->var_pf_bass), L"bass");
      MyTextOut_Color(buf, MTO_UPPER_LEFT, color);
      swprintf(buf, L"%s %6.2f %s", ((double)mysound.avg_rel[0] >= 1.3) ? L"+" : L" ", (float)(*m_pState->var_pf_bass_att), L"bass_att");
      MyTextOut_Color(buf, MTO_UPPER_LEFT, color);
      swprintf(buf, L"%s %6.2f %s", ((double)mysound.smooth_rel[0] >= 1.3) ? L"+" : L" ", (float)(*m_pState->var_pf_bass_smooth), L"bass_smooth");
      MyTextOut_Color(buf, MTO_UPPER_LEFT, color);

      swprintf(buf, L"%s %6.2f %s", ((double)mysound.imm_rel[1] >= 1.3) ? L"+" : L" ", (float)(*m_pState->var_pf_mid), L"mid");
      MyTextOut_Color(buf, MTO_UPPER_LEFT, color);
      swprintf(buf, L"%s %6.2f %s", ((double)mysound.avg_rel[1] >= 1.3) ? L"+" : L" ", (float)(*m_pState->var_pf_mid_att), L"mid_att");
      MyTextOut_Color(buf, MTO_UPPER_LEFT, color);
      swprintf(buf, L"%s %6.2f %s", ((double)mysound.smooth_rel[1] >= 1.3) ? L"+" : L" ", (float)(*m_pState->var_pf_mid_smooth), L"mid_smooth");
      MyTextOut_Color(buf, MTO_UPPER_LEFT, color);

      swprintf(buf, L"%s %6.2f %s", ((double)mysound.imm_rel[2] >= 1.3) ? L"+" : L" ", (float)(*m_pState->var_pf_treb), L"treb");
      MyTextOut_Color(buf, MTO_UPPER_LEFT, color);
      swprintf(buf, L"%s %6.2f %s", ((double)mysound.avg_rel[2] >= 1.3) ? L"+" : L" ", (float)(*m_pState->var_pf_treb_att), L"treb_att");
      MyTextOut_Color(buf, MTO_UPPER_LEFT, color);
      swprintf(buf, L"%s %6.2f %s", ((double)mysound.smooth_rel[2] >= 1.3) ? L"+" : L" ", (float)(*m_pState->var_pf_treb_smooth), L"treb_smooth");
      MyTextOut_Color(buf, MTO_UPPER_LEFT, color);

      swprintf(buf, L"q=%.2f hue=%.2f sat=%.2f bri=%.2f", m_fRenderQuality, m_ColShiftHue, m_ColShiftSaturation, m_ColShiftBrightness);
      MyTextOut_Color(buf, MTO_LOWER_RIGHT, color);

      if (m_bEnableMouseInteraction) {
        swprintf(buf, L"%s x=%0.2f y=%0.2f z=%s ", L"mouse", m_mouseX, m_mouseY, m_mouseDown ? L"1" : L"0");
        MyTextOut_Color(buf, MTO_LOWER_RIGHT, color);
      }
    }
    // NOTE: custom timed msg comes at the end!!
  }

  // 2. render text in lower-right corner
  {
    // waitstring tooltip:
    if (m_waitstring.bActive && m_bShowMenuToolTips && m_waitstring.szToolTip[0]) {
      DrawTooltip(m_waitstring.szToolTip, xR, *lower_right_corner_y);
    }
  }

  // 3. render text in lower-left corner
  {
    wchar_t buf2[512] = {0};
    wchar_t buf3[512 + 1] = {0};  // add two extra spaces to end, so italicized fonts don't get clipped

    // render song title in lower-left corner:
    if (m_bShowSongTitle) {
      wchar_t buf4[512] = {0};
      SelectFont(DECORATIVE_FONT);
      GetSongTitle(buf4, sizeof(buf4));  // defined in utility.h/cpp

      MyTextOut_Shadow(buf4, MTO_LOWER_LEFT);
    }

    // render song time & len above that:
    if (m_bShowSongTime || m_bShowSongLen) {
      /*if (playbackService) {
          FormatSongTime(playbackService->GetPosition(), buf); // defined in utility.h/cpp
          FormatSongTime(playbackService->GetDuration(), buf2); // defined in utility.h/cpp
          if (m_bShowSongTime && m_bShowSongLen)
          {
              // only show playing position and track length if it is playing (buffer is valid)
              if (buf[0])
                  swprintf(buf3, L"%s / %s ", buf, buf2);
              else
                  lstrcpynW(buf3, buf2, 512);
          }
          else if (m_bShowSongTime)
              lstrcpynW(buf3, buf, 512);
          else
              lstrcpynW(buf3, buf2, 512);

          SelectFont(DECORATIVE_FONT);
          MyTextOut_Shadow(buf3, MTO_LOWER_LEFT);
      }*/
    }
  }

  // 4. render text in upper-left corner
  {
    wchar_t buf[64000] = {0};  // must fit the longest strings (code strings are 32768 chars)
    // AND leave extra space for &->&&, and [,[,& insertion
    char bufA[64000] = {0};

    SelectFont(SIMPLE_FONT);

    // stuff for loading presets, menus, etc:

    if (m_waitstring.bActive) {
      // 1. draw the prompt string
      MyTextOut(m_waitstring.szPrompt, MTO_UPPER_LEFT, true);

      // extra instructions:
      bool bIsWarp = m_waitstring.bDisplayAsCode && (m_pCurMenu == &m_menuPreset) && !wcscmp(m_menuPreset.GetCurItem()->m_szName, L"[ edit warp shader ]");
      bool bIsComp = m_waitstring.bDisplayAsCode && (m_pCurMenu == &m_menuPreset) && !wcscmp(m_menuPreset.GetCurItem()->m_szName, L"[ edit composite shader ]");
      if (bIsWarp || bIsComp) {
        if (m_bShowShaderHelp) {
          MyTextOut(wasabiApiLangString(IDS_PRESS_F9_TO_HIDE_SHADER_QREF), MTO_UPPER_LEFT, true);
        } else {
          MyTextOut(wasabiApiLangString(IDS_PRESS_F9_TO_SHOW_SHADER_QREF), MTO_UPPER_LEFT, true);
        }
        *upper_left_corner_y += h * 2 / 3;

        if (m_bShowShaderHelp) {
          // draw dark box - based on longest line & # lines...
          SetRect(&r, 0, 0, 2048, 2048);
          m_text.DrawTextW(pFont, wasabiApiLangString(IDS_STRING615), -1, &r, DT_NOPREFIX | DT_SINGLELINE | DT_WORD_ELLIPSIS | DT_CALCRECT, 0xFFFFFFFF, false, 0xFF000000);
          RECT darkbox;
          SetRect(&darkbox, xL, *upper_left_corner_y - 2, xL + r.right - r.left, *upper_left_corner_y + (r.bottom - r.top) * 13 + 2);
          DrawDarkTranslucentBox(&darkbox);

          MyTextOut(wasabiApiLangString(IDS_STRING616), MTO_UPPER_LEFT, false);
          MyTextOut(wasabiApiLangString(IDS_STRING617), MTO_UPPER_LEFT, false);
          MyTextOut(wasabiApiLangString(IDS_STRING618), MTO_UPPER_LEFT, false);
          MyTextOut(wasabiApiLangString(IDS_STRING619), MTO_UPPER_LEFT, false);
          MyTextOut(wasabiApiLangString(IDS_STRING620), MTO_UPPER_LEFT, false);
          MyTextOut(wasabiApiLangString(IDS_STRING621), MTO_UPPER_LEFT, false);
          if (bIsWarp) {
            MyTextOut(wasabiApiLangString(IDS_STRING622), MTO_UPPER_LEFT, false);
            MyTextOut(wasabiApiLangString(IDS_STRING623), MTO_UPPER_LEFT, false);
            MyTextOut(wasabiApiLangString(IDS_STRING624), MTO_UPPER_LEFT, false);
            MyTextOut(wasabiApiLangString(IDS_STRING625), MTO_UPPER_LEFT, false);
            MyTextOut(wasabiApiLangString(IDS_STRING626), MTO_UPPER_LEFT, false);
            MyTextOut(wasabiApiLangString(IDS_STRING627), MTO_UPPER_LEFT, false);
            MyTextOut(wasabiApiLangString(IDS_STRING628), MTO_UPPER_LEFT, false);
          } else if (bIsComp) {
            MyTextOut(wasabiApiLangString(IDS_STRING629), MTO_UPPER_LEFT, false);
            MyTextOut(wasabiApiLangString(IDS_STRING630), MTO_UPPER_LEFT, false);
            MyTextOut(wasabiApiLangString(IDS_STRING631), MTO_UPPER_LEFT, false);
            MyTextOut(wasabiApiLangString(IDS_STRING632), MTO_UPPER_LEFT, false);
            MyTextOut(wasabiApiLangString(IDS_STRING633), MTO_UPPER_LEFT, false);
            MyTextOut(wasabiApiLangString(IDS_STRING634), MTO_UPPER_LEFT, false);
            MyTextOut(wasabiApiLangString(IDS_STRING635), MTO_UPPER_LEFT, false);
          }
          *upper_left_corner_y += h * 2 / 3;
        }
      } else if (m_UI_mode == UI_SAVEAS && (m_bWarpShaderLock || m_bCompShaderLock)) {
        wchar_t buf[256] = {0};
        int shader_msg_id = IDS_COMPOSITE_SHADER_LOCKED;
        if (m_bWarpShaderLock && m_bCompShaderLock)
          shader_msg_id = IDS_WARP_AND_COMPOSITE_SHADERS_LOCKED;
        else if (m_bWarpShaderLock && !m_bCompShaderLock)
          shader_msg_id = IDS_WARP_SHADER_LOCKED;
        else
          shader_msg_id = IDS_COMPOSITE_SHADER_LOCKED;

        wasabiApiLangString(shader_msg_id, buf, 256);
        MyTextOut_BGCOLOR(buf, MTO_UPPER_LEFT, true, 0xFF000000);
        *upper_left_corner_y += h * 2 / 3;
      } else
        *upper_left_corner_y += h * 2 / 3;

      // 2. reformat the waitstring text for display
      int bBrackets = m_waitstring.nSelAnchorPos != -1 && m_waitstring.nSelAnchorPos != m_waitstring.nCursorPos;
      int bCursorBlink = (!bBrackets &&
                          ((int)(GetTime() * 270.0f) % 100 > 50)
                          //((GetFrame() % 3) >= 2)
      );

      lstrcpyW(buf, m_waitstring.szText);
      lstrcpyA(bufA, (char*)m_waitstring.szText);

      int temp_cursor_pos = m_waitstring.nCursorPos;
      int temp_anchor_pos = m_waitstring.nSelAnchorPos;

      if (bBrackets) {
        if (m_waitstring.bDisplayAsCode) {
          // insert [] around the selection
          int start = (temp_cursor_pos < temp_anchor_pos) ? temp_cursor_pos : temp_anchor_pos;
          int end = (temp_cursor_pos > temp_anchor_pos) ? temp_cursor_pos - 1 : temp_anchor_pos - 1;
          int len = lstrlenA(bufA);
          int i;

          for (i = len; i > end; i--)
            bufA[i + 1] = bufA[i];
          bufA[end + 1] = ']';
          len++;

          for (i = len; i >= start; i--)
            bufA[i + 1] = bufA[i];
          bufA[start] = '[';
          len++;
        } else {
          // insert [] around the selection
          int start = (temp_cursor_pos < temp_anchor_pos) ? temp_cursor_pos : temp_anchor_pos;
          int end = (temp_cursor_pos > temp_anchor_pos) ? temp_cursor_pos - 1 : temp_anchor_pos - 1;
          int len = lstrlenW(buf);
          int i;

          for (i = len; i > end; i--)
            buf[i + 1] = buf[i];
          buf[end + 1] = L']';
          len++;

          for (i = len; i >= start; i--)
            buf[i + 1] = buf[i];
          buf[start] = L'[';
          len++;
        }
      } else {
        // underline the current cursor position by rapidly toggling the character with an underscore
        if (m_waitstring.bDisplayAsCode) {
          if (bCursorBlink) {
            if (bufA[temp_cursor_pos] == 0) {
              bufA[temp_cursor_pos] = '_';
              bufA[temp_cursor_pos + 1] = 0;
            } else if (bufA[temp_cursor_pos] == LINEFEED_CONTROL_CHAR) {
              for (int i = strlen(bufA); i >= temp_cursor_pos; i--)
                bufA[i + 1] = bufA[i];
              bufA[temp_cursor_pos] = '_';
            } else if (bufA[temp_cursor_pos] == '_')
              bufA[temp_cursor_pos] = ' ';
            else  // it's a space or symbol or alphanumeric.
              bufA[temp_cursor_pos] = '_';
          } else {
            if (bufA[temp_cursor_pos] == 0) {
              bufA[temp_cursor_pos] = ' ';
              bufA[temp_cursor_pos + 1] = 0;
            } else if (bufA[temp_cursor_pos] == LINEFEED_CONTROL_CHAR) {
              for (int i = strlen(bufA); i >= temp_cursor_pos; i--)
                bufA[i + 1] = bufA[i];
              bufA[temp_cursor_pos] = ' ';
            }
            // else if (buf[temp_cursor_pos] == '_')
            //  do nothing
            // else // it's a space or symbol or alphanumeric.
            //  do nothing
          }
        } else {
          if (bCursorBlink) {
            if (buf[temp_cursor_pos] == 0) {
              buf[temp_cursor_pos] = L'_';
              buf[temp_cursor_pos + 1] = 0;
            } else if (buf[temp_cursor_pos] == LINEFEED_CONTROL_CHAR) {
              for (int i = wcslen(buf); i >= temp_cursor_pos; i--)
                buf[i + 1] = buf[i];
              buf[temp_cursor_pos] = L'_';
            } else if (buf[temp_cursor_pos] == L'_')
              buf[temp_cursor_pos] = L' ';
            else  // it's a space or symbol or alphanumeric.
              buf[temp_cursor_pos] = L'_';
          } else {
            if (buf[temp_cursor_pos] == 0) {
              buf[temp_cursor_pos] = L' ';
              buf[temp_cursor_pos + 1] = 0;
            } else if (buf[temp_cursor_pos] == LINEFEED_CONTROL_CHAR) {
              for (int i = wcslen(buf); i >= temp_cursor_pos; i--)
                buf[i + 1] = buf[i];
              buf[temp_cursor_pos] = L' ';
            }
            // else if (buf[temp_cursor_pos] == '_')
            //  do nothing
            // else // it's a space or symbol or alphanumeric.
            //  do nothing
          }
        }
      }

      RECT rect = {0};
      SetRect(&rect, xL, *upper_left_corner_y, xR, *lower_left_corner_y);
      rect.top += PLAYLIST_INNER_MARGIN;
      rect.left += PLAYLIST_INNER_MARGIN;
      rect.right -= PLAYLIST_INNER_MARGIN;
      rect.bottom -= PLAYLIST_INNER_MARGIN;

      // then draw the edit string
      if (m_waitstring.bDisplayAsCode) {
        char buf2[8192] = {0};
        int top_of_page_pos = 0;

        // compute top_of_page_pos so that the line the cursor is on will show.
        // also compute dims of the black rectangle while we're at it.
        {
          int start = 0;
          int pos = 0;
          int ypixels = 0;
          int page = 1;
          int exit_on_next_page = 0;

          RECT box = rect;
          box.right = box.left;
          box.bottom = box.top;

          while (bufA[pos] != 0)  // for each line of text... (note that it might wrap)
          {
            start = pos;
            while (bufA[pos] != LINEFEED_CONTROL_CHAR && bufA[pos] != 0)
              pos++;

            char ch = bufA[pos];
            bufA[pos] = 0;
            sprintf(buf2, "   %sX", &bufA[start]);  // put a final 'X' instead of ' ' b/c CALCRECT returns w==0 if string is entirely whitespace!
            RECT r2 = rect;
            r2.bottom = 4096;
            m_text.DrawTextA(GetFont(SIMPLE_FONT), buf2, -1, &r2, DT_CALCRECT /*| DT_WORDBREAK*/, 0xFFFFFFFF, false);
            int h = r2.bottom - r2.top;
            ypixels += h;
            bufA[pos] = ch;

            if (start > m_waitstring.nCursorPos)  // make sure 'box' gets updated for each line on this page
              exit_on_next_page = 1;

            if (ypixels > rect.bottom - rect.top)  // this line belongs on the next page
            {
              if (exit_on_next_page) {
                bufA[start] = 0;  // so text stops where the box stops, when we draw the text
                break;
              }

              ypixels = h;
              top_of_page_pos = start;
              page++;

              box = rect;
              box.right = box.left;
              box.bottom = box.top;
            }
            box.bottom += h;
            box.right = max(box.right, box.left + r2.right - r2.left);

            if (bufA[pos] == 0)
              break;
            pos++;
          }

          // use r2 to draw a dark box:
          box.top -= PLAYLIST_INNER_MARGIN;
          box.left -= PLAYLIST_INNER_MARGIN;
          box.right += PLAYLIST_INNER_MARGIN;
          box.bottom += PLAYLIST_INNER_MARGIN;
          DrawDarkTranslucentBox(&box);
          *upper_left_corner_y += box.bottom - box.top + PLAYLIST_INNER_MARGIN * 3;
          swprintf(m_waitstring.szToolTip, wasabiApiLangString(IDS_PAGE_X), page);
        }

        // display multiline (replace all character 13's with a CR)
        {
          int start = top_of_page_pos;
          int pos = top_of_page_pos;

          while (bufA[pos] != 0) {
            while (bufA[pos] != LINEFEED_CONTROL_CHAR && bufA[pos] != 0)
              pos++;

            char ch = bufA[pos];
            bufA[pos] = 0;
            sprintf(buf2, "   %s ", &bufA[start]);
            DWORD color = MENU_COLOR;
            if (m_waitstring.nCursorPos >= start && m_waitstring.nCursorPos <= pos)
              color = MENU_HILITE_COLOR;
            rect.top += m_text.DrawTextA(GetFont(SIMPLE_FONT), buf2, -1, &rect, 0 /*DT_WORDBREAK*/, color, false);
            bufA[pos] = ch;

            if (rect.top > rect.bottom)
              break;

            if (bufA[pos] != 0) pos++;
            start = pos;
          }
        }
        // note: *upper_left_corner_y is updated above, when the dark box is drawn.
      } else {
        wchar_t buf2[8192] = {0};

        // display on one line
        RECT box = rect;
        box.bottom = 4096;
        swprintf(buf2, L"    %sX", buf);  // put a final 'X' instead of ' ' b/c CALCRECT returns w==0 if string is entirely whitespace!
        m_text.DrawTextW(GetFont(SIMPLE_FONT), buf2, -1, &box, DT_CALCRECT, MENU_COLOR, false);

        // use r2 to draw a dark box:
        box.top -= PLAYLIST_INNER_MARGIN;
        box.left -= PLAYLIST_INNER_MARGIN;
        box.right += PLAYLIST_INNER_MARGIN;
        box.bottom += PLAYLIST_INNER_MARGIN;
        DrawDarkTranslucentBox(&box);
        *upper_left_corner_y += box.bottom - box.top + PLAYLIST_INNER_MARGIN * 3;

        swprintf(buf2, L"    %s ", buf);
        m_text.DrawTextW(GetFont(SIMPLE_FONT), buf2, -1, &rect, 0, MENU_COLOR, false);
      }
    } else if (m_UI_mode == UI_MENU) {
      assert(m_pCurMenu);
      SetRect(&r, xL, *upper_left_corner_y, xR, *lower_left_corner_y);

      RECT darkbox = {0};
      m_pCurMenu->DrawMenu(r, xR, *lower_right_corner_y, 1, &darkbox);
      *upper_left_corner_y += darkbox.bottom - darkbox.top + PLAYLIST_INNER_MARGIN * 3;

      darkbox.right += PLAYLIST_INNER_MARGIN * 2;
      darkbox.bottom += PLAYLIST_INNER_MARGIN * 2;
      DrawDarkTranslucentBox(&darkbox);

      r.top += PLAYLIST_INNER_MARGIN;
      r.left += PLAYLIST_INNER_MARGIN;
      r.right += PLAYLIST_INNER_MARGIN;
      r.bottom += PLAYLIST_INNER_MARGIN;
      m_pCurMenu->DrawMenu(r, xR, *lower_right_corner_y);
    } else if (m_UI_mode == UI_UPGRADE_PIXEL_SHADER) {
      RECT rect = {0};
      SetRect(&rect, xL, *upper_left_corner_y, xR, *lower_left_corner_y);

      if (m_pState->m_nWarpPSVersion >= m_nMaxPSVersion &&
          m_pState->m_nCompPSVersion >= m_nMaxPSVersion) {
        assert(m_pState->m_nMaxPSVersion == m_nMaxPSVersion);
        wchar_t buf[1024] = {0};
        swprintf(buf, wasabiApiLangString(IDS_PRESET_USES_HIGHEST_PIXEL_SHADER_VERSION), m_nMaxPSVersion);
        rect.top += m_text.DrawTextW(GetFont(SIMPLE_FONT), buf, -1, &rect, DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX, MENU_COLOR, true);
        rect.top += m_text.DrawTextW(GetFont(SIMPLE_FONT), wasabiApiLangString(IDS_PRESS_ESC_TO_RETURN), -1, &rect, DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX, MENU_COLOR, true);
      } else {
        if (m_pState->m_nMinPSVersion != m_pState->m_nMaxPSVersion) {
          switch (m_pState->m_nMinPSVersion) {
            case MD2_PS_NONE:
              rect.top += m_text.DrawTextW(GetFont(SIMPLE_FONT), wasabiApiLangString(IDS_PRESET_HAS_MIXED_VERSIONS_OF_SHADERS), -1, &rect, DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX, MENU_COLOR, true);
              rect.top += m_text.DrawTextW(GetFont(SIMPLE_FONT), wasabiApiLangString(IDS_UPGRADE_SHADERS_TO_USE_PS2), -1, &rect, DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX, MENU_COLOR, true);
              break;
            case MD2_PS_2_0:
              rect.top += m_text.DrawTextW(GetFont(SIMPLE_FONT), wasabiApiLangString(IDS_PRESET_HAS_MIXED_VERSIONS_OF_SHADERS), -1, &rect, DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX, MENU_COLOR, true);
              rect.top += m_text.DrawTextW(GetFont(SIMPLE_FONT), wasabiApiLangString(IDS_UPGRADE_SHADERS_TO_USE_PS2X), -1, &rect, DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX, MENU_COLOR, true);
              break;
            case MD2_PS_2_X:
              rect.top += m_text.DrawTextW(GetFont(SIMPLE_FONT), wasabiApiLangString(IDS_PRESET_HAS_MIXED_VERSIONS_OF_SHADERS), -1, &rect, DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX, MENU_COLOR, true);
              rect.top += m_text.DrawTextW(GetFont(SIMPLE_FONT), wasabiApiLangString(IDS_UPGRADE_SHADERS_TO_USE_PS3), -1, &rect, DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX, MENU_COLOR, true);
              break;
            case MD2_PS_3_0:
              assert(false);
              break;
            default:
              assert(0);
              break;
          }
        } else {
          switch (m_pState->m_nMinPSVersion) {
            case MD2_PS_NONE:
              rect.top += m_text.DrawTextW(GetFont(SIMPLE_FONT), wasabiApiLangString(IDS_PRESET_DOES_NOT_USE_PIXEL_SHADERS), -1, &rect, DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX, MENU_COLOR, true);
              rect.top += m_text.DrawTextW(GetFont(SIMPLE_FONT), wasabiApiLangString(IDS_UPGRADE_TO_USE_PS2), -1, &rect, DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX, MENU_COLOR, true);
              rect.top += m_text.DrawTextW(GetFont(SIMPLE_FONT), wasabiApiLangString(IDS_WARNING_OLD_GPU_MIGHT_NOT_WORK_WITH_PRESET), -1, &rect, DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX, MENU_COLOR, true);
              break;
            case MD2_PS_2_0:
              rect.top += m_text.DrawTextW(GetFont(SIMPLE_FONT), wasabiApiLangString(IDS_PRESET_CURRENTLY_USES_PS2), -1, &rect, DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX, MENU_COLOR, true);
              rect.top += m_text.DrawTextW(GetFont(SIMPLE_FONT), wasabiApiLangString(IDS_UPGRADE_TO_USE_PS2X), -1, &rect, DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX, MENU_COLOR, true);
              rect.top += m_text.DrawTextW(GetFont(SIMPLE_FONT), wasabiApiLangString(IDS_WARNING_OLD_GPU_MIGHT_NOT_WORK_WITH_PRESET), -1, &rect, DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX, MENU_COLOR, true);
              break;
            case MD2_PS_2_X:
              rect.top += m_text.DrawTextW(GetFont(SIMPLE_FONT), wasabiApiLangString(IDS_PRESET_CURRENTLY_USES_PS2X), -1, &rect, DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX, MENU_COLOR, true);
              rect.top += m_text.DrawTextW(GetFont(SIMPLE_FONT), wasabiApiLangString(IDS_UPGRADE_TO_USE_PS3), -1, &rect, DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX, MENU_COLOR, true);
              rect.top += m_text.DrawTextW(GetFont(SIMPLE_FONT), wasabiApiLangString(IDS_WARNING_OLD_GPU_MIGHT_NOT_WORK_WITH_PRESET), -1, &rect, DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX, MENU_COLOR, true);
              break;
            case MD2_PS_3_0:
              rect.top += m_text.DrawTextW(GetFont(SIMPLE_FONT), wasabiApiLangString(IDS_PRESET_CURRENTLY_USES_PS3), -1, &rect, DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX, MENU_COLOR, true);
              rect.top += m_text.DrawTextW(GetFont(SIMPLE_FONT), wasabiApiLangString(IDS_UPGRADE_TO_USE_PS4), -1, &rect, DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX, MENU_COLOR, true);
              rect.top += m_text.DrawTextW(GetFont(SIMPLE_FONT), wasabiApiLangString(IDS_WARNING_OLD_GPU_MIGHT_NOT_WORK_WITH_PRESET), -1, &rect, DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX, MENU_COLOR, true);
              break;
            default:
              assert(0);
              break;
          }
        }
      }
      *upper_left_corner_y = rect.top;
    } else if (m_UI_mode == UI_LOAD_DEL) {
      RECT rect;
      SetRect(&rect, xL, *upper_left_corner_y, xR, *lower_left_corner_y);
      rect.top += m_text.DrawTextW(GetFont(SIMPLE_FONT), wasabiApiLangString(IDS_ARE_YOU_SURE_YOU_WANT_TO_DELETE_PRESET), -1, &rect, DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX, MENU_COLOR, true);
      swprintf(buf, wasabiApiLangString(IDS_PRESET_TO_DELETE), m_presets[m_nPresetListCurPos].szFilename.c_str());
      rect.top += m_text.DrawTextW(GetFont(SIMPLE_FONT), buf, -1, &rect, DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX, MENU_COLOR, true);
      *upper_left_corner_y = rect.top;
    } else if (m_UI_mode == UI_SAVE_OVERWRITE) {
      RECT rect;
      SetRect(&rect, xL, *upper_left_corner_y, xR, *lower_left_corner_y);
      rect.top += m_text.DrawTextW(GetFont(SIMPLE_FONT), wasabiApiLangString(IDS_FILE_ALREADY_EXISTS_OVERWRITE_IT), -1, &rect, DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX, MENU_COLOR, true);
      swprintf(buf, wasabiApiLangString(IDS_FILE_IN_QUESTION_X_MILK), m_waitstring.szText);
      rect.top += m_text.DrawTextW(GetFont(SIMPLE_FONT), buf, -1, &rect, DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX, MENU_COLOR, true);
      if (m_bWarpShaderLock)
        rect.top += m_text.DrawTextW(GetFont(SIMPLE_FONT), wasabiApiLangString(IDS_WARNING_DO_NOT_FORGET_WARP_SHADER_WAS_LOCKED), -1, &rect, DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX, 0xFFFFFFFF, true, 0xFFCC0000);
      if (m_bCompShaderLock)
        rect.top += m_text.DrawTextW(GetFont(SIMPLE_FONT), wasabiApiLangString(IDS_WARNING_DO_NOT_FORGET_COMPOSITE_SHADER_WAS_LOCKED), -1, &rect, DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX, 0xFFFFFFFF, true, 0xFFCC0000);
      *upper_left_corner_y = rect.top;
    } else if (m_UI_mode == UI_MASHUP) {
      if (m_nPresets - m_nDirs == 0) {
        // note: this error message is repeated in milkdrop.cpp in LoadRandomPreset()
        wchar_t buf[1024];
        swprintf(buf, wasabiApiLangString(IDS_ERROR_NO_PRESET_FILE_FOUND_IN_X_MILK), m_szPresetDir);
        AddError(buf, 6.0f, ERR_MISC, true);
        m_UI_mode = UI_REGULAR;
      } else {
        UpdatePresetList(true);  // make sure list is completely ready

        // quick checks
        int mash;
        for (mash = 0; mash < MASH_SLOTS; mash++) {
          // check validity
          if (m_nMashPreset[mash] < m_nDirs)
            m_nMashPreset[mash] = m_nDirs;
          if (m_nMashPreset[mash] >= m_nPresets)
            m_nMashPreset[mash] = m_nPresets - 1;

          // apply changes, if it's time
          if (m_nLastMashChangeFrame[mash] + MASH_APPLY_DELAY_FRAMES + 1 == GetFrame()) {
            // import just a fragment of a preset!!
            DWORD ApplyFlags = 0;
            switch (mash) {
              case 0:
                ApplyFlags = STATE_GENERAL;
                break;
              case 1:
                ApplyFlags = STATE_MOTION;
                break;
              case 2:
                ApplyFlags = STATE_WAVE;
                break;
              case 3:
                ApplyFlags = STATE_WARP;
                break;
              case 4:
                ApplyFlags = STATE_COMP;
                break;
            }

            wchar_t szFile[MAX_PATH];
            swprintf(szFile, L"%s%s", m_szPresetDir, m_presets[m_nMashPreset[mash]].szFilename.c_str());

            m_pState->Import(szFile, GetTime(), m_pState, ApplyFlags);

            if (ApplyFlags & STATE_WARP)
              SafeRelease(m_shaders.warp.ptr);
            if (ApplyFlags & STATE_COMP)
              SafeRelease(m_shaders.comp.ptr);
            LoadShaders(&m_shaders, m_pState, false, false);

            SetMenusForPresetVersion(m_pState->m_nWarpPSVersion, m_pState->m_nCompPSVersion);
          }
        }

        MyTextOut(wasabiApiLangString(IDS_PRESET_MASH_UP_TEXT1), MTO_UPPER_LEFT, true);
        MyTextOut(wasabiApiLangString(IDS_PRESET_MASH_UP_TEXT2), MTO_UPPER_LEFT, true);
        MyTextOut(wasabiApiLangString(IDS_PRESET_MASH_UP_TEXT3), MTO_UPPER_LEFT, true);
        MyTextOut(wasabiApiLangString(IDS_PRESET_MASH_UP_TEXT4), MTO_UPPER_LEFT, true);
        *upper_left_corner_y += PLAYLIST_INNER_MARGIN;

        RECT rect;
        SetRect(&rect, xL, *upper_left_corner_y, xR, *lower_left_corner_y);
        rect.top += PLAYLIST_INNER_MARGIN;
        rect.left += PLAYLIST_INNER_MARGIN;
        rect.right -= PLAYLIST_INNER_MARGIN;
        rect.bottom -= PLAYLIST_INNER_MARGIN;

        int lines_available = (rect.bottom - rect.top - PLAYLIST_INNER_MARGIN * 2) / GetFontHeight(SIMPLE_FONT);
        lines_available -= MASH_SLOTS;

        if (lines_available < 10) {
          // force it
          rect.bottom = rect.top + GetFontHeight(SIMPLE_FONT) * 10 + 1;
          lines_available = 10;
        }
        if (lines_available > 16)
          lines_available = 16;

        if (m_bUserPagedDown) {
          m_nMashPreset[m_nMashSlot] += lines_available;
          if (m_nMashPreset[m_nMashSlot] >= m_nPresets)
            m_nMashPreset[m_nMashSlot] = m_nPresets - 1;
          m_bUserPagedDown = false;
        }
        if (m_bUserPagedUp) {
          m_nMashPreset[m_nMashSlot] -= lines_available;
          if (m_nMashPreset[m_nMashSlot] < m_nDirs)
            m_nMashPreset[m_nMashSlot] = m_nDirs;
          m_bUserPagedUp = false;
        }

        int i;
        int first_line = m_nMashPreset[m_nMashSlot] - (m_nMashPreset[m_nMashSlot] % lines_available);
        int last_line = first_line + lines_available;
        wchar_t str[512], str2[512];

        if (last_line > m_nPresets)
          last_line = m_nPresets;

        // tooltip:
        if (m_bShowMenuToolTips) {
          wchar_t buf[256];
          swprintf(buf, wasabiApiLangString(IDS_PAGE_X_OF_X), m_nMashPreset[m_nMashSlot] / lines_available + 1, (m_nPresets + lines_available - 1) / lines_available);
          DrawTooltip(buf, xR, *lower_right_corner_y);
        }

        RECT orig_rect = rect;

        RECT box;
        box.top = rect.top;
        box.left = rect.left;
        box.right = rect.left;
        box.bottom = rect.top;

        int mashNames[MASH_SLOTS] = {
            IDS_MASHUP_GENERAL_POSTPROC,
            IDS_MASHUP_MOTION_EQUATIONS,
            IDS_MASHUP_WAVEFORMS_SHAPES,
            IDS_MASHUP_WARP_SHADER,
            IDS_MASHUP_COMP_SHADER,
        };

        int pass;
        for (pass = 0; pass < 2; pass++) {
          box = orig_rect;
          int w = 0;
          int h = 0;

          int start_y = orig_rect.top;
          for (mash = 0; mash < MASH_SLOTS; mash++) {
            int idx = m_nMashPreset[mash];

            wchar_t buf[1024];
            // SPOUT
            // swprintf(buf, L"%s%s", wasabiApiLangString(mashNames[mash]), m_presets[idx].szFilename);
            swprintf(buf, L"%s%s", wasabiApiLangString(mashNames[mash]), m_presets[idx].szFilename.c_str());
            RECT r2 = orig_rect;
            r2.top += h;
            h += m_text.DrawTextW(GetFont(SIMPLE_FONT), buf, -1, &r2, DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX | (pass == 0 ? DT_CALCRECT : 0), (mash == m_nMashSlot) ? PLAYLIST_COLOR_HILITE_TRACK : PLAYLIST_COLOR_NORMAL, false);
            w = max(w, r2.right - r2.left);
          }
          if (pass == 0) {
            box.right = box.left + w;
            box.bottom = box.top + h;
            DrawDarkTranslucentBox(&box);
          } else
            orig_rect.top += h;
        }

        orig_rect.top += GetFontHeight(SIMPLE_FONT) + PLAYLIST_INNER_MARGIN;

        box = orig_rect;
        box.right = box.left;
        box.bottom = box.top;

        // draw a directory listing box right after...
        for (pass = 0; pass < 2; pass++) {
          // if (pass==1)
          //     GetFont(SIMPLE_FONT)->Begin();

          rect = orig_rect;
          for (i = first_line; i < last_line && m_presets[i].szFilename.c_str(); i++) {
            // remove the extension before displaying the filename.  also pad w/spaces.
            // lstrcpy(str, m_pPresetAddr[i]);
            bool bIsDir = (m_presets[i].szFilename.c_str()[0] == '*');
            bool bIsRunning = false;
            bool bIsSelected = (i == m_nMashPreset[m_nMashSlot]);

            if (bIsDir) {
              // directory
              if (wcscmp(m_presets[i].szFilename.c_str() + 1, L"..") == 0)
                swprintf(str2, L" [ %s ] (%s) ", m_presets[i].szFilename.c_str() + 1, wasabiApiLangString(IDS_PARENT_DIRECTORY));
              else
                swprintf(str2, L" [ %s ] ", m_presets[i].szFilename.c_str() + 1);
            } else {
              // preset file
              lstrcpyW(str, m_presets[i].szFilename.c_str());
              RemoveExtension(str);
              swprintf(str2, L" %s ", str);

              if (wcscmp(m_presets[m_nMashPreset[m_nMashSlot]].szFilename.c_str(), str) == 0)
                bIsRunning = true;
            }

            if (bIsRunning && m_bPresetLockedByUser)
              lstrcatW(str2, wasabiApiLangString(IDS_LOCKED));

            DWORD color = bIsDir ? DIR_COLOR : PLAYLIST_COLOR_NORMAL;
            if (bIsRunning)
              color = bIsSelected ? PLAYLIST_COLOR_BOTH : PLAYLIST_COLOR_PLAYING_TRACK;
            else if (bIsSelected)
              color = PLAYLIST_COLOR_HILITE_TRACK;

            RECT r2 = rect;
            rect.top += m_text.DrawTextW(GetFont(SIMPLE_FONT), str2, -1, &r2, DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX | (pass == 0 ? DT_CALCRECT : 0), color, false);

            if (pass == 0)  // calculating dark box
            {
              box.right = max(box.right, box.left + r2.right - r2.left);
              box.bottom += r2.bottom - r2.top;
            }
          }

          // if (pass==1)
          //     GetFont(SIMPLE_FONT)->End();

          if (pass == 0)  // calculating dark box
          {
            box.top -= PLAYLIST_INNER_MARGIN;
            box.left -= PLAYLIST_INNER_MARGIN;
            box.right += PLAYLIST_INNER_MARGIN;
            box.bottom += PLAYLIST_INNER_MARGIN;
            DrawDarkTranslucentBox(&box);
            *upper_left_corner_y = box.bottom + PLAYLIST_INNER_MARGIN;
          } else
            orig_rect.top += box.bottom - box.top;
        }

        orig_rect.top += PLAYLIST_INNER_MARGIN;
      }
    } else if (m_UI_mode == UI_LOAD) {
      if (m_nPresets == 0) {
        // note: this error message is repeated in milkdrop.cpp in LoadRandomPreset()
        wchar_t buf[1024];
        swprintf(buf, wasabiApiLangString(IDS_ERROR_NO_PRESET_FILE_FOUND_IN_X_MILK), m_szPresetDir);
        AddError(buf, 6.0f, ERR_MISC, true);
        m_UI_mode = UI_REGULAR;
      } else {
        SelectFont(PLAYLIST_FONT);
        DWORD menuColor = GetFontColor(PLAYLIST_FONT);
        MyTextOut_Color_Box(wasabiApiLangString(IDS_LOAD_WHICH_PRESET_PLUS_COMMANDS), MTO_UPPER_LEFT, menuColor);

        wchar_t buf[MAX_PATH + 64];
        swprintf(buf, wasabiApiLangString(IDS_DIRECTORY_OF_X), m_szPresetDir);
        MyTextOut_Color_Box(buf, MTO_UPPER_LEFT, menuColor);

        *upper_left_corner_y += h / 2;

        RECT rect;
        SetRect(&rect, xL, *upper_left_corner_y, xR, *lower_left_corner_y);
        rect.top += PLAYLIST_INNER_MARGIN;
        rect.left += PLAYLIST_INNER_MARGIN;
        rect.right -= PLAYLIST_INNER_MARGIN;
        rect.bottom -= PLAYLIST_INNER_MARGIN;

        int lines_available = (rect.bottom - rect.top - PLAYLIST_INNER_MARGIN * 2) / GetFontHeight(PLAYLIST_FONT);

        if (lines_available < 1) {
          // force it
          rect.bottom = rect.top + GetFontHeight(PLAYLIST_FONT) + 1;
          lines_available = 1;
        }
        if (lines_available > MAX_PRESETS_PER_PAGE)
          lines_available = MAX_PRESETS_PER_PAGE;

        if (m_bUserPagedDown) {
          m_nPresetListCurPos += lines_available;
          if (m_nPresetListCurPos >= m_nPresets)
            m_nPresetListCurPos = m_nPresets - 1;

          // remember this preset's name so the next time they hit 'L' it jumps straight to it
          // lstrcpy(m_szLastPresetSelected, m_presets[m_nPresetListCurPos].szFilename.c_str());

          m_bUserPagedDown = false;
        }

        if (m_bUserPagedUp) {
          m_nPresetListCurPos -= lines_available;
          if (m_nPresetListCurPos < 0)
            m_nPresetListCurPos = 0;

          // remember this preset's name so the next time they hit 'L' it jumps straight to it
          // lstrcpy(m_szLastPresetSelected, m_presets[m_nPresetListCurPos].szFilename.c_str());

          m_bUserPagedUp = false;
        }

        int i;
        int first_line = m_nPresetListCurPos - (m_nPresetListCurPos % lines_available);
        int last_line = first_line + lines_available;
        wchar_t str[512], str2[512];

        if (last_line > m_nPresets)
          last_line = m_nPresets;

        // tooltip:
        if (m_bShowMenuToolTips) {
          wchar_t buf[256];
          swprintf(buf, wasabiApiLangString(IDS_PAGE_X_OF_X), m_nPresetListCurPos / lines_available + 1, (m_nPresets + lines_available - 1) / lines_available);
          RECT r, r2;
          SetRect(&r, 0, 0, xR - TEXT_MARGIN * 2, 2048);
          m_text.DrawTextW(GetFont(PLAYLIST_FONT), buf, -1, &r, DT_CALCRECT, 0xFFFFFFFF, false);
          r2.bottom = *lower_right_corner_y - TEXT_MARGIN;
          r2.right = xR - TEXT_MARGIN;
          r2.left = r2.right - (r.right - r.left);
          r2.top = r2.bottom - (r.bottom - r.top);
          RECT r3 = r2;
          r3.left -= 4;
          r3.top -= 2;
          r3.right += 2;
          r3.bottom += 2;
          DrawDarkTranslucentBox(&r3);
          m_text.DrawTextW(GetFont(PLAYLIST_FONT), buf, -1, &r2, 0, GetFontColor(PLAYLIST_FONT), false);
        }

        RECT orig_rect = rect;

        RECT box;
        box.top = rect.top;
        box.left = rect.left;
        box.right = rect.left;
        box.bottom = rect.top;

        for (int pass = 0; pass < 2; pass++) {
          // if (pass==1)
          //     GetFont(SIMPLE_FONT)->Begin();

          rect = orig_rect;
          for (i = first_line; i < last_line && m_presets[i].szFilename.c_str(); i++) {
            // remove the extension before displaying the filename.  also pad w/spaces.
            // lstrcpy(str, m_pPresetAddr[i]);
            bool bIsDir = (m_presets[i].szFilename.c_str()[0] == '*');
            bool bIsRunning = (i == m_nCurrentPreset);  // false;
            bool bIsSelected = (i == m_nPresetListCurPos);

            if (bIsDir) {
              // directory
              if (wcscmp(m_presets[i].szFilename.c_str() + 1, L"..") == 0)
                swprintf(str2, L" [ %s ] (%s) ", m_presets[i].szFilename.c_str() + 1, wasabiApiLangString(IDS_PARENT_DIRECTORY));
              else
                swprintf(str2, L" [ %s ] ", m_presets[i].szFilename.c_str() + 1);
            } else {
              // preset file
              lstrcpyW(str, m_presets[i].szFilename.c_str());
              RemoveExtension(str);
              swprintf(str2, L" %s ", str);

              // if (lstrcmp(m_pState->m_szDesc, str)==0)
              //    bIsRunning = true;
            }

            if (bIsRunning && m_bPresetLockedByUser)
              lstrcatW(str2, wasabiApiLangString(IDS_LOCKED));

            DWORD color = bIsDir ? DIR_COLOR : GetFontColor(PLAYLIST_FONT);
            if (bIsRunning)
              color = bIsSelected ? PLAYLIST_COLOR_BOTH : PLAYLIST_COLOR_PLAYING_TRACK;
            else if (bIsSelected)
              color = PLAYLIST_COLOR_HILITE_TRACK;

            RECT r2 = rect;
            rect.top += m_text.DrawTextW(GetFont(PLAYLIST_FONT), str2, -1, &r2, DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX | (pass == 0 ? DT_CALCRECT : 0), color, false);

            if (pass == 0)  // calculating dark box
            {
              box.right = max(box.right, box.left + r2.right - r2.left);
              box.bottom += r2.bottom - r2.top;
            }
          }

          // if (pass==1)
          //     GetFont(SIMPLE_FONT)->End();

          if (pass == 0)  // calculating dark box
          {
            box.top -= PLAYLIST_INNER_MARGIN;
            box.left -= PLAYLIST_INNER_MARGIN;
            box.right += PLAYLIST_INNER_MARGIN;
            box.bottom += PLAYLIST_INNER_MARGIN;
            DrawDarkTranslucentBox(&box);
            *upper_left_corner_y = box.bottom + PLAYLIST_INNER_MARGIN;
          }
        }
      }
    }
  }

  // 5. render *remaining* text to upper-right corner
  {
    // e) custom timed message:
    if (!m_bWarningsDisabled2) {
      wchar_t buf[512] = {0};
      float t = GetRealTime();
      int N = m_errors.size();
      for (int i = 0; i < N; i++) {
        if (t >= m_errors[i].birthTime && t < m_errors[i].expireTime) {
          if (m_errors[i].category == ERR_MSG_BOTTOM_EXTRA_1 || m_errors[i].category == ERR_MSG_BOTTOM_EXTRA_2 || m_errors[i].category == ERR_MSG_BOTTOM_EXTRA_3) {
            // ERR_MSG_BOTTOM_EXTRA_1 = 6
            int fontIndex = NUM_BASIC_FONTS + m_errors[i].category - ERR_MSG_BOTTOM_EXTRA_1;
            SelectFont(static_cast<eFontIndex>(fontIndex));

            int songInfoMaxWidth = xR - xL;
            if (m_textBorder > 0) {
              songInfoMaxWidth -= m_textBorder;
            }
            if (songInfoMaxWidth < 1) {
              songInfoMaxWidth = 1;
            }
            std::wstring songInfoText = m_errors[i].msg + L" ";
            songInfoText = TruncateTextWithEllipsis(pFont, songInfoText, songInfoMaxWidth);
            wcsncpy_s(buf, _countof(buf), songInfoText.c_str(), _TRUNCATE);

            // 0..1
            float age_rel = (t - m_errors[i].birthTime) / (m_errors[i].expireTime - m_errors[i].birthTime);
            DWORD cr = m_fontinfo[fontIndex].R;
            DWORD cg = m_fontinfo[fontIndex].G;
            DWORD cb = m_fontinfo[fontIndex].B;
            DWORD alpha = 0;
            if (m_bShowSongInfo) {
              // Pinned with 'b': no fade in/out, the info stays on screen.
              alpha = 255;
            } else if (age_rel >= 0.0f && age_rel < 0.05f) {
              alpha = (DWORD)(255 * (age_rel / 0.05f));
            } else if (age_rel > 0.8f && age_rel <= 1.0f) {
              alpha = (DWORD)(255 * ((1.0f - age_rel) / 0.2f));
            } else if (age_rel >= 0.05f && age_rel <= 0.8f) {
              alpha = 255;
            }
            DWORD z = (alpha << 24) | (cr << 16) | (cg << 8) | cb;
            if (m_SongInfoDisplayCorner == 1) {
              MyTextOut_Color(buf, MTO_UPPER_LEFT, z);
            } else if (m_SongInfoDisplayCorner == 2) {
              MyTextOut_Color(buf, MTO_UPPER_RIGHT, z);
            } else if (m_SongInfoDisplayCorner == 4) {
              MyTextOut_Color(buf, MTO_LOWER_RIGHT, z);
            } else {
              MyTextOut_Color(buf, MTO_LOWER_LEFT, z);
            }
          } else {
            float age = t - m_errors[i].birthTime;
            if (!m_errors[i].bSentToRemote) {
              // send once
              int res = SendMessageToMilkwaveRemote((L"STATUS=" + m_errors[i].msg).c_str());
              m_errors[i].bSentToRemote = res != 0;
            }
            if (!m_errors[i].bSentToRemote || !m_HideNotificationsWhenRemoteActive) {
              SelectFont(SIMPLE_FONT);
              swprintf(buf, L"%s ", m_errors[i].msg.c_str());
              DWORD col = GetFontColor(SIMPLE_FONT);
              MyTextOut_Color(buf, MTO_UPPER_RIGHT, col);

              /*
              float age_rel = (age) / (m_errors[i].expireTime - m_errors[i].birthTime);
              DWORD cr = (DWORD)(200 - 199 * powf(age_rel, 4));
              DWORD cg = 0;//(DWORD)(136 - 135*powf(age_rel,1));
              DWORD cb = 0;
              DWORD z = 0xFF000000 | (cr << 16) | (cg << 8) | cb;
              MyTextOut_BGCOLOR(buf, MTO_UPPER_RIGHT, false, m_errors[i].bBold ? z : 0xFF000000);
              */
            }
          }
        } else {
          m_errors.erase(m_errors.begin() + i);
          i--;
          N--;
        }
      }
    }
  }
}
