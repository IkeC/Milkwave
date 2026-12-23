// plugin_messages.cpp - Custom messages and song title animations
// Extracted from plugin.cpp

#include "plugin.h"
#include "plugin_internals.h"
#include "utility.h"
#include "support.h"
#include "resource.h"
#include "defines.h"
#include "shell_defines.h"
#include "wasabi.h"
#include <strsafe.h>
#include <cmath>
#include <cwchar>

namespace {
bool ParseHdrSettingsCommand(const wchar_t* command, HdrSettings& settings) {
  constexpr size_t fieldCount = 6;
  const wchar_t* names[fieldCount] = {
      L"PAPERWHITE", L"PEAK", L"HIGHLIGHTS", L"COMPRESSION",
      L"TITLEBRIGHTNESS", L"LYRICSBRIGHTNESS"};
  const float minimums[fieldCount] = {0.0f, 0.0f, 0.0f, 0.25f, 0.1f, 0.1f};
  const float maximums[fieldCount] = {1000.0f, 10000.0f, 4.0f, 4.0f, 4.0f, 4.0f};
  float parsedValues[fieldCount] = {};
  bool found[fieldCount] = {};

  if (wcsncmp(command, L"HDR_SETTINGS|", 13) != 0)
    return false;

  std::wstring payload(command + 13);
  size_t start = 0;
  while (start < payload.size()) {
    const size_t end = payload.find(L'|', start);
    const std::wstring field = payload.substr(start, end == std::wstring::npos ? end : end - start);
    const size_t separator = field.find(L'=');
    if (separator == std::wstring::npos || separator == 0 || separator + 1 >= field.size())
      return false;

    size_t index = 0;
    for (; index < fieldCount; ++index) {
      if (field.compare(0, separator, names[index]) == 0 &&
          wcslen(names[index]) == separator)
        break;
    }
    if (index == fieldCount || found[index])
      return false;

    const wchar_t* value = field.c_str() + separator + 1;
    wchar_t* parsedEnd = nullptr;
    const float parsed = std::wcstof(value, &parsedEnd);
    if (parsedEnd == value || *parsedEnd != L'\0' || !std::isfinite(parsed) ||
        parsed < minimums[index] || parsed > maximums[index])
      return false;

    parsedValues[index] = parsed;
    found[index] = true;
    if (end == std::wstring::npos)
      break;
    start = end + 1;
    if (start == payload.size())
      return false;
  }

  for (bool present : found) {
    if (!present)
      return false;
  }
  if (parsedValues[0] > 0.0f && parsedValues[1] > 0.0f &&
      parsedValues[1] < parsedValues[0])
    return false;

  settings.paperWhite = parsedValues[0];
  settings.peak = parsedValues[1];
  settings.highlights = parsedValues[2];
  settings.compression = parsedValues[3];
  settings.titleBrightness = parsedValues[4];
  settings.lyricsBrightness = parsedValues[5];
  return true;
}
}  // namespace

void CPlugin::ReadCustomMessages() {
  int n;

  // First, clear all old data
  for (n = 0; n < MAX_CUSTOM_MESSAGE_FONTS; n++) {
    wcscpy(m_CustomMessageFont[n].szFace, L"arial");
    m_CustomMessageFont[n].bBold = false;
    m_CustomMessageFont[n].bItal = false;
    m_CustomMessageFont[n].nColorR = 255;
    m_CustomMessageFont[n].nColorG = 255;
    m_CustomMessageFont[n].nColorB = 255;
  }

  for (n = 0; n < MAX_CUSTOM_MESSAGES; n++) {
    m_CustomMessage[n].szText[0] = 0;
    m_CustomMessage[n].nFont = 0;
    m_CustomMessage[n].fSize = 50.0f;  // [0..100]  note that size is not absolute, but relative to the size of the window
    m_CustomMessage[n].x = 0.5f;
    m_CustomMessage[n].y = 0.5f;
    m_CustomMessage[n].randx = 0;
    m_CustomMessage[n].randy = 0;
    m_CustomMessage[n].growth = 1.0f;
    m_CustomMessage[n].fTime = 1.5f;
    m_CustomMessage[n].fFade = 0.2f;
    m_CustomMessage[n].fFadeOut = 0.0f;

    m_CustomMessage[n].bOverrideBold = false;
    m_CustomMessage[n].bOverrideItal = false;
    m_CustomMessage[n].bOverrideFace = false;
    m_CustomMessage[n].bOverrideColorR = false;
    m_CustomMessage[n].bOverrideColorG = false;
    m_CustomMessage[n].bOverrideColorB = false;
    m_CustomMessage[n].bBold = false;
    m_CustomMessage[n].bItal = false;
    wcscpy(m_CustomMessage[n].szFace, L"arial");
    m_CustomMessage[n].nColorR = 255;
    m_CustomMessage[n].nColorG = 255;
    m_CustomMessage[n].nColorB = 255;
    m_CustomMessage[n].nRandR = 0;
    m_CustomMessage[n].nRandG = 0;
    m_CustomMessage[n].nRandB = 0;
  }

  // Then read in the new file
  for (n = 0; n < MAX_CUSTOM_MESSAGE_FONTS; n++) {
    wchar_t szSectionName[32];
    swprintf(szSectionName, L"font%02d", n);

    // get face, bold, italic, x, y for this custom message FONT
    GetPrivateProfileStringW(szSectionName, L"face", L"arial", m_CustomMessageFont[n].szFace, sizeof(m_CustomMessageFont[n].szFace), m_szMsgIniFile);
    m_CustomMessageFont[n].bBold = GetPrivateProfileBoolW(szSectionName, L"bold", m_CustomMessageFont[n].bBold, m_szMsgIniFile);
    m_CustomMessageFont[n].bItal = GetPrivateProfileBoolW(szSectionName, L"ital", m_CustomMessageFont[n].bItal, m_szMsgIniFile);
    m_CustomMessageFont[n].nColorR = GetPrivateProfileIntW(szSectionName, L"r", m_CustomMessageFont[n].nColorR, m_szMsgIniFile);
    m_CustomMessageFont[n].nColorG = GetPrivateProfileIntW(szSectionName, L"g", m_CustomMessageFont[n].nColorG, m_szMsgIniFile);
    m_CustomMessageFont[n].nColorB = GetPrivateProfileIntW(szSectionName, L"b", m_CustomMessageFont[n].nColorB, m_szMsgIniFile);
  }

  for (n = 0; n < MAX_CUSTOM_MESSAGES; n++) {
    wchar_t szSectionName[64];
    swprintf(szSectionName, L"message%02d", n);

    // get fontID, size, text, etc. for this custom message:
    GetPrivateProfileStringW(szSectionName, L"text", L"", m_CustomMessage[n].szText, sizeof(m_CustomMessage[n].szText), m_szMsgIniFile);
    if (m_CustomMessage[n].szText[0]) {
      m_CustomMessage[n].nFont = GetPrivateProfileIntW(szSectionName, L"font", m_CustomMessage[n].nFont, m_szMsgIniFile);
      m_CustomMessage[n].fSize = GetPrivateProfileFloatW(szSectionName, L"size", m_CustomMessage[n].fSize, m_szMsgIniFile);
      m_CustomMessage[n].x = GetPrivateProfileFloatW(szSectionName, L"x", m_CustomMessage[n].x, m_szMsgIniFile);
      m_CustomMessage[n].y = GetPrivateProfileFloatW(szSectionName, L"y", m_CustomMessage[n].y, m_szMsgIniFile);
      m_CustomMessage[n].randx = GetPrivateProfileFloatW(szSectionName, L"randx", m_CustomMessage[n].randx, m_szMsgIniFile);
      m_CustomMessage[n].randy = GetPrivateProfileFloatW(szSectionName, L"randy", m_CustomMessage[n].randy, m_szMsgIniFile);

      m_CustomMessage[n].growth = GetPrivateProfileFloatW(szSectionName, L"growth", m_CustomMessage[n].growth, m_szMsgIniFile);
      m_CustomMessage[n].fTime = GetPrivateProfileFloatW(szSectionName, L"time", m_CustomMessage[n].fTime, m_szMsgIniFile);

      m_CustomMessage[n].fFade = GetPrivateProfileFloatW(szSectionName, L"fade", m_MessageDefaultFadeinTime, m_szMsgIniFile);
      m_CustomMessage[n].fFadeOut = GetPrivateProfileFloatW(szSectionName, L"fadeout", m_MessageDefaultFadeoutTime, m_szMsgIniFile);
      m_CustomMessage[n].fBurnTime = GetPrivateProfileFloatW(szSectionName, L"burntime", m_MessageDefaultBurnTime, m_szMsgIniFile);

      m_CustomMessage[n].nColorR = GetPrivateProfileIntW(szSectionName, L"r", m_CustomMessage[n].nColorR, m_szMsgIniFile);
      m_CustomMessage[n].nColorG = GetPrivateProfileIntW(szSectionName, L"g", m_CustomMessage[n].nColorG, m_szMsgIniFile);
      m_CustomMessage[n].nColorB = GetPrivateProfileIntW(szSectionName, L"b", m_CustomMessage[n].nColorB, m_szMsgIniFile);
      m_CustomMessage[n].nRandR = GetPrivateProfileIntW(szSectionName, L"randr", m_CustomMessage[n].nRandR, m_szMsgIniFile);
      m_CustomMessage[n].nRandG = GetPrivateProfileIntW(szSectionName, L"randg", m_CustomMessage[n].nRandG, m_szMsgIniFile);
      m_CustomMessage[n].nRandB = GetPrivateProfileIntW(szSectionName, L"randb", m_CustomMessage[n].nRandB, m_szMsgIniFile);

      // overrides: r,g,b,face,bold,ital
      GetPrivateProfileStringW(szSectionName, L"face", L"", m_CustomMessage[n].szFace, sizeof(m_CustomMessage[n].szFace), m_szMsgIniFile);
      m_CustomMessage[n].bBold = GetPrivateProfileIntW(szSectionName, L"bold", -1, m_szMsgIniFile);
      m_CustomMessage[n].bItal = GetPrivateProfileIntW(szSectionName, L"ital", -1, m_szMsgIniFile);
      m_CustomMessage[n].nColorR = GetPrivateProfileIntW(szSectionName, L"r", -1, m_szMsgIniFile);
      m_CustomMessage[n].nColorG = GetPrivateProfileIntW(szSectionName, L"g", -1, m_szMsgIniFile);
      m_CustomMessage[n].nColorB = GetPrivateProfileIntW(szSectionName, L"b", -1, m_szMsgIniFile);

      m_CustomMessage[n].bOverrideFace = (m_CustomMessage[n].szFace[0] != 0);
      m_CustomMessage[n].bOverrideBold = (m_CustomMessage[n].bBold != -1);
      m_CustomMessage[n].bOverrideItal = (m_CustomMessage[n].bItal != -1);
      m_CustomMessage[n].bOverrideColorR = (m_CustomMessage[n].nColorR != -1);
      m_CustomMessage[n].bOverrideColorG = (m_CustomMessage[n].nColorG != -1);
      m_CustomMessage[n].bOverrideColorB = (m_CustomMessage[n].nColorB != -1);
    }
  }
}

void CPlugin::LaunchCustomMessage(int nMsgNum) {
  if (nMsgNum > 99)
    nMsgNum = 99;

  if (nMsgNum < 0) {
    int count = 0;
    // choose randomly
    for (nMsgNum = 0; nMsgNum < 100; nMsgNum++)
      if (m_CustomMessage[nMsgNum].szText[0])
        count++;

    int sel = (rand() % count) + 1;
    count = 0;
    for (nMsgNum = 0; nMsgNum < 100; nMsgNum++) {
      if (m_CustomMessage[nMsgNum].szText[0])
        count++;
      if (count == sel)
        break;
    }
  }

  if (nMsgNum < 0 ||
      nMsgNum >= MAX_CUSTOM_MESSAGES ||
      m_CustomMessage[nMsgNum].szText[0] == 0) {
    return;
  }

  int fontID = m_CustomMessage[nMsgNum].nFont;

  int nextFreeSupertextIndex = GetNextFreeSupertextIndex();
  if (nextFreeSupertextIndex > -1) {
    m_supertexts[nextFreeSupertextIndex].bRedrawSuperText = true;
    m_supertexts[nextFreeSupertextIndex].bIsSongTitle = false;
    lstrcpyW(m_supertexts[nextFreeSupertextIndex].szTextW, m_CustomMessage[nMsgNum].szText);

    // regular properties:
    m_supertexts[nextFreeSupertextIndex].fFontSize = m_CustomMessage[nMsgNum].fSize;
    m_supertexts[nextFreeSupertextIndex].fX = m_CustomMessage[nMsgNum].x + m_CustomMessage[nMsgNum].randx * ((rand() % 1037) / 1037.0f * 2.0f - 1.0f);
    m_supertexts[nextFreeSupertextIndex].fY = m_CustomMessage[nMsgNum].y + m_CustomMessage[nMsgNum].randy * ((rand() % 1037) / 1037.0f * 2.0f - 1.0f);
    m_supertexts[nextFreeSupertextIndex].fGrowth = m_CustomMessage[nMsgNum].growth;
    m_supertexts[nextFreeSupertextIndex].fDuration = m_CustomMessage[nMsgNum].fTime;
    m_supertexts[nextFreeSupertextIndex].fFadeInTime = m_CustomMessage[nMsgNum].fFade;
    m_supertexts[nextFreeSupertextIndex].fFadeOutTime = m_CustomMessage[nMsgNum].fFadeOut;
    m_supertexts[nextFreeSupertextIndex].fBurnTime = m_CustomMessage[nMsgNum].fBurnTime;

    // overrideables:
    if (m_CustomMessage[nMsgNum].bOverrideFace)
      lstrcpyW(m_supertexts[nextFreeSupertextIndex].nFontFace, m_CustomMessage[nMsgNum].szFace);
    else
      lstrcpyW(m_supertexts[nextFreeSupertextIndex].nFontFace, m_CustomMessageFont[fontID].szFace);
    m_supertexts[nextFreeSupertextIndex].bItal = (m_CustomMessage[nMsgNum].bOverrideItal) ? (m_CustomMessage[nMsgNum].bItal != 0) : (m_CustomMessageFont[fontID].bItal != 0);
    m_supertexts[nextFreeSupertextIndex].bBold = (m_CustomMessage[nMsgNum].bOverrideBold) ? (m_CustomMessage[nMsgNum].bBold != 0) : (m_CustomMessageFont[fontID].bBold != 0);
    m_supertexts[nextFreeSupertextIndex].nColorR = (m_CustomMessage[nMsgNum].bOverrideColorR) ? m_CustomMessage[nMsgNum].nColorR : m_CustomMessageFont[fontID].nColorR;
    m_supertexts[nextFreeSupertextIndex].nColorG = (m_CustomMessage[nMsgNum].bOverrideColorG) ? m_CustomMessage[nMsgNum].nColorG : m_CustomMessageFont[fontID].nColorG;
    m_supertexts[nextFreeSupertextIndex].nColorB = (m_CustomMessage[nMsgNum].bOverrideColorB) ? m_CustomMessage[nMsgNum].nColorB : m_CustomMessageFont[fontID].nColorB;

    // randomize color
    m_supertexts[nextFreeSupertextIndex].nColorR += (int)(m_CustomMessage[nMsgNum].nRandR * ((rand() % 1037) / 1037.0f * 2.0f - 1.0f));
    m_supertexts[nextFreeSupertextIndex].nColorG += (int)(m_CustomMessage[nMsgNum].nRandG * ((rand() % 1037) / 1037.0f * 2.0f - 1.0f));
    m_supertexts[nextFreeSupertextIndex].nColorB += (int)(m_CustomMessage[nMsgNum].nRandB * ((rand() % 1037) / 1037.0f * 2.0f - 1.0f));
    if (m_supertexts[nextFreeSupertextIndex].nColorR < 0) m_supertexts[nextFreeSupertextIndex].nColorR = 0;
    if (m_supertexts[nextFreeSupertextIndex].nColorG < 0) m_supertexts[nextFreeSupertextIndex].nColorG = 0;
    if (m_supertexts[nextFreeSupertextIndex].nColorB < 0) m_supertexts[nextFreeSupertextIndex].nColorB = 0;
    if (m_supertexts[nextFreeSupertextIndex].nColorR > 255) m_supertexts[nextFreeSupertextIndex].nColorR = 255;
    if (m_supertexts[nextFreeSupertextIndex].nColorG > 255) m_supertexts[nextFreeSupertextIndex].nColorG = 255;
    if (m_supertexts[nextFreeSupertextIndex].nColorB > 255) m_supertexts[nextFreeSupertextIndex].nColorB = 255;

    // fix &'s for display:
    /*
    {
      int pos = 0;
      int len = lstrlen(m_supertext[nextFreeSupertextIndex].szText);
      while (m_supertext[nextFreeSupertextIndex].szText[pos] && pos<255)
      {
        if (m_supertext[nextFreeSupertextIndex].szText[pos] == '&')
        {
          for (int x=len; x>=pos; x--)
            m_supertext[nextFreeSupertextIndex].szText[x+1] = m_supertext[nextFreeSupertextIndex].szText[x];
          len++;
          pos++;
        }
        pos++;
      }
    }*/

    m_supertexts[nextFreeSupertextIndex].fStartTime = GetRealTime();
  }
  // no free supertext slots available
  return;
}

void CPlugin::LaunchSongTitleAnim(int supertextIndex) {
  wchar_t debugMsg[128];
  swprintf(debugMsg, sizeof(debugMsg) / sizeof(debugMsg[0]), L"LaunchSongTitleAnim: supertextIndex=%d\n", supertextIndex);
  OutputDebugStringW(debugMsg);

  if (supertextIndex == -1) {
    supertextIndex = GetNextFreeSupertextIndex();
  }
  m_supertexts[supertextIndex].bRedrawSuperText = true;
  m_supertexts[supertextIndex].bIsSongTitle = true;
  lstrcpyW(m_supertexts[supertextIndex].szTextW, m_szSongTitle);
  // lstrcpy(m_supertext[supertextIndex].szText, " ");
  lstrcpyW(m_supertexts[supertextIndex].nFontFace, m_fontinfo[SONGTITLE_FONT].szFace);
  m_supertexts[supertextIndex].fFontSize = (float)m_fontinfo[SONGTITLE_FONT].nSize;
  m_supertexts[supertextIndex].bBold = m_fontinfo[SONGTITLE_FONT].bBold;
  m_supertexts[supertextIndex].bItal = m_fontinfo[SONGTITLE_FONT].bItalic;
  m_supertexts[supertextIndex].fX = 0.5f;
  m_supertexts[supertextIndex].fY = 0.5f;
  m_supertexts[supertextIndex].fGrowth = 1.0f;
  m_supertexts[supertextIndex].fDuration = m_fSongTitleAnimDuration;
  m_supertexts[supertextIndex].nColorR = 255;
  m_supertexts[supertextIndex].nColorG = 255;
  m_supertexts[supertextIndex].nColorB = 255;

  m_supertexts[supertextIndex].fStartTime = GetRealTime();
}

// Convert std::wstring to LPCWSTR
LPCWSTR ConvertToLPCWSTR(const std::wstring& wstr) {
  return wstr.c_str();
}

// Display mode indices match the Remote dropdowns: Always, Song Change, Off.
void CPlugin::SetSongDisplayMode(int mode) {
  if (mode < 0 || mode > 2) {
    AddNotification(L"Invalid song display mode. Use 0, 1, or 2.");
    return;
  }

  const bool showSongInfo = mode == 0;
  const bool pollSongInfo = mode != 2;
  if (m_bShowSongInfo == showSongInfo && m_SongInfoPollingEnabled == pollSongInfo)
    return;

  m_bShowSongInfo = showSongInfo;
  m_SongInfoPollingEnabled = pollSongInfo;
  ::milkwave.doPoll = pollSongInfo;
  WritePrivateProfileIntW(m_bShowSongInfo, L"ShowSongInfo", GetConfigIniFile(), L"Milkwave");
  WritePrivateProfileIntW(m_SongInfoPollingEnabled, L"SongInfoPollingEnabled", GetConfigIniFile(), L"Milkwave");

  if (showSongInfo) {
    ::milkwave.doPollExplicit = true;
    AddNotification(L"Song info: always visible");
  } else {
    ::milkwave.doPollExplicit = false;
    ClearErrors(ERR_MSG_BOTTOM_EXTRA_1);
    ClearErrors(ERR_MSG_BOTTOM_EXTRA_2);
    ClearErrors(ERR_MSG_BOTTOM_EXTRA_3);
    if (!pollSongInfo) {
      ::milkwave.currentArtist = L"";
      ::milkwave.currentTitle = L"";
      ::milkwave.currentAlbum = L"";
      ::milkwave.doPollExplicit = false;
      AddNotification(L"Song info: off");
    } else {
      AddNotification(L"Song info: on track change only");
    }
  }

  SendSettingsInfoToMilkwaveRemote();
}

void CPlugin::SetCoverDisplayMode(int mode) {
  if (mode < 0 || mode > 2) {
    AddNotification(L"Invalid cover display mode. Use 0, 1, or 2.");
    return;
  }

  const bool displayCover = mode != 2;
  // The cover sprite reads this mode to keep its image visible until it changes.
  const bool displayCoverAlways = mode == 0;
  if (m_DisplayCover == displayCover && m_DisplayCoverAlways == displayCoverAlways)
    return;

  m_DisplayCover = displayCover;
  m_DisplayCoverAlways = displayCoverAlways;
  ::milkwave.doSaveCover = displayCover;
  m_texmgr.m_fCoverAlways = displayCoverAlways ? 1.0f : 0.0f;
  if (mode == 0) {
    ::milkwave.doPollCoverExplicit = true;
  } else {
    ::milkwave.doPollCoverExplicit = false;
  }
  WritePrivateProfileIntW(mode, L"CoverDisplayMode", GetConfigIniFile(), L"Milkwave");
  AddNotification(mode == 0 ? L"Cover display: always" :
                  mode == 1 ? L"Cover display: on song change" : L"Cover display: off");
  SendSettingsInfoToMilkwaveRemote();
}

void CPlugin::SetCoverStyle(int style) {
  if (style < 0) style = 0;
  if (style > 6) style = 6;
  if (style == m_CoverStyle)
    return;

  m_CoverStyle = style;
  m_texmgr.m_fCoverStyle = static_cast<float>(style);
  if (m_DisplayCover) {
    ::milkwave.doPollCoverExplicit = true;
  }
  WritePrivateProfileIntW(style, L"CoverStyle", GetConfigIniFile(), L"Milkwave");
  AddNotification(style == 0 ? L"Cover: Corner (small)" :
                  style == 1 ? L"Cover: Corner (medium)" :
                  style == 2 ? L"Cover: Corner (large)" :
                  style == 3 ? L"Cover: Fullscreen (Move)" :
                  style == 4 ? L"Cover: Fullscreen" :
                  style == 5 ? L"Cover: DVD Video (medium)" : L"Cover: DVD Video (large)");
  SendSettingsInfoToMilkwaveRemote();
}

void CPlugin::SetCoverOpacity(int opacity) {
  if (opacity < 1) opacity = 1;
  if (opacity > 100) opacity = 100;
  if (opacity == m_CoverOpacity)
    return;

  m_CoverOpacity = opacity;
  m_texmgr.m_fCoverOpacity = opacity / 100.0f;
  // Sprite code reads cover_opacity every frame, so the change applies without relaunching.
  WritePrivateProfileIntW(opacity, L"CoverOpacity", GetConfigIniFile(), L"Milkwave");
  SendSettingsInfoToMilkwaveRemote();
}

void CPlugin::SetCoverBorder(int width) {
  if (width < 0) width = 0;
  if (width > 16) width = 16;
  if (width == m_CoverBorder)
    return;

  m_CoverBorder = width;
  // Drawn together with the cover sprite every frame, so no sprite code change is needed.
  WritePrivateProfileIntW(width, L"CoverBorder", GetConfigIniFile(), L"Milkwave");
  SendSettingsInfoToMilkwaveRemote();
}

void CPlugin::SetCoverBorderColor(int r, int g, int b) {
  if (r < 0) r = 0;
  if (r > 255) r = 255;
  if (g < 0) g = 0;
  if (g > 255) g = 255;
  if (b < 0) b = 0;
  if (b > 255) b = 255;
  if (r == m_CoverBorderColorR && g == m_CoverBorderColorG && b == m_CoverBorderColorB)
    return;

  m_CoverBorderColorR = r;
  m_CoverBorderColorG = g;
  m_CoverBorderColorB = b;
  WritePrivateProfileIntW(r, L"CoverBorderColorR", GetConfigIniFile(), L"Milkwave");
  WritePrivateProfileIntW(g, L"CoverBorderColorG", GetConfigIniFile(), L"Milkwave");
  WritePrivateProfileIntW(b, L"CoverBorderColorB", GetConfigIniFile(), L"Milkwave");
  SendSettingsInfoToMilkwaveRemote();
}

void CPlugin::SetPresetDisplayMode(int mode) {
  if (mode < 0 || mode > 2) {
    AddNotification(L"Invalid preset display mode. Use 0, 1, or 2.");
    return;
  }

  const bool showPresetInfo = mode == 0;
  // Keep the on-change option underneath permanent mode so F4 can return to it.
  const bool presetInfoOnChange = mode == 0 ? m_bPresetInfoOnChange : mode == 1;
  if (m_bShowPresetInfo == showPresetInfo && m_bPresetInfoOnChange == presetInfoOnChange)
    return;

  m_bShowPresetInfo = showPresetInfo;
  m_bPresetInfoOnChange = presetInfoOnChange;
  m_fShowPresetInfoUntilThisTime = 0.0f;
  WritePrivateProfileIntW(m_bShowPresetInfo, L"bShowPresetInfo", GetConfigIniFile(), L"Settings");
  WritePrivateProfileIntW(m_bPresetInfoOnChange, L"PresetInfoOnChange", GetConfigIniFile(), L"Milkwave");
  AddNotification(mode == 0 ? L"Preset info: always visible" :
                  mode == 1 ? L"Preset info: on change" : L"Preset info: off");
  SendSettingsInfoToMilkwaveRemote();
}

void CPlugin::LaunchMessage(wchar_t* sMessage) {
  // Cover border commands are handled here instead of in the long else-if chain below,
  // which is already at the compiler's block-nesting limit.
  if (wcsncmp(sMessage, L"COVER_BORDER", 12) == 0) {
    if (wcsncmp(sMessage, L"COVER_BORDER_COLOR=", 19) == 0) {
      // "COVER_BORDER_COLOR=r,g,b": border color around the cover.
      int r = 0, g = 0, b = 0;
      if (swscanf_s(sMessage + 19, L"%d,%d,%d", &r, &g, &b) == 3) {
        SetCoverBorderColor(r, g, b);
      }
    } else if (wcsncmp(sMessage, L"COVER_BORDER=", 13) == 0) {
      // "COVER_BORDER=0..16": border width around the cover, in pixels (0 = off).
      std::wstring borderValue(sMessage + 13);
      SetCoverBorder(_wtoi(borderValue.c_str()));
    }
    return;
  }

  if (wcsncmp(sMessage, L"DISCORD_PRESENCE", 16) == 0) {
    if (wcscmp(sMessage, L"DISCORD_PRESENCE") == 0) {
      SetDiscordPresenceEnabled(!m_bDiscordPresence);
    } else if (wcscmp(sMessage, L"DISCORD_PRESENCE=1") == 0) {
      SetDiscordPresenceEnabled(true);
    } else if (wcscmp(sMessage, L"DISCORD_PRESENCE=0") == 0) {
      SetDiscordPresenceEnabled(false);
    } else {
      AddNotification(L"Invalid DISCORD_PRESENCE value; use 0 or 1.");
    }
    return;
  }

  if (wcsncmp(sMessage, L"MSG|", 4) == 0) {
    std::wstring message(sMessage + 4);  // Remove "MSG|"
    std::wstringstream ss(message);
    std::wstring token;
    std::map<std::wstring, std::wstring> params;

    // Parse key-value pairs
    while (std::getline(ss, token, L'|')) {
      size_t pos = token.find(L'=');
      if (pos != std::wstring::npos) {
        std::wstring key = token.substr(0, pos);
        std::wstring value = token.substr(pos + 1);
        params[key] = value;
      }
    }

    int nextFreeSupertextIndex = GetNextFreeSupertextIndex();
    // Set m_supertext properties
    if (params.find(L"text") != params.end()) {
      lstrcpyW(m_supertexts[nextFreeSupertextIndex].szTextW, ConvertToLPCWSTR(params[L"text"]));
    } else {
      return;  // 'text' parameter is required
    }

    m_supertexts[nextFreeSupertextIndex].bRedrawSuperText = true;
    m_supertexts[nextFreeSupertextIndex].bIsSongTitle = false;

    if (params.find(L"font") != params.end()) {
      lstrcpyW(m_supertexts[nextFreeSupertextIndex].nFontFace, ConvertToLPCWSTR(params[L"font"]));
    } else {
      // Default font
      lstrcpyW(m_supertexts[nextFreeSupertextIndex].nFontFace, L"Segoe UI");
    }

    if (params.find(L"size") != params.end()) {
      m_supertexts[nextFreeSupertextIndex].fFontSize = std::stof(params[L"size"]);
    } else {
      m_supertexts[nextFreeSupertextIndex].fFontSize = 30.0f;  // Default size
    }

    if (params.find(L"x") != params.end()) {
      m_supertexts[nextFreeSupertextIndex].fX = std::stof(params[L"x"]);
    } else {
      m_supertexts[nextFreeSupertextIndex].fX = 0.49f;  // Default x position
    }

    if (params.find(L"y") != params.end()) {
      m_supertexts[nextFreeSupertextIndex].fY = std::stof(params[L"y"]);
    } else {
      m_supertexts[nextFreeSupertextIndex].fY = 0.5f;  // Default y position
    }

    if (params.find(L"randx") != params.end()) {
      m_supertexts[nextFreeSupertextIndex].fX += std::stof(params[L"randx"]) * ((rand() % 1037) / 1037.0f * 2.0f - 1.0f);
    }

    if (params.find(L"randy") != params.end()) {
      m_supertexts[nextFreeSupertextIndex].fY += std::stof(params[L"randy"]) * ((rand() % 1037) / 1037.0f * 2.0f - 1.0f);
    }

    if (params.find(L"growth") != params.end()) {
      m_supertexts[nextFreeSupertextIndex].fGrowth = std::stof(params[L"growth"]);
    } else {
      m_supertexts[nextFreeSupertextIndex].fGrowth = 1.0f;  // Default growth
    }

    if (params.find(L"time") != params.end()) {
      m_supertexts[nextFreeSupertextIndex].fDuration = std::stof(params[L"time"]);
    } else {
      m_supertexts[nextFreeSupertextIndex].fDuration = 5.0f;  // Default duration
    }

    if (params.find(L"fade") != params.end()) {
      m_supertexts[nextFreeSupertextIndex].fFadeInTime = std::stof(params[L"fade"]);
    } else {
      m_supertexts[nextFreeSupertextIndex].fFadeInTime = m_MessageDefaultFadeinTime;
    }

    if (params.find(L"fadeout") != params.end()) {
      m_supertexts[nextFreeSupertextIndex].fFadeOutTime = std::stof(params[L"fadeout"]);
    } else {
      m_supertexts[nextFreeSupertextIndex].fFadeOutTime = m_MessageDefaultFadeoutTime;
    }

    if (params.find(L"bold") != params.end()) {
      m_supertexts[nextFreeSupertextIndex].bBold = std::stoi(params[L"bold"]);
    } else {
      m_supertexts[nextFreeSupertextIndex].bBold = 0;  // Default bold
    }

    if (params.find(L"ital") != params.end()) {
      m_supertexts[nextFreeSupertextIndex].bItal = std::stoi(params[L"ital"]);
    } else {
      m_supertexts[nextFreeSupertextIndex].bItal = 0;  // Default italic
    }

    if (params.find(L"r") != params.end()) {
      m_supertexts[nextFreeSupertextIndex].nColorR = std::stoi(params[L"r"]);
    } else {
      m_supertexts[nextFreeSupertextIndex].nColorR = 255;  // Default red color
    }

    if (params.find(L"g") != params.end()) {
      m_supertexts[nextFreeSupertextIndex].nColorG = std::stoi(params[L"g"]);
    } else {
      m_supertexts[nextFreeSupertextIndex].nColorG = 255;  // Default green color
    }

    if (params.find(L"b") != params.end()) {
      m_supertexts[nextFreeSupertextIndex].nColorB = std::stoi(params[L"b"]);
    } else {
      m_supertexts[nextFreeSupertextIndex].nColorB = 255;  // Default blue color
    }

    if (params.find(L"randr") != params.end()) {
      m_supertexts[nextFreeSupertextIndex].nColorR += (int)(std::stof(params[L"randr"]) * ((rand() % 1037) / 1037.0f * 2.0f - 1.0f));
    }

    if (params.find(L"randg") != params.end()) {
      m_supertexts[nextFreeSupertextIndex].nColorG += (int)(std::stof(params[L"randg"]) * ((rand() % 1037) / 1037.0f * 2.0f - 1.0f));
    }

    if (params.find(L"randb") != params.end()) {
      m_supertexts[nextFreeSupertextIndex].nColorB += (int)(std::stof(params[L"randb"]) * ((rand() % 1037) / 1037.0f * 2.0f - 1.0f));
    }

    if (m_supertexts[nextFreeSupertextIndex].nColorR < 0) m_supertexts[nextFreeSupertextIndex].nColorR = 0;
    if (m_supertexts[nextFreeSupertextIndex].nColorG < 0) m_supertexts[nextFreeSupertextIndex].nColorG = 0;
    if (m_supertexts[nextFreeSupertextIndex].nColorB < 0) m_supertexts[nextFreeSupertextIndex].nColorB = 0;
    if (m_supertexts[nextFreeSupertextIndex].nColorR > 255) m_supertexts[nextFreeSupertextIndex].nColorR = 255;
    if (m_supertexts[nextFreeSupertextIndex].nColorG > 255) m_supertexts[nextFreeSupertextIndex].nColorG = 255;
    if (m_supertexts[nextFreeSupertextIndex].nColorB > 255) m_supertexts[nextFreeSupertextIndex].nColorB = 255;

    if (params.find(L"startx") != params.end()) {
      m_supertexts[nextFreeSupertextIndex].fStartX = std::stof(params[L"startx"]);
    }

    if (params.find(L"starty") != params.end()) {
      m_supertexts[nextFreeSupertextIndex].fStartY = std::stof(params[L"starty"]);
    }

    if (params.find(L"movetime") != params.end()) {
      m_supertexts[nextFreeSupertextIndex].fMoveTime = std::stof(params[L"movetime"]);
    }

    if (params.find(L"easemode") != params.end()) {
      m_supertexts[nextFreeSupertextIndex].nEaseMode = std::stoi(params[L"easemode"]);
    }

    if (params.find(L"easefactor") != params.end()) {
      m_supertexts[nextFreeSupertextIndex].fEaseFactor = std::stof(params[L"easefactor"]);
    }

    if (params.find(L"shadowoffset") != params.end()) {
      m_supertexts[nextFreeSupertextIndex].fShadowOffset = std::stof(params[L"shadowoffset"]);
    }

    if (params.find(L"burntime") != params.end()) {
      m_supertexts[nextFreeSupertextIndex].fBurnTime = std::stof(params[L"burntime"]);
    } else {
      m_supertexts[nextFreeSupertextIndex].fBurnTime = m_MessageDefaultBurnTime;
    }

    if (params.find(L"box_alpha") != params.end()) {
      m_supertexts[nextFreeSupertextIndex].fBoxAlpha = std::stof(params[L"box_alpha"]);
    }
    if (params.find(L"box_col") != params.end()) {
      std::wstring colorStr = params[L"box_col"];
      std::wistringstream ss(colorStr);
      std::wstring token;
      std::vector<float> rgb;

      while (std::getline(ss, token, L',')) {
        try {
          rgb.push_back(std::stof(token));
        } catch (...) {
          rgb.push_back(0.0f);  // fallback if parsing fails
        }
      }

      if (rgb.size() == 3) {
        m_supertexts[nextFreeSupertextIndex].fBoxColR = rgb[0];
        m_supertexts[nextFreeSupertextIndex].fBoxColG = rgb[1];
        m_supertexts[nextFreeSupertextIndex].fBoxColB = rgb[2];
      }
    }

    if (params.find(L"box_left") != params.end()) {
      m_supertexts[nextFreeSupertextIndex].fBoxLeft = std::stof(params[L"box_left"]);
    }
    if (params.find(L"box_right") != params.end()) {
      m_supertexts[nextFreeSupertextIndex].fBoxRight = std::stof(params[L"box_right"]);
    }
    if (params.find(L"box_top") != params.end()) {
      m_supertexts[nextFreeSupertextIndex].fBoxTop = std::stof(params[L"box_top"]);
    }
    if (params.find(L"box_bottom") != params.end()) {
      m_supertexts[nextFreeSupertextIndex].fBoxBottom = std::stof(params[L"box_bottom"]);
    }

    m_supertexts[nextFreeSupertextIndex].fStartTime = GetRealTime();

    for (int i = 0; i < NUM_SUPERTEXTS; i++) {
      if (i != nextFreeSupertextIndex && m_supertexts[i].fStartTime != -1.0f && m_supertexts[i].fStartX == -100 && m_supertexts[i].fStartY == -100 && m_supertexts[i].fX == m_supertexts[nextFreeSupertextIndex].fX && m_supertexts[i].fY == m_supertexts[nextFreeSupertextIndex].fY) {
        // If the new supertext overlaps with an existing non-animated one, end it
        float fProgress = (GetRealTime() - m_supertexts[i].fStartTime) / m_supertexts[i].fDuration;
        // If text was growing, try keeping the current size
        if (m_supertexts[i].fGrowth != 1) {
          m_supertexts[i].fGrowth *= fProgress;
        }
        // set duration to the elapsed time, so burn-in is still applied
        m_supertexts[i].fDuration = GetRealTime() - m_supertexts[i].fStartTime;
      }
    }
  } else if (wcsncmp(sMessage, L"AMP|", 4) == 0) {
    // EQ message
    std::wstring message(sMessage + 4);  // Remove "AMP|"
    std::wstringstream ss(message);
    std::wstring token;
    std::map<std::wstring, std::wstring> params;
    // Parse key-value pairs
    while (std::getline(ss, token, L'|')) {
      size_t pos = token.find(L'=');
      if (pos != std::wstring::npos) {
        std::wstring key = token.substr(0, pos);
        std::wstring value = token.substr(pos + 1);
        params[key] = value;
      }
    }
    if (params.find(L"l") != params.end() && params.find(L"r") != params.end()) {
      // Convert the std::wstring to a float using std::stof
      try {
        milkwave_amp_left = std::stof(params[L"l"]);
        milkwave_amp_right = std::stof(params[L"r"]);
      } catch (const std::exception&) {
        // Handle the error if the conversion fails
        milkwave_amp_left = 1.0f;   // Default value
        milkwave_amp_right = 1.0f;  // Default value
      }
    }
  } else if (wcsncmp(sMessage, L"PRESET=", 7) == 0 || wcsncmp(sMessage, L"OPEN_PRESET=", 12) == 0) {
    // OPEN_PRESET= is what opening a .milk file in Explorer sends to a running Visualizer: that
    // file's folder is re-read, so presets that were deleted from it outside the Visualizer do not
    // stay in the list. PRESET= (Remote, scripts) selects a file the Visualizer already lists and
    // only switches the folder when it really differs.
    const bool bReopenFolder = (wcsncmp(sMessage, L"OPEN_PRESET=", 12) == 0);
    std::wstring message(sMessage + (bReopenFolder ? 12 : 7));

    if (bReopenFolder) {
      g_plugin.RefreshPresetFolderForFile(message.c_str());
    } else {
      size_t pos = message.find_last_of(L"\\/");
      std::wstring sFilename;
      if (pos != std::wstring::npos) {
        // Extract the path up to and including the last separator
        std::wstring sPath = message.substr(0, pos + 1);
        // Extract the filename after the last separator
        sFilename = message.substr(pos + 1);

        // Ensure 'sNewPath' is zero-terminated before using it in wcscmp
        wchar_t sNewPath[MAX_PATH];
        wcscpy_s(sNewPath, sPath.c_str());
        // ensure it is zero-terminated
        sNewPath[MAX_PATH - 1] = L'\0';
        if (wcscmp(sNewPath, g_plugin.m_szPresetDir) != 0) {
          g_plugin.ChangePresetDir(sNewPath, g_plugin.m_szPresetDir);
        }
      } else {
        // If no separator is found, assume the fullPath is just a filename
        sFilename = message;
      }

      // try to set the current preset index
      for (size_t i = 0; i < m_presets.size(); i++) {
        if (wcscmp(m_presets[i].szFilename.c_str(), sFilename.c_str()) == 0) {
          m_nCurrentPreset = (int)i;
          break;
        }
      }
    }

    LoadPreset(message.c_str(), 1);
    // Handle other message types here if needed
  } else if (wcsncmp(sMessage, L"WAVE|", 5) == 0) {
    std::wstring message(sMessage + 5);
    SetWaveParamsFromMessage(message);
  } else if (wcsncmp(sMessage, L"DEVICE=", 7) == 0) {
    std::wstring message(sMessage + 7);
    int newRequestType = 0;
    if (wcsncmp(message.c_str(), L"IN|", 3) == 0) {
      message = message.substr(3);
      newRequestType = 1;
    } else if (wcsncmp(message.c_str(), L"OUT|", 4) == 0) {
      message = message.substr(4);
      newRequestType = 2;
    } else {
      newRequestType = 0;
    }
    m_nAudioDeviceRequestType = newRequestType;
    wcscpy_s(g_plugin.m_szAudioDevicePrevious, g_plugin.m_szAudioDevice);
    g_plugin.m_nAudioDevicePreviousType = g_plugin.m_nAudioDeviceActiveType;
    wcscpy(g_plugin.m_szAudioDevice, message.c_str());
    bool isRenderDevice = true;
    if (newRequestType == 1) {
      isRenderDevice = false;
    } else if (newRequestType == 2) {
      isRenderDevice = true;
    }
    g_plugin.SetAudioDeviceDisplayName(message.c_str(), isRenderDevice);
    // Restart audio
    m_nAudioLoopState = 1;
  } else if (wcsncmp(sMessage, L"VIDEOINPUT=", 11) == 0) {
    std::wstring message(sMessage + 11);
    size_t pos = message.find(L'|');
    if (pos != std::wstring::npos) {
      std::wstring enabledStr = message.substr(0, pos);
      std::wstring deviceName = message.substr(pos + 1);
      bool enabled = (enabledStr == L"1");

      // For now, just enable/disable - device selection could be added later
      EnableVideoMixing(enabled);
    }
  } else if (wcsncmp(sMessage, L"SPOUTINPUT=", 11) == 0) {
    std::wstring message(sMessage + 11);
    size_t pos = message.find(L'|');
    if (pos != std::wstring::npos) {
      std::wstring enabledStr = message.substr(0, pos);
      std::wstring senderName = message.substr(pos + 1);
      bool enabled = (enabledStr == L"1");

      // Set the sender name first
      if (!senderName.empty()) {
        SetSpoutSender(senderName.c_str());
      }

      // Then enable/disable mixing
      EnableSpoutMixing(enabled);
    }
  } else if (wcsncmp(sMessage, L"OPACITY=", 8) == 0) {
    std::wstring message(sMessage + 8);
    fOpacity = std::stof(message);
    SetOpacity(GetPluginWindow());
  } else if (wcscmp(sMessage, L"HDR_ACTIVE") == 0) {
    SetHdrActive(!m_bHdrEnabled);
  } else if (wcscmp(sMessage, L"HDR_ACTIVE=1") == 0) {
    SetHdrActive(true);
  } else if (wcscmp(sMessage, L"HDR_ACTIVE=0") == 0) {
    SetHdrActive(false);
  } else if (wcsncmp(sMessage, L"HDR_ACTIVE", 10) == 0) {
    wchar_t error[] = L"Invalid HDR_ACTIVE value; use 0 or 1.";
    AddNotification(error);
  } else if (wcsncmp(sMessage, L"HDR_SETTINGS|", 13) == 0) {
    HdrSettings settings;
    if (!ParseHdrSettingsCommand(sMessage, settings)) {
      wchar_t error[] = L"Invalid HDR_SETTINGS values; check the ranges and display peak.";
      AddNotification(error);
    } else {
      m_hdr.settings = settings;
      m_hdr.Reset();
      SaveHdrSettings();
      wchar_t status[] = L"HDR settings saved";
      AddNotification(status);
      SendSettingsInfoToMilkwaveRemote();
    }
  } else if (wcsncmp(sMessage, L"STATE", 5) == 0) {
    int display = static_cast<int>(std::ceil(100 * fOpacity));
    wchar_t buf[1024];
    swprintf(buf, 64, L"Opacity: %d%%", display);  // Use %d for integers
    SendMessageToMilkwaveRemote((L"OPACITY=" + std::to_wstring(display)).c_str());
    SendPresetChangedInfoToMilkwaveRemote();
    SendSettingsInfoToMilkwaveRemote();
    if (m_nNumericInputMode == NUMERIC_INPUT_MODE_CUST_MSG) {
      PostMessageToMilkwaveRemote(WM_USER_MESSAGE_MODE);
    } else {
      PostMessageToMilkwaveRemote(WM_USER_SPRITE_MODE);
    }
  } else if (wcsncmp(sMessage, L"LINK=", 5) == 0) {
    std::wstring message(sMessage + 5);
    m_RemotePresetLink = std::stoi(message);
  } else if (wcsncmp(sMessage, L"SONG_DISPLAY_MODE=", 18) == 0) {
    SetSongDisplayMode(_wtoi(sMessage + 18));
  } else if (wcsncmp(sMessage, L"COVER_DISPLAY_MODE=", 19) == 0) {
    SetCoverDisplayMode(_wtoi(sMessage + 19));
  } else if (wcsncmp(sMessage, L"PRESET_DISPLAY_MODE=", 20) == 0) {
    SetPresetDisplayMode(_wtoi(sMessage + 20));
  } else if (wcsncmp(sMessage, L"PRESET_CHANGE_WITH_SONG", 23) == 0) {
    // "PRESET_CHANGE_WITH_SONG=1/0" sets the state (Remote checkbox), the bare
    // "PRESET_CHANGE_WITH_SONG" (command buttons / scripts) toggles it like Ctrl+A.
    const bool enabled = (sMessage[23] == L'=') ? (sMessage[24] == L'1') : !g_plugin.m_ChangePresetWithSong;
    if (enabled != g_plugin.m_ChangePresetWithSong) {
      g_plugin.m_ChangePresetWithSong = enabled;
      if (enabled && g_plugin.m_bPresetLockedByUser) {
        g_plugin.m_bPresetLockedByUser = false;
        g_plugin.AddNotification(L"Preset unlocked");
      }
      WritePrivateProfileIntW(enabled, L"ChangePresetWithSong", g_plugin.GetConfigIniFile(), L"Milkwave");
      g_plugin.AddNotification(enabled ? L"Auto Preset Change enabled" : L"Auto Preset Change disabled");
      // "Change with song" replaces the "After" interval, so re-arm the timer: it
      // starts counting (again) from now when this mode is switched off.
      g_plugin.m_fNextPresetTime = -1.0f;
      g_plugin.SendSettingsInfoToMilkwaveRemote();
    }
  } else if (wcsncmp(sMessage, L"DISPLAY_COVER", 13) == 0) {
    // "DISPLAY_COVER=1/0" sets the state (Remote checkbox), the bare
    // "DISPLAY_COVER" (command buttons / scripts) cycles the cover display modes like Ctrl+C.
    const int currentMode = g_plugin.GetCoverDisplayMode();
    const int nextMode = (sMessage[13] == L'=') ? (sMessage[14] == L'1' ? 0 : 2) : (currentMode + 1) % 3;
    g_plugin.SetCoverDisplayMode(nextMode);
  } else if (wcsncmp(sMessage, L"COVER_STYLE=", 12) == 0) {
    // "COVER_STYLE=0..6": corner sizes, fullscreen move, fullscreen fit, DVD Video medium/large.
    std::wstring styleValue(sMessage + 12);
    SetCoverStyle(_wtoi(styleValue.c_str()));
  } else if (wcsncmp(sMessage, L"COVER_OPACITY=", 14) == 0) {
    // "COVER_OPACITY=1..100": cover sprite alpha in percent.
    std::wstring opacityValue(sMessage + 14);
    SetCoverOpacity(_wtoi(opacityValue.c_str()));
  } else if (wcsncmp(sMessage, L"SONGINFO_POLLING", 16) == 0) {
    // "SONGINFO_POLLING=1/0" sets the state (Remote checkbox), the bare
    // "SONGINFO_POLLING" (command buttons / scripts) toggles it like Ctrl+B.
    const bool enabled = (sMessage[16] == L'=') ? (sMessage[17] == L'1') : !g_plugin.m_SongInfoPollingEnabled;
    if (enabled != g_plugin.m_SongInfoPollingEnabled) {
      g_plugin.m_SongInfoPollingEnabled = enabled;
      ::milkwave.doPoll = enabled;
      if (!enabled) {
        ::milkwave.currentArtist = L"";
        ::milkwave.currentTitle = L"";
        ::milkwave.currentAlbum = L"";
        // Nothing can be polled anymore, so a pinned display would only freeze stale text.
        ClearErrors(ERR_MSG_BOTTOM_EXTRA_1);
        ClearErrors(ERR_MSG_BOTTOM_EXTRA_2);
        ClearErrors(ERR_MSG_BOTTOM_EXTRA_3);
      }
      WritePrivateProfileIntW(enabled, L"SongInfoPollingEnabled", g_plugin.GetConfigIniFile(), L"Milkwave");
      g_plugin.AddNotification(enabled ? L"Song Info enabled" : L"Song Info disabled");
      g_plugin.SendSettingsInfoToMilkwaveRemote();
    }
  } else if (wcsncmp(sMessage, L"PRESETINFO_ON_CHANGE", 20) == 0) {
    // "PRESETINFO_ON_CHANGE=1/0" sets the state (Remote checkbox), the bare
    // "PRESETINFO_ON_CHANGE" (command buttons / scripts) toggles it.
    const bool enabled = (sMessage[20] == L'=') ? (sMessage[21] == L'1') : !g_plugin.m_bPresetInfoOnChange;
    if (enabled != g_plugin.m_bPresetInfoOnChange) {
      g_plugin.m_bPresetInfoOnChange = enabled;
      WritePrivateProfileIntW(enabled, L"PresetInfoOnChange", g_plugin.GetConfigIniFile(), L"Milkwave");
      g_plugin.AddNotification(enabled ? L"Preset info on change enabled" : L"Preset info on change disabled");
      g_plugin.SendSettingsInfoToMilkwaveRemote();
    }
  } else if (wcsncmp(sMessage, L"MIXTYPE=", 8) == 0) {
    // "MIXTYPE=-1..20" sets the preset blend transition type used by the next
    // preset change. -1 lets the Visualizer pick a random type.
    g_plugin.SetTransitionType(_wtoi(sMessage + 8), true);
  } else if (wcsncmp(sMessage, L"CYCLE_VERSION", 13) == 0) {
    // Cycle the visual version 1 -> 2 -> 3 (same as Ctrl+V in the Visualizer)
    g_plugin.CycleVisVersion();
  } else if (wcsncmp(sMessage, L"NETWORK_SERVER_STATUS", 21) == 0) {
    // Show the network server state and its clients (same as Ctrl+N)
    ShowNetworkServerStatus();
  } else if (wcsncmp(sMessage, L"NETWORK_SERVER", 14) == 0) {
    // Start/stop the TCP network server (same as Ctrl+Shift+N)
    ToggleNetworkServer(GetPluginWindow());
  } else if (wcsncmp(sMessage, L"INVERT_PRESET", 13) == 0) {
    // "INVERT_PRESET=1/0" sets the state (Remote checkbox), the bare
    // "INVERT_PRESET" (command buttons / scripts) toggles it.
    const bool enabled = (sMessage[13] == L'=') ? (sMessage[14] == L'1') : !g_plugin.m_InvertPresetOutput;
    if (enabled != g_plugin.m_InvertPresetOutput) {
      g_plugin.m_InvertPresetOutput = enabled;
      WritePrivateProfileIntW(enabled, L"InvertPresetOutput", g_plugin.GetConfigIniFile(), L"Milkwave");
      g_plugin.AddNotification(enabled ? L"Preset Invert enabled" : L"Preset Invert disabled");
      g_plugin.SendSettingsInfoToMilkwaveRemote();
    }
  } else if (wcsncmp(sMessage, L"QUICKSAVE2", 10) == 0) {
    g_plugin.SaveCurrentPresetToQuicksave(true);
  } else if (wcsncmp(sMessage, L"QUICKSAVE", 9) == 0) {
    g_plugin.SaveCurrentPresetToQuicksave(false);
  } else if (wcsncmp(sMessage, L"CONFIG", 6) == 0) {
    ReadConfig();
    // to update fonts
    AllocateDX9Stuff();
    milkwave->logLevel = m_LogLevel;
    milkwave->LogDebug(L"Config reloaded: " + std::wstring(GetConfigIniFile()));
  } else if (wcsncmp(sMessage, L"SETTINGS", 8) == 0) {
    m_fTimeBetweenPresets = GetPrivateProfileFloatW(L"Settings", L"fTimeBetweenPresets", m_fTimeBetweenPresets, GetConfigIniFile());
    m_fPresetStartTime = GetTime();
    m_fNextPresetTime = -1.0f;  // force recalculation
  } else if (wcsncmp(sMessage, L"FLASH_INFO", 10) == 0) {
    // Same as Ctrl+Space: re-poll the track info/cover and flash the preset info.
    if (milkwave) {
      milkwave->doPollExplicit = true;
    }
    g_plugin.FlashPresetInfo();
  } else if (wcsncmp(sMessage, L"TESTFONTS", 9) == 0) {
    ClearErrors(ERR_MSG_BOTTOM_EXTRA_1);
    ClearErrors(ERR_MSG_BOTTOM_EXTRA_2);
    ClearErrors(ERR_MSG_BOTTOM_EXTRA_3);
    // Send text to appear at the bottom first, assuming a bottom corner is used
    g_plugin.AddError(L"Finally the Album", g_plugin.m_SongInfoDisplaySeconds, ERR_MSG_BOTTOM_EXTRA_3, false);
    g_plugin.AddError(L"Here goes the Title", g_plugin.m_SongInfoDisplaySeconds, ERR_MSG_BOTTOM_EXTRA_2, false);
    g_plugin.AddError(L"This is the Artist", g_plugin.m_SongInfoDisplaySeconds, ERR_MSG_BOTTOM_EXTRA_1, false);
    // Only preview the preset name for a moment, the way a preset change does. Pinning it
    // permanently would override the user's F4 state (the Remote's Fonts tab save/test
    // used to leave the name on screen even when it had been switched off).
    if (!g_plugin.m_bShowPresetInfo) {
      const float previewSeconds = (g_plugin.m_PresetInfoOnChangeSeconds > 0.0f) ? g_plugin.m_PresetInfoOnChangeSeconds : 6.5f;
      g_plugin.m_fShowPresetInfoUntilThisTime = GetRealTime() + previewSeconds;
    }
    g_plugin.AddNotification(L"This is a notification");
  } else if (wcsncmp(sMessage, L"CLEARPRESET", 11) == 0) {
    ClearPreset();
  } else if (wcsncmp(sMessage, L"CLEARSPRITES", 12) == 0) {
    g_plugin.KillAllSprites();
  } else if (wcsncmp(sMessage, L"CLEARTEXTS", 10) == 0) {
    g_plugin.KillAllSupertexts();
  } else if (wcsncmp(sMessage, L"SET_TIME=", 9) == 0) {
    const wchar_t* value = sMessage + 9;
    wchar_t* end = nullptr;
    float time = wcstof(value, &end);
    if (end == value || *end != L'\0' || !g_plugin.SetAnimationTime(time))
      g_plugin.AddError(L"SET_TIME must be a number from 0 to less than 250000", 2.0f, ERR_NOTIFY, false);
  } else if (wcsncmp(sMessage, L"VAR_TIME=", 9) == 0) {
    const wchar_t* value = sMessage + 9;
    wchar_t* end = nullptr;
    float factor = wcstof(value, &end);
    const float previousFactor = g_plugin.m_timeFactor;
    if (end == value || *end != L'\0' || !g_plugin.SetTimeFactor(factor))
      g_plugin.AddError(L"VAR_TIME must be a finite number", 2.0f, ERR_NOTIFY, false);
    else if (g_plugin.m_timeFactor != previousFactor) {
      g_plugin.NotifyTimeFactorChanged();
      g_plugin.ShowTimeFactorNotification();
    }
  } else if (wcsncmp(sMessage, L"TIME_SPEED_UP", 13) == 0) {
    g_plugin.AdjustTimeFactor(0.05f);
  } else if (wcsncmp(sMessage, L"TIME_SLOW_DOWN", 14) == 0) {
    g_plugin.AdjustTimeFactor(-0.05f);
  } else if (wcsncmp(sMessage, L"TIME_SPEED_RESET", 16) == 0) {
    g_plugin.ResetTimeFactor();
  } else if (wcsncmp(sMessage, L"VAR_FRAME=", 10) == 0) {
    std::wstring message(sMessage + 10);
    g_plugin.m_frameFactor = std::stof(message);
  } else if (wcsncmp(sMessage, L"VAR_FPS=", 8) == 0) {
    std::wstring message(sMessage + 8);
    g_plugin.m_fpsFactor = std::stof(message);
  } else if (wcsncmp(sMessage, L"VAR_INTENSITY=", 14) == 0) {
    std::wstring message(sMessage + 14);
    g_plugin.m_VisIntensity = std::stof(message);
  } else if (wcsncmp(sMessage, L"VAR_SHIFT=", 10) == 0) {
    std::wstring message(sMessage + 10);
    g_plugin.m_VisShift = std::stof(message);
  } else if (wcsncmp(sMessage, L"VAR_VERSION=", 12) == 0) {
    std::wstring message(sMessage + 12);
    const float version = std::stof(message);
    if (fabsf(version - g_plugin.m_VisVersion) > 0.0001f)
      g_plugin.ApplyVisVersion(version, false);
  } else if (wcsncmp(sMessage, L"AUDIO_TEST=", 11) == 0) {
    // Test hook: "AUDIO_TEST=bass,mid,treb[,notify][,wave]" injects fixed relative band
    // levels (1 = average, as the shader sees them) so preset audio reactions can be
    // verified silently and reproducibly; "AUDIO_TEST=off" returns to the captured audio.
    // One value is broadcast to all three bands. The optional notify flag (or the word
    // "notify") shows the current levels as a notification. The optional wave flag (or
    // the word "wave") also synthesises waveform samples and a band-shaped get_fft()
    // spectrum for wave- and FFT-based presets; the Remote's Audio Test button enables
    // both, while the automated capture harness uses plain values so its frames stay
    // byte-identical.
    std::wstring message(sMessage + 11);
    float b = 1.0f, m = 1.0f, t = 1.0f, notify = 0.0f, wave = 0.0f;
    const int got = swscanf_s(message.c_str(), L"%f,%f,%f,%f,%f", &b, &m, &t, &notify, &wave);
    if (got < 1) {
      const bool wasNotifying = g_plugin.m_bAudioTestNotify;
      g_plugin.m_bAudioTestOverride = false;
      g_plugin.m_bAudioTestNotify = false;
      g_plugin.m_bAudioTestWave = false;
      if (wasNotifying)
        g_plugin.AddNotification(L"Audio test: off - live audio", 2.5f);
    } else {
      if (got < 2) m = b;
      if (got < 3) t = m;
      b = max(0.0f, min(4.0f, b));
      m = max(0.0f, min(4.0f, m));
      t = max(0.0f, min(4.0f, t));
      g_plugin.m_AudioTestBands[0] = b;
      g_plugin.m_AudioTestBands[1] = m;
      g_plugin.m_AudioTestBands[2] = t;
      g_plugin.m_bAudioTestOverride = true;
      g_plugin.m_bAudioTestNotify = (got >= 4 && notify > 0.0f) ||
        message.find(L"notify") != std::wstring::npos;
      g_plugin.m_bAudioTestWave = (got >= 5 && wave > 0.0f) ||
        message.find(L"wave") != std::wstring::npos;
      if (g_plugin.m_bAudioTestNotify) {
        wchar_t buf[128];
        swprintf_s(buf, 128, L"Audio test: bass %.2f  mid %.2f  treble %.2f", b, m, t);
        g_plugin.AddNotification(buf, 2.5f);
      }
    }
  } else if (wcsncmp(sMessage, L"COL_HUE=", 8) == 0) {
    std::wstring message(sMessage + 8);
    g_plugin.m_ColShiftHue = std::stof(message);
  } else if (wcsncmp(sMessage, L"HUE_AUTO=", 9) == 0) {
    g_plugin.m_AutoHue = (sMessage[9] == L'1');
  } else if (wcsncmp(sMessage, L"HUE_AUTO_SECONDS=", 17) == 0) {
    std::wstring message(sMessage + 17);
    g_plugin.m_AutoHueSeconds = std::stof(message);
  } else if (wcsncmp(sMessage, L"COL_SATURATION=", 15) == 0) {
    std::wstring message(sMessage + 15);
    g_plugin.m_ColShiftSaturation = std::stof(message);
  } else if (wcsncmp(sMessage, L"COL_BRIGHTNESS=", 15) == 0) {
    std::wstring message(sMessage + 15);
    g_plugin.m_ColShiftBrightness = std::stof(message);
  } else if (wcsncmp(sMessage, L"EQ_ATTACK=", 10) == 0) {
    std::wstring message(sMessage + 10);
    g_plugin.m_fEQAttackGlobal = max(0.0f, min(1.0f, std::stof(message)));
    if (g_plugin.m_pState)
      g_plugin.m_pState->m_fFFTAttack = g_plugin.m_fEQAttackGlobal;
    wchar_t buf[64];
    swprintf(buf, 64, L"EQ Attack: %.2f", g_plugin.m_fEQAttackGlobal);
    g_plugin.AddError(buf, 2.0f, ERR_NOTIFY, false);
  } else if (wcsncmp(sMessage, L"FFT_ATTACK=", 11) == 0) {
    std::wstring message(sMessage + 11);
    g_plugin.m_fEQAttackGlobal = max(0.0f, min(1.0f, std::stof(message)));
    if (g_plugin.m_pState)
      g_plugin.m_pState->m_fFFTAttack = g_plugin.m_fEQAttackGlobal;
    wchar_t buf[64];
    swprintf(buf, 64, L"EQ Attack: %.2f", g_plugin.m_fEQAttackGlobal);
    g_plugin.AddError(buf, 2.0f, ERR_NOTIFY, false);
  } else if (wcsncmp(sMessage, L"EQ_DECAY=", 9) == 0) {
    std::wstring message(sMessage + 9);
    g_plugin.m_fEQDecayGlobal = max(0.0f, min(1.0f, std::stof(message)));
    if (g_plugin.m_pState)
      g_plugin.m_pState->m_fFFTDecay = g_plugin.m_fEQDecayGlobal;
    wchar_t buf[64];
    swprintf(buf, 64, L"EQ Decay: %.2f", g_plugin.m_fEQDecayGlobal);
    g_plugin.AddError(buf, 2.0f, ERR_NOTIFY, false);
  } else if (wcsncmp(sMessage, L"FFT_DECAY=", 10) == 0) {
    std::wstring message(sMessage + 10);
    g_plugin.m_fEQDecayGlobal = max(0.0f, min(1.0f, std::stof(message)));
    if (g_plugin.m_pState)
      g_plugin.m_pState->m_fFFTDecay = g_plugin.m_fEQDecayGlobal;
    wchar_t buf[64];
    swprintf(buf, 64, L"EQ Decay: %.2f", g_plugin.m_fEQDecayGlobal);
    g_plugin.AddError(buf, 2.0f, ERR_NOTIFY, false);
  } else if (wcsncmp(sMessage, L"EQ_BOOST=", 9) == 0) {
    std::wstring message(sMessage + 9);
    g_plugin.m_fEQBoostGlobal = max(0.0f, min(9.99f, std::stof(message)));
    wchar_t buf[64];
    swprintf(buf, 64, L"EQ Boost: %.2f", g_plugin.m_fEQBoostGlobal);
    g_plugin.AddError(buf, 2.0f, ERR_NOTIFY, false);
  } else if (wcsncmp(sMessage, L"FFT_BOOST=", 10) == 0) {
    std::wstring message(sMessage + 10);
    g_plugin.m_fEQBoostGlobal = max(0.0f, min(9.99f, std::stof(message)));
    wchar_t buf[64];
    swprintf(buf, 64, L"EQ Boost: %.2f", g_plugin.m_fEQBoostGlobal);
    g_plugin.AddError(buf, 2.0f, ERR_NOTIFY, false);
  } else if (wcsncmp(sMessage, L"VAR_QUALITY=", 12) == 0) {
    std::wstring message(sMessage + 12);
    g_plugin.SetRenderQuality(std::stof(message));  // Remote slider: notifies "Quality NN%"
  } else if (wcsncmp(sMessage, L"VAR_AUTO=", 9) == 0) {
    g_plugin.bQualityAuto = (sMessage[9] == L'1');
    ResetBufferAndFonts();
    g_plugin.NotifyRenderQuality();  // auto quality changes the effective value too
  } else if (wcsncmp(sMessage, L"SPOUT_ACTIVE=", 13) == 0) {
    wchar_t status = sMessage[13];
    if ((status == L'0' && bSpoutOut) || (status == L'1' && !bSpoutOut)) {
      ToggleSpout();
    }
  } else if (wcsncmp(sMessage, L"SPOUT_FIXEDSIZE", 15) == 0) {
    // "SPOUT_FIXEDSIZE=1/0" sets the state (Remote checkbox), the bare
    // "SPOUT_FIXEDSIZE" (command buttons / scripts) toggles it like Shift+F10.
    const wchar_t status = (sMessage[15] == L'=') ? sMessage[16] : (bSpoutFixedSize ? L'0' : L'1');
    if ((status == L'0' && bSpoutFixedSize) || (status == L'1' && !bSpoutFixedSize)) {
      SetSpoutFixedSize(true, true);
    }
  } else if (wcsncmp(sMessage, L"LYRICS_ACTIVE", 13) == 0) {
    // "LYRICS_ACTIVE=1/0" sets the state (Remote checkbox), the bare
    // "LYRICS_ACTIVE" (command buttons / scripts) toggles it like Ctrl+L.
    const bool enabled = (sMessage[13] == L'=') ? (sMessage[14] == L'1') : !g_plugin.m_lyricsDisplayEnabled;
    if (enabled != g_plugin.m_lyricsDisplayEnabled) {
      g_plugin.m_lyricsDisplayEnabled = enabled;
      WritePrivateProfileStringW(L"Lyrics", L"LyricsEnabled", enabled ? L"1" : L"0", g_plugin.GetConfigIniFile());
      g_plugin.AddNotification(enabled ? L"Lyrics enabled" : L"Lyrics disabled");
      g_plugin.SendSettingsInfoToMilkwaveRemote();
    }
  } else if (wcsncmp(sMessage, L"LYRICS_AUTO=", 12) == 0) {
    const bool autoLoad = (sMessage[12] == L'1');
    if (autoLoad != g_plugin.m_bLyricsAutoLoad) {
      g_plugin.m_bLyricsAutoLoad = autoLoad;
      ::milkwave.SetLyricsAutoLoad(autoLoad);
      WritePrivateProfileStringW(L"Lyrics", L"LyricsAutoLoad", autoLoad ? L"1" : L"0", g_plugin.GetConfigIniFile());
      if (autoLoad) ::milkwave.RequestLyricsNow();  // load the current track now
      g_plugin.SendSettingsInfoToMilkwaveRemote();
    }
  } else if (wcsncmp(sMessage, L"LYRICS_LOAD=", 12) == 0) {
    std::wstring path(sMessage + 12);
    if (!path.empty() && ::milkwave.LoadLyricsFromFile(path)) {
      g_plugin.SendSettingsInfoToMilkwaveRemote();
    }
  } else if (wcsncmp(sMessage, L"LYRICS_RESTART", 14) == 0) {
    ::milkwave.ResetTimeline();
  } else if (wcsncmp(sMessage, L"LYRICS_CLEAR_LINE", 17) == 0) {
    g_plugin.m_lyricsLineClearPending = true;
  } else if (wcsncmp(sMessage, L"LYRICS_FONT=", 12) == 0) {
    std::wstring face(sMessage + 12);
    if (!face.empty() && face.size() < _countof(g_plugin.m_lyricsFont)) {
      lstrcpyW(g_plugin.m_lyricsFont, face.c_str());
      WritePrivateProfileStringW(L"Lyrics", L"LyricsFont", g_plugin.m_lyricsFont, g_plugin.GetConfigIniFile());
      g_plugin.RecreateLyricsFont();
      g_plugin.RecreateLyricsMeasureFont();
      g_plugin.InvalidateLyricsWrapCache();
      g_plugin.SendSettingsInfoToMilkwaveRemote();
    }
  } else if (wcsncmp(sMessage, L"LYRICS_FONTSIZE=", 16) == 0) {
    try {
      int size = std::stoi(sMessage + 16);
      if (size < 8) size = 8;
      if (size > 256) size = 256;
      if (size != g_plugin.m_lyricsFontSize) {
        g_plugin.m_lyricsFontSize = size;
        WritePrivateProfileIntW(size, L"LyricsFontSize", g_plugin.GetConfigIniFile(), L"Lyrics");
        g_plugin.RecreateLyricsFont();
        g_plugin.RecreateLyricsMeasureFont();
        g_plugin.InvalidateLyricsWrapCache();
        g_plugin.SendSettingsInfoToMilkwaveRemote();
      }
    } catch (...) {
    }
  } else if (wcsncmp(sMessage, L"LYRICS_FONTBOLD=", 16) == 0) {
    const bool bold = (sMessage[16] == L'1');
    if (bold != g_plugin.m_lyricsFontBold) {
      g_plugin.m_lyricsFontBold = bold;
      WritePrivateProfileIntW(bold, L"LyricsFontBold", g_plugin.GetConfigIniFile(), L"Lyrics");
      g_plugin.RecreateLyricsFont();
      g_plugin.RecreateLyricsMeasureFont();
      g_plugin.InvalidateLyricsWrapCache();
      g_plugin.SendSettingsInfoToMilkwaveRemote();
    }
  } else if (wcsncmp(sMessage, L"LYRICS_FONTITALIC=", 18) == 0) {
    const bool italic = (sMessage[18] == L'1');
    if (italic != g_plugin.m_lyricsFontItalic) {
      g_plugin.m_lyricsFontItalic = italic;
      WritePrivateProfileIntW(italic, L"LyricsFontItalic", g_plugin.GetConfigIniFile(), L"Lyrics");
      g_plugin.RecreateLyricsFont();
      g_plugin.RecreateLyricsMeasureFont();
      g_plugin.InvalidateLyricsWrapCache();
      g_plugin.SendSettingsInfoToMilkwaveRemote();
    }
  } else if (wcsncmp(sMessage, L"LYRICS_FONTAA=", 14) == 0) {
    const bool aa = (sMessage[14] == L'1');
    if (aa != g_plugin.m_lyricsFontAA) {
      g_plugin.m_lyricsFontAA = aa;
      WritePrivateProfileIntW(aa, L"LyricsFontAA", g_plugin.GetConfigIniFile(), L"Lyrics");
      g_plugin.RecreateLyricsFont();
      g_plugin.RecreateLyricsMeasureFont();
      g_plugin.InvalidateLyricsWrapCache();
      g_plugin.SendSettingsInfoToMilkwaveRemote();
    }
  } else if (wcsncmp(sMessage, L"LYRICS_COLOR=", 13) == 0) {
    int r = 0, g = 0, b = 0;
    if (swscanf_s(sMessage + 13, L"%d,%d,%d", &r, &g, &b) == 3) {
      r = r < 0 ? 0 : r > 255 ? 255
                              : r;
      g = g < 0 ? 0 : g > 255 ? 255
                              : g;
      b = b < 0 ? 0 : b > 255 ? 255
                              : b;
      if (r != g_plugin.m_lyricsColorR || g != g_plugin.m_lyricsColorG || b != g_plugin.m_lyricsColorB) {
        g_plugin.m_lyricsColorR = r;
        g_plugin.m_lyricsColorG = g;
        g_plugin.m_lyricsColorB = b;
        WritePrivateProfileIntW(r, L"LyricsColorR", g_plugin.GetConfigIniFile(), L"Lyrics");
        WritePrivateProfileIntW(g, L"LyricsColorG", g_plugin.GetConfigIniFile(), L"Lyrics");
        WritePrivateProfileIntW(b, L"LyricsColorB", g_plugin.GetConfigIniFile(), L"Lyrics");
        g_plugin.InvalidateLyricsWrapCache();
        g_plugin.SendSettingsInfoToMilkwaveRemote();
      }
    }
  } else if (wcsncmp(sMessage, L"LYRICS_POSX=", 12) == 0) {
    try {
      float v = std::stof(sMessage + 12);
      v = v < 0.0f ? 0.0f : v > 1.0f ? 1.0f
                                     : v;
      if (v != g_plugin.m_lyricsPositionX) {
        g_plugin.m_lyricsPositionX = v;
        WritePrivateProfileFloatW(v, L"LyricsPositionX", g_plugin.GetConfigIniFile(), L"Lyrics");
        g_plugin.SendSettingsInfoToMilkwaveRemote();
      }
    } catch (...) {
    }
  } else if (wcsncmp(sMessage, L"LYRICS_POSY=", 12) == 0) {
    try {
      float v = std::stof(sMessage + 12);
      v = v < 0.0f ? 0.0f : v > 1.0f ? 1.0f
                                     : v;
      if (v != g_plugin.m_lyricsPositionY) {
        g_plugin.m_lyricsPositionY = v;
        WritePrivateProfileFloatW(v, L"LyricsPositionY", g_plugin.GetConfigIniFile(), L"Lyrics");
        g_plugin.SendSettingsInfoToMilkwaveRemote();
      }
    } catch (...) {
    }
  } else if (wcsncmp(sMessage, L"LYRICS_STARTX=", 14) == 0) {
    try {
      float v = std::stof(sMessage + 14);
      v = v < 0.0f ? 0.0f : v > 1.0f ? 1.0f
                                     : v;
      if (v != g_plugin.m_lyricsStartX) {
        g_plugin.m_lyricsStartX = v;
        WritePrivateProfileFloatW(v, L"LyricsStartX", g_plugin.GetConfigIniFile(), L"Lyrics");
        g_plugin.SendSettingsInfoToMilkwaveRemote();
      }
    } catch (...) {
    }
  } else if (wcsncmp(sMessage, L"LYRICS_STARTY=", 14) == 0) {
    try {
      float v = std::stof(sMessage + 14);
      v = v < 0.0f ? 0.0f : v > 1.0f ? 1.0f
                                     : v;
      if (v != g_plugin.m_lyricsStartY) {
        g_plugin.m_lyricsStartY = v;
        WritePrivateProfileFloatW(v, L"LyricsStartY", g_plugin.GetConfigIniFile(), L"Lyrics");
        g_plugin.SendSettingsInfoToMilkwaveRemote();
      }
    } catch (...) {
    }
  } else if (wcsncmp(sMessage, L"LYRICS_ZOOM=", 12) == 0) {
    try {
      float v = std::stof(sMessage + 12);
      if (v < 0.05f) v = 0.05f;
      if (v > 10.0f) v = 10.0f;
      if (v != g_plugin.m_lyricsZoom) {
        g_plugin.m_lyricsZoom = v;
        WritePrivateProfileFloatW(v, L"LyricsZoom", g_plugin.GetConfigIniFile(), L"Lyrics");
        g_plugin.SendSettingsInfoToMilkwaveRemote();
      }
    } catch (...) {
    }
  } else if (wcsncmp(sMessage, L"LYRICS_FADE=", 12) == 0) {
    try {
      float v = std::stof(sMessage + 12);
      if (v < 0.0f) v = 0.0f;
      if (v > 10.0f) v = 10.0f;
      if (v != g_plugin.m_lyricsFade) {
        g_plugin.m_lyricsFade = v;
        WritePrivateProfileFloatW(v, L"LyricsFade", g_plugin.GetConfigIniFile(), L"Lyrics");
        g_plugin.SendSettingsInfoToMilkwaveRemote();
      }
    } catch (...) {
    }
  } else if (wcsncmp(sMessage, L"LYRICS_OFFSET=", 14) == 0) {
    try {
      // LyricsOffsetSeconds is stored in seconds (float); internally the
      // offset is kept in milliseconds.
      float seconds = std::stof(sMessage + 14);
      if (seconds < -600.0f) seconds = -600.0f;
      if (seconds > 600.0f) seconds = 600.0f;
      const std::int64_t offsetMs = static_cast<std::int64_t>(seconds * 1000.0f);
      if (offsetMs != g_plugin.m_lyricsOffsetMs) {
        g_plugin.m_lyricsOffsetMs = offsetMs;
        WritePrivateProfileFloatW(seconds, L"LyricsOffsetSeconds", g_plugin.GetConfigIniFile(), L"Lyrics");
        g_plugin.SendSettingsInfoToMilkwaveRemote();
      }
    } catch (...) {
    }
  } else if (wcsncmp(sMessage, L"LYRICS_WIDTH=", 13) == 0) {
    try {
      float v = std::stof(sMessage + 13);
      v = v < 0.05f ? 0.05f : v > 1.0f ? 1.0f
                                       : v;
      if (v != g_plugin.m_lyricsMaxWidth) {
        g_plugin.m_lyricsMaxWidth = v;
        WritePrivateProfileFloatW(v, L"LyricsMaxWidth", g_plugin.GetConfigIniFile(), L"Lyrics");
        g_plugin.SendSettingsInfoToMilkwaveRemote();
      }
    } catch (...) {
    }
  } else if (wcsncmp(sMessage, L"LYRICS_BURN=", 12) == 0) {
    try {
      float v = std::stof(sMessage + 12);
      if (v < 0.0f) v = 0.0f;
      if (v > 60.0f) v = 60.0f;
      if (v != g_plugin.m_lyricsBurnTime) {
        g_plugin.m_lyricsBurnTime = v;
        WritePrivateProfileFloatW(v, L"LyricsBurnTime", g_plugin.GetConfigIniFile(), L"Lyrics");
        g_plugin.SendSettingsInfoToMilkwaveRemote();
      }
    } catch (...) {
    }
  } else if (wcsncmp(sMessage, L"LYRICS_BURNTYPE=", 16) == 0) {
    try {
      int v = std::stoi(sMessage + 16);
      if (v < 0) v = 0;
      if (v > 3) v = 3;
      if (v != g_plugin.m_lyricsBurnType) {
        g_plugin.m_lyricsBurnType = v;
        WritePrivateProfileIntW(v, L"LyricsBurnType", g_plugin.GetConfigIniFile(), L"Lyrics");
        g_plugin.SendSettingsInfoToMilkwaveRemote();
      }
    } catch (...) {
    }
  } else if (wcsncmp(sMessage, L"LYRICS_SHADOW=", 14) == 0) {
    try {
      int v = std::stoi(sMessage + 14);
      if (v < 0) v = 0;
      if (v > 16) v = 16;
      if (v != g_plugin.m_lyricsShadow) {
        g_plugin.m_lyricsShadow = v;
        WritePrivateProfileIntW(v, L"LyricsShadow", g_plugin.GetConfigIniFile(), L"Lyrics");
        g_plugin.InvalidateLyricsWrapCache();
        g_plugin.SendSettingsInfoToMilkwaveRemote();
      }
    } catch (...) {
    }
  } else if (wcsncmp(sMessage, L"LYRICS_OUTLINE=", 15) == 0) {
    try {
      int v = std::stoi(sMessage + 15);
      if (v < 0) v = 0;
      if (v > 5) v = 5;
      if (v != g_plugin.m_lyricsOutlineMode) {
        g_plugin.m_lyricsOutlineMode = v;
        WritePrivateProfileIntW(v, L"LyricsOutline", g_plugin.GetConfigIniFile(), L"Lyrics");
        g_plugin.InvalidateLyricsWrapCache();
        g_plugin.SendSettingsInfoToMilkwaveRemote();
      }
    } catch (...) {
    }
  } else if (wcsncmp(sMessage, L"LYRICS_OUTLINE_AMOUNT=", 22) == 0) {
    try {
      int v = std::stoi(sMessage + 22);
      if (v < 0) v = 0;
      if (v > 16) v = 16;
      if (v != g_plugin.m_lyricsOutlineAmount) {
        g_plugin.m_lyricsOutlineAmount = v;
        WritePrivateProfileIntW(v, L"LyricsOutlineAmount", g_plugin.GetConfigIniFile(), L"Lyrics");
        g_plugin.InvalidateLyricsWrapCache();
        g_plugin.SendSettingsInfoToMilkwaveRemote();
      }
    } catch (...) {
    }
  } else if (wcsncmp(sMessage, L"LYRICS_OUTLINE_COLOR=", 21) == 0) {
    int r = 0, g = 0, b = 0;
    if (swscanf_s(sMessage + 21, L"%d,%d,%d", &r, &g, &b) == 3) {
      r = r < 0 ? 0 : r > 255 ? 255 : r;
      g = g < 0 ? 0 : g > 255 ? 255 : g;
      b = b < 0 ? 0 : b > 255 ? 255 : b;
      if (r != g_plugin.m_lyricsOutlineColorR || g != g_plugin.m_lyricsOutlineColorG ||
          b != g_plugin.m_lyricsOutlineColorB) {
        g_plugin.m_lyricsOutlineColorR = r;
        g_plugin.m_lyricsOutlineColorG = g;
        g_plugin.m_lyricsOutlineColorB = b;
        WritePrivateProfileIntW(r, L"LyricsOutlineColorR", g_plugin.GetConfigIniFile(), L"Lyrics");
        WritePrivateProfileIntW(g, L"LyricsOutlineColorG", g_plugin.GetConfigIniFile(), L"Lyrics");
        WritePrivateProfileIntW(b, L"LyricsOutlineColorB", g_plugin.GetConfigIniFile(), L"Lyrics");
        g_plugin.InvalidateLyricsWrapCache();
        g_plugin.SendSettingsInfoToMilkwaveRemote();
      }
    }
  } else if (wcsncmp(sMessage, L"LYRICS_AUTOSCALE=", 17) == 0) {
    const bool enabled = (sMessage[17] == L'1');
    if (enabled != g_plugin.m_lyricsAutoScale) {
      g_plugin.m_lyricsAutoScale = enabled;
      WritePrivateProfileIntW(enabled, L"LyricsAutoScale", g_plugin.GetConfigIniFile(), L"Lyrics");
      g_plugin.SendSettingsInfoToMilkwaveRemote();
    }
  } else if (wcsncmp(sMessage, L"TEXTBORDER_COLOR=", 17) == 0) {
    // "TEXTBORDER_COLOR=r,g,b" sets the outline color of all messages and notifications
    // (Remote Settings tab: the color panel next to "Textborder").
    int r = 0, g = 0, b = 0;
    if (swscanf_s(sMessage + 17, L"%d,%d,%d", &r, &g, &b) == 3) {
      r = r < 0 ? 0 : r > 255 ? 255 : r;
      g = g < 0 ? 0 : g > 255 ? 255 : g;
      b = b < 0 ? 0 : b > 255 ? 255 : b;
      if (r != g_plugin.m_textBorderColorR || g != g_plugin.m_textBorderColorG ||
          b != g_plugin.m_textBorderColorB) {
        g_plugin.m_textBorderColorR = r;
        g_plugin.m_textBorderColorG = g;
        g_plugin.m_textBorderColorB = b;
        WritePrivateProfileIntW(r, L"TextBorderColorR", g_plugin.GetConfigIniFile(), L"Milkwave");
        WritePrivateProfileIntW(g, L"TextBorderColorG", g_plugin.GetConfigIniFile(), L"Milkwave");
        WritePrivateProfileIntW(b, L"TextBorderColorB", g_plugin.GetConfigIniFile(), L"Milkwave");
        g_plugin.SendSettingsInfoToMilkwaveRemote();
      }
    }
  } else if (wcsncmp(sMessage, L"TEXTBORDER=", 11) == 0) {
    try {
      int v = std::stoi(sMessage + 11);
      if (v < 0) v = 0;
      if (v > 16) v = 16;
      if (v != g_plugin.m_textBorder) {
        g_plugin.m_textBorder = v;
        WritePrivateProfileIntW(v, L"TextBorder", g_plugin.GetConfigIniFile(), L"Milkwave");
        g_plugin.SendSettingsInfoToMilkwaveRemote();
      }
    } catch (...) {
    }
  } else if (wcsncmp(sMessage, L"SHOWTAB", 7) == 0) {
    // "SHOWTAB<Name>=0|1" shows or hides one tab of the Remote (settings.ini
    // [Milkwave] ShowTab*, Remote menu "Show/Hide Tabs"). The new state is echoed
    // back with the SETTINGS message so every connected Remote updates its menu.
    const wchar_t* suffix = sMessage + 7;
    const wchar_t* separator = wcschr(suffix, L'=');
    if (separator != nullptr) {
      const bool visible = separator[1] == L'1';
      const std::wstring name(suffix, separator - suffix);
      struct RemoteTabSetting {
        const wchar_t* name;
        const wchar_t* iniKey;
        bool* value;
      };
      const RemoteTabSetting tabSettings[] = {
          {L"PRESET", L"ShowTabPreset", &g_plugin.m_ShowTabPreset},
          {L"MESSAGE", L"ShowTabMessage", &g_plugin.m_ShowTabMessage},
          {L"INOUT", L"ShowTabInOut", &g_plugin.m_ShowTabInOut},
          {L"SETTINGS", L"ShowTabSettings", &g_plugin.m_ShowTabSettings},
          {L"LYRICS", L"ShowTabLyrics", &g_plugin.m_ShowTabLyrics},
          {L"FONTS", L"ShowTabFonts", &g_plugin.m_ShowTabFonts},
          {L"MIDI", L"ShowTabMidi", &g_plugin.m_ShowTabMidi},
          {L"WAVE", L"ShowTabWave", &g_plugin.m_ShowTabWave},
          {L"SHADER", L"ShowTabShader", &g_plugin.m_ShowTabShader},
      };
      for (const RemoteTabSetting& tabSetting : tabSettings) {
        if (_wcsicmp(name.c_str(), tabSetting.name) != 0) {
          continue;
        }
        if (*tabSetting.value != visible) {
          *tabSetting.value = visible;
          std::wstring iniKey(tabSetting.iniKey);
          WritePrivateProfileIntW(visible, iniKey.data(), g_plugin.GetConfigIniFile(), L"Milkwave");
          g_plugin.SendSettingsInfoToMilkwaveRemote();
        }
        break;
      }
    }
  } else if (wcsncmp(sMessage, L"SPOUT_RESOLUTION=", 17) == 0) {
    std::wstring message(sMessage + 17);
    size_t pos = message.find(L'x');
    if (pos != std::wstring::npos) {
      std::wstring width = message.substr(0, pos);
      std::wstring height = message.substr(pos + 1);
      nSpoutFixedWidth = std::stoi(width);
      nSpoutFixedHeight = std::stoi(height);
      SetSpoutFixedSize(false, true);
    }
  } else if (wcsncmp(sMessage, L"CAPTURE", 7) == 0) {
    OutputDebugStringW(L"[CAPTURE] Message received\n");
    milkwave->LogInfo(L"CAPTURE message received, calling CaptureScreenshot()");
    CaptureScreenshot();
    OutputDebugStringW(L"[CAPTURE] CaptureScreenshot() returned\n");
  } else if (wcsncmp(sMessage, L"PRECOMPILE_CACHE", 16) == 0) {
    milkwave->LogInfo(L"PRECOMPILE_CACHE message received");
    extern void StartSetupThread(bool manualTrigger);
    StartSetupThread(true);
    // ─── Commands that mirror Visualizer shortcuts not sent as plain keystrokes ───
  } else if (wcsncmp(sMessage, L"STRETCH_MONITORS", 16) == 0) {
    ToggleStretch(GetPluginWindow());  // Alt+S
  } else if (wcsncmp(sMessage, L"DESKTOP_MODE_MONITORS=", 22) == 0) {
    // Area covered by Desktop Mode: "all" (whole virtual desktop), "primary" or the GDI device
    // name of a specific monitor (e.g. "\\.\DISPLAY2"). Same path as Shift+F9 in the visualizer.
    std::wstring monitorDevice;
    const int monitorMode = ParseDesktopModeMonitor(sMessage + 22, &monitorDevice);
    ApplyDesktopModeMonitor(GetPluginWindow(), monitorMode, monitorDevice);
  } else if (wcsncmp(sMessage, L"DESKTOP_MODE_MONITORS_CYCLE", 27) == 0) {
    CycleDesktopModeMonitor(GetPluginWindow());  // Shift+F9
  } else if (wcsncmp(sMessage, L"WINDOW_RESET", 12) == 0) {
    ResetWindow(GetPluginWindow());  // Ctrl+F2
  } else if (wcsncmp(sMessage, L"WINDOW_FIXED_SIZE", 17) == 0) {
    SetWindowFixedDimensions(GetPluginWindow());  // Shift+Ctrl+F2
  } else if (wcsncmp(sMessage, L"OPACITY_UP", 10) == 0) {
    ChangeWindowOpacityByStep(true);  // Shift+Mousewheel Up
  } else if (wcsncmp(sMessage, L"OPACITY_DOWN", 12) == 0) {
    ChangeWindowOpacityByStep(false);  // Shift+Mousewheel Down
  } else if (wcsncmp(sMessage, L"SHOW_FPS_SETTING", 16) == 0) {
    wchar_t buf[64];
    if (m_max_fps_fs == 0)
      lstrcpyW(buf, L"Unlimited fps");
    else
      swprintf_s(buf, 64, L"%d fps", m_max_fps_fs);
    g_plugin.AddNotification(buf);  // Ctrl+F3
  } else if (wcsncmp(sMessage, L"BLACKMODE", 9) == 0) {
    m_blackmode = !m_blackmode;  // Ctrl+F12
    AddNotification(m_blackmode ? L"Black Mode enabled" : L"Black Mode disabled");
  } else if (wcsncmp(sMessage, L"QUALITY_DOUBLE", 14) == 0) {
    SetRenderQuality(m_fRenderQuality * 2.0f);  // Ctrl+Q
  } else if (wcsncmp(sMessage, L"QUALITY_HALF", 12) == 0) {
    SetRenderQuality(m_fRenderQuality * 0.5f);  // Shift+Ctrl+Q
  } else if (wcsncmp(sMessage, L"HUE_SHIFT_UP", 12) == 0) {
    m_ColShiftHue += 0.02f;  // Ctrl+H
    if (m_ColShiftHue >= 1.0f) m_ColShiftHue = -1.0f;
    SendSettingsInfoToMilkwaveRemote();
  } else if (wcsncmp(sMessage, L"HUE_SHIFT_DOWN", 14) == 0) {
    m_ColShiftHue -= 0.02f;  // Shift+Ctrl+H
    if (m_ColShiftHue <= -1.0f) m_ColShiftHue = 1.0f;
    SendSettingsInfoToMilkwaveRemote();
  } else if (wcsncmp(sMessage, L"MOUSE_INTERACTION", 17) == 0) {
    m_bEnableMouseInteraction = !m_bEnableMouseInteraction;  // Ctrl+M
    AddNotification(m_bEnableMouseInteraction ? L"Mouse interaction enabled" : L"Mouse interaction disabled");
  } else if (wcsncmp(sMessage, L"AUDIO_DEVICE_DEFAULT", 20) == 0) {
    SetDefaultAudioDevice();  // Ctrl+D
  } else if (wcsncmp(sMessage, L"AUDIO_DEVICE_INFO", 17) == 0) {
    ShowAudioDeviceName();  // Shift+Ctrl+D
  } else if (wcsncmp(sMessage, L"SPRITE_KILL_MODE", 16) == 0) {
    m_nNumericInputMode = NUMERIC_INPUT_MODE_SPRITE_KILL;  // Shift+K
    SendMessageToMilkwaveRemote(L"STATUS=Sprite Mode set");
    PostMessageToMilkwaveRemote(WM_USER_SPRITE_MODE);
    m_nNumericInputNum = 0;
    m_nNumericInputDigits = 0;
  } else if (wcsncmp(sMessage, L"CLEAR_OLDEST_SPRITE", 19) == 0) {
    // Shift+Delete: remove the sprite that was started first
    m_nNumericInputNum = 0;
    m_nNumericInputDigits = 0;
    int oldest = -1;
    int oldestFrame = 0;
    for (int x = 0; x < NUM_TEX; x++) {
      if (m_texmgr.m_tex[x].pSurface) {
        if (oldest == -1 || m_texmgr.m_tex[x].nStartFrame < oldestFrame) {
          oldest = x;
          oldestFrame = m_texmgr.m_tex[x].nStartFrame;
        }
      }
    }
    if (oldest != -1)
      m_texmgr.KillTex(oldest);
  } else if (wcsncmp(sMessage, L"CLEAR_ALL_SPRITES_MESSAGES", 26) == 0) {
    // Shift+Ctrl+Delete: remove every sprite
    m_nNumericInputNum = 0;
    m_nNumericInputDigits = 0;
    for (int x = 0; x < NUM_TEX; x++)
      m_texmgr.KillTex(x);
  } else if (wcsncmp(sMessage, L"SEND=", 5) == 0) {
    // Keystroke sent via pipe
    std::wstring val(sMessage + 5);
    HWND hWnd = GetPluginWindow();
    if (hWnd && !val.empty()) {
      if (val.length() >= 2 && val[0] == L'0' && (val[1] == L'x' || val[1] == L'X')) {
        // Hex keycode (e.g. "0x73" for F4)
        int vkCode = (int)wcstol(val.c_str(), nullptr, 16);
        if (vkCode > 0) {
          PostMessageW(hWnd, WM_KEYDOWN, (WPARAM)vkCode, 0);
          // For character keys, also post WM_CHAR since HandleRegularKey
          // processes WM_CHAR, not WM_KEYDOWN. PostMessage bypasses
          // TranslateMessage which normally generates WM_CHAR.
          if ((vkCode >= 0x30 && vkCode <= 0x39) ||  // 0-9
              (vkCode >= 0x41 && vkCode <= 0x5A) ||  // A-Z
              vkCode == 0x20)                        // Space
            PostMessageW(hWnd, WM_CHAR, (WPARAM)vkCode, 0);
          PostMessageW(hWnd, WM_KEYUP, (WPARAM)vkCode, 0);
        }
      } else {
        // Send as WM_CHAR sequence (e.g. "00" for sprite trigger, "~" for tilde)
        for (wchar_t ch : val)
          PostMessageW(hWnd, WM_CHAR, (WPARAM)ch, 0);
      }
    }
  }
}
