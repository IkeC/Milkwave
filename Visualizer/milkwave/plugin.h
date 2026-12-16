/*
  LICENSE
  -------
Copyright 2005-2013 Nullsoft, Inc.
All rights reserved.

Redistribution and use in source and binary forms, with or without modification,
are permitted provided that the following conditions are met:

  * Redistributions of source code must retain the above copyright notice,
    this list of conditions and the following disclaimer.

  * Redistributions in binary form must reproduce the above copyright notice,
    this list of conditions and the following disclaimer in the documentation
    and/or other materials provided with the distribution.

  * Neither the name of Nullsoft nor the names of its contributors may be used to
    endorse or promote products derived from this software without specific prior written permission.

THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND ANY EXPRESS OR
IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND
FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT OWNER OR
CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL
DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER
IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT
OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
*/

#ifndef __NULLSOFT_DX9_EXAMPLE_PLUGIN_H__
#define __NULLSOFT_DX9_EXAMPLE_PLUGIN_H__ 1

// =========================================================
// SPOUT
#include "..\spoutDX9\SpoutDX9.h"  // SpoutDX9 support class
#include <io.h>                    // for file existence check
// =========================================================

#include "pluginshell.h"
#include "md_defines.h"
#include "menu.h"
#include "support.h"
#include "texmgr.h"
#include "state.h"
#include "VideoCapture.h"
#include "hdr.h"
#include "discord_presence.h"
#include <vector>
#include <array>
#include <cmath>
#include "../ns-eel2-shim/ns-eel.h"
#include "milkwave.h"

// #include <core/sdk/IPlaybackService.h>

// 8-bit layered-window alpha for a 0..1 window opacity. The percentage is perceptual
// (alpha = round(255 * opacity^1.25)), so 1% maps to alpha byte 1, 2% to 2, 100% to 255.
inline BYTE WindowOpacityToAlphaByte(float opacity) {
  if (!(opacity > 0.0f))
    return 0;
  if (opacity >= 1.0f)
    return 255;
  return static_cast<BYTE>(std::lround(std::pow(opacity, 1.25f) * 255.0f));
}

// The same value as a 0..1 factor, for fading rendered content (HDR presenter).
inline float WindowOpacityToAlpha(float opacity) {
  return WindowOpacityToAlphaByte(opacity) / 255.0f;
}

extern "C" int (*warand)(void);

typedef enum { TEX_DISK,
               TEX_VS,
               TEX_FFT,
               TEX_WAVE,
               TEX_BLUR0,
               TEX_BLUR1,
               TEX_BLUR2,
               TEX_BLUR3,
               TEX_BLUR4,
               TEX_BLUR5,
               TEX_BLUR6,
               TEX_BLUR_LAST } tex_code;
typedef enum { UI_REGULAR,
               UI_MENU,
               UI_LOAD,
               UI_LOAD_DEL,
               UI_LOAD_RENAME,
               UI_SAVEAS,
               UI_SAVE_OVERWRITE,
               UI_EDIT_MENU_STRING,
               UI_CHANGEDIR,
               UI_IMPORT_WAVE,
               UI_EXPORT_WAVE,
               UI_IMPORT_SHAPE,
               UI_EXPORT_SHAPE,
               UI_UPGRADE_PIXEL_SHADER,
               UI_MASHUP } ui_mode;
typedef struct {
  float rad;
  float ang;
  float a;
  float c;
} td_vertinfo;  // blending: mix = max(0,min(1,a*t + c));
typedef char* CHARPTR;
LRESULT CALLBACK WndProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam);

#define MY_FFT_SAMPLES 512             // for old [pre-vms] milkdrop sound analysis
#define MAX_FFT_SHADER_INPUT 8192      // maximum input samples for shader FFT (circular buffer limit)
#define MAX_FFT_SHADER_BINS 4096       // maximum output frequency bins for shader FFT texture
#define DEFAULT_FFT_SHADER_INPUT 2048  // default input samples (~46ms window at 44100 Hz, ~2.8 frames at 60fps)
#define MIN_FFT_SHADER_INPUT 256       // minimum input samples (~6ms window at 44100 Hz; below this the 0-250 Hz range has too few bins)
typedef struct {
  float imm[3];       // bass, mids, treble (absolute)
  float imm_rel[3];   // bass, mids, treble (relative to song; 1=avg, 0.9~below, 1.1~above)
  float avg[3];       // bass, mids, treble (absolute)
  float avg_rel[3];   // bass, mids, treble (relative to song; 1=avg, 0.9~below, 1.1~above)
  float long_avg[3];  // bass, mids, treble (absolute)
  float fWave[2][576];
  float fSpecLeft[MY_FFT_SAMPLES];
  float fSpecRight[MY_FFT_SAMPLES];
  std::array<std::vector<float>, 3> recent;
  float smooth[3];
  float smooth_rel[3];
} td_mysounddata;

typedef struct {
  int bActive;
  int bFilterBadChars;  // if true, it will filter out any characters that don't belong in a filename, plus the & symbol (because it doesn't display properly with DrawText)
  int bDisplayAsCode;   // if true, semicolons will be followed by a newline, for display
  int nMaxLen;          // can't be more than 511
  int nCursorPos;
  int nSelAnchorPos;  // -1 if no selection made
  int bOvertypeMode;
  wchar_t szText[48000];
  wchar_t szPrompt[512];
  wchar_t szToolTip[512];
  char szClipboard[48000];
  wchar_t szClipboardW[48000];
} td_waitstr;

typedef struct {
  int bBold;
  int bItal;
  wchar_t szFace[128];
  int nColorR;  // 0..255
  int nColorG;  // 0..255
  int nColorB;  // 0..255
} td_custom_msg_font;

enum {
  MD2_PS_NONE = 0,
  MD2_PS_2_0 = 2,
  MD2_PS_2_X = 3,
  MD2_PS_3_0 = 4,
  MD2_PS_4_0 = 5,  // not supported by milkdrop
};

// Area covered by Desktop Mode ([Milkwave] DesktopModeMonitors / DESKTOP_MODE_MONITORS=...)
enum {
  DESKTOP_MODE_MONITOR_ALL = 0,       // the whole virtual desktop (default)
  DESKTOP_MODE_MONITOR_PRIMARY = 1,   // the primary monitor only
  DESKTOP_MODE_MONITOR_SPECIFIC = 2,  // the monitor named by m_DesktopModeMonitorDevice
};

typedef struct {
  int nFont;
  float fSize;  // 0..100
  float x;
  float y;
  float randx;
  float randy;
  float growth;
  float fTime;  // total time to display the message, in seconds
  float fFade;  // % (0..1) of the time that is spent fading in
  float fFadeOut;
  float fBurnTime;

  // overrides
  int bOverrideBold;
  int bOverrideItal;
  int bOverrideFace;
  int bOverrideColorR;
  int bOverrideColorG;
  int bOverrideColorB;
  int nColorR;  // 0..255
  int nColorG;  // 0..255
  int nColorB;  // 0..255
  int nRandR;
  int nRandG;
  int nRandB;
  int bBold;
  int bItal;
  wchar_t szFace[128];

  wchar_t szText[256];
} td_custom_msg;

typedef struct td_supertext {
  float fStartTime = -1.0f;  // off state
  int bRedrawSuperText;      // true if it needs redraw
  int bIsSongTitle;          // false for custom message, true for song title
  // char	szText[256];
  wchar_t szTextW[512];
  wchar_t nFontFace[128];
  int bBold;
  int bItal;
  float fMoveTime = -1;
  float fStartX = -100;
  float fStartY = -100;
  float fX;
  float fY;
  float fFontSize;    // [0..100] for custom messages, [0..4] for song titles
  float fGrowth;      // applies to custom messages only
  int nFontSizeUsed;  // height IN PIXELS
  float fDuration;
  float fFadeInTime;   // applies to custom messages only; song title fade times are handled specially
  float fFadeOutTime;  // applies to custom messages only; song title fade times are handled specially
  int nColorR;
  int nColorG;
  int nColorB;
  int nEaseMode = 2;         // 0 = linear, 1 = ease-in, 2 = ease-out (default)
  float fEaseFactor = 2.0f;  // 1.0f = linear, 2.0f = ease-in/out, 3.0f = more pronounced ease-in/out
  float fShadowOffset = 2.0f;
  float fBurnTime;         // seconds
  float fBoxAlpha = 0.0f;  // 0 = transparent, 255 = opaque
  float fBoxColR = 0.0f;
  float fBoxColG = 0.0f;
  float fBoxColB = 0.0f;
  float fBoxLeft = 1.0f;
  float fBoxRight = 1.0f;
  float fBoxTop = 1.0f;
  float fBoxBottom = 1.0f;
} td_supertext;

typedef struct {
  wchar_t texname[256];  // ~filename, but without path or extension!
  LPDIRECT3DBASETEXTURE9 texptr;
  int w, h, d;
  // D3DXHANDLE         texsize_param;
  bool bEvictable;
  int nAge;          // only valid if bEvictable is true
  int nSizeInBytes;  // only valid if bEvictable is true
} TexInfo;

typedef struct {
  std::wstring texname;  // just for ref
  D3DXHANDLE texsize_param;
  int w, h;
} TexSizeParamInfo;

typedef struct {
  LPDIRECT3DBASETEXTURE9 texptr;
  bool bBilinear;
  bool bWrap;
} SamplerInfo;

typedef struct {
  std::wstring msg;
  bool bBold;  // true == red bkg; false == black bkg
  float birthTime;
  float expireTime;
  int category;
  bool bSentToRemote;
} ErrorMsg;

typedef std::vector<ErrorMsg> ErrorMsgList;

class CShaderParams {
 public:
  // float4 handles:
  D3DXHANDLE rand_frame;
  D3DXHANDLE rand_preset;
  D3DXHANDLE luma_params;
  D3DXHANDLE const_handles[24];
  D3DXHANDLE q_const_handles[(NUM_Q_VAR + 3) / 4];
  D3DXHANDLE rot_mat[24];

  typedef std::vector<TexSizeParamInfo> TexSizeParamInfoList;
  TexSizeParamInfoList texsize_params;

  // sampler stages for various PS texture bindings:
  // int texbind_vs;
  // int texbind_disk[32];
  // int texbind_voronoi;
  //...
  SamplerInfo m_texture_bindings[16];  // an entry for each sampler slot.  These are ALIASES - DO NOT DELETE.
  tex_code m_texcode[16];              // if ==TEX_VS, forget the pointer - texture bound @ that stage is the double-buffered VS.

  void Clear();
  void CacheParams(LPD3DXCONSTANTTABLE pCT, bool bHardErrors);
  void OnTextureEvict(LPDIRECT3DBASETEXTURE9 texptr);
  CShaderParams();
  ~CShaderParams();
};

typedef std::vector<CShaderParams*> CShaderParamsList;

class VShaderInfo {
 public:
  IDirect3DVertexShader9* ptr;
  LPD3DXCONSTANTTABLE CT;
  CShaderParams params;
  VShaderInfo() {
    ptr = NULL;
    CT = NULL;
    params.Clear();
  }
  ~VShaderInfo() { Clear(); }
  void Clear();
};

class PShaderInfo {
 public:
  IDirect3DPixelShader9* ptr;
  LPD3DXCONSTANTTABLE CT;
  CShaderParams params;
  PShaderInfo() {
    ptr = NULL;
    CT = NULL;
    params.Clear();
  }
  ~PShaderInfo() { Clear(); }
  void Clear();
};

typedef struct {
  VShaderInfo vs;
  PShaderInfo ps;
} ShaderPairInfo;

typedef struct {
  PShaderInfo warp;
  PShaderInfo comp;
} PShaderSet;

typedef struct {
  VShaderInfo warp;
  VShaderInfo comp;
} VShaderSet;

typedef struct {
  std::wstring szFilename;  // without path
  float fRatingThis;
  float fRatingCum;
} PresetInfo;
typedef std::vector<PresetInfo> PresetList;

class CPlugin : public CPluginShell {
 public:
  Milkwave* milkwave;
  void SetInputMixOpacity(float opacity);
  void SetInputMixOnTop(bool onTop);
  //====[ 1. members added to create this specific example plugin: ]================================================

  // =========================================================
  // SPOUT variables
  spoutDX9 spoutsender;  // A spout DX9 sender object

  char WinampSenderName[256];  // The sender name
  bool bInitialized;           // did it work ?
  bool OpenSender(unsigned int width, unsigned int height);
  void OpenMilkwaveRemote();
  void SetHdrActive(bool active, bool notify = true);
  void SetDiscordPresenceEnabled(bool active, bool notify = true);
  void ToggleDiscordPresence(bool notify = true);
  // HDR start throttling: a failed start is retried a few times (the D3D9 device is often
  // reset right after the window opens) before the Visualizer falls back to SDR.
  bool CanAttemptHdr();
  void OnHdrStarted();
  void HandleHdrFailure(const std::wstring& reason);
  void SaveHdrSettings();
  void SetAudioDeviceDisplayName(const wchar_t* displayName, bool isRenderDevice);
  void SetAMDFlag();

  void SaveShaderBytecodeToFile(ID3DXBuffer* pShaderByteCode, uint32_t checksum, char* prefix);
  ID3DXBuffer* LoadShaderBytecodeFromFile(uint32_t checksum, char* prefix);

  uint32_t crc32(const char* data, size_t length);

  bool CheckDX9DLL();
  void ShowDirectXMissingMessage();

  bool bSpoutChanged;  // set to write config on exit
  bool m_bHdrEnabled = false;
  // settings.ini said "bHdrEnabled=detect": HDR output follows the display's own HDR mode
  // instead of a fixed choice, so the value is re-detected on every launch and saved back
  // as "detect" until the user toggles HDR explicitly.
  bool m_bHdrDetect = false;
  bool m_bHdrDetectLogged = false;  // the detection result is logged on the first frame
  int m_nHdrRetryCount = 0;
  double m_fHdrNextAttemptTime = 0.0;
  HdrPresenter m_hdr;
  DiscordPresence m_discordPresence;

  bool bEnablePresetStartup;
  bool bAutoLockPresetWhenNoMusic;
  // bool StartupPresetLoaded = false;
  unsigned int g_Width;
  unsigned int g_Height;
  HWND g_hwnd;
  HDC g_hdc;
  wchar_t m_szSavedSongTitle[512];  // for saving song tile with Spout on or off
  // =========================================================

  /// CONFIG PANEL SETTINGS THAT WE'VE ADDED (TAB #2)
  bool m_bFirstRun;
  float m_fBlendTimeAuto;           // blend time when preset auto-switches
  float m_fBlendTimeUser;           // blend time when user loads a new preset
  float m_fTimeBetweenPresets;      // <- this is in addition to m_fBlendTimeAuto
  float m_fTimeBetweenPresetsRand;  // <- this is in addition to m_fTimeBetweenPresets
  bool m_bSequentialPresetOrder;
  bool m_bHardCutsDisabled;
  float m_fHardCutLoudnessThresh;
  float m_fHardCutHalflife;
  float m_fHardCutThresh;
  // int			m_nWidth;
  // int			m_nHeight;
  // int			m_nDispBits;
  int m_nCanvasStretch;  // 0=Auto, 100=None, 125 = 1.25X, 133, 150, 167, 200, 300, 400 (4X).
  int m_nTexSizeX;       // -1 = exact match to screen; -2 = nearest power of 2.
  int m_nTexSizeY;
  float m_fAspectX;
  float m_fAspectY;
  float m_fInvAspectX;
  float m_fInvAspectY;
  int m_nTexBitsPerCh;
  int m_nGridX;
  int m_nGridY;
  int m_nMixType = -1;  // -1 = Random, 0-20 = fixed transition type

  // bool		m_bShowPressF1ForHelp;
  // char		m_szMonitorName[256];
  bool m_bShowMenuToolTips;
  int m_n16BitGamma;
  bool m_bAutoGamma;
  // int		m_nFpsLimit;
  // int			m_cLeftEye3DColor[3];
  // int			m_cRightEye3DColor[3];
  bool m_bEnableRating;
  // bool        m_bInstaScan;
  bool m_bSongTitleAnims;
  float m_fSongTitleAnimDuration;
  float m_fTimeBetweenRandomSongTitles;
  float m_fTimeBetweenRandomCustomMsgs;
  int m_nSongTitlesSpawned;
  int m_nCustMsgsSpawned;
  bool m_bEnablePresetStartup;
  bool m_bEnableAudioCapture = true;
  bool m_bEnablePresetStartupSavingOnClose = true;
  bool m_bAutoLockPresetWhenNoMusic;
  bool m_bScreenDependentRenderMode;
  int m_nBassStart = 0;
  int m_nBassEnd = 250;
  int m_nMidStart = 250;
  int m_nMidEnd = 4000;
  int m_nTrebStart = 4000;
  int m_nTrebEnd = 20000;
  float m_MessageDefaultBurnTime = 0.1f;
  float m_MessageDefaultFadeinTime = 0.2f;
  float m_MessageDefaultFadeoutTime = 0.0f;

  bool m_WindowBorderless = false;
  bool m_WindowDesktopMode = false;  // persisted state: Desktop Mode is restored on the next start
  bool m_bDiscordPresence = true;    // Discord Rich Presence is on by default (Ctrl+Alt+Q toggles it)
  float m_WindowWatermarkModeOpacity = 0.3f;
  float m_WindowDesktopModeOpacity = 1.0f;
  int m_WindowX = 0;
  int m_WindowY = 0;
  int m_WindowWidth = 0;
  int m_WindowHeight = 0;
  int m_WindowFixedWidth = 960;
  int m_WindowFixedHeight = 540;

  // Desktop Mode (window re-parented behind the desktop icons)
  bool m_bDesktopMode = false;
  // Which area Desktop Mode covers ([Milkwave] DesktopModeMonitors): all monitors (virtual
  // desktop), the primary monitor only, or a specific monitor.
  int m_DesktopModeMonitor = DESKTOP_MODE_MONITOR_ALL;
  // GDI device name of the specific monitor (e.g. "\\.\DISPLAY2"), empty otherwise.
  std::wstring m_DesktopModeMonitorDevice;
  RECT m_desktop_lastRect = {0};
  LONG_PTR m_desktop_lastStyle = 0;
  LONG_PTR m_desktop_lastStyleEx = 0;

  // Preset mouse interaction controls
  bool m_bEnableMouseInteraction = true;
  float m_mouseX = 0.5;
  float m_mouseY = 0.5;
  float m_lastMouseX;
  float m_lastMouseY;
  bool m_mouseDown;
  int m_mouseClicked;

  // System time and date, read once per rendered frame (see MyRenderFn).
  // Presets get them as the per-frame variables year, month, day, weekday, hour,
  // minute, second, milliseconds and totalseconds, and as the shader variables
  // sysTime and sysDate.
  int m_sysYear = 0, m_sysMonth = 0, m_sysDay = 0, m_sysWeekday = 0;
  int m_sysHour = 0, m_sysMinute = 0, m_sysSecond = 0, m_sysMilliseconds = 0;
  float m_sysTotalSeconds = 0.0f;

  float fOpacity = 1.0f;  // 0.0f = 100% transparent, 1.0f = 100% opaque
  bool m_RemotePresetLink = false;
  float m_MediaKeyNotifyTime = 1.0f;
  bool m_bAlwaysOnTop = false;

  bool m_SongInfoPollingEnabled = true;
  int m_SongInfoDisplayCorner = 3;

  bool m_ChangePresetWithSong = true;
  float m_SongInfoDisplaySeconds = 5.0f;
  bool m_bShowSongInfo = false;  // "Always" song display mode (persisted)
  bool m_DisplayCover = true;
  bool m_DisplayCoverAlways = false;
  bool m_bCoverSpriteNeedsRestore = false;
  // Album cover: 0-2 = lower-right thumbnails, 3 = fullscreen move, 4 = fullscreen fit, 5-6 = DVD Video.
  // Exposed to sprite code as "cover_style" so [img00] in sprites.ini can choose the behaviour.
  int m_CoverStyle = 1;
  // Cover opacity in percent (1..100), exposed to sprite code as "cover_opacity".
  int m_CoverOpacity = 90;
  // Border drawn around the album cover: width in pixels (0 = off, 2 px by default) and color.
  int m_CoverBorder = 2;
  int m_CoverBorderColorR = 0;
  int m_CoverBorderColorG = 0;
  int m_CoverBorderColorB = 0;
  // Show the preset info for PresetInfoOnChangeSeconds seconds on every preset
  // change while it is not shown permanently (F4). Toggle with Ctrl+F4.
  bool m_bPresetInfoOnChange = true;
  float m_PresetInfoOnChangeSeconds = 6.5f;
  // Settings-tab "Invert": invert the preset output (composite) while leaving the
  // text overlays (song titles, messages, lyrics) un-inverted.
  bool m_InvertPresetOutput = false;
  bool m_HideNotificationsWhenRemoteActive = false;

  // Remote tab visibility (settings.ini [Milkwave] ShowTab* keys; forwarded to
  // the Remote via SETTINGS so it can hide/show its tabs). All on by default
  // except the Shader tab.
  bool m_ShowTabPreset = true;
  bool m_ShowTabMessage = true;
  bool m_ShowTabInOut = true;
  bool m_ShowTabSettings = true;
  bool m_ShowTabLyrics = true;
  bool m_ShowTabFonts = true;
  bool m_ShowTabMidi = true;
  bool m_ShowTabWave = true;
  bool m_ShowTabShader = false;

  // Network (TCP server)
  bool m_TcpEnabled = false;
  int m_TcpPort = 9270;
  wchar_t m_szTcpPIN[128] = {};      // Clear-text PIN (takes precedence over PinHash if set)
  wchar_t m_szTcpPinHash[128] = {};  // SHA256 hash of PIN (future use)

  int m_MinPSVersionConfig = 2;
  int m_MaxPSVersionConfig = 4;
  bool m_ShowUpArrowInDescriptionIfPSMinVersionForced = true;
  bool m_IsAMD = false;

  // bool		m_bAlways3D;
  // float       m_fStereoSep;
  // bool		m_bAlwaysOnTop;
  // bool		m_bFixSlowText;
  // bool		m_bWarningsDisabled;		// messageboxes
  bool m_bWarningsDisabled2;  // warnings/errors in upper-right corner (m_szUserMessage)
  // bool        m_bAnisotropicFiltering;
  bool m_bPresetLockOnAtStartup;
  bool m_bPreventScollLockHandling;
  int m_nMaxPSVersion_ConfigPanel;  // -1 = auto, 0 = disable shaders, 2 = ps_2_0, 3 = ps_3_0
  int m_nMaxPSVersion_DX9;          // 0 = no shader support, 2 = ps_2_0, 3 = ps_3_0
  int m_nMaxPSVersion;              // this one will be the ~min of the other two.  0/2/3.
  int m_nMaxImages;
  int m_nMaxBytes;

  HFONT m_gdi_title_font_doublesize;
  LPD3DXFONT m_d3dx_title_font_doublesize;

  // PIXEL SHADERS
  DWORD m_dwShaderFlags;  // Shader compilation/linking flags
  // ID3DXFragmentLinker*    m_pFragmentLinker;     // Fragment linker interface
  // LPD3DXBUFFER            m_pCompiledFragments;  // Buffer containing compiled fragments
  LPD3DXBUFFER m_pShaderCompileErrors;
  VShaderSet m_fallbackShaders_vs;  // *these are the only vertex shaders used for the whole app.*
  PShaderSet m_fallbackShaders_ps;  // these are just used when the preset's pixel shaders fail to compile.
  PShaderSet m_shaders;             // includes shader pointers and constant tables for warp & comp shaders, for cur. preset
  PShaderSet m_OldShaders;          // includes shader pointers and constant tables for warp & comp shaders, for prev. preset
  PShaderSet m_NewShaders;          // includes shader pointers and constant tables for warp & comp shaders, for coming preset
  ShaderPairInfo m_BlurShaders[2];
  bool m_bWarpShaderLock;
  bool m_bCompShaderLock;
  // bool LoadShaderFromFile( char* szFile, char* szFn, char* szProfile,
  //                          LPD3DXCONSTANTTABLE* ppConstTable, void** ppShader );
#define SHADER_WARP 0
#define SHADER_COMP 1
#define SHADER_BLUR 2
#define SHADER_OTHER 3
  bool LoadShaderFromMemory(const char* szShaderText, char* szFn, char* szProfile,
                            LPD3DXCONSTANTTABLE* ppConstTable, void** ppShader, int shaderType, bool bHardErrors,
                            bool compileOnly, bool skipIfCached = false);
  bool RecompileVShader(const char* szShadersText, VShaderInfo* si, int shaderType, bool bHardErrors, bool bCompileOnly);
  bool RecompilePShader(const char* szShadersText, PShaderInfo* si, int shaderType, bool bHardErrors, int PSVersion,
                        bool bCompileOnly, bool bSkipIfCached = false);
  HRESULT CompileShaderWithCrashRetry(const char* text, int len, const char* fn, const char* profile,
                                      LPD3DXBUFFER* code, LPD3DXBUFFER* errors, LPD3DXCONSTANTTABLE* table,
                                      DWORD* crashCode);
  // Shader text that already failed to compile, keyed by crc32 and profile (session scope).
  // D3DXCompileShader cannot be interrupted and a heavy preset can keep it busy for minutes
  // before it gives up, so the render thread must never retry text that already failed.
  std::mutex m_badShaderMutex;
  std::vector<std::pair<uint32_t, std::string>> m_badShaders;
  bool IsShaderKnownBad(uint32_t checksum, const char* profile);
  void RememberBadShader(uint32_t checksum, const char* profile);
  // Notifications coming from a background shader compile; the render thread drains them so
  // m_errors is only modified from one thread.
  std::mutex m_shaderNotifyMutex;
  std::vector<std::pair<std::wstring, float>> m_pendingShaderNotifications;
  void QueueShaderNotification(const wchar_t* msg, float duration);
  void FlushShaderNotifications();
  bool EvictSomeTexture();
  typedef std::vector<TexInfo> TexInfoList;
  TexInfoList m_textures;
  bool m_bNeedRescanTexturesDir;
  // vertex declarations:
  IDirect3DVertexDeclaration9* m_pSpriteVertDecl;
  IDirect3DVertexDeclaration9* m_pWfVertDecl;
  IDirect3DVertexDeclaration9* m_pMyVertDecl;

  D3DXVECTOR4 m_rand_frame;  // 4 random floats (0..1); randomized once per frame; fed to pixel shaders.

  // RUNTIME SETTINGS THAT WE'VE ADDED
  float m_prev_time;
  bool m_bTexSizeWasAutoPow2;
  bool m_bTexSizeWasAutoExact;
  bool m_bPresetLockedByUser;
  bool m_bPresetLockedByCode;
  bool m_ShaderCaching = true;
  bool m_ShaderPrecompileOnStartup = true;
  int m_LogLevel = 1;  // 0 = Off, 1 = Error, 2 = Info
  bool m_ShowLockSymbol = true;
  float m_fAnimTime;
  float m_fStartTime;
  float m_fPresetStartTime;
  // Baseline for the N-key monitor's elapsed time. Unlike m_fPresetStartTime it is
  // not re-armed by the lock/menu freeze, so the display keeps counting there.
  float m_fPresetDisplayStartTime;
  float m_fNextPresetTime;
  float m_fSnapPoint;
  CState* m_pState;     // points to current CState
  CState* m_pOldState;  // points to previous CState
  CState* m_pNewState;  // points to the coming CState - we're not yet blending to it b/c we're still compiling the shaders for it!
  int m_nLoadingPreset;
  wchar_t m_szLoadingPreset[MAX_PATH];
  float m_fLoadingPresetBlendTime;
  HANDLE m_hPresetCompileThread = NULL;
  volatile LONG m_nPresetCompileStatus = 0;  // 0=idle, 1=running, 2=done
  volatile LONG m_nPresetCompileCancel = 0;  // 1 = the user aborted the pending preset load (ESC)
  ULONGLONG m_nPresetCompileStartTick = 0;
  bool m_bPresetCompileNotificationShown = false;
  std::wstring m_sPresetCompilePath;
  int m_nPresetsLoadedTotal;              // important for texture eviction age-tracking...
  CState m_state_DO_NOT_USE[4];           // do not use; use pState, pOldState, pNewState, pMilk2OldState instead.
  CState* m_pMilk2OldState;               // 4th CState for .milk2 preset 1 (blend-from state)
  PShaderSet m_Milk2OldShaders;           // preset 1's shaders during .milk2 load
  bool m_bLoadingMilk2 = false;           // true when loading a .milk2 double-preset
  int m_nMilk2MixType = -1;               // blend pattern from .milk2 metadata (-1 = random)
  float m_fMilk2BlendDirection = 0.0f;    // blend direction from .milk2 metadata (0 = random; other values tune angle)
  bool m_bMilk2VerticalWipe = false;      // true = "horizontal" pattern (horizontal split => vertical wipe axis)
  bool m_bMilk2LinesVertical = false;     // true when the .milk2 pattern name is linesvertical
  bool m_bMilk2CornerWipe = false;        // true when the .milk2 pattern name is corner
  bool m_bMilk2PermanentBlend = false;    // true = blend never completes (both presets render forever)
  float m_fMilk2BlendProgress = 0.5f;     // fixed blend position from .milk2 header (0..1)
  float m_fMilk2FrozenProgress = 0.5f;    // derived blend position used while the .milk2 blend is pinned
  float m_fMilk2Random1 = 0.0f;           // .milk2 random_1 metadata
  float m_fMilk2Random2 = 0.0f;           // .milk2 random_2 metadata
  float m_fMilk2Random3 = 0.0f;           // .milk2 random_3 metadata
  float m_fMilk2Random4 = 0.0f;           // .milk2 random_4 metadata
  float m_fMilk2Random5 = 0.0f;           // .milk2 random_5 metadata
  bool m_bMilk2ArrowWipe = false;         // true when the .milk2 pattern name is arrow
  bool m_bMilk2Snail2 = false;            // true when the .milk2 pattern name is snail2
  bool m_bMilk2Snail3 = false;            // true when the .milk2 pattern name is snail3
  bool m_bMilk2Plasma3 = false;           // true when the .milk2 pattern name is plasma3
  unsigned int m_nMilk2PatternSeed = 0;   // deterministic seed from .milk2 random_1..5 values
  wchar_t m_szMilk2Temp1[MAX_PATH] = {};  // temp file for .milk2 preset 1
  wchar_t m_szMilk2Temp2[MAX_PATH] = {};  // temp file for .milk2 preset 2

  // .milk2 embedded sprite support
  struct Milk2Sprite {
    bool valid = false;
    wchar_t szImgPath[512] = {};  // resolved absolute path to sprite image
    unsigned int nColorKey = 0x000000;
    int nLayer = 0;  // 0 = behind composite, 1 = on top
    int nBlend = 0;  // blend mode (MilkDrop 3 range: 0-10)
    float fAlpha = 1.0f;
    bool bBurn = true;
    float fX = 0.0f;
    float fY = 0.0f;
    float fSX = 1.0f;
    float fSY = 1.0f;
    float fRot = 0.0f;
    float fSpeed = 0.0f;
    float fRepeatX = 1.0f;
    float fRepeatY = 1.0f;
    char szInitCode[8192] = {};
    char szCode[8192] = {};
  };
  static const int MAX_MILK2_SPRITES = 4;
  Milk2Sprite m_milk2Sprites[MAX_MILK2_SPRITES];
  int m_nMilk2SpriteCount = 0;
  int m_nMilk2SpriteSlots[MAX_MILK2_SPRITES] = {-1, -1, -1, -1};  // texmgr slot for each milk2 sprite
  bool m_bMilk2SpriteRestoreSlots[MAX_MILK2_SPRITES] = {};
  bool m_bMilk2SpritesNeedRestore = false;
  void LaunchMilk2Sprites(const bool* restoreMask = nullptr);
  void KillMilk2Sprites();

  ui_mode m_UI_mode;  // can be UI_REGULAR, UI_LOAD, UI_SAVEHOW, or UI_SAVEAS

#define MASH_SLOTS 5
#define MASH_APPLY_DELAY_FRAMES 1
  int m_nMashSlot;  // 0..MASH_SLOTS-1
  int m_nMashPreset[MASH_SLOTS];
  int m_nLastMashChangeFrame[MASH_SLOTS];

  bool m_bUserPagedUp;
  bool m_bUserPagedDown;
  float m_fMotionVectorsTempDx;
  float m_fMotionVectorsTempDy;

  td_waitstr m_waitstring;
  void WaitString_NukeSelection();
  void WaitString_Cut();
  void WaitString_Copy();
  void WaitString_Paste();
  void WaitString_SeekLeftWord();
  void WaitString_SeekRightWord();
  int WaitString_GetCursorColumn();
  int WaitString_GetLineLength();
  void WaitString_SeekUpOneLine();
  void WaitString_SeekDownOneLine();

  int m_nPresets;           // the # of entries in the file listing.  Includes directories and then files, sorted alphabetically.
  int m_nDirs;              // the # of presets that are actually directories.  Always between 0 and m_nPresets.
  int m_nPresetListCurPos;  // Index of the currently-HIGHLIGHTED preset (the user must press Enter on it to select it).
  int m_nCurrentPreset;     // Index of the currently-RUNNING preset.
  //   Note that this is NOT the same as the currently-highlighted preset! (that's m_nPresetListCurPos)
  //   Be careful - this can be -1 if the user changed dir. & a new preset hasn't been loaded yet.
  wchar_t m_szCurrentPresetFile[512];  // w/o path.  this is always valid (unless no presets were found)
  // Full path of a preset that a rebuilt preset list must select once the scan is done. Set when a
  // folder is re-read for a preset that was opened from Explorer or dropped onto the window: the
  // scan then starts before the load, so m_szCurrentPresetFile still names the old preset.
  wchar_t m_szPresetSelectAfterScan[MAX_PATH] = {};
  PresetList m_presets;
  void UpdatePresetList(bool bBackground = false, bool bForce = false, bool bTryReselectCurrentPreset = true);
  wchar_t m_szUpdatePresetMask[MAX_PATH];
  bool m_bPresetListReady;
  // void		UpdatePresetRatings();
  // int         m_nRatingReadProgress;  // equals 'm_nPresets' if all ratings are read in & ready to go; -1 if uninitialized; otherwise, it's still reading them in, and range is: [0 .. m_nPresets-1]
  bool m_bInitialPresetSelected;

  // PRESET HISTORY
#define PRESET_HIST_LEN (64 + 2)                  // make this 2 more than the # you REALLY want to be able to go back.
  std::wstring m_presetHistory[PRESET_HIST_LEN];  // circular
  int m_presetHistoryPos;
  int m_presetHistoryBackFence;
  int m_presetHistoryFwdFence;
  void PrevPreset(float fBlendTime);
  void NextPreset(float fBlendTime);  // if not retracing our former steps, it will choose a random one.
  void TogglePresetLock();
  void OnFinishedLoadingPreset();
  // Show the preset info for m_PresetInfoOnChangeSeconds seconds, the way a preset
  // change does. Does nothing while the info is shown permanently (F4) or when the
  // feature is turned off (Ctrl+F4).
  void FlashPresetInfo();
  // Applies a new render quality (clamped to 1..100%), rebuilds the buffers and fonts, tells the
  // Remote and shows "Quality NN%" - one path for the shortcuts, the Remote slider and IPC.
  void SetRenderQuality(float newQuality, bool notify = true);
  // Shows the effective quality (auto quality included) as "Quality NN%" / "Quality NN% (auto)".
  void NotifyRenderQuality();
  int SendMessageToMilkwaveRemote(const wchar_t* presetFile);
  int SendMessageToMilkwaveRemote(const wchar_t* presetFile, bool doForce);
  void PostMessageToMilkwaveRemote(UINT msg);

#define WM_USER_NEXT_PRESET WM_USER + 100
#define WM_USER_PREV_PRESET WM_USER + 101
#define WM_USER_COVER_CHANGED WM_USER + 102
#define WM_USER_SPRITE_MODE WM_USER + 103
#define WM_USER_MESSAGE_MODE WM_USER + 104
#define WM_USER_SET_VIDEO_DEVICE WM_USER + 106
#define WM_USER_ENABLE_VIDEO_MIX WM_USER + 107
#define WM_USER_ENABLE_SPOUT_MIX WM_USER + 109
#define WM_USER_SET_INPUTMIX_OPACITY WM_USER + 150
#define WM_USER_SET_INPUTMIX_LUMAKEY WM_USER + 151
#define WM_USER_SET_INPUTMIX_ONTOP WM_USER + 152
#define WM_USER_SET_INPUTMIX_TINT WM_USER + 153
#define WM_USER_FULLSCREEN WM_USER + 160
#define WM_USER_WATERMARK WM_USER + 161
#define WM_USER_BORDERLESS_FS WM_USER + 162
#define WM_USER_DESKTOP_MODE WM_USER + 169
#define WM_USER_OPEN_REMOTE WM_USER + 170  // bring Milkwave Remote to the front, start it if needed
#define WM_USER_DISCORD_PRESENCE WM_USER + 171  // toggle Discord Rich Presence
// System-wide hotkey registered while Desktop Mode is active (Ctrl+F9)
#define MW_HOTKEY_DESKTOP_MODE 0xBD01
// System-wide hotkey registered while Desktop Mode is active (Shift+F9: cycle the covered area)
#define MW_HOTKEY_DESKTOP_MONITOR_CYCLE 0xBD02
#define WM_USER_PIPE_IPC_MESSAGE WM_USER + 200  // lParam = heap-allocated wchar_t* from pipe server

  FFT myfft;
  FFT m_fftShader;  // separate FFT for get_fft() shader texture - no equalization
  td_mysounddata mysound;

  // stuff for displaying text to user:
  bool m_bShowFPS;
  bool m_bShowRating;
  bool m_bShowPresetInfo;
  bool m_bShowDebugInfo;
  bool m_bShowSongTitle;
  bool m_bShowSongTime;
  bool m_bShowSongLen;
  float m_fShowRatingUntilThisTime;
  float m_fShowPresetInfoUntilThisTime;  // preset info shows until this time after a preset change

#define ERR_ALL 0
#define ERR_INIT 1    // specifically, loading a preset
#define ERR_PRESET 2  // specifically, loading a preset
#define ERR_MISC 3
#define ERR_NOTIFY 4  // a simple notification - not an error at all. ("shuffle is now ON." etc.)
  // NOTE: each NOTIFY msg clears all the old NOTIFY messages!
#define ERR_SCANNING_PRESETS 5
#define ERR_MSG_BOTTOM_EXTRA_1 6
#define ERR_MSG_BOTTOM_EXTRA_2 7
#define ERR_MSG_BOTTOM_EXTRA_3 8
#define ERR_PRESET_COMPILING 9

  ErrorMsgList m_errors;
  void AddNotification(wchar_t* szMsg);
  void AddNotificationAudioDevice();
  void AddNotification(wchar_t* szMsg, float time);
  void AddError(wchar_t* szMsg, float fDuration, int category = ERR_ALL, bool bBold = true);
  void ClearErrors(int category = ERR_ALL);  // 0=all categories

  void GetSongTitle(wchar_t* szSongTitle, int nSize);

  // musik::core::sdk::IPlaybackService* playbackService;
  std::string emulatedWinampSongTitle;
  char m_szDebugMessage[512];
  wchar_t m_szSongTitle[512];
  wchar_t m_szSongTitlePrev[512];

  // stuff for menu system:
  CMilkMenu* m_pCurMenu;  // should always be valid!
  CMilkMenu m_menuPreset;
  CMilkMenu m_menuWave;
  CMilkMenu m_menuAugment;
  CMilkMenu m_menuCustomWave;
  CMilkMenu m_menuCustomShape;
  CMilkMenu m_menuMotion;
  CMilkMenu m_menuPost;
  CMilkMenu m_menuWavecode[MAX_CUSTOM_WAVES];
  CMilkMenu m_menuShapecode[MAX_CUSTOM_SHAPES];
  bool m_bShowShaderHelp;

  wchar_t m_szMilkdrop2Path[MAX_PATH];  // ends in a backslash
  wchar_t m_szMsgIniFile[MAX_PATH];
  wchar_t m_szImgIniFile[MAX_PATH];
  wchar_t m_szPresetDir[MAX_PATH];
  wchar_t m_szPresetStartup[MAX_PATH];
  wchar_t m_szCommandLinePreset[MAX_PATH] = {};  // .milk file passed by Explorer; wins over m_szPresetStartup and sets the preset folder
  wchar_t m_szAudioDevicePrevious[MAX_PATH];
  wchar_t m_szAudioDevice[MAX_PATH];
  wchar_t m_szAudioDeviceDisplayName[MAX_PATH];
  wchar_t m_SongInfoFormat[MAX_PATH];
  int m_nAudioLoopState = 0;          // 0: Running, 1: Cancel running thread, 2: Must restart
  int m_nAudioDeviceRequestType = 0;  // 0: Undefined, 1: Capture (in), 2: Render (out)
  int m_nAudioDeviceActiveType = 2;   // 0: Unknown, 1: Capture (in), 2: Render (out)
  int m_nAudioDevicePreviousType = 2;
  float m_fRandStart[4];

  // DIRECTX 9:
  IDirect3DTexture9* m_lpVS[2];
  int m_nFFTShaderInput = DEFAULT_FFT_SHADER_INPUT;     // runtime FFT input samples (configurable via settings.ini FFTSize)
  int m_nFFTShaderBins = DEFAULT_FFT_SHADER_INPUT / 2;  // runtime FFT output bins (always input / 2)
  IDirect3DTexture9* m_lpFFTTexture = nullptr;          // R32F FFT spectrum texture (row0=smoothed, row1=peak hold)
  IDirect3DTexture9* m_lpWaveTexture = nullptr;         // R32F waveform texture (row0=left, row1=right)
  float m_fFFTSmoothed[MAX_FFT_SHADER_BINS] = {};       // smoothed mono FFT buffer (sized to max)
  float m_fFFTPeak[MAX_FFT_SHADER_BINS] = {};           // peak hold values (sized to max)
  int m_nFFTPeakHold[MAX_FFT_SHADER_BINS] = {};         // frames remaining at current peak (sized to max)
#define NUM_BLUR_TEX 6
#if (NUM_BLUR_TEX > 0)
  IDirect3DTexture9* m_lpBlur[NUM_BLUR_TEX];  // each is successively 1/2 size of prev.
  int m_nBlurTexW[NUM_BLUR_TEX];
  int m_nBlurTexH[NUM_BLUR_TEX];
#endif
  int m_nHighestBlurTexUsedThisFrame;

#define NUM_SUPERTEXTS 10
  IDirect3DTexture9* m_lpDDSTitle[NUM_SUPERTEXTS];
  td_supertext m_supertexts[NUM_SUPERTEXTS];

  int m_nTitleTexSizeX, m_nTitleTexSizeY;
  UINT m_adapterId;
  MYVERTEX* m_verts;
  MYVERTEX* m_verts_temp;
  td_vertinfo* m_vertinfo;
  int* m_indices_strip;
  int* m_indices_list;

  // for final composite grid:
#define FCGSX 32  // final composite gridsize - # verts - should be EVEN.
#define FCGSY 24  // final composite gridsize - # verts - should be EVEN.
                  // # of grid *cells* is two less,
                  // since we have redundant verts along the center line in X and Y (...for clean 'ang' interp)
  MYVERTEX m_comp_verts[FCGSX * FCGSY];
  int m_comp_indices[(FCGSX - 2) * (FCGSY - 2) * 2 * 3];

  bool m_bMMX;
  // bool		m_bSSE;
  bool m_bHasFocus;
  bool m_bHadFocus;
  bool m_bOrigScrollLockState;
  // bool      m_bMilkdropScrollLockState;  // saved when focus is lost; restored when focus is regained

  int m_nNumericInputMode;  // NUMERIC_INPUT_MODE_CUST_MSG, NUMERIC_INPUT_MODE_SPRITE
  int m_nNumericInputNum;
  int m_nNumericInputDigits;
  td_custom_msg_font m_CustomMessageFont[MAX_CUSTOM_MESSAGE_FONTS];
  td_custom_msg m_CustomMessage[MAX_CUSTOM_MESSAGES];

  texmgr m_texmgr;  // for user sprites
  int m_nSpriteRestoreIds[NUM_TEX] = {};
  float m_fSpriteRestoreStartTimes[NUM_TEX] = {};
  int m_nSpriteRestoreStartFrames[NUM_TEX] = {};
  bool m_bSpriteRestoreSlots[NUM_TEX] = {};

  // Cover sprites the preset pass deferred to the full-resolution overlay.
  int m_nDeferredCoverSprites[NUM_TEX] = {};
  int m_nDeferredCoverSpriteCount = 0;
  // Real-time sprite motion clock: ignores the time factor and animation clock resets.
  double m_spriteMotionTime = 0.0;
  float m_spriteMotionLastAnimationTime = 0.0f;
  bool m_bSpriteMotionTimeInitialized = false;

  bool m_blackmode = false;
  int m_AMDDetectionMode = 0;  // 0 = Auto detect, 1 = Force AMD, 2 = Force non-AMD

  IDirect3DTexture9* m_tracer_tex;

  // Unified Input mixing settings (SSOT)
  bool m_bVideoInputEnabled;
  int m_nVideoDeviceIndex;
  bool m_bSpoutInputEnabled;
  wchar_t m_szSpoutSenderName[256];
  float m_fInputMixOpacity;           // 0.0 to 1.0 (replaces m_fPresetOpacity)
  D3DCOLOR m_cInputMixTint;           // Tint color (default White)
  bool m_bInputMixLumaActive;         // bool instead of threshold < 0 check
  float m_fInputMixLumakeyThreshold;  // 0.0 to 1.0
  float m_fInputMixLumakeySoftness;   // 0.0 to 1.0
  bool m_bInputMixOnTop;              // true: overlay, false: background (underlay)

  // Video capture resources
  class VideoCapture* m_pVideoCapture;
  IDirect3DTexture9* m_pVideoCaptureTexture;
  int m_nVideoCaptureWidth;   // Video capture texture width
  int m_nVideoCaptureHeight;  // Video capture texture height

  // Spout receiver resources
  spoutDX9* m_pSpoutReceiver;
  IDirect3DTexture9* m_pSpoutInputTexture;

  // Input mixing shader
  IDirect3DPixelShader9* m_lpPS_InputMix;
  void CompileInputMixShader();
  int m_nSpoutInputWidth;
  int m_nSpoutInputHeight;

  int m_nFramesSinceResize;
  int m_textBorder = 2;  // outline thickness for messages and notifications (0 = off)
  int m_textBorderColorR = 0;
  int m_textBorderColorG = 0;
  int m_textBorderColorB = 0;
  bool m_lyricsDisplayEnabled = true;
  bool m_bLyricsAutoLoad = true;
  bool m_lyricsAutoScale = true;  // auto-fit font so ~LyricsFontSize chars fit per line in the max-width area (on by default)
  float m_lyricsBurnTime = 0.5f;  // seconds; >0 enables burn-in of lyrics into the texture
  int m_lyricsBurnType = 1;       // 0=off, 1=burn leaving line on fade-out (default), 2=burn while fading in, 3=burn only (no overlay)
  float m_lyricsPositionX = 0.50f;
  float m_lyricsPositionY = 0.82f;
  float m_lyricsStartX = 0.50f;  // lyrics move from start to position while fading
  float m_lyricsStartY = 0.50f;
  float m_lyricsZoom = 0.95f;  // font scale applied before fade-in / after fade-out
  float m_lyricsMaxWidth = 0.82f;
  wchar_t m_lyricsFont[256] = L"Segoe UI";
  int m_lyricsFontSize = 40;
  bool m_lyricsFontBold = false;
  bool m_lyricsFontItalic = false;
  bool m_lyricsFontAA = true;
  int m_lyricsColorR = 255;
  int m_lyricsColorG = 255;
  int m_lyricsColorB = 255;
  int m_lyricsShadow = 2;
  int m_lyricsOutlineMode = 1;       // 0=none, 1=outline, 2/3/4=25/50/75% opacity background, 5=solid
  int m_lyricsOutlineAmount = 3;     // outline thickness / box padding; background sides use at least 8px
  int m_lyricsOutlineColorR = 0;
  int m_lyricsOutlineColorG = 0;
  int m_lyricsOutlineColorB = 0;
  std::int64_t m_lyricsOffsetMs = 0;
  float m_lyricsFade = 0.15f;  // fade in/out time in seconds
  wchar_t m_lyricsApiUrl[512] = L"https://lrclib.net/api";
  LPD3DXFONT m_lyricsFontObject = NULL;
  void RecreateLyricsFont(float scale = -1.0f);  // rebuild m_lyricsFontObject; scale applies zoom (-1 = use last/1.0)
  float m_lyricsCurrentFontScale = -1.0f;        // last scale used to build m_lyricsFontObject
  std::wstring m_lastSentLyricsStatus;           // last lyrics status pushed to the Remote
  std::wstring m_lastSentLyricsLine;             // last current lyric line pushed to the Remote
  std::wstring m_lastSentLyricsFile;             // last lyrics file path pushed to the Remote
  std::wstring m_burnLyricsActiveText;           // current line rendered into the burn-in
  std::wstring m_burnLyricsPrevText;             // previous line burning out in the texture
  double m_burnLyricsPrevChangeTime = -1.0;
  bool m_lyricsLineClearPending = false;
  std::int64_t m_lyricsClearedLineStartMs = -1;

  // Stable word-wrap: lines are laid out ONCE at the target (end-of-fade)
  // font size with m_lyricsMeasureFontObject and pre-rendered into
  // m_lyricsTexture, so the line breaks never change while fading.
  LPD3DXFONT m_lyricsMeasureFontObject = NULL;       // font at the target scale, used only for wrap measurement
  float m_lyricsMeasureFontScale = -1.0f;            // target scale used to build m_lyricsMeasureFontObject
  std::vector<std::wstring> m_lyricsWrapCacheLines;  // cached wrapped lines (target layout)
  std::wstring m_lyricsWrapCacheText;                // text the wrap cache was built for
  int m_lyricsWrapCacheWidth = -1;                   // wrap width (px) the wrap cache was built for
  float m_lyricsWrapCacheScale = -1.0f;              // target scale the wrap cache was built for
  void RecreateLyricsMeasureFont(float targetScale = -1.0f);
  void InvalidateLyricsWrapCache();
  void WrapLyricsText(const std::wstring& text, int wrapWidthPixels, LPD3DXFONT measureFont,
                      std::vector<std::wstring>& outLines) const;
  std::wstring TruncateTextWithEllipsis(LPD3DXFONT font, const std::wstring& text, int maxWidth) const;

  // Message-style lyrics rendering: the wrapped text is drawn ONCE at the
  // target scale into an offscreen texture and then GPU-scaled each frame, so
  // the zoom fade is perfectly smooth (no per-frame GDI font re-rasterization
  // at integer pixel sizes, which made the zoom step/pop like the old code).
  LPDIRECT3DTEXTURE9 m_lyricsTexture = NULL;  // current line texture
  int m_lyricsTextureSizeX = 0;               // texture dimensions (texels, pow2)
  int m_lyricsTextureSizeY = 0;
  int m_lyricsTextureUseW = 0;                // used text area inside the texture (texels)
  int m_lyricsTextureUseH = 0;
  std::wstring m_lyricsTextureCacheText;      // cache key: rendered text
  float m_lyricsTextureCacheScale = -1.0f;    // cache key: target scale
  int m_lyricsTextureCacheWrapWidth = -1;     // cache key: wrap width (px)
  LPDIRECT3DTEXTURE9 m_lyricsBurnTexture = NULL;  // previous ("burned") line texture
  int m_lyricsBurnTextureSizeX = 0;
  int m_lyricsBurnTextureSizeY = 0;
  int m_lyricsBurnTextureUseW = 0;
  int m_lyricsBurnTextureUseH = 0;
  std::wstring m_lyricsBurnTextureCacheText;
  float m_lyricsBurnTextureCacheScale = -1.0f;
  int m_lyricsBurnTextureCacheWrapWidth = -1;
  void RenderLyricsTextToTexture(LPDIRECT3DTEXTURE9& tex, int& texSizeX, int& texSizeY, int& useW, int& useH,
                                 std::wstring& cacheText, float& cacheScale, int& cacheWrapWidth,
                                 const std::wstring& text, const std::vector<std::wstring>& lines,
                                 int wrapWidthPixels, float targetScale);
  void DrawLyricsTextureQuad(LPDIRECT3DTEXTURE9 tex, int useW, int useH, int texSizeX, int texSizeY,
                             int canvasWidth, int canvasHeight, int centerX, int centerY,
                             float scale, float opacity, float resolutionScale = 1.0f);

  char m_szShaderIncludeText[32768];       // note: this still has char 13's and 10's in it - it's never edited on screen or loaded/saved with a preset.
  int m_nShaderIncludeTextLen;             //  # of chars, not including the final NULL.
  char m_szDefaultWarpVShaderText[32768];  // THIS HAS CHAR 13/10 CONVERTED TO LINEFEED_CONTROL_CHAR
  char m_szDefaultWarpPShaderText[32768];  // THIS HAS CHAR 13/10 CONVERTED TO LINEFEED_CONTROL_CHAR
  char m_szDefaultCompVShaderText[32768];  // THIS HAS CHAR 13/10 CONVERTED TO LINEFEED_CONTROL_CHAR
  char m_szDefaultCompPShaderText[32768];  // THIS HAS CHAR 13/10 CONVERTED TO LINEFEED_CONTROL_CHAR
  char m_szBlurVS[32768];
  char m_szBlurPSX[32768];
  char m_szBlurPSY[32768];
  void GenWarpPShaderText(char* szShaderText, float decay, bool bWrap);
  void GenCompPShaderText(char* szShaderText, float brightness, float ve_alpha, float ve_zoom, int ve_orient, float hue_shader, bool bBrighten, bool bDarken, bool bSolarize, bool bInvert);

  //====[ 2. methods added: ]=====================================================================================

  void RenderFrame(int bRedraw);
  void AlignWave(int nSamples);

  void DrawTooltip(wchar_t* str, int xR, int yB);
  void RandomizeBlendPattern();
  void GenPlasma(int x0, int x1, int y0, int y1, float dt);
  void CompilePresetShadersToFile(wchar_t* m_szCurrentPresetFile, bool bSkipIfCached = false);
  void StartPendingPresetCompile();
  void StopPendingPresetCompile(bool wait);
  // Non-blocking: asks a running background compile to stop (used by the device reset path).
  void CancelPendingPresetCompile();
  bool CancelPendingPresetLoad();  // ESC while a preset compiles: keep the current preset
  static unsigned __stdcall PendingPresetCompileThreadProc(void* param);
  void CompilePendingPresetShaders();
  void ClearPreset();
  void RemoveAngleBrackets(wchar_t* str);
  void LoadPerFrameEvallibVars(CState* pState);
  void LoadCustomWavePerFrameEvallibVars(CState* pState, int i);
  void LoadCustomShapePerFrameEvallibVars(CState* pState, int i, int instance);
  void WriteRealtimeConfig();  // called on Finish()
  void dumpmsg(wchar_t* s);
  void Randomize();
  void LoadRandomPreset(float fBlendTime);
  // Returns false when the load did not start (missing file, empty name, or a
  // background shader compile still running). Callers that move the preset
  // history position before the call must undo that move on false.
  bool LoadPreset(const wchar_t* szPresetFilename, float fBlendTime);
  void LoadPresetTick();
  bool ParseMilk2File(const wchar_t* szPath, wchar_t* outTemp1, wchar_t* outTemp2, int& outMixType, float& outProgress, float& outDirection, unsigned int& outSeed);
  void FindValidPresetDir();
  wchar_t* GetMsgIniFile() { return m_szMsgIniFile; };
  wchar_t* GetPresetDir() { return m_szPresetDir; };
  void SavePresetAs(wchar_t* szNewFile);  // overwrites the file if it was already there.
  void DeletePresetFile(wchar_t* szDelFile);
  void RenamePresetFile(wchar_t* szOldFile, wchar_t* szNewFile);
  void SetCurrentPresetRating(float fNewRating);
  void SeekToPreset(wchar_t cStartChar);
  bool ReversePropagatePoint(float fx, float fy, float* fx2, float* fy2);
  int HandleRegularKey(WPARAM wParam);
  void SaveCurrentPresetToQuicksave(bool altDir);
  bool OnResizeGraphicsWindow();
  bool OnResizeTextWindow();
  void ClearGraphicsWindow();  // for windowed mode only
  void LaunchCustomMessage(int nMsgNum);
  void LaunchMessage(wchar_t* sMessage);
  void SetSongDisplayMode(int mode);
  void SetCoverDisplayMode(int mode);
  // Album cover display mode: 0 = always, 1 = on song change, 2 = off.
  int GetCoverDisplayMode() const { return !m_DisplayCover ? 2 : m_DisplayCoverAlways ? 0 : 1; }
  void SetCoverStyle(int style);
  void SetCoverOpacity(int opacity);
  void SetCoverBorder(int width);
  void SetCoverBorderColor(int r, int g, int b);
  void SetPresetDisplayMode(int mode);
  void SendPresetChangedInfoToMilkwaveRemote();
  void SendPresetWaveInfoToMilkwaveRemote();
  void SendSettingsInfoToMilkwaveRemote();
  void SetTransitionType(int mixType, bool notifyRemote);
  void CycleTransitionType(bool reverse = false);
  void AdjustTimeFactor(float delta);
  void ResetTimeFactor();
  void ShowTimeFactorNotification();
  void NotifyTimeFactorChanged();
  void SetWaveParamsFromMessage(std::wstring& message);
  void ApplyVisVersion(float version, bool notifyRemote);
  void CycleVisVersion();
  void ReadCustomMessages();
  void LaunchSongTitleAnim(int supertextIndex);
  void CaptureScreenshot();
  bool CaptureScreenshotWithFilename(wchar_t* outFilename, size_t outFilenameSize);

  bool RenderStringToTitleTexture(int supertextIndex);
  void ShowSongTitleAnim(/*IDirect3DTexture9* lpRenderTarget,*/ int w, int h, float fProgress, int supertextIndex);
  void DrawWave(float* fL, float* fR);
  void DrawCustomWaves();
  void DrawCustomShapes();
  void DrawSprites();

  // DrawUserSprites() passes. When a reduced render quality would pixelate the
  // album cover, the preset pass defers it and DrawDeferredCoverSprites() replays
  // it at full resolution on the overlay (and at backbuffer resolution for
  // Spout/captures).
  enum eSpritePass {
    SPRITE_PASS_PRESET = 0,        // normal preset pass (also runs the sprite code)
    SPRITE_PASS_COVER_BACKBUFFER,  // low-res cover copy for Spout/captures
    SPRITE_PASS_COVER_OVERLAY      // crisp cover on the full-resolution overlay
  };
  void DrawUserSprites(eSpritePass nPass = SPRITE_PASS_PRESET);
  void DrawDeferredCoverSprites(eSpritePass nPass);
  bool IsCoverSpriteSlot(int iSlot) const;
  void ComputeGridAlphaValues();

  // Input mixing methods
  void UpdateVideoInputTexture();
  void UpdateSpoutInputTexture();
  void CompositeInputMixing(bool isBackground = false);
  void SetVideoDevice(int deviceIndex);
  void EnableVideoMixing(bool enable);
  void SetSpoutSender(const wchar_t* senderName);
  void EnableSpoutMixing(bool enable);

  // void        WarpedBlit();
  //  note: 'bFlipAlpha' just flips the alpha blending in fixed-fn pipeline - not the values for culling tiles.
  void WarpedBlit_Shaders(int nPass, bool bAlphaBlend, bool bFlipAlpha, bool bCullTiles, bool bFlipCulling);
  void WarpedBlit_NoShaders(int nPass, bool bAlphaBlend, bool bFlipAlpha, bool bCullTiles, bool bFlipCulling);
  void ShowToUser_Shaders(int nPass, bool bAlphaBlend, bool bFlipAlpha, bool bCullTiles, bool bFlipCulling);
  void ShowToUser_NoShaders();
  void InvertBackBuffer();
  void BlurPasses();
  void GetSafeBlurMinMax(CState* pState, float* blur_min, float* blur_max);
  void RunPerFrameEquations(int code);
  void MergeSortPresets(int left, int right);
  void BuildMenus();
  void SetMenusForPresetVersion(int WarpPSVersion, int CompPSVersion);
  // void  ResetWindowSizeOnDisk();
  bool LaunchSprite(int nSpriteNum, int nSlot);
  void KillSprite(int iSlot);
  int GetNextFreeSupertextIndex();
  void DoCustomSoundAnalysis();
  void DrawMotionVectors();
  void RenderLyricsOverlay(bool burnIn, int targetWidth = -1, int targetHeight = -1);
  void RenderFullResOverlayExtras(int width, int height) override;
  void DrawActiveSongTitles(int width, int height);

  bool LoadShaders(PShaderSet* sh, CState* pState, bool bTick, bool bCompileOnly, bool bSkipIfCached = false);
  void UvToMathSpace(float u, float v, float* rad, float* ang);
  void ApplyShaderParams(CShaderParams* p, LPD3DXCONSTANTTABLE pCT, CState* pState);
  void RestoreShaderParams();
  bool AddNoiseTex(const wchar_t* szTexName, int size, int zoom_factor);
  bool AddNoiseVol(const wchar_t* szTexName, int size, int zoom_factor);

  //====[ 3. virtual functions: ]===========================================================================

  virtual void OverrideDefaults();
  virtual void MyPreInitialize();
  virtual void MyReadConfig();
  virtual void MyWriteConfig();
  void SaveWindowSizeAndPosition(HWND hwnd);
  virtual int AllocateMyNonDx9Stuff();
  virtual void CleanUpMyNonDx9Stuff();
  virtual int AllocateMyDX9Stuff();
  virtual void CleanUpMyDX9Stuff(int final_cleanup);
  virtual void MyRenderFn(int redraw);
  virtual void MyRenderUI(int* upper_left_corner_y, int* upper_right_corner_y, int* lower_left_corner_y, int* lower_right_corner_y, int xL, int xR);
  virtual void OnAnimationTimeChanged() override;
  void ToggleAlwaysOnTop(HWND hwnd);
  void SetOpacity(HWND hwnd);
  // Applies an opacity to the window, adding or removing the layered style as needed so
  // that a fully opaque window really is a plain (unlayered) window.
  void ApplyWindowOpacity(HWND hwnd, float opacity);
  bool IsBorderlessFullscreen(HWND hWnd);
  int GetDesktopModeTaskbarHeight();  // taskbar covering the bottom of the window, in canvas pixels (0 outside Desktop Mode)
  float GetDesktopModeBottomInset();  // same as a fraction of the window height (0 = nothing covers the bottom)
  virtual LRESULT MyWindowProc(HWND hWnd, unsigned uMsg, WPARAM wParam, LPARAM lParam);
  void KillAllSprites();
  void KillAllSupertexts();
  bool ChangePresetDir(wchar_t* newDir, wchar_t* oldDir, bool bBackground = true, bool bTryReselectCurrentPreset = false);
  // Re-reads the folder of szPresetFile in the background, even when it already is the current
  // preset folder, and keeps that preset selected in the rebuilt list.
  void RefreshPresetFolderForFile(const wchar_t* szPresetFile);
  int ToggleSpout();
  int SetSpoutFixedSize(bool toggleSwitch, bool showNotifications);
  virtual void OnAltK();
};

#endif