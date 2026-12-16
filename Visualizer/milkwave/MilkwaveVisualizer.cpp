//
// Milkwave - A Milkdrop2 Music Visualizer
// 
// based on the original Milkdrop2 plugin for Winamp
// by Ryan Geiss and John Baker
//
// Authors: IkeC, Maxim Volskiy, Matthew van Eerde, Lynn Jarvis, Patrick Pomerleau, Incubo and many others

#ifdef DEBUG
#define _CRTDBG_MAP_ALLOC
#endif

// Define VK_B if it is not already defined
#ifndef VK_B
#define VK_B 0x42  // ASCII code for 'B'
#endif

// Define VK_C if it is not already defined
#ifndef VK_C
#define VK_C 0x43  // ASCII code for 'C'
#endif

#ifndef VK_P
#define VK_P 0x50  // ASCII code for 'P'
#endif

#ifndef VK_D
#define VK_D 0x44  // ASCII code for 'D'
#endif

#ifndef VK_M
#define VK_M 0x4D  // ASCII code for 'M'
#endif

#ifndef VK_N
#define VK_N 0x4E  // ASCII code for 'N'
#endif

#include <stdlib.h>
#include <malloc.h>
#include <crtdbg.h>

#include <winsock2.h>  // Must precede windows.h for tcp_server.h
#include <ws2tcpip.h>
#include <windows.h>
#include <commctrl.h>  // desktop icon list messages (LVM_*) for Desktop Mode
#include <shobjidl.h>  // taskbar jump list tasks for Desktop Mode
#include <shellapi.h>  // CommandLineToArgvW for the .milk file association
#include <propkey.h>
#include <propvarutil.h>
#include <process.h>
#include <d3d9.h>
#include <math.h>
#include <dwmapi.h>

#include <ShellScalingApi.h>        // for dpi awareness
#pragma comment(lib, "shcore.lib")  // for dpi awareness
#pragma comment(lib, "version.lib")
#pragma comment(lib, "shell32.lib")  // jump list / AppUserModelID
#pragma comment(lib, "propsys.lib")  // PKEY_Title for jump list tasks
// older Windows versions: Entry Point Not Found Fix

#include "plugin.h"
#include "pipe_server.h"
#include "tcp_server.h"
#include "resource.h"
#include "pluginshell.h"
#include "plugin_internals.h"

#include <mutex>
#include <atomic>
#include <algorithm>

// #include <core/sdk/constants.h>
// #include <core/sdk/IPcmVisualizer.h>
// #include <core/sdk/IPlaybackRemote.h>

#include "..\audio\common.h"
#include "milkwave.h"
#define _SILENCE_CXX17_CODECVT_HEADER_DEPRECATION_WARNING
#define _SILENCE_LOCALE_EMPTY_DEPRECATION_WARNING
#define _SILENCE_ALL_MS_EXT_DEPRECATION_WARNINGS
#include <locale>
#include <codecvt>
#include "MilkwaveVisualizer.h"

namespace fs = std::filesystem;

#define DLL_EXPORT __declspec(dllexport)
// #define COMPILE_AS_DLL
#define SAMPLE_SIZE 576
#define DEFAULT_WIDTH 720;
#define DEFAULT_HEIGHT 720;

CPlugin g_plugin;
Milkwave milkwave;
PipeServer g_pipeServer;
TcpServer g_tcpServer;
HINSTANCE api_orig_hinstance = nullptr;
_locale_t g_use_C_locale;
char keyMappings[8];

#define IDT_TCP_POLL 42
// DWM only discards the window surface it composited for Desktop Mode when the window is
// hidden and shown again in separate composition cycles, so the show is delayed by a timer.
#define IDT_DESKTOP_MODE_RESHOW 43
#define DESKTOP_MODE_RESHOW_DELAY_MS 120
// Explorer can replace its desktop windows (wallpaper or work-area changes, a shell
// restart). These retry a desktop re-attach shortly afterwards and verify it periodically.
#define IDT_DESKTOP_MODE_REFRESH 44
#define IDT_DESKTOP_MODE_WATCHDOG 45
#define DESKTOP_MODE_REFRESH_DELAY_MS 500

// SPOUT
// ===============================================
static int nBeatDrops = 0;                       // Number of BeatDrop instances already running
BOOL CALLBACK GetWindowNames(HWND h, LPARAM l);  // Window enumerator callback
// ===============================================

// TCP network server startup (defined further down, used by CreateWindowAndRun)
static bool StartNetworkServer(HWND hwnd);

// SPOUT - DX9EX
static IDirect3D9Ex* pD3D9 = nullptr;
static IDirect3DDevice9Ex* pD3DDevice = nullptr;

static LONG lastWindowStyle = 0;
static LONG lastWindowStyleEx = 0;

static bool fullscreen = false;
static bool stretch = false;
static bool borderless = false;
static bool clickthrough = false;
static RECT lastRect = {0};

// Desktop Mode state
static bool desktopModeHotkeyRegistered = false;
static bool desktopModeMonitorHotkeyRegistered = false;
static HWND desktopWorkerW = nullptr;
static float desktopModePreviousOpacity = 1.0f;
static bool desktopModePreviousClickthrough = false;
static bool desktopModePreviousColorKey = false;  // Transparency Mode (colour key) was in effect
// Set when the taskbar jump list's "Desktop Mode" task starts this process
// because no running visualizer answered on the old instance's pipe.
static bool startInDesktopModeFromJumpList = false;
// Same for the "Watermark Mode" task.
static bool startInWatermarkModeFromJumpList = false;
// A Watermark Mode request that had to leave Desktop Mode first is remembered until the
// restored window is shown again (see ToggleWatermarkMode and IDT_DESKTOP_MODE_RESHOW).
static bool pendingWatermarkMode = false;
// Set when the taskbar jump list's "Flash Info" task has no running instance to signal.
static bool startWithFlashInfoFromJumpList = false;

static HWND desktopControllerWindow = nullptr;
static HWND desktopControllerOwner = nullptr;
static bool desktopControllerClassRegistered = false;
static const wchar_t kDesktopControllerClass[] = L"MilkwaveDesktopController";
static const wchar_t kMilkwaveAppUserModelId[] = L"IkeC.Milkwave.Visualizer";
static const wchar_t kFlashInfoJumpListArgument[] = L"--flash-info=";
static const wchar_t kDesktopModeJumpListArgument[] = L"--toggle-desktop-mode=";
static const wchar_t kWatermarkModeJumpListArgument[] = L"--toggle-watermark-mode=";
static const wchar_t kOpenRemoteJumpListArgument[] = L"--open-remote=";

// Taskbar thumbnail toolbar: buttons on the preview shown when the taskbar
// button is hovered.
static const UINT kThumbButtonPrevPreset = 1;
static const UINT kThumbButtonOpacityDown = 2;
static const UINT kThumbButtonPresetLock = 3;
static const UINT kThumbButtonOpacityUp = 4;
static const UINT kThumbButtonNextPreset = 5;
static UINT taskbarButtonCreatedMessage = 0;
static UINT taskbarCreatedMessage = 0;
static ITaskbarList3* taskbarList = nullptr;
static HWND renderWindow = nullptr;  // main visualizer window, set once it exists

// Set when Explorer destroyed the window our render window was parented into (Desktop Mode).
// Explorer rebuilds its wallpaper WorkerW whenever the wallpaper changes, and a child window
// is destroyed together with its parent, so the render window dies with it. Instead of closing
// the visualizer, CreateWindowAndRun re-creates the window and re-enters Desktop Mode.
static bool desktopHostDestroyed = false;
static bool desktopModeRestorePending = false;
// A device reset or a re-parent leaves layered windows opaque, so the opacity of the
// active mode is applied again on the next rendered frame (see ToggleDesktopMode and
// SafeResetDevice).
static bool opacityReapplyPending = false;
// Duration of the pinned song info display (m_bShowSongInfo): large enough to never
// expire while the app is running.
static constexpr float kSongInfoPermanentSeconds = 1.0e9f;
static HWND taskbarThumbnailWindow = nullptr;
static bool taskbarPresetLockButtonLocked = false;
static HICON thumbPrevPresetIcon = nullptr;
static HICON thumbNextPresetIcon = nullptr;
static HICON thumbLockedIcon = nullptr;
static HICON thumbUnlockedIcon = nullptr;
static HICON thumbOpacityDownIcon = nullptr;
static HICON thumbOpacityUpIcon = nullptr;

static HMODULE module = nullptr;
static std::atomic<HANDLE> threadRender = nullptr;
static std::atomic<HANDLE> threadSetup = nullptr;
static unsigned threadId = 0;
static std::mutex pcmMutex;
static unsigned char pcmLeftIn[SAMPLE_SIZE];
static unsigned char pcmRightIn[SAMPLE_SIZE];
static unsigned char pcmLeftOut[SAMPLE_SIZE];
static unsigned char pcmRightOut[SAMPLE_SIZE];

wchar_t m_szAudioDevice[MAX_PATH];
wchar_t m_szAudioDevicePrevious[MAX_PATH];

HANDLE hThreadLoopbackCapture;

bool pauseRender = false;

static HICON icon = nullptr;

// SPOUT
// ===============================================
BOOL CALLBACK GetWindowNames(HWND h, LPARAM l) {
  if (h == NULL)
    return FALSE;

  char search_window_name[MAX_PATH];

  if (IsWindow(h) && IsWindowVisible(h)) {
    GetWindowTextA(h, search_window_name, MAX_PATH);
    if (search_window_name[0]) {
      // Does the search window name contain "Milkwave Visualizer" ?
      if (strstr(search_window_name, "Milkwave Visualizer") != NULL) {
        nBeatDrops++;
      }
    }
  }
  return TRUE;
}
// ===============================================

// SPOUT - DX9EX
void InitD3d(HWND hwnd, int width, int height) {
  HRESULT Hr = Direct3DCreate9Ex(D3D_SDK_VERSION, &pD3D9);
  if (Hr != S_OK) {
    printf("MilkwaveVisualizer::InitD3d - Direct3DCreate9Ex error\n");
    return;
  }

  D3DCAPS9 d3dCaps;

  D3DDISPLAYMODEEX mode;
  D3DDISPLAYROTATION rot;
  pD3D9->GetAdapterDisplayModeEx(D3DADAPTER_DEFAULT, &mode, &rot);

  UINT adapterId = g_plugin.m_adapterId;

  if (adapterId > pD3D9->GetAdapterCount()) {
    adapterId = D3DADAPTER_DEFAULT;
  }

  memset(&g_plugin.d3dPp, 0, sizeof(g_plugin.d3dPp));

  g_plugin.d3dPp.BackBufferCount = 1;
  g_plugin.d3dPp.BackBufferFormat = D3DFMT_UNKNOWN;  // mode.Format;

  if (g_plugin.IsSpoutActiveAndFixed()) {
    g_plugin.d3dPp.BackBufferWidth = width;
    g_plugin.d3dPp.BackBufferHeight = height;
  } else {
    g_plugin.SetVariableBackBuffer(width, height);
  }

  g_plugin.d3dPp.SwapEffect = D3DSWAPEFFECT_COPY;
  g_plugin.d3dPp.Flags = 0;
  g_plugin.d3dPp.EnableAutoDepthStencil = FALSE;         // TRUE;
  g_plugin.d3dPp.AutoDepthStencilFormat = D3DFMT_D24S8;  // D3DFMT_D24X8;
  g_plugin.d3dPp.Windowed = TRUE;
  g_plugin.d3dPp.PresentationInterval = D3DPRESENT_INTERVAL_ONE;
  g_plugin.d3dPp.MultiSampleType = D3DMULTISAMPLE_NONE;
  g_plugin.d3dPp.hDeviceWindow = (HWND)hwnd;

  // Test for hardware vertex processing capability and set up as needed
  // D3DCREATE_MULTITHREADED required by interop spec
  if (pD3D9->GetDeviceCaps(adapterId, D3DDEVTYPE_HAL, &d3dCaps) != S_OK) {
    printf("MilkwaveVisualizer::CreateDX9device - GetDeviceCaps error\n");
    return;
  }

  DWORD dwBehaviorFlags = D3DCREATE_PUREDEVICE | D3DCREATE_MULTITHREADED;
  if (d3dCaps.VertexProcessingCaps != 0)
    dwBehaviorFlags |= D3DCREATE_HARDWARE_VERTEXPROCESSING;
  else
    dwBehaviorFlags |= D3DCREATE_SOFTWARE_VERTEXPROCESSING;

  Hr = pD3D9->CreateDeviceEx(
      adapterId,
      D3DDEVTYPE_HAL,
      (HWND)hwnd,
      dwBehaviorFlags,
      &g_plugin.d3dPp,
      NULL,
      &pD3DDevice);
}

void DeinitD3d() {
  if (pD3DDevice) {
    __try {
      pD3DDevice->Release();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
      wchar_t msg[256];
      swprintf_s(msg, L"DeinitD3d - Exception during device Release (0x%X)", GetExceptionCode());
      milkwave.LogInfo(msg);
    }
    pD3DDevice = nullptr;
  }

  if (pD3D9) {
    __try {
      pD3D9->Release();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
      wchar_t msg[256];
      swprintf_s(msg, L"DeinitD3d - Exception during D3D9 Release (0x%X)", GetExceptionCode());
      milkwave.LogInfo(msg);
    }
    pD3D9 = nullptr;
  }
}

// True while the window uses the colour key (Transparency Mode: black becomes
// transparent) instead of an alpha value.
static bool IsWindowColorKey(HWND hWnd) {
  COLORREF colorKey = 0;
  BYTE alpha = 255;
  DWORD flags = 0;
  return GetLayeredWindowAttributes(hWnd, &colorKey, &alpha, &flags) && (flags & LWA_COLORKEY) != 0;
}

// A D3D9 device reset leaves layered windows opaque; restore the active mode's opacity right
// away and once more on the next rendered frame so Desktop/Watermark Mode never flashes.
void ReapplyWindowOpacityAfterDeviceReset() {
  if (renderWindow != nullptr && IsWindow(renderWindow)) {
    g_plugin.ApplyWindowOpacity(renderWindow, g_plugin.fOpacity);
    opacityReapplyPending = true;
  }
}

// Safe D3D device Reset with error logging. Returns true on success.
static bool SafeResetDevice() {
  if (!pD3DDevice) return false;
  // Resetting the device releases everything that was created in the default pool. Re-create it
  // right away (the same cleanup/re-create cycle a window resize does): the device pointer and
  // the back buffer size do not change, so nothing else would notice, and frames drawn with the
  // released resources stay black.
  HRESULT hr = E_FAIL;
  if (g_plugin.ResetDeviceAndResources(&hr)) {
    ReapplyWindowOpacityAfterDeviceReset();
    return true;
  }
  wchar_t buf[256];
  swprintf_s(buf, L"D3D Reset failed: 0x%08X", hr);
  milkwave.LogInfo(buf);
  g_plugin.AddError(buf, 5.0f, ERR_NOTIFY, false);
  return false;
}

// Multiple monitor stretch - Credit to @milkdropper for the code!
void ToggleStretch(HWND hwnd) {
  if (!stretch) {
    ShowCursor(FALSE);
    int width = GetSystemMetrics(SM_CXVIRTUALSCREEN);
    int height = GetSystemMetrics(SM_CYVIRTUALSCREEN);
    int left = GetSystemMetrics(SM_XVIRTUALSCREEN);
    int top = GetSystemMetrics(SM_YVIRTUALSCREEN);

    if (!fullscreen) {
      lastWindowStyle = GetWindowLong(hwnd, GWL_STYLE);
      lastWindowStyleEx = GetWindowLongW(hwnd, GWL_EXSTYLE);
      lastWindowStyleEx &= ~WS_EX_TOPMOST;
      GetWindowRect(hwnd, &lastRect);
    }

    g_plugin.SetVariableBackBuffer(width, height);
    SafeResetDevice();

    SetWindowLongW(hwnd, GWL_STYLE, WS_POPUP | WS_VISIBLE);
    SetWindowLongW(hwnd, GWL_EXSTYLE, WS_EX_APPWINDOW);
    SetWindowPos(hwnd, HWND_NOTOPMOST, left, top, width, height, SWP_DRAWFRAME | SWP_FRAMECHANGED);
    SetThreadExecutionState(ES_DISPLAY_REQUIRED | ES_CONTINUOUS | ES_SYSTEM_REQUIRED | ES_AWAYMODE_REQUIRED);
    DragAcceptFiles(hwnd, TRUE);

    stretch = true;
  } else {
    ShowCursor(TRUE);

    int x = lastRect.left;
    int y = lastRect.top;
    int width = lastRect.right - lastRect.left;
    int height = lastRect.bottom - lastRect.top;

    g_plugin.SetVariableBackBuffer(width, height);
    SafeResetDevice();

    SetThreadExecutionState(ES_DISPLAY_REQUIRED | ES_SYSTEM_REQUIRED | ES_AWAYMODE_REQUIRED);
    stretch = false;

    SetWindowLongW(hwnd, GWL_STYLE, lastWindowStyle);
    SetWindowLongW(hwnd, GWL_EXSTYLE, lastWindowStyleEx);
    SetWindowPos(hwnd, (g_plugin.m_bAlwaysOnTop || borderless) ? HWND_TOPMOST : HWND_NOTOPMOST, lastRect.left, lastRect.top, width, height, SWP_DRAWFRAME | SWP_FRAMECHANGED);
    SetWindowPos(hwnd, 0, 0, 0, 0, 0, SWP_DRAWFRAME | SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOZORDER);
    if (borderless) {
      SetWindowLongW(hwnd, GWL_STYLE, WS_POPUP | WS_VISIBLE);
      SetWindowPos(hwnd, HWND_TOPMOST, x, y, width, height, SWP_DRAWFRAME | SWP_FRAMECHANGED);
    }
  }
  fullscreen = false;
}

static void ToggleClickThrough(HWND hWnd) {
  try {
    // Make the window click-through or normal, keeping the opacity that is set for the
    // active mode. Reading the current attributes instead would re-apply a stale value,
    // eg. the Desktop Mode opacity left behind by a mode switch.
    LONG_PTR style = GetWindowLongPtr(hWnd, GWL_EXSTYLE);
    if (clickthrough) {
      style &= ~WS_EX_TRANSPARENT;  // Remove click-through
      SetWindowLongPtr(hWnd, GWL_EXSTYLE, style);
      clickthrough = false;
      // Click-through is the only reason for the layered style in this mode, so drop it
      // again when the window does not need it any more.
      g_plugin.ApplyWindowOpacity(hWnd, g_plugin.fOpacity);
    } else {
      style |= WS_EX_LAYERED | WS_EX_TRANSPARENT;
      SetWindowLongPtr(hWnd, GWL_EXSTYLE, style);
      clickthrough = true;
      SetLayeredWindowAttributes(hWnd, 0, WindowOpacityToAlphaByte(g_plugin.fOpacity), LWA_ALPHA);
    }
  } catch (const std::exception& e) {
    milkwave.LogException(L"ToggleClickThrough", e, true);
  }
}

static void ToggleBorderlessFullscreen(HWND hWnd, bool watermarkMode) {
  try {
    static bool previousClickthrough = false;  // Store the previous clickthrough state
    static float previousOpacity = 1.0f;       // Store the previous opacity (fully opaque by default)

    bool isShiftPressed = watermarkMode;

    // Get the work area of the monitor (excluding the taskbar)
    MONITORINFO monitorInfo = {sizeof(MONITORINFO)};
    HMONITOR hMonitor = MonitorFromWindow(hWnd, MONITOR_DEFAULTTONEAREST);
    if (GetMonitorInfo(hMonitor, &monitorInfo)) {
      RECT workArea = monitorInfo.rcWork;

      // Check if the window is already in borderless fullscreen mode
      RECT currentRect;
      GetWindowRect(hWnd, &currentRect);

      if (currentRect.left == workArea.left &&
          currentRect.top == workArea.top &&
          currentRect.right == workArea.right &&
          currentRect.bottom == workArea.bottom) {
        // window appears to be borderless fullscreen
        // Restore the previous window dimensions, borderless state, clickthrough state, and opacity
        LONG_PTR style = GetWindowLongPtr(hWnd, GWL_STYLE);
        if (g_plugin.m_WindowBorderless) {
          style = WS_POPUP | WS_VISIBLE;  // Restore borderless style
        } else {
          style = WS_OVERLAPPEDWINDOW | WS_VISIBLE;  // Restore normal window style
        }
        SetWindowLongPtr(hWnd, GWL_STYLE, style);

        // Check if the saved dimensions are the same as the current dimensions
        if (g_plugin.m_WindowWidth == (currentRect.right - currentRect.left) &&
            g_plugin.m_WindowHeight == (currentRect.bottom - currentRect.top)) {
          // Reduce the dimensions by 50%
          g_plugin.m_WindowWidth /= 2;
          g_plugin.m_WindowHeight /= 2;

          // Center the window
          g_plugin.m_WindowX = (workArea.right - workArea.left - g_plugin.m_WindowWidth) / 2;
          g_plugin.m_WindowY = (workArea.bottom - workArea.top - g_plugin.m_WindowHeight) / 2;
        }

        SetWindowPos(
            hWnd,
            g_plugin.m_bAlwaysOnTop ? HWND_TOPMOST : HWND_NOTOPMOST,
            g_plugin.m_WindowX,
            g_plugin.m_WindowY,
            g_plugin.m_WindowWidth,
            g_plugin.m_WindowHeight,
            SWP_FRAMECHANGED | SWP_NOACTIVATE);

        // Restore the previous clickthrough state
        if (clickthrough != previousClickthrough) {
          ToggleClickThrough(hWnd);
        }

        if (g_plugin.fOpacity != previousOpacity) {
          g_plugin.fOpacity = previousOpacity;
          g_plugin.SetOpacity(hWnd);
        }

        // Restore the previous opacity
        // SetLayeredWindowAttributes(hWnd, 0, previousOpacity, LWA_ALPHA);

        borderless = g_plugin.m_WindowBorderless;  // Restore the borderless state
        fullscreen = false;
        if (watermarkMode) {
          g_plugin.AddNotification(L"Watermark Mode disabled");
        }
      } else {
        // not in borderless fullscreen mode, so toggle to it
        // Save the current window dimensions, borderless state, clickthrough state, and opacity
        RECT currentWindowRect;
        GetWindowRect(hWnd, &currentWindowRect);
        g_plugin.m_WindowX = currentWindowRect.left;
        g_plugin.m_WindowY = currentWindowRect.top;
        g_plugin.m_WindowWidth = currentWindowRect.right - currentWindowRect.left;
        g_plugin.m_WindowHeight = currentWindowRect.bottom - currentWindowRect.top;
        g_plugin.m_WindowBorderless = borderless;  // Save the current borderless state

        previousClickthrough = clickthrough;  // Save the current clickthrough state
        previousOpacity = g_plugin.fOpacity;

        // Set the window style to borderless
        LONG_PTR style = GetWindowLongPtr(hWnd, GWL_STYLE);
        style &= ~(WS_OVERLAPPEDWINDOW);  // Remove standard window styles
        style |= WS_POPUP;                // Add popup style for borderless
        SetWindowLongPtr(hWnd, GWL_STYLE, style);

        // Set the window position and size to fit the work area. Always-on-top is
        // kept when it was enabled before entering this mode. Watermark Mode has to
        // be topmost, but must not overwrite the user's setting: leaving the mode
        // restores whatever was active before.
        SetWindowPos(
            hWnd,
            (isShiftPressed || g_plugin.m_bAlwaysOnTop) ? HWND_TOPMOST : HWND_NOTOPMOST,
            workArea.left,
            workArea.top,
            workArea.right - workArea.left,
            workArea.bottom - workArea.top,
            SWP_FRAMECHANGED | SWP_NOACTIVATE);

        // If Shift is pressed, enable clickthrough
        if (isShiftPressed) {
          if (!clickthrough) {
            ToggleClickThrough(hWnd);
          }
          g_plugin.fOpacity = g_plugin.m_WindowWatermarkModeOpacity;
          g_plugin.SetOpacity(hWnd);
          // SetLayeredWindowAttributes(hWnd, 0, (BYTE)(g_plugin.m_WindowWatermarkModeOpacity * 255), LWA_ALPHA);
        }

        // m_bAlwaysOnTop is intentionally left untouched: Watermark Mode is temporarily
        // topmost (see above), but the user's always-on-top setting has to survive the
        // round trip through fullscreen.
        borderless = true;
        if (watermarkMode) {
          g_plugin.AddNotification(L"Watermark Mode enabled");
        }
      }
    }
  } catch (const std::exception& e) {
    milkwave.LogException(L"ToggleBorderlessFullscreen", e, true);
  }
}

static void ToggleFullScreen(HWND hwnd) {
  if (g_plugin.IsBorderlessFullscreen(hwnd)) {
    // ShowCursor(TRUE);
    ToggleBorderlessFullscreen(hwnd, false);
  } else if (!fullscreen) {
    ShowCursor(FALSE);

    if (!stretch) {
      lastWindowStyle = GetWindowLong(hwnd, GWL_STYLE);
      lastWindowStyleEx = GetWindowLongW(hwnd, GWL_EXSTYLE);
      lastWindowStyleEx &= ~WS_EX_TOPMOST;
      GetWindowRect(hwnd, &lastRect);
    }

    HMONITOR monitor = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);

    MONITORINFO info;
    info.cbSize = sizeof(MONITORINFO);

    GetMonitorInfoW(monitor, &info);

    int width = info.rcMonitor.right - info.rcMonitor.left;
    int height = info.rcMonitor.bottom - info.rcMonitor.top;

    SetWindowLongW(hwnd, GWL_STYLE, WS_POPUP | WS_VISIBLE);
    SetWindowLongW(hwnd, GWL_EXSTYLE, WS_EX_APPWINDOW);
    SetWindowPos(hwnd, HWND_TOPMOST, info.rcMonitor.left, info.rcMonitor.top, width, height, SWP_DRAWFRAME | SWP_FRAMECHANGED);

    g_plugin.SetVariableBackBuffer(width, height);
    if (!SafeResetDevice()) {
      // Fallback to windowed mode on Reset failure
      fullscreen = false;
      SetWindowLongW(hwnd, GWL_STYLE, lastWindowStyle);
      SetWindowLongW(hwnd, GWL_EXSTYLE, lastWindowStyleEx);
      SetWindowPos(hwnd, g_plugin.m_bAlwaysOnTop ? HWND_TOPMOST : HWND_NOTOPMOST, lastRect.left, lastRect.top,
                   lastRect.right - lastRect.left, lastRect.bottom - lastRect.top,
                   SWP_DRAWFRAME | SWP_FRAMECHANGED);
    }

    SetThreadExecutionState(ES_DISPLAY_REQUIRED | ES_CONTINUOUS | ES_SYSTEM_REQUIRED | ES_AWAYMODE_REQUIRED);
    DragAcceptFiles(hwnd, TRUE);
    fullscreen = true;
  } else {
    ShowCursor(TRUE);

    int x = lastRect.left;
    int y = lastRect.top;
    int width = lastRect.right - lastRect.left;
    int height = lastRect.bottom - lastRect.top;

    g_plugin.SetVariableBackBuffer(width, height);
    SafeResetDevice();

    SetThreadExecutionState(ES_DISPLAY_REQUIRED | ES_SYSTEM_REQUIRED | ES_AWAYMODE_REQUIRED);
    fullscreen = false;

    SetWindowLongW(hwnd, GWL_STYLE, lastWindowStyle);
    SetWindowLongW(hwnd, GWL_EXSTYLE, lastWindowStyleEx);
    SetWindowPos(hwnd, (g_plugin.m_bAlwaysOnTop || borderless) ? HWND_TOPMOST : HWND_NOTOPMOST, lastRect.left, lastRect.top, width, height, SWP_DRAWFRAME | SWP_FRAMECHANGED);
    SetWindowPos(hwnd, 0, 0, 0, 0, 0, SWP_DRAWFRAME | SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOZORDER);
    if (borderless) {
      SetWindowLongW(hwnd, GWL_STYLE, WS_POPUP | WS_VISIBLE);
      SetWindowPos(hwnd, HWND_TOPMOST, x, y, width, height, SWP_DRAWFRAME | SWP_FRAMECHANGED);
    }
  }
  stretch = false;
}

void SetWindowFixedDimensions(HWND hwnd) {
  int windowX = 0;
  int windowY = 0;

  RECT rect;
  if (GetWindowRect(hwnd, &rect)) {
    windowX = rect.left;
    windowY = rect.top;
  }

  // Restore the window to a normal state if minimized or maximized
  ShowWindow(hwnd, SW_RESTORE);

  // Adjust the window size and position
  SetWindowPos(hwnd, HWND_NOTOPMOST, windowX, windowY, g_plugin.m_WindowFixedWidth, g_plugin.m_WindowFixedHeight, SWP_FRAMECHANGED | SWP_NOZORDER | SWP_NOACTIVATE);
}

void ResetWindow(HWND hwnd) {
  // Get the screen dimensions
  int screenWidth = GetSystemMetrics(SM_CXSCREEN);
  int screenHeight = GetSystemMetrics(SM_CYSCREEN);

  int windowWidth = screenWidth / 3;
  int windowHeight = screenHeight / 3;

  int windowX = screenWidth - windowWidth - windowWidth / 4;
  int windowY = windowHeight / 4;

  // Restore the window to a normal state if minimized or maximized
  ShowWindow(hwnd, SW_RESTORE);

  // Remove any transparency or click-through flags
  LONG_PTR exStyle = GetWindowLongPtr(hwnd, GWL_EXSTYLE);
  exStyle &= ~(WS_EX_LAYERED | WS_EX_TRANSPARENT);  // Remove transparency and click-through
  SetWindowLongPtr(hwnd, GWL_EXSTYLE, exStyle);

  // Reset the window style to a standard overlapped window
  SetWindowLongW(hwnd, GWL_STYLE, WS_OVERLAPPEDWINDOW | WS_VISIBLE);

  // Adjust the window size and position
  SetWindowPos(hwnd, HWND_NOTOPMOST, windowX, windowY, windowWidth, windowHeight, SWP_FRAMECHANGED | SWP_NOZORDER | SWP_NOACTIVATE);

  // Ensure the window is fully opaque
  SetLayeredWindowAttributes(hwnd, 0, 255, LWA_ALPHA);

  g_plugin.fOpacity = 1.0f;
  g_plugin.m_WindowBorderless = false;
  borderless = false;
  clickthrough = false;
  fullscreen = false;
}

static void ToggleBorderlessWindow(HWND hwnd) {
  static RECT lastRect = {0};  // Store the previous window position and size
  GetWindowRect(hwnd, &lastRect);
  int x = lastRect.left;
  int y = lastRect.top;
  int width = lastRect.right - lastRect.left;
  int height = lastRect.bottom - lastRect.top;
  GetWindowRect(hwnd, &lastRect);

  static bool wasTransparent = false;  // Track if the window was transparent before toggling

  // Check if the window currently has transparency
  BYTE currentAlpha = 255;  // Default to fully opaque
  DWORD flags = 0;
  COLORREF colorKey = 0;
  if (GetLayeredWindowAttributes(hwnd, &colorKey, &currentAlpha, &flags)) {
    wasTransparent = (flags & LWA_COLORKEY) != 0;  // Check if LWA_COLORKEY is set
  }

  // --- Preserve current topmost state ---
  // Determine if the window is currently topmost
  HWND hInsertAfter = HWND_NOTOPMOST;
  // WS_EX_TOPMOST is 0x00000008L
  LONG_PTR exStyle = GetWindowLongPtr(hwnd, GWL_EXSTYLE);
  if (exStyle & WS_EX_TOPMOST) {
    hInsertAfter = HWND_TOPMOST;
  }

  if (!borderless) {
    // Save the current window position and size

    // Set the window style to borderless
    SetWindowLongW(hwnd, GWL_STYLE, WS_POPUP | WS_VISIBLE);

    // Reapply transparency only if it was present before
    if (wasTransparent) {
      SetLayeredWindowAttributes(hwnd, RGB(0, 0, 0), 255, LWA_COLORKEY);
    }

    SetWindowPos(hwnd, hInsertAfter, x, y, width, height, SWP_DRAWFRAME | SWP_FRAMECHANGED);
    borderless = true;
  } else {
    // Restore the previous window style and position
    SetWindowLongW(hwnd, GWL_STYLE, WS_OVERLAPPEDWINDOW | WS_VISIBLE);

    // Reapply transparency only if it was present before
    if (wasTransparent) {
      SetLayeredWindowAttributes(hwnd, RGB(0, 0, 0), 255, LWA_COLORKEY);
    }

    SetWindowPos(hwnd, hInsertAfter, x, y, width, height, SWP_DRAWFRAME | SWP_FRAMECHANGED);
    borderless = false;
  }
  g_plugin.m_WindowBorderless = borderless;
}

// ===============================================
// Desktop Mode: renders the visualizer as a wallpaper behind the desktop icons.
// The window is re-parented into the Explorer "WorkerW" window that sits behind
// the icon view (same approach as BeatDrop) and stretched across the entire
// virtual screen. Recent Windows builds no longer create that WorkerW (the
// 0x052C request is accepted but ignored), so the window that hosts the icons is
// used as a fallback parent - the render window then becomes its last child and
// stays behind the icons.
// ===============================================

// Set when the host found by FindDesktopWorkerWProc is the icon host itself rather
// than a dedicated wallpaper WorkerW: such a host already has the icon view as a
// child, so the render window has to go to the bottom of its z-order instead of the
// top (a wallpaper WorkerW has no other children).
static bool desktopHostIsDefViewHost = false;

struct DesktopHostSearch {
  HWND host = NULL;
  bool isDefViewHost = false;
};

// Explorer (and other shell components) also create tiny, hidden WorkerW helper windows.
// Only the visible wallpaper WorkerW that covers the desktop may host the render window;
// parenting into a hidden helper makes the visualizer disappear (e.g. after Show Desktop).
static bool IsUsableWallpaperWorker(HWND worker, DWORD shellProcess, const RECT& hostRect) {
  if (worker == NULL || !IsWindowVisible(worker)) {
    return false;
  }
  DWORD workerProcess = 0;
  GetWindowThreadProcessId(worker, &workerProcess);
  if (shellProcess != 0 && workerProcess != shellProcess) {
    return false;
  }
  if (FindWindowExW(worker, NULL, L"SHELLDLL_DefView", NULL) != NULL) {
    return false;
  }
  RECT rect = {0};
  if (!GetWindowRect(worker, &rect)) {
    return false;
  }
  const LONG hostWidth = hostRect.right - hostRect.left;
  const LONG hostHeight = hostRect.bottom - hostRect.top;
  if (hostWidth <= 0 || hostHeight <= 0) {
    return false;
  }
  const LONG left = (std::max)(rect.left, hostRect.left);
  const LONG top = (std::max)(rect.top, hostRect.top);
  const LONG right = (std::min)(rect.right, hostRect.right);
  const LONG bottom = (std::min)(rect.bottom, hostRect.bottom);
  const long long width = (std::max)(0L, right - left);
  const long long height = (std::max)(0L, bottom - top);
  const long long hostArea = static_cast<long long>(hostWidth) * hostHeight;
  return width * height * 4 >= hostArea * 3;
}

static BOOL CALLBACK FindDesktopWorkerWProc(HWND hwnd, LPARAM lParam) {
  const HWND icons = FindWindowExW(hwnd, NULL, L"SHELLDLL_DefView", NULL);
  if (icons == NULL) {
    return TRUE;
  }

  // The wallpaper WorkerW belongs to the same Explorer process as the icon view and sits
  // directly behind the window that hosts the icons. Ignore WorkerW windows owned by other
  // processes, hidden helper WorkerW windows and ones that contain their own icon view.
  DWORD shellProcess = 0;
  GetWindowThreadProcessId(icons, &shellProcess);
  RECT hostRect = {0};
  if (!GetWindowRect(hwnd, &hostRect)) {
    hostRect = {0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN)};
  }
  DesktopHostSearch* search = reinterpret_cast<DesktopHostSearch*>(lParam);
  for (HWND childWorker = FindWindowExW(hwnd, NULL, L"WorkerW", NULL); childWorker != NULL;
       childWorker = FindWindowExW(hwnd, childWorker, L"WorkerW", NULL)) {
    if (IsUsableWallpaperWorker(childWorker, shellProcess, hostRect)) {
      search->host = childWorker;
      search->isDefViewHost = false;
      return FALSE;
    }
  }
  for (HWND worker = hwnd; (worker = FindWindowExW(NULL, worker, L"WorkerW", NULL)) != NULL;) {
    if (IsUsableWallpaperWorker(worker, shellProcess, hostRect)) {
      search->host = worker;
      search->isDefViewHost = false;
      return FALSE;
    }
  }
  // Without a wallpaper WorkerW the icon host itself is the only place left that is
  // still behind the desktop icons.
  search->host = hwnd;
  search->isDefViewHost = true;
  return FALSE;
}

static HWND FindProgramManager();

// Finds the current desktop host, asking Explorer to create the wallpaper WorkerW when it
// is missing (e.g. after a shell restart). Leaves the cached host untouched when none is found.
static HWND FindDesktopHost(bool createWorker) {
  HWND progman = FindProgramManager();
  if (progman != NULL) {
    if (createWorker) {
      SendMessageTimeoutW(progman, 0x052C, 0xD, 0x1, SMTO_ABORTIFHUNG, 1000, NULL);
      SendMessageTimeoutW(progman, 0x052C, 0xD, 0x0, SMTO_ABORTIFHUNG, 1000, NULL);
      SendMessageTimeoutW(progman, 0x052C, 0x0, 0x0, SMTO_ABORTIFHUNG, 1000, NULL);
    }
  }

  DesktopHostSearch search;
  EnumWindows(FindDesktopWorkerWProc, reinterpret_cast<LPARAM>(&search));
  if (search.host != NULL) {
    desktopWorkerW = search.host;
    desktopHostIsDefViewHost = search.isDefViewHost;
  }
  return search.host;
}

static BOOL CALLBACK FindShellDefViewProc(HWND hwnd, LPARAM lParam) {
  HWND defView = FindWindowExW(hwnd, NULL, L"SHELLDLL_DefView", NULL);
  if (defView != NULL) {
    *reinterpret_cast<HWND*>(lParam) = defView;
    return FALSE;
  }
  return TRUE;
}

static BOOL CALLBACK FindProgramManagerProc(HWND hwnd, LPARAM lParam) {
  wchar_t className[32];
  if (GetClassNameW(hwnd, className, _countof(className)) == 0) {
    return TRUE;
  }
  if (wcscmp(className, L"Progman") != 0) {
    return TRUE;
  }
  *reinterpret_cast<HWND*>(lParam) = hwnd;
  return FALSE;
}

// FindWindow is not reliable in every host process, so fall back to enumerating.
static HWND FindProgramManager() {
  HWND progman = FindWindowW(L"Progman", NULL);
  if (progman == NULL) {
    EnumWindows(FindProgramManagerProc, reinterpret_cast<LPARAM>(&progman));
  }
  return progman;
}

// Forces the desktop icon list to repaint above the render window.
static void RefreshDesktopIcons(HWND progman) {
  HWND shellDefView = NULL;
  if (progman != NULL) {
    shellDefView = FindWindowExW(progman, NULL, L"SHELLDLL_DefView", NULL);
  }
  if (shellDefView == NULL) {
    EnumWindows(FindShellDefViewProc, reinterpret_cast<LPARAM>(&shellDefView));
  }
  if (shellDefView == NULL) {
    return;
  }

  HWND listView = FindWindowExW(shellDefView, NULL, L"SysListView32", NULL);
  if (listView != NULL) {
    LRESULT itemCount = SendMessageW(listView, LVM_GETITEMCOUNT, 0, 0);
    if (itemCount > 0) {
      PostMessageW(listView, LVM_REDRAWITEMS, 0, (LPARAM)(itemCount - 1));
    }
  }
  InvalidateRect(shellDefView, NULL, TRUE);
  UpdateWindow(shellDefView);
}

// Desktop Mode cannot be left by clicking the window, so Ctrl+F9 is registered
// as a system-wide hotkey while the mode is active.
static void RegisterDesktopModeHotkey(HWND hwnd) {
  if (desktopModeHotkeyRegistered) {
    return;
  }
  desktopModeHotkeyRegistered =
      RegisterHotKey(hwnd, MW_HOTKEY_DESKTOP_MODE, MOD_CONTROL | MOD_NOREPEAT, VK_F9) != FALSE;
  if (!desktopModeHotkeyRegistered) {
    milkwave.LogInfo(L"Desktop Mode: RegisterHotKey(Ctrl+F9) failed; use the Remote to exit");
  }
  // Shift+F9 changes the covered area from outside the window as well; the render window
  // cannot be focused while it is a child of the desktop.
  desktopModeMonitorHotkeyRegistered =
      RegisterHotKey(hwnd, MW_HOTKEY_DESKTOP_MONITOR_CYCLE, MOD_SHIFT | MOD_NOREPEAT, VK_F9) != FALSE;
  if (!desktopModeMonitorHotkeyRegistered) {
    milkwave.LogInfo(L"Desktop Mode: RegisterHotKey(Shift+F9) failed; cycle with the Remote");
  }
}

static void UnregisterDesktopModeHotkey(HWND hwnd) {
  if (desktopModeHotkeyRegistered) {
    UnregisterHotKey(hwnd, MW_HOTKEY_DESKTOP_MODE);
    desktopModeHotkeyRegistered = false;
  }
  if (desktopModeMonitorHotkeyRegistered) {
    UnregisterHotKey(hwnd, MW_HOTKEY_DESKTOP_MONITOR_CYCLE);
    desktopModeMonitorHotkeyRegistered = false;
  }
}

// ── Taskbar thumbnail toolbar (preset navigation and preset lock) ────────────

// Rasterizes a shape into an icon; isSolid(x, y, size) decides whether a point
// belongs to the shape. 16 sub-samples per pixel give soft edges.
template <typename ShapeFn>
static HICON CreateShapeIcon(int size, ShapeFn isSolid) {
  if (size <= 0) {
    return nullptr;
  }

  BITMAPINFO bitmapInfo = {0};
  bitmapInfo.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
  bitmapInfo.bmiHeader.biWidth = size;
  bitmapInfo.bmiHeader.biHeight = -size;  // top-down
  bitmapInfo.bmiHeader.biPlanes = 1;
  bitmapInfo.bmiHeader.biBitCount = 32;
  bitmapInfo.bmiHeader.biCompression = BI_RGB;

  void* bitmapBits = nullptr;
  HBITMAP colorBitmap = CreateDIBSection(nullptr, &bitmapInfo, DIB_RGB_COLORS, &bitmapBits, nullptr, 0);
  if (colorBitmap == nullptr || bitmapBits == nullptr) {
    if (colorBitmap != nullptr) {
      DeleteObject(colorBitmap);
    }
    return nullptr;
  }

  const int samples = 4;  // 16 sub-samples per pixel for soft edges

  DWORD* pixels = static_cast<DWORD*>(bitmapBits);
  for (int y = 0; y < size; ++y) {
    for (int x = 0; x < size; ++x) {
      int covered = 0;
      for (int sampleY = 0; sampleY < samples; ++sampleY) {
        for (int sampleX = 0; sampleX < samples; ++sampleX) {
          const double px = x + (sampleX + 0.5) / samples;
          const double py = y + (sampleY + 0.5) / samples;
          if (isSolid(px, py, size)) {
            covered++;
          }
        }
      }
      const DWORD alpha = (DWORD)(covered * 255 / (samples * samples));
      pixels[y * size + x] = (alpha << 24) | 0x00FFFFFF;
    }
  }

  // The alpha channel defines the shape; CreateIconIndirect still wants a mask.
  const int maskStride = ((size + 15) / 16) * 2;
  std::vector<BYTE> maskBits((size_t)maskStride * size, 0);
  HBITMAP maskBitmap = CreateBitmap(size, size, 1, 1, maskBits.data());

  ICONINFO iconInfo = {0};
  iconInfo.fIcon = TRUE;
  iconInfo.hbmColor = colorBitmap;
  iconInfo.hbmMask = maskBitmap;
  HICON hIcon = CreateIconIndirect(&iconInfo);

  if (maskBitmap != nullptr) {
    DeleteObject(maskBitmap);
  }
  DeleteObject(colorBitmap);
  return hIcon;
}

static HICON CreatePresetArrowIcon(bool pointLeft, int size) {
  return CreateShapeIcon(size, [pointLeft](double px, double py, double size) {
    const double padding = size / 8.0;
    const double centerY = size / 2.0;
    const double halfHeight = centerY - padding;
    if (!pointLeft) {
      px = size - px;
    }
    // progress 0 is the apex on the left edge, progress 1 the vertical base on
    // the right edge, so the mirrored shape points to the right.
    const double progress = (px - padding) / (size - 2.0 * padding);
    if (progress < 0.0 || progress > 1.0) {
      return false;
    }
    return fabs(py - centerY) <= halfHeight * progress;
  });
}

// A horizontal bar, with a vertical bar added for the "+" button.
static HICON CreateOpacityIcon(bool increase, int size) {
  return CreateShapeIcon(size, [increase](double px, double py, double size) {
    const double center = size * 0.5;
    const double halfLength = size * 0.30;
    const double halfThickness = size * 0.09;
    if (fabs(py - center) <= halfThickness && fabs(px - center) <= halfLength) {
      return true;
    }
    return increase && fabs(px - center) <= halfThickness && fabs(py - center) <= halfLength;
  });
}

static HICON CreatePresetLockIcon(bool locked, int size) {
  return CreateShapeIcon(size, [locked](double px, double py, double size) {
    const double centerX = size * 0.5;
    const double bodyTop = size * 0.44;

    // Body of the padlock.
    if (fabs(px - centerX) <= size * 0.30 && py >= bodyTop && py <= size * 0.86) {
      return true;
    }

    // Shackle: an arc above the body. It is lifted and open on the right while
    // the preset is not locked.
    const double shackleCenterX = locked ? centerX : centerX - size * 0.08;
    const double shackleCenterY = locked ? size * 0.42 : size * 0.30;
    const double dx = px - shackleCenterX;
    const double dy = py - shackleCenterY;
    const double distance = sqrt(dx * dx + dy * dy);
    if (distance < size * 0.13 || distance > size * 0.24) {
      return false;
    }
    if (py <= shackleCenterY) {
      return true;
    }
    // The lower half of the arc forms the legs that reach down into the body;
    // the open shackle keeps only the left one.
    return locked || dx <= 0.0;
  });
}

static void EnsureTaskbarThumbnailIcons() {
  const int iconSize = GetSystemMetrics(SM_CXSMICON);
  if (thumbPrevPresetIcon == nullptr) {
    thumbPrevPresetIcon = CreatePresetArrowIcon(true, iconSize);
  }
  if (thumbNextPresetIcon == nullptr) {
    thumbNextPresetIcon = CreatePresetArrowIcon(false, iconSize);
  }
  if (thumbLockedIcon == nullptr) {
    thumbLockedIcon = CreatePresetLockIcon(true, iconSize);
  }
  if (thumbUnlockedIcon == nullptr) {
    thumbUnlockedIcon = CreatePresetLockIcon(false, iconSize);
  }
  if (thumbOpacityDownIcon == nullptr) {
    thumbOpacityDownIcon = CreateOpacityIcon(false, iconSize);
  }
  if (thumbOpacityUpIcon == nullptr) {
    thumbOpacityUpIcon = CreateOpacityIcon(true, iconSize);
  }
}

static void FillTaskbarOpacityButton(THUMBBUTTON& button, UINT id, HICON icon, bool increase) {
  ZeroMemory(&button, sizeof(button));
  button.iId = id;
  button.dwMask = (THUMBBUTTONMASK)(THB_ICON | THB_TOOLTIP);
  button.dwFlags = THBF_ENABLED;
  button.hIcon = icon;
  wcscpy_s(button.szTip, increase ? L"Increase Opacity" : L"Reduce Opacity");
}

static void FillTaskbarPresetLockButton(THUMBBUTTON& button) {
  const bool locked = g_plugin.m_bPresetLockedByUser;
  ZeroMemory(&button, sizeof(button));
  button.iId = kThumbButtonPresetLock;
  button.dwMask = (THUMBBUTTONMASK)(THB_ICON | THB_TOOLTIP);
  button.dwFlags = THBF_ENABLED;
  button.hIcon = locked ? thumbLockedIcon : thumbUnlockedIcon;
  wcscpy_s(button.szTip, locked ? L"Preset locked - click to unlock" : L"Preset unlocked - click to lock");
}

static void ReleaseTaskbarThumbnailToolbar() {
  if (taskbarList != nullptr) {
    taskbarList->Release();
    taskbarList = nullptr;
  }
  if (thumbPrevPresetIcon != nullptr) {
    DestroyIcon(thumbPrevPresetIcon);
    thumbPrevPresetIcon = nullptr;
  }
  if (thumbNextPresetIcon != nullptr) {
    DestroyIcon(thumbNextPresetIcon);
    thumbNextPresetIcon = nullptr;
  }
  if (thumbLockedIcon != nullptr) {
    DestroyIcon(thumbLockedIcon);
    thumbLockedIcon = nullptr;
  }
  if (thumbUnlockedIcon != nullptr) {
    DestroyIcon(thumbUnlockedIcon);
    thumbUnlockedIcon = nullptr;
  }
  if (thumbOpacityDownIcon != nullptr) {
    DestroyIcon(thumbOpacityDownIcon);
    thumbOpacityDownIcon = nullptr;
  }
  if (thumbOpacityUpIcon != nullptr) {
    DestroyIcon(thumbOpacityUpIcon);
    thumbOpacityUpIcon = nullptr;
  }
  taskbarThumbnailWindow = nullptr;
}

// The taskbar object must not outlive the COM apartment it was created in, so
// the apartment is kept initialized for the rest of the process lifetime.
static bool EnsureTaskbarList() {
  if (taskbarList != nullptr) {
    return true;
  }
  CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
  if (FAILED(CoCreateInstance(CLSID_TaskbarList, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&taskbarList)))) {
    taskbarList = nullptr;
    return false;
  }
  if (FAILED(taskbarList->HrInit())) {
    taskbarList->Release();
    taskbarList = nullptr;
    return false;
  }
  return true;
}

// Called whenever Explorer (re-)creates the taskbar button of a window, which
// happens at startup and every time the button moves between the render window
// and the Desktop Mode controller window.
static void AddTaskbarThumbnailButtons(HWND hwnd) {
  if (!EnsureTaskbarList()) {
    milkwave.LogInfo(L"Taskbar: thumbnail toolbar is not available");
    return;
  }

  EnsureTaskbarThumbnailIcons();

  THUMBBUTTON buttons[5];
  ZeroMemory(buttons, sizeof(buttons));
  buttons[0].iId = kThumbButtonPrevPreset;
  buttons[0].dwMask = (THUMBBUTTONMASK)(THB_ICON | THB_TOOLTIP);
  buttons[0].dwFlags = THBF_ENABLED;
  buttons[0].hIcon = thumbPrevPresetIcon;
  wcscpy_s(buttons[0].szTip, L"Previous preset");

  FillTaskbarOpacityButton(buttons[1], kThumbButtonOpacityDown, thumbOpacityDownIcon, false);
  FillTaskbarPresetLockButton(buttons[2]);
  FillTaskbarOpacityButton(buttons[3], kThumbButtonOpacityUp, thumbOpacityUpIcon, true);

  buttons[4].iId = kThumbButtonNextPreset;
  buttons[4].dwMask = (THUMBBUTTONMASK)(THB_ICON | THB_TOOLTIP);
  buttons[4].dwFlags = THBF_ENABLED;
  buttons[4].hIcon = thumbNextPresetIcon;
  wcscpy_s(buttons[4].szTip, L"Next preset");

  const HRESULT hr = taskbarList->ThumbBarAddButtons(hwnd, (UINT)_countof(buttons), buttons);
  if (FAILED(hr)) {
    // Happens when the taskbar button does not exist yet; the
    // "TaskbarButtonCreated" notification adds the buttons then.
    wchar_t message[160];
    swprintf_s(message, L"Taskbar: adding thumbnail toolbar buttons failed: 0x%08X", hr);
    milkwave.LogInfo(message);
  } else {
    taskbarThumbnailWindow = hwnd;
    taskbarPresetLockButtonLocked = g_plugin.m_bPresetLockedByUser;
    milkwave.LogInfo(L"Taskbar: thumbnail toolbar buttons added");
  }
}

// Used by the Remote's "Opacity +/-" functions; the taskbar opacity buttons
// scale the value instead.
void ChangeWindowOpacityByStep(bool increase) {
  if (renderWindow == nullptr || !IsWindow(renderWindow)) {
    return;
  }

  const float previous = g_plugin.fOpacity;
  float updated = increase ? previous + 0.05f : previous - 0.05f;
  if (updated < 0.05f) {
    updated = 0.05f;
  } else if (updated > 1.0f) {
    updated = 1.0f;
  }
  if (updated == previous) {
    return;
  }

  g_plugin.fOpacity = updated;
  g_plugin.SetOpacity(renderWindow);  // notifies the Remote and shows the percentage
}

// The taskbar opacity buttons scale the value by 20% of the current opacity.
static void ScaleWindowOpacity(bool increase) {
  static constexpr float kMinOpacity = 0.01f;  // same floor as the Shift+mouse wheel shortcut
  static constexpr float kFactor = 0.2f;       // 20% of the current value per click

  if (renderWindow == nullptr || !IsWindow(renderWindow)) {
    return;
  }

  const float previous = g_plugin.fOpacity;
  float updated = increase ? previous * (1.0f + kFactor) : previous * (1.0f - kFactor);
  if (updated < kMinOpacity) {
    updated = kMinOpacity;
  } else if (updated > 1.0f) {
    updated = 1.0f;
  }
  if (updated == previous) {
    return;
  }

  g_plugin.fOpacity = updated;
  g_plugin.SetOpacity(renderWindow);  // notifies the Remote and shows the percentage
}

// The preset lock can also be toggled with '~' or by the Remote, so the lock
// button follows the state instead of only the clicks on the button itself.
static void UpdateTaskbarPresetLockButton() {
  if (taskbarList == nullptr || taskbarThumbnailWindow == nullptr || !IsWindow(taskbarThumbnailWindow)) {
    return;
  }
  if (g_plugin.m_bPresetLockedByUser == taskbarPresetLockButtonLocked) {
    return;
  }

  EnsureTaskbarThumbnailIcons();
  THUMBBUTTON button;
  FillTaskbarPresetLockButton(button);
  if (SUCCEEDED(taskbarList->ThumbBarUpdateButtons(taskbarThumbnailWindow, 1, &button))) {
    taskbarPresetLockButtonLocked = g_plugin.m_bPresetLockedByUser;
  }
}

// Returns true when the command came from the thumbnail toolbar.
static bool HandleTaskbarThumbnailButton(UINT buttonId) {
  switch (buttonId) {
    case kThumbButtonPrevPreset:
      if (!g_plugin.m_bPresetLockedByCode) {
        g_plugin.PrevPreset(g_plugin.m_fBlendTimeUser);
      }
      return true;
    case kThumbButtonNextPreset:
      if (!g_plugin.m_bPresetLockedByCode) {
        g_plugin.NextPreset(g_plugin.m_fBlendTimeUser);
      }
      return true;
    case kThumbButtonPresetLock:
      g_plugin.TogglePresetLock();
      UpdateTaskbarPresetLockButton();
      return true;
    case kThumbButtonOpacityDown:
      ScaleWindowOpacity(false);
      return true;
    case kThumbButtonOpacityUp:
      ScaleWindowOpacity(true);
      return true;
    default:
      return false;
  }
}

static LRESULT CALLBACK DesktopControllerWndProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
  if (taskbarButtonCreatedMessage != 0 && uMsg == taskbarButtonCreatedMessage) {
    AddTaskbarThumbnailButtons(hWnd);
    return 0;
  }
  if (uMsg == WM_COMMAND && HIWORD(wParam) == THBN_CLICKED && HandleTaskbarThumbnailButton(LOWORD(wParam))) {
    return 0;
  }

  switch (uMsg) {
    case WM_KEYDOWN:
    case WM_KEYUP:
    case WM_SYSKEYDOWN:
    case WM_SYSKEYUP:
      // Desktop Mode makes the render window a non-activatable child of the desktop, so it can
      // never take the keyboard focus by itself (SetFocus is refused for it). The taskbar button
      // belongs to this controller window, so when the user selects the visualizer there, hand
      // the keys over to the render window and the usual shortcuts (F1, Ctrl+Q, Ctrl+F9, ...)
      // work as expected.
      if (desktopControllerOwner != nullptr && IsWindow(desktopControllerOwner)) {
        PostMessageW(desktopControllerOwner, uMsg, wParam, lParam);
      }
      return 0;
    case WM_CHAR:
    case WM_SYSCHAR:
      // Not forwarded: the render window's message loop translates the forwarded WM_KEYDOWN
      // into its own WM_CHAR, so passing the character message on top of it made every character
      // key fire twice (pressing R toggled the preset order twice and only re-displayed the
      // unchanged value).
      return 0;
    case WM_DISPLAYCHANGE:
      // Desktop Mode makes the render window a child of the desktop, so the broadcast no longer
      // reaches it. Forward it, e.g. to fall back to the primary monitor when one is unplugged.
      if (desktopControllerOwner != nullptr && IsWindow(desktopControllerOwner)) {
        PostMessageW(desktopControllerOwner, uMsg, wParam, lParam);
      }
      return 0;
    case WM_CLOSE: {
      // The taskbar's "Close window" must close the visualizer, not just the
      // invisible controller window.
      if (desktopControllerOwner != nullptr && IsWindow(desktopControllerOwner)) {
        PostMessageW(desktopControllerOwner, WM_CLOSE, 0, 0);
      } else {
        DestroyWindow(hWnd);
      }
      return 0;
    }
    case WM_DESTROY:
      desktopControllerWindow = nullptr;
      if (taskbarThumbnailWindow == hWnd) {
        taskbarThumbnailWindow = nullptr;
      }
      return 0;
    default:
      break;
  }

  return DefWindowProcW(hWnd, uMsg, wParam, lParam);
}

// Creates the tiny invisible top-level window that keeps the taskbar button
// while the render window is re-parented into the WorkerW.
static void EnsureDesktopControllerWindow(HWND mainWindow) {
  if (desktopControllerWindow != nullptr) {
    return;
  }

  HINSTANCE instance = (HINSTANCE)GetWindowLongPtrW(mainWindow, GWLP_HINSTANCE);
  if (!desktopControllerClassRegistered) {
    WNDCLASSW wc = {0};
    wc.lpfnWndProc = DesktopControllerWndProc;
    wc.hInstance = instance;
    wc.hIcon = icon != nullptr ? icon : LoadIconW(instance, MAKEINTRESOURCEW(IDI_PLUGIN_ICON));
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.lpszClassName = kDesktopControllerClass;
    if (RegisterClassW(&wc) != 0 || GetLastError() == ERROR_CLASS_ALREADY_EXISTS) {
      desktopControllerClassRegistered = true;
    }
  }
  if (!desktopControllerClassRegistered) {
    return;
  }

  wchar_t title[256] = L"Milkwave Visualizer";
  GetWindowTextW(mainWindow, title, _countof(title));

  desktopControllerOwner = mainWindow;
  // No WS_EX_NOACTIVATE: the user may pick the visualizer in the taskbar while Desktop Mode is
  // active, and this window has to take the focus so the keyboard shortcuts can be forwarded.
  desktopControllerWindow = CreateWindowExW(
      WS_EX_APPWINDOW | WS_EX_LAYERED | WS_EX_TRANSPARENT,
      kDesktopControllerClass, title, WS_POPUP,
      0, 0, 1, 1, nullptr, nullptr, instance, nullptr);
  if (desktopControllerWindow != nullptr) {
    SetLayeredWindowAttributes(desktopControllerWindow, 0, 0, LWA_ALPHA);
    ShowWindow(desktopControllerWindow, SW_SHOWNOACTIVATE);
    wchar_t message[128];
    swprintf_s(message, L"Desktop Mode: controller window 0x%p created", desktopControllerWindow);
    milkwave.LogInfo(message);
  } else {
    wchar_t message[128];
    swprintf_s(message, L"Desktop Mode: controller window could not be created (err=%lu)", GetLastError());
    milkwave.LogInfo(message);
  }
}

static void DestroyDesktopControllerWindow() {
  if (desktopControllerWindow != nullptr && IsWindow(desktopControllerWindow)) {
    DestroyWindow(desktopControllerWindow);  // WM_DESTROY clears the handle
  }
  desktopControllerWindow = nullptr;
  desktopControllerOwner = nullptr;
}

// Adds the taskbar button's right-click menu entries (jump list tasks):
// "Flash Info", "Desktop Mode", "Watermark Mode" and "Open Milkwave Remote". Clicking
// one starts this exe again with "--<action>=<pid>"; that instance forwards the action over the
// pipe and exits, see ForwardJumpListTask().
static void BuildTaskbarJumpList() {
  HRESULT hrCom = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
  const bool comInitializedHere = SUCCEEDED(hrCom);

  wchar_t exePath[MAX_PATH] = {0};
  HRESULT hr = E_FAIL;
  if (GetModuleFileNameW(nullptr, exePath, MAX_PATH) != 0) {
    ICustomDestinationList* pDestList = nullptr;
    hr = CoCreateInstance(CLSID_DestinationList, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&pDestList));
    if (SUCCEEDED(hr)) {
      UINT minSlots = 0;
      IObjectArray* pRemoved = nullptr;
      hr = pDestList->BeginList(&minSlots, IID_PPV_ARGS(&pRemoved));
      if (SUCCEEDED(hr)) {
        IObjectCollection* pTasks = nullptr;
        hr = CoCreateInstance(CLSID_EnumerableObjectCollection, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&pTasks));
        if (SUCCEEDED(hr)) {
          // The Remote shows its own icon when the executable is found next to
          // the visualizer.
          std::wstring remoteExePath;
          const bool hasRemoteExe = MilkwaveRemoteFindExecutable(remoteExePath);

          const struct {
            const wchar_t* title;
            const wchar_t* argumentPrefix;
            const wchar_t* iconPath;
          } jumpListTasks[] = {
              {L"Flash Info", kFlashInfoJumpListArgument, exePath},
              {L"Desktop Mode", kDesktopModeJumpListArgument, exePath},
              {L"Watermark Mode", kWatermarkModeJumpListArgument, exePath},
              {L"Open Milkwave Remote", kOpenRemoteJumpListArgument, hasRemoteExe ? remoteExePath.c_str() : exePath},
          };

          for (const auto& jumpListTask : jumpListTasks) {
            IShellLinkW* pLink = nullptr;
            hr = CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&pLink));
            if (FAILED(hr)) {
              break;
            }

            wchar_t arguments[64];
            swprintf_s(arguments, L"%ls%u", jumpListTask.argumentPrefix, GetCurrentProcessId());
            pLink->SetPath(exePath);
            pLink->SetArguments(arguments);
            pLink->SetIconLocation(jumpListTask.iconPath, 0);

            IPropertyStore* pProperties = nullptr;
            if (SUCCEEDED(pLink->QueryInterface(IID_PPV_ARGS(&pProperties)))) {
              PROPVARIANT title;
              if (SUCCEEDED(InitPropVariantFromString(jumpListTask.title, &title))) {
                HRESULT hrSetValue = pProperties->SetValue(PKEY_Title, title);
                if (FAILED(hrSetValue)) {
                  wchar_t message[128];
                  swprintf_s(message, L"Taskbar: PKEY_Title SetValue failed: 0x%08X", hrSetValue);
                  milkwave.LogInfo(message);
                }
                PropVariantClear(&title);
              }
              HRESULT hrCommit = pProperties->Commit();
              if (FAILED(hrCommit)) {
                wchar_t message[128];
                swprintf_s(message, L"Taskbar: property store Commit failed: 0x%08X", hrCommit);
                milkwave.LogInfo(message);
              }
              pProperties->Release();
            }
            hr = pTasks->AddObject(pLink);
            pLink->Release();
            if (FAILED(hr)) {
              break;
            }
          }

          if (SUCCEEDED(hr)) {
            IObjectArray* pTaskArray = nullptr;
            if (SUCCEEDED(pTasks->QueryInterface(IID_PPV_ARGS(&pTaskArray)))) {
              hr = pDestList->AddUserTasks(pTaskArray);
              pTaskArray->Release();
            }
          }
          pTasks->Release();
        }
        if (SUCCEEDED(hr)) {
          hr = pDestList->CommitList();
        }
      }
      if (pRemoved != nullptr) {
        pRemoved->Release();
      }
      pDestList->Release();
    }
  }

  if (FAILED(hr)) {
    milkwave.LogInfo(L"Taskbar: jump list tasks could not be registered");
  }
  if (comInitializedHere) {
    CoUninitialize();
  }
}

// Hands the keyboard back to the render window once it is a normal, activatable window again.
// Deliberately without AttachThreadInput: attaching to another application's input queue can
// block (it does so for Explorer's), and the hand-over to the controller window in
// ToggleDesktopMode keeps the foreground in this process, so SetForegroundWindow is granted.
static void ActivateVisualizerWindow(HWND hWnd) {
  SetForegroundWindow(hWnd);
  SetFocus(hWnd);
}

// Area covered by Desktop Mode: the whole virtual desktop (all monitors), the primary monitor or
// a specific monitor - see [Milkwave] DesktopModeMonitors.
struct DesktopModeMonitorSearch {
  const wchar_t* deviceName;
  HMONITOR monitor;
};

static BOOL CALLBACK FindDesktopModeMonitorProc(HMONITOR monitor, HDC, LPRECT, LPARAM data) {
  auto* search = reinterpret_cast<DesktopModeMonitorSearch*>(data);
  MONITORINFOEXW info = {sizeof(MONITORINFOEXW)};
  if (GetMonitorInfoW(monitor, &info) && _wcsicmp(info.szDevice, search->deviceName) == 0) {
    search->monitor = monitor;
    return FALSE;
  }
  return TRUE;
}

HMONITOR FindDesktopModeMonitor(const std::wstring& deviceName) {
  if (deviceName.empty()) {
    return nullptr;
  }
  DesktopModeMonitorSearch search = {deviceName.c_str(), nullptr};
  EnumDisplayMonitors(nullptr, nullptr, FindDesktopModeMonitorProc, reinterpret_cast<LPARAM>(&search));
  return search.monitor;
}

static BOOL CALLBACK CollectDesktopModeMonitorProc(HMONITOR monitor, HDC, LPRECT, LPARAM data) {
  auto* devices = reinterpret_cast<std::vector<std::wstring>*>(data);
  MONITORINFOEXW info = {sizeof(MONITORINFOEXW)};
  if (GetMonitorInfoW(monitor, &info)) {
    devices->emplace_back(info.szDevice);
  }
  return TRUE;
}

std::vector<std::wstring> GetDesktopModeMonitorDevices() {
  std::vector<std::wstring> devices;
  EnumDisplayMonitors(nullptr, nullptr, CollectDesktopModeMonitorProc, reinterpret_cast<LPARAM>(&devices));
  return devices;
}

// Human readable monitor name for notifications, e.g. "DELL U2412M".
std::wstring GetDesktopModeMonitorDisplayName(const std::wstring& deviceName) {
  DISPLAY_DEVICEW displayDevice = {sizeof(DISPLAY_DEVICEW)};
  if (!deviceName.empty() && EnumDisplayDevicesW(deviceName.c_str(), 0, &displayDevice, 0) &&
      displayDevice.DeviceString[0] != L'\0') {
    return displayDevice.DeviceString;
  }
  return deviceName;
}

static void GetDesktopModeRect(RECT* rect) {
  HMONITOR monitor = nullptr;
  switch (g_plugin.m_DesktopModeMonitor) {
    case DESKTOP_MODE_MONITOR_PRIMARY:
      monitor = MonitorFromPoint(POINT{0, 0}, MONITOR_DEFAULTTOPRIMARY);
      break;
    case DESKTOP_MODE_MONITOR_SPECIFIC:
      // A monitor that is not connected anymore falls back to the primary monitor.
      monitor = FindDesktopModeMonitor(g_plugin.m_DesktopModeMonitorDevice);
      if (monitor == nullptr) {
        monitor = MonitorFromPoint(POINT{0, 0}, MONITOR_DEFAULTTOPRIMARY);
      }
      break;
    default:
      break;
  }

  if (monitor != nullptr) {
    MONITORINFO info = {sizeof(MONITORINFO)};
    if (GetMonitorInfoW(monitor, &info)) {
      *rect = info.rcMonitor;
      return;
    }
  }

  rect->left = GetSystemMetrics(SM_XVIRTUALSCREEN);
  rect->top = GetSystemMetrics(SM_YVIRTUALSCREEN);
  rect->right = rect->left + GetSystemMetrics(SM_CXVIRTUALSCREEN);
  rect->bottom = rect->top + GetSystemMetrics(SM_CYVIRTUALSCREEN);
}

// Makes sure the render window is a child of the current desktop host. Explorer may replace
// its desktop windows on wallpaper or work-area changes and shell restarts, which detaches
// the renderer from the new desktop layer.
static bool EnsureDesktopHost(HWND hWnd, bool* reattached) {
  if (reattached) {
    *reattached = false;
  }

  // Resolve the current desktop host on every refresh: Explorer can create a new desktop
  // layer while an older WorkerW window still exists (e.g. on wallpaper changes).
  HWND host = FindDesktopHost(false);
  if (host == nullptr) {
    if (desktopWorkerW != nullptr && IsWindow(desktopWorkerW) && GetParent(hWnd) == desktopWorkerW) {
      return true;
    }
    host = FindDesktopHost(true);
    if (host == nullptr) {
      return false;
    }
  }
  if (GetParent(hWnd) == host) {
    return true;
  }

  const LONG_PTR style = GetWindowLongPtrW(hWnd, GWL_STYLE);
  const LONG_PTR exStyle = GetWindowLongPtrW(hWnd, GWL_EXSTYLE);
  const bool needChildStyles = (style & WS_CHILD) == 0;
  if (needChildStyles) {
    SetWindowLongPtrW(hWnd, GWL_STYLE, WS_VISIBLE | WS_CHILD | WS_CLIPSIBLINGS);
    SetWindowLongPtrW(hWnd, GWL_EXSTYLE, WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_LAYERED);
    SetLayeredWindowAttributes(hWnd, 0, 255, LWA_ALPHA);
  }
  SetParent(hWnd, host);
  if (GetParent(hWnd) != host) {
    milkwave.LogInfo(L"Desktop Mode: failed to re-attach to the desktop window");
    if (needChildStyles) {
      SetWindowLongPtrW(hWnd, GWL_STYLE, style);
      SetWindowLongPtrW(hWnd, GWL_EXSTYLE, exStyle);
    }
    return false;
  }

  milkwave.LogInfo(desktopHostIsDefViewHost
                       ? L"Desktop Mode: using the desktop icon host (no wallpaper WorkerW)"
                       : L"Desktop Mode: using the wallpaper WorkerW");
  if (reattached) {
    *reattached = true;
  }
  return true;
}

// Moves/resizes the render window to the current Desktop Mode area, e.g. after the monitor
// setting was changed while Desktop Mode is active. Also re-attaches the window when Explorer
// replaced the desktop host.
void RefreshDesktopMode(HWND hWnd) {
  if (!g_plugin.m_bDesktopMode || hWnd == nullptr || !IsWindow(hWnd)) {
    return;
  }

  try {
    bool reattached = false;
    if (!EnsureDesktopHost(hWnd, &reattached)) {
      return;
    }

    RECT rect = {0};
    GetDesktopModeRect(&rect);
    const int width = rect.right - rect.left;
    const int height = rect.bottom - rect.top;
    if (width <= 0 || height <= 0) {
      return;
    }

    RECT current = {0};
    const LONG_PTR style = GetWindowLongPtrW(hWnd, GWL_STYLE);
    const bool rectKnown = GetWindowRect(hWnd, &current) != 0;
    if (!reattached && (style & WS_VISIBLE) != 0 && rectKnown &&
        current.left == rect.left && current.top == rect.top &&
        current.right == rect.right && current.bottom == rect.bottom) {
      return;
    }

    POINT origin = {rect.left, rect.top};
    if (!ScreenToClient(desktopWorkerW, &origin)) {
      return;
    }

    // Re-attaching to a new desktop host only moves the window. The size did not change, so the
    // swap chain and everything else in the default pool stays valid: a device reset here (the
    // desktop host can change a few times while Explorer rebuilds its desktop windows) would
    // rebuild the whole render state while a preset is playing.
    const bool sizeChanged = !rectKnown ||
        (current.right - current.left) != width || (current.bottom - current.top) != height;
    if (sizeChanged) {
      g_plugin.SetVariableBackBuffer(width, height);
      SafeResetDevice();
    }
    SetWindowPos(hWnd, desktopHostIsDefViewHost ? HWND_BOTTOM : HWND_TOP, origin.x, origin.y, width, height,
                 SWP_FRAMECHANGED | SWP_NOACTIVATE | SWP_SHOWWINDOW);
    g_plugin.ApplyWindowOpacity(hWnd, g_plugin.fOpacity);
    opacityReapplyPending = true;
    RefreshDesktopIcons(FindProgramManager());
  } catch (const std::exception& e) {
    milkwave.LogException(L"RefreshDesktopMode", e, true);
  }
}

// Stores a new Desktop Mode area, persists it, announces it and applies it right away when
// Desktop Mode is active. The Remote's "Desktop Mode" combo shows the same notification.
void ApplyDesktopModeMonitor(HWND hwnd, int mode, const std::wstring& device) {
  std::wstring monitorDevice = device;
  if (mode == DESKTOP_MODE_MONITOR_SPECIFIC && FindDesktopModeMonitor(monitorDevice) == nullptr) {
    // The monitor was disconnected (or never was there): fall back to the primary monitor.
    mode = DESKTOP_MODE_MONITOR_PRIMARY;
  }
  if (mode != DESKTOP_MODE_MONITOR_PRIMARY && mode != DESKTOP_MODE_MONITOR_SPECIFIC) {
    mode = DESKTOP_MODE_MONITOR_ALL;
  }
  if (mode != DESKTOP_MODE_MONITOR_SPECIFIC) {
    monitorDevice.clear();
  }

  g_plugin.m_DesktopModeMonitor = mode;
  g_plugin.m_DesktopModeMonitorDevice = monitorDevice;
  WritePrivateProfileStringW(L"Milkwave", L"DesktopModeMonitors",
                             GetDesktopModeMonitorSettingName(mode, monitorDevice).c_str(),
                             g_plugin.GetConfigIniFile());
  switch (mode) {
    case DESKTOP_MODE_MONITOR_PRIMARY:
      g_plugin.AddNotification(L"Desktop Mode covers the primary monitor");
      break;
    case DESKTOP_MODE_MONITOR_SPECIFIC: {
      std::wstring notification = L"Desktop Mode covers " + GetDesktopModeMonitorDisplayName(monitorDevice);
      g_plugin.AddNotification(notification.data());
      break;
    }
    default:
      g_plugin.AddNotification(L"Desktop Mode covers all monitors");
      break;
  }
  RefreshDesktopMode(hwnd);
  g_plugin.SendSettingsInfoToMilkwaveRemote();
}

// Shift+F9: all monitors -> primary monitor -> each connected monitor -> all monitors.
void CycleDesktopModeMonitor(HWND hwnd) {
  const std::vector<std::wstring> devices = GetDesktopModeMonitorDevices();
  switch (g_plugin.m_DesktopModeMonitor) {
    case DESKTOP_MODE_MONITOR_ALL:
      ApplyDesktopModeMonitor(hwnd, DESKTOP_MODE_MONITOR_PRIMARY);
      return;
    case DESKTOP_MODE_MONITOR_PRIMARY:
      if (!devices.empty()) {
        ApplyDesktopModeMonitor(hwnd, DESKTOP_MODE_MONITOR_SPECIFIC, devices.front());
      } else {
        ApplyDesktopModeMonitor(hwnd, DESKTOP_MODE_MONITOR_ALL);
      }
      return;
    case DESKTOP_MODE_MONITOR_SPECIFIC: {
      const auto current = std::find(devices.begin(), devices.end(), g_plugin.m_DesktopModeMonitorDevice);
      const auto next = (current != devices.end()) ? current + 1 : devices.end();
      if (next != devices.end()) {
        ApplyDesktopModeMonitor(hwnd, DESKTOP_MODE_MONITOR_SPECIFIC, *next);
      } else {
        ApplyDesktopModeMonitor(hwnd, DESKTOP_MODE_MONITOR_ALL);
      }
      return;
    }
    default:
      ApplyDesktopModeMonitor(hwnd, DESKTOP_MODE_MONITOR_ALL);
      return;
  }
}

static void ToggleDesktopMode(HWND hWnd, bool updatePersistedState = true, bool quiet = false) {
  try {
    if (!g_plugin.m_bDesktopMode) {
      // Desktop Mode replaces the wallpaper, so leave the exclusive display
      // modes first and remember the current window and transparency state.
      if (fullscreen) {
        ToggleFullScreen(hWnd);
      } else if (g_plugin.IsBorderlessFullscreen(hWnd)) {
        ToggleBorderlessFullscreen(hWnd, false);
      }
      if (stretch) {
        ToggleStretch(hWnd);
      }

      // Ask Explorer to (re-)create the WorkerW window behind the icons.
      HWND progman = FindProgramManager();
      desktopWorkerW = nullptr;
      desktopHostIsDefViewHost = false;
      desktopWorkerW = FindDesktopHost(true);
      if (desktopWorkerW == NULL) {
        milkwave.LogInfo(L"Desktop Mode: desktop icon host window not found");
        if (!quiet) {
          g_plugin.AddError(L"Desktop Mode failed: desktop window not found", 5.0f, ERR_MISC, false);
        }
        return;
      }
      milkwave.LogInfo(desktopHostIsDefViewHost
                           ? L"Desktop Mode: using the desktop icon host (no wallpaper WorkerW)"
                           : L"Desktop Mode: using the wallpaper WorkerW");

      GetWindowRect(hWnd, &g_plugin.m_desktop_lastRect);
      g_plugin.m_desktop_lastStyle = GetWindowLongPtrW(hWnd, GWL_STYLE);
      g_plugin.m_desktop_lastStyleEx = GetWindowLongPtrW(hWnd, GWL_EXSTYLE);
      desktopModePreviousOpacity = g_plugin.fOpacity;
      desktopModePreviousClickthrough = clickthrough;
      // The TranspaMode flag can lag behind the window (changing the opacity switches the
      // window back to alpha transparency), so the window state decides.
      desktopModePreviousColorKey = IsWindowColorKey(hWnd);
      TranspaMode = desktopModePreviousColorKey;

      if (clickthrough) {
        ToggleClickThrough(hWnd);
      }
      if (TranspaMode) {
        TranspaMode = false;
        ToggleTransparency(hWnd);
      }
      g_plugin.fOpacity = g_plugin.m_WindowDesktopModeOpacity;

      // Keep the application in the taskbar while the render window becomes a
      // child of the WorkerW.
      EnsureDesktopControllerWindow(hWnd);

      // Area covered by Desktop Mode ([Milkwave] DesktopModeMonitors), evaluated before the
      // window is re-parented into the desktop.
      RECT desktopRect = {0};
      GetDesktopModeRect(&desktopRect);
      const int width = desktopRect.right - desktopRect.left;
      const int height = desktopRect.bottom - desktopRect.top;
      POINT origin = {desktopRect.left, desktopRect.top};
      ScreenToClient(desktopWorkerW, &origin);

      SetWindowLongPtrW(hWnd, GWL_STYLE, WS_VISIBLE | WS_CHILD | WS_CLIPSIBLINGS);
      SetWindowLongPtrW(hWnd, GWL_EXSTYLE, WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_LAYERED);
      // Set before the opacity is applied, so that it is stored as the Desktop Mode value.
      g_plugin.m_bDesktopMode = true;
      SetParent(hWnd, desktopWorkerW);

      g_plugin.SetVariableBackBuffer(width, height);
      SafeResetDevice();
      // A wallpaper WorkerW has no other children, so the render window can go on top of
      // it; inside the icon host it has to stay below the icon view.
      SetWindowPos(hWnd, desktopHostIsDefViewHost ? HWND_BOTTOM : HWND_TOP, origin.x, origin.y, width, height,
                   SWP_FRAMECHANGED | SWP_NOACTIVATE | SWP_SHOWWINDOW);

      // Re-parenting and the device reset above leave the layered window opaque, so
      // the opacity has to be applied once they are done. Setting it earlier only
      // takes effect after the value is changed again.
      if (g_plugin.m_WindowDesktopModeOpacity < 1.0f) {
        g_plugin.SetOpacity(hWnd);  // also updates the Remote and shows the percentage
      } else {
        g_plugin.ApplyWindowOpacity(hWnd, 1.0f);
      }
      opacityReapplyPending = true;

      RefreshDesktopIcons(progman);

      if (updatePersistedState) {
        g_plugin.m_WindowDesktopMode = true;
      }
      RegisterDesktopModeHotkey(hWnd);
      SetTimer(hWnd, IDT_DESKTOP_MODE_WATCHDOG, 1000, NULL);
      g_plugin.AddNotification(L"Desktop Mode enabled (Ctrl+F9 to exit)");
    } else {
      // Leaving Desktop Mode always gives the keyboard back to the window once it is back, no
      // matter how the switch was triggered. Windows only grants that to a process that owns the
      // foreground, received the last input event or was allowed to take it (the taskbar's jump
      // list passes that right on, see ForwardJumpListTask), so the attempts below can still be
      // refused - they are not harmful then.
      UnregisterDesktopModeHotkey(hWnd);
      KillTimer(hWnd, IDT_DESKTOP_MODE_REFRESH);
      KillTimer(hWnd, IDT_DESKTOP_MODE_WATCHDOG);
      // Leave Desktop Mode before the device reset below, so that nothing applies the
      // Desktop Mode alpha after the switch back, and restore the normal opacity first.
      g_plugin.m_bDesktopMode = false;
      if (updatePersistedState) {
        g_plugin.m_WindowDesktopMode = false;
      }
      const bool opacityChanged = (g_plugin.fOpacity != desktopModePreviousOpacity);
      g_plugin.fOpacity = desktopModePreviousOpacity;

      SetParent(hWnd, NULL);
      desktopWorkerW = nullptr;
      desktopHostIsDefViewHost = false;

      SetWindowLongPtrW(hWnd, GWL_STYLE, g_plugin.m_desktop_lastStyle);
      SetWindowLongPtrW(hWnd, GWL_EXSTYLE, g_plugin.m_desktop_lastStyleEx);

      const int width = g_plugin.m_desktop_lastRect.right - g_plugin.m_desktop_lastRect.left;
      const int height = g_plugin.m_desktop_lastRect.bottom - g_plugin.m_desktop_lastRect.top;
      g_plugin.SetVariableBackBuffer(width, height);
      SafeResetDevice();
      SetWindowPos(hWnd, HWND_TOP, g_plugin.m_desktop_lastRect.left, g_plugin.m_desktop_lastRect.top,
                   width, height, SWP_FRAMECHANGED);

      // The controller has to outlive the switch. It is the only window of this process that can
      // still be activated once the render window is hidden for the surface rebuild below: if it
      // were destroyed here, the process would be left without any foreground window, and Win32
      // no longer grants it the foreground when the window comes back - the keys keep going to
      // the desktop or the taskbar, which beep on every key press. Hand the foreground to the
      // controller before the window goes away; the reshow timer activates the render window and
      // only then destroys the controller.
      if (desktopControllerWindow != nullptr && IsWindow(desktopControllerWindow)) {
        SetForegroundWindow(desktopControllerWindow);
        SetFocus(desktopControllerWindow);
      } else {
        DestroyDesktopControllerWindow();
      }
      AddTaskbarThumbnailButtons(hWnd);

      if (g_plugin.m_bAlwaysOnTop) {
        g_plugin.ToggleAlwaysOnTop(hWnd);
      }
      if (desktopModePreviousClickthrough && !clickthrough) {
        ToggleClickThrough(hWnd);
      }
      // The Desktop Mode alpha must not survive the switch back, even when the normal
      // opacity happens to have the same value. When the restored state does not need the
      // layered style any more (100% opacity, no click-through, no colour key), the style
      // is dropped, which is what makes the window opaque again instead of leaving it
      // blended with the desktop.
      g_plugin.ApplyWindowOpacity(hWnd, g_plugin.fOpacity);
      if (opacityChanged) {
        g_plugin.SetOpacity(hWnd);  // also updates the Remote and shows the percentage
      }
      // Transparency Mode (colour key: black becomes transparent) is only restored when
      // the window really used it before Desktop Mode, or when it was switched on while
      // in Desktop Mode. Otherwise the window keeps the alpha transparency that matches
      // the opacity setting.
      if (desktopModePreviousColorKey || TranspaMode) {
        TranspaMode = true;
        ToggleTransparency(hWnd);
      }

      // The Desktop Mode alpha is baked into the window surface while the window is layered,
      // and it survives everything that happened afterwards so far: hiding/showing, the
      // device reset, style changes and further opacity changes - the window stayed
      // translucent even when a higher opacity was set again. Dropping the layered style
      // *before* the window is hidden makes Windows build the next surface without that
      // alpha; the opacity (and with it the layered style for values below 100%) is applied
      // again once the window is back, see IDT_DESKTOP_MODE_RESHOW.
      LONG_PTR exStyle = GetWindowLongPtrW(hWnd, GWL_EXSTYLE);
      if ((exStyle & WS_EX_LAYERED) != 0) {
        SetWindowLongPtrW(hWnd, GWL_EXSTYLE, exStyle & ~WS_EX_LAYERED);
        SetWindowPos(hWnd, NULL, 0, 0, 0, 0,
                     SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
      }
      if (IsWindowVisible(hWnd)) {
        ShowWindow(hWnd, SW_HIDE);
      }
      SetTimer(hWnd, IDT_DESKTOP_MODE_RESHOW, DESKTOP_MODE_RESHOW_DELAY_MS, NULL);
      // Only now: while the window is hidden the render thread stalls on presenting to it,
      // so this lands after the window has been shown again.
      opacityReapplyPending = true;

      g_plugin.AddNotification(L"Desktop Mode disabled");

      // Force the desktop to repaint its wallpaper.
      SystemParametersInfoW(SPI_SETDESKWALLPAPER, 0, NULL, SPIF_SENDCHANGE);
    }
  } catch (const std::exception& e) {
    milkwave.LogException(L"ToggleDesktopMode", e, true);
  }
}

// Watermark Mode is a top-level borderless fullscreen state, so it cannot be entered while
// Desktop Mode has the render window parented into the desktop as a hidden, non-activatable
// child. Leave Desktop Mode first and run the switch once the window is back: leaving it is
// not finished before IDT_DESKTOP_MODE_RESHOW shows the restored window again.
static void ToggleWatermarkMode(HWND hWnd) {
  if (pendingWatermarkMode) {
    // A switch is already waiting for the window to come back from Desktop Mode; a second
    // request cancels it, so the window stays a normal window.
    pendingWatermarkMode = false;
    return;
  }
  if (g_plugin.m_bDesktopMode) {
    pendingWatermarkMode = true;
    ToggleDesktopMode(hWnd);
    if (g_plugin.m_bDesktopMode) {
      // Desktop Mode could not be left (no desktop host window); do not stack the
      // fullscreen switch on top of it.
      pendingWatermarkMode = false;
    }
    return;
  }
  ToggleBorderlessFullscreen(hWnd, true);
}

HRESULT GetDefaultAudioDeviceName(IMMDevice** ppMMDevice, std::wstring* m_szAudioDeviceDisplayName) {
  HRESULT hr = S_OK;
  IMMDeviceEnumerator* pMMDeviceEnumerator;

  // activate a device enumerator
  hr = CoCreateInstance(
      __uuidof(MMDeviceEnumerator), NULL, CLSCTX_ALL,
      __uuidof(IMMDeviceEnumerator),
      (void**)&pMMDeviceEnumerator);
  if (FAILED(hr)) {
    ERR(L"CoCreateInstance(IMMDeviceEnumerator) failed: hr = 0x%08x", hr);
    return hr;
  }
  ReleaseOnExit releaseMMDeviceEnumerator(pMMDeviceEnumerator);

  // get the default render endpoint
  hr = pMMDeviceEnumerator->GetDefaultAudioEndpoint(eRender, eConsole, ppMMDevice);
  if (FAILED(hr)) {
    ERR(L"IMMDeviceEnumerator::GetDefaultAudioEndpoint failed: hr = 0x%08x", hr);
    return hr;
  }

  // open the property store on that device
  IPropertyStore* pPropertyStore;
  hr = (*ppMMDevice)->OpenPropertyStore(STGM_READ, &pPropertyStore);
  if (FAILED(hr)) {
    ERR(L"IMMDevice::OpenPropertyStore failed: hr = 0x%08x", hr);
    return hr;
  }
  ReleaseOnExit releasePropertyStore(pPropertyStore);

  // get the long name property
  PROPVARIANT pv;
  PropVariantInit(&pv);
  hr = pPropertyStore->GetValue(PKEY_Device_FriendlyName, &pv);
  if (FAILED(hr)) {
    ERR(L"IPropertyStore::GetValue failed: hr = 0x%08x", hr);
    return hr;
  }
  PropVariantClearOnExit clearPv(&pv);

  if (VT_LPWSTR != pv.vt) {
    ERR(L"PKEY_Device_FriendlyName variant type is %u - expected VT_LPWSTR", pv.vt);
    return E_UNEXPECTED;
  }
  *m_szAudioDeviceDisplayName = std::wstring(pv.pwszVal);

  return S_OK;
}

// Ctrl+D and the Remote's "Set Default Audio Device" button function.
void SetDefaultAudioDevice() {
  wcscpy_s(g_plugin.m_szAudioDevicePrevious, g_plugin.m_szAudioDevice);
  g_plugin.m_nAudioDevicePreviousType = g_plugin.m_nAudioDeviceActiveType;

  IMMDevice* m_pMMDevice;
  std::wstring sAudioDeviceDisplayName;
  GetDefaultAudioDeviceName(&m_pMMDevice, &sAudioDeviceDisplayName);
  wcscpy(g_plugin.m_szAudioDevice, sAudioDeviceDisplayName.c_str());

  g_plugin.SetAudioDeviceDisplayName(sAudioDeviceDisplayName.c_str(), true);

  // Restart audio
  g_plugin.m_nAudioDeviceRequestType = 2;
  g_plugin.m_nAudioLoopState = 1;
}

// Ctrl+Shift+D and the Remote's "Show Audio Device" button function.
void ShowAudioDeviceName() {
  g_plugin.AddNotification(g_plugin.m_szAudioDeviceDisplayName);
}

// C and Ctrl+Alt+C cycle the cover style: corner sizes, fullscreen, DVD Video.
static void CycleCoverStyle() {
  const int nextStyle = g_plugin.m_CoverStyle == 2 ? 4 :
                        g_plugin.m_CoverStyle == 4 ? 3 :
                        g_plugin.m_CoverStyle == 3 ? 5 :
                        g_plugin.m_CoverStyle == 5 ? 6 :
                        g_plugin.m_CoverStyle == 6 ? 0 :
                        g_plugin.m_CoverStyle + 1;
  g_plugin.SetCoverStyle(nextStyle);
}

static bool IsDesktopSettingChange(WPARAM wParam, LPARAM lParam) {
  if (wParam == SPI_SETDESKWALLPAPER || wParam == SPI_SETWORKAREA) {
    return true;
  }
  if (!lParam) {
    return false;
  }
  const wchar_t* area = reinterpret_cast<const wchar_t*>(lParam);
  return _wcsicmp(area, L"Desktop") == 0 ||
         _wcsicmp(area, L"Control Panel\\Desktop") == 0;
}

LRESULT CALLBACK StaticWndProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
  static bool rightMouseButtonHeld = false;  // Track the state of the right mouse button
  static bool rightMouseInteractionActive = false;

  if (taskbarButtonCreatedMessage != 0 && uMsg == taskbarButtonCreatedMessage) {
    AddTaskbarThumbnailButtons(hWnd);
    return 0;
  }
  if (taskbarCreatedMessage != 0 && uMsg == taskbarCreatedMessage) {
    if (g_plugin.m_bDesktopMode) {
      // Explorer removed and rebuilt its desktop/tray windows; re-attach once it settles.
      SetTimer(hWnd, IDT_DESKTOP_MODE_REFRESH, 750, NULL);
      SetTimer(hWnd, IDT_DESKTOP_MODE_WATCHDOG, 1000, NULL);
    }
    return 0;
  }
  if (uMsg == WM_COMMAND && HIWORD(wParam) == THBN_CLICKED && HandleTaskbarThumbnailButton(LOWORD(wParam))) {
    return 0;
  }

  switch (uMsg) {
    case WM_CLOSE: {
      if (g_plugin.m_bDesktopMode) {
        // Restore the normal window, but keep the persisted Desktop Mode state so
        // the app starts in Desktop Mode again next time.
        ToggleDesktopMode(hWnd, false);
      }
      DestroyDesktopControllerWindow();
      g_plugin.SaveWindowSizeAndPosition(hWnd);
      DestroyWindow(hWnd);
      UnregisterClassW(L"Direct3DWindowClass", NULL);
      return 0;
    }

    case WM_DESTROY: {
      DestroyDesktopControllerWindow();
      UnregisterDesktopModeHotkey(hWnd);
      ReleaseTaskbarThumbnailToolbar();
      if (renderWindow == hWnd) {
        renderWindow = nullptr;
      }
      if (g_plugin.m_bDesktopMode) {
        // The window is a child of Explorer's wallpaper WorkerW. Explorer destroys that window
        // when the wallpaper changes (and on other desktop rebuilds), which takes the render
        // window down with it. Re-create it and re-attach instead of quitting.
        milkwave.LogInfo(L"Desktop Mode: desktop host window was destroyed, re-creating the render window");
        g_plugin.m_bDesktopMode = false;
        desktopModeRestorePending = true;
        desktopHostDestroyed = true;
      } else {
        PostQuitMessage(0);
      }
      break;
    }

    case WM_TIMER: {
      if (wParam == IDT_TCP_POLL) {
        g_tcpServer.Poll();
        return 0;
      }
      if (wParam == IDT_DESKTOP_MODE_RESHOW) {
        KillTimer(hWnd, IDT_DESKTOP_MODE_RESHOW);
        RECT rect;
        if (!g_plugin.m_bDesktopMode && GetWindowRect(hWnd, &rect)) {
          ShowWindow(hWnd, SW_SHOWNOACTIVATE);
          // The window was hidden while frames were presented to it, so the swap chain has
          // to be re-created. Same sequence as leaving full screen, which is known to make
          // the window draw again after its surface was replaced. The back buffer size is
          // already the client size the resize handler set, so it is left alone here.
          SafeResetDevice();
          SetWindowLongPtrW(hWnd, GWL_STYLE, g_plugin.m_desktop_lastStyle);
          // Shown without the layered style: the Desktop Mode alpha must not be baked into
          // the surface that is being built now. The opacity re-apply below brings the style
          // back when the restored state needs it.
          SetWindowLongPtrW(hWnd, GWL_EXSTYLE, g_plugin.m_desktop_lastStyleEx & ~WS_EX_LAYERED);
          SetWindowPos(hWnd, HWND_TOP, rect.left, rect.top, rect.right - rect.left, rect.bottom - rect.top,
                       SWP_FRAMECHANGED | SWP_DRAWFRAME | SWP_NOACTIVATE);
          g_plugin.ApplyWindowOpacity(hWnd, g_plugin.fOpacity);
          // The window is a normal, activatable window again; hand the keyboard back to it.
          ActivateVisualizerWindow(hWnd);
        }
        // The controller kept the process in the foreground while the window was hidden.
        if (!g_plugin.m_bDesktopMode) {
          DestroyDesktopControllerWindow();
        }
        // A Watermark Mode request that had to leave Desktop Mode first runs only now: the
        // restored window is a normal top-level window again.
        if (pendingWatermarkMode) {
          pendingWatermarkMode = false;
          if (!g_plugin.m_bDesktopMode) {
            ToggleBorderlessFullscreen(hWnd, true);
          }
        }
        return 0;
      }
      if (wParam == IDT_DESKTOP_MODE_REFRESH) {
        KillTimer(hWnd, IDT_DESKTOP_MODE_REFRESH);
        if (g_plugin.m_bDesktopMode) {
          RefreshDesktopMode(hWnd);
        }
        return 0;
      }
      if (wParam == IDT_DESKTOP_MODE_WATCHDOG) {
        if (!g_plugin.m_bDesktopMode) {
          KillTimer(hWnd, IDT_DESKTOP_MODE_WATCHDOG);
          return 0;
        }
        // Recovers if Explorer replaced its desktop windows without a notification.
        RefreshDesktopMode(hWnd);
        return 0;
      }
      break;
    }

    case WM_HOTKEY: {
      if (wParam == MW_HOTKEY_DESKTOP_MODE) {
        ToggleDesktopMode(hWnd);
        return 0;
      }
      if (wParam == MW_HOTKEY_DESKTOP_MONITOR_CYCLE) {
        CycleDesktopModeMonitor(hWnd);
        return 0;
      }
      break;
    }

    case WM_SETTINGCHANGE: {
      // A wallpaper or work-area change can make Explorer replace its desktop windows.
      if (g_plugin.m_bDesktopMode && IsDesktopSettingChange(wParam, lParam)) {
        SetTimer(hWnd, IDT_DESKTOP_MODE_REFRESH, DESKTOP_MODE_REFRESH_DELAY_MS, NULL);
      }
      break;
    }

    case WM_DISPLAYCHANGE: {
      // A monitor was added, removed or changed resolution: re-apply the Desktop Mode geometry,
      // and fall back to the primary monitor when the configured one is not connected anymore.
      if (g_plugin.m_DesktopModeMonitor == DESKTOP_MODE_MONITOR_SPECIFIC &&
          FindDesktopModeMonitor(g_plugin.m_DesktopModeMonitorDevice) == nullptr) {
        ApplyDesktopModeMonitor(hWnd, DESKTOP_MODE_MONITOR_PRIMARY);
      } else {
        RefreshDesktopMode(hWnd);
      }
      break;
    }

    case WM_MOVE: {
      // Desktop Mode placement is owned by RefreshDesktopMode, not by moving the window.
      if (g_plugin.m_bDesktopMode) {
        break;
      }
      // Get the current window rectangle
      RECT windowRect;
      GetWindowRect(hWnd, &windowRect);

      // Get the virtual screen area (spanning all monitors)
      int virtualLeft = GetSystemMetrics(SM_XVIRTUALSCREEN);
      int virtualTop = GetSystemMetrics(SM_YVIRTUALSCREEN);
      int virtualWidth = GetSystemMetrics(SM_CXVIRTUALSCREEN);
      int virtualHeight = GetSystemMetrics(SM_CYVIRTUALSCREEN);

      int virtualRight = virtualLeft + virtualWidth;
      int virtualBottom = virtualTop + virtualHeight;

      int windowWidth = windowRect.right - windowRect.left;
      int windowHeight = windowRect.bottom - windowRect.top;

      // Constrain the window to stay within the virtual screen area
      int newX = windowRect.left;
      int newY = windowRect.top;

      if (newX < virtualLeft) {
        newX = virtualLeft;
      }
      if (newY < virtualTop) {
        newY = virtualTop;
      }
      if (newX + windowWidth > virtualRight) {
        newX = virtualRight - windowWidth;
      }
      if (newY + windowHeight > virtualBottom) {
        newY = virtualBottom - windowHeight;
      }

      // Set the new position if adjustments were made
      if (newX != windowRect.left || newY != windowRect.top) {
        SetWindowPos(hWnd, NULL, newX, newY, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
      }
      break;
    }

    case WM_KEYDOWN: {
      g_plugin.PluginShellWindowProc(hWnd, uMsg, wParam, lParam);
    }
      if (wParam == VK_F2) {
        bool isCtrlPressed = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
        if (isCtrlPressed) {
          bool isShiftPressed = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
          if (isShiftPressed) {
            SetWindowFixedDimensions(hWnd);
          } else {
            ResetWindow(hWnd);
          }
        } else if (!fullscreen && !stretch) {
          ToggleBorderlessWindow(hWnd);
        }
      }
      if (wParam == VK_F9) {
        bool isCtrlPressed = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
        bool isShiftPressed = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
        if (isCtrlPressed) {
          if (isShiftPressed) {
            ToggleWatermarkMode(hWnd);  // watermark mode
          } else {
            ToggleDesktopMode(hWnd);
          }
        } else if (isShiftPressed) {
          CycleDesktopModeMonitor(hWnd);  // all monitors -> primary -> each monitor
        } else {
          ToggleClickThrough(hWnd);
          if (clickthrough) {
            g_plugin.AddNotification(L"Clickthrough Mode enabled");
          } else {
            g_plugin.AddNotification(L"Clickthrough Mode disabled");
          }
        }
      } else if (wParam == VK_B && (GetKeyState(VK_CONTROL) & 0x8000) != 0) {
        const int currentMode = g_plugin.m_bShowSongInfo ? 0 : g_plugin.m_SongInfoPollingEnabled ? 1 : 2;
        g_plugin.SetSongDisplayMode((currentMode + 1) % 3);
        return 0;
      } else if (wParam == VK_C) {
        const bool ctrlHeld = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
        const bool altHeld = (GetKeyState(VK_MENU) & 0x8000) != 0;
        if (ctrlHeld && !altHeld) {
          const int currentMode = g_plugin.GetCoverDisplayMode();
          g_plugin.SetCoverDisplayMode((currentMode + 1) % 3);
        } else {
          // C and Ctrl+Alt+C change the style; with Alt held the key normally arrives as
          // WM_SYSKEYDOWN instead, which repeats this from its own branch below.
          CycleCoverStyle();
        }
        return 0;
      } else if (wParam == VK_P && (GetKeyState(VK_CONTROL) & 0x8000) != 0) {
        const int currentMode = g_plugin.m_bShowPresetInfo ? 0 : g_plugin.m_bPresetInfoOnChange ? 1 : 2;
        g_plugin.SetPresetDisplayMode((currentMode + 1) % 3);
        return 0;
      } else if (wParam == 'L') {
        if (GetKeyState(VK_CONTROL) & 0x8000) {
          g_plugin.m_lyricsDisplayEnabled = !g_plugin.m_lyricsDisplayEnabled;
          WritePrivateProfileStringW(L"Lyrics", L"LyricsEnabled",
                                     g_plugin.m_lyricsDisplayEnabled ? L"1" : L"0",
                                     g_plugin.GetConfigIniFile());
          g_plugin.AddNotification(g_plugin.m_lyricsDisplayEnabled ? L"Lyrics enabled" : L"Lyrics disabled");
          g_plugin.SendSettingsInfoToMilkwaveRemote();
          return 0;
        }
      } else if (wParam == VK_D) {
        if (GetKeyState(VK_CONTROL) & 0x8000) {  // Check if Ctrl is pressed
          if (GetKeyState(VK_SHIFT) & 0x8000) {
            ShowAudioDeviceName();  // Ctrl+Shift+D
          } else {
            SetDefaultAudioDevice();  // Ctrl+D
          }
        }
        return 0;
      } else if (wParam == VK_M) {
        if (GetKeyState(VK_CONTROL) & 0x8000) {  // Check if Ctrl is pressed
          g_plugin.m_bEnableMouseInteraction = !g_plugin.m_bEnableMouseInteraction;
          if (g_plugin.m_bEnableMouseInteraction) {
            g_plugin.AddNotification(L"Mouse interaction enabled");
          } else {
            g_plugin.AddNotification(L"Mouse interaction disabled");
          }
        }
      } else if (wParam == VK_N) {
        if (GetKeyState(VK_CONTROL) & 0x8000) {  // Ctrl+N: network server info
          if (GetKeyState(VK_SHIFT) & 0x8000) {
            ToggleNetworkServer(hWnd);  // Ctrl+Shift+N: toggle server on/off and persist
          } else {
            ShowNetworkServerStatus();  // Ctrl+N: show network status
          }
          return 0;
        }
      }

    case WM_NCHITTEST:  // used for borderless window
    {
      // if (borderless)
      if (!fullscreen && !stretch) {
        // resizable borderless
        // from https://stackoverflow.com/questions/19106047/winapi-c-reprogramming-window-resize
#define BORDERWIDTH 10
#define TITLEBARWIDTH 30
        RECT rect;
        int x, y;
        GetWindowRect(hWnd, &rect);

        x = GET_X_LPARAM(lParam) - rect.left;
        y = GET_Y_LPARAM(lParam) - rect.top;

        // When mouse interaction is enabled, let the plugin handle client-area mouse events.
        // Still allow resizing by returning the correct HT* edge codes for the border zones.
        if (g_plugin.m_bEnableMouseInteraction && !(GetAsyncKeyState(VK_LBUTTON) & 0x8000)) {
          if (x < BORDERWIDTH && y < BORDERWIDTH)
            return HTTOPLEFT;
          else if (x > rect.right - rect.left - BORDERWIDTH && y < BORDERWIDTH)
            return HTTOPRIGHT;
          else if (x > rect.right - rect.left - BORDERWIDTH && y > rect.bottom - rect.top - BORDERWIDTH)
            return HTBOTTOMRIGHT;
          else if (x < BORDERWIDTH && y > rect.bottom - rect.top - BORDERWIDTH)
            return HTBOTTOMLEFT;
          else if (x < BORDERWIDTH)
            return HTLEFT;
          else if (y < BORDERWIDTH)
            return HTTOP;
          else if (x > rect.right - rect.left - BORDERWIDTH)
            return HTRIGHT;
          else if (y > rect.bottom - rect.top - BORDERWIDTH)
            return HTBOTTOM;

          // interior -> client area (so MyWindowProc receives mouse messages)
          return HTCLIENT;
        }

        // Default (existing) behavior when mouse interaction is disabled:
        if (x >= BORDERWIDTH && x <= rect.right - rect.left - BORDERWIDTH && y >= BORDERWIDTH && y <= TITLEBARWIDTH)
          return HTCAPTION;

        else if (x < BORDERWIDTH && y < BORDERWIDTH)
          return HTTOPLEFT;
        else if (x > rect.right - rect.left - BORDERWIDTH && y < BORDERWIDTH)
          return HTTOPRIGHT;
        else if (x > rect.right - rect.left - BORDERWIDTH && y > rect.bottom - rect.top - BORDERWIDTH)
          return HTBOTTOMRIGHT;
        else if (x < BORDERWIDTH && y > rect.bottom - rect.top - BORDERWIDTH)
          return HTBOTTOMLEFT;

        else if (x < BORDERWIDTH)
          return HTLEFT;
        else if (y < BORDERWIDTH)
          return HTTOP;
        else if (x > rect.right - rect.left - BORDERWIDTH)
          return HTRIGHT;
        else if (y > rect.bottom - rect.top - BORDERWIDTH)
          return HTBOTTOM;
        return HTCAPTION;
      }
      break;
    }

    case WM_NCLBUTTONDBLCLK: {
      if (fullscreen) {
        ToggleFullScreen(hWnd);
        return 0;
      }

      bool ctrlHeld = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
      if (ctrlHeld) {
        ToggleBorderlessWindow(hWnd);
        return 0;
      }

      ToggleFullScreen(hWnd);
      return 0;
    }

    case WM_NCRBUTTONDBLCLK: {
      ToggleBorderlessWindow(hWnd);
      break;
    }

    case WM_SYSKEYDOWN: {
      // Alt+F4 closes the visualizer. Some keyboards report a plain F4 as a system key as
      // well, so F4 without the Alt context bit is passed on instead of closing the window
      // (the plugin then toggles the preset info display).
      if (wParam == VK_F4 && (lParam & (1 << 29)) != 0) {
        PostQuitMessage(0);
      } else if (wParam == 'S' || wParam == 's') {
        ToggleStretch(hWnd);
      } else if (wParam == VK_C && (GetKeyState(VK_CONTROL) & 0x8000) != 0) {
        CycleCoverStyle();  // Ctrl+Alt+C
      } else if (wParam == 'Q' && (GetKeyState(VK_CONTROL) & 0x8000) != 0) {
        g_plugin.ToggleDiscordPresence();  // Ctrl+Alt+Q
      } else if (wParam == VK_RETURN) {
        // Ctrl+Alt+Enter toggles borderless fullscreen; Alt+Enter the exclusive fullscreen.
        if (GetKeyState(VK_CONTROL) & 0x8000) {
          ToggleBorderlessFullscreen(hWnd, false);
        } else {
          ToggleFullScreen(hWnd);
        }
      } else {
        g_plugin.PluginShellWindowProc(hWnd, uMsg, wParam, lParam);
      }
      break;
    }

    case WM_RBUTTONDOWN:
    case WM_NCRBUTTONDOWN:  // Right mouse button pressed
      // If plugin-level mouse interaction is enabled, let the plugin handle the event.
      rightMouseButtonHeld = true;
      rightMouseInteractionActive = uMsg == WM_RBUTTONDOWN && g_plugin.m_bEnableMouseInteraction;
      if (g_plugin.m_bEnableMouseInteraction) {
        SetCapture(hWnd);
        return g_plugin.PluginShellWindowProc(hWnd, uMsg, wParam, lParam);
      }
      break;

    case WM_RBUTTONUP:
    case WM_NCRBUTTONUP:  // Right mouse button released
      rightMouseButtonHeld = false;
      if (GetCapture() == hWnd) {
        ReleaseCapture();
      }
      if (g_plugin.m_bEnableMouseInteraction || rightMouseInteractionActive) {
        rightMouseInteractionActive = false;
        return g_plugin.PluginShellWindowProc(hWnd, uMsg, wParam, lParam);
      }
      break;

    case WM_CAPTURECHANGED:
    case WM_CANCELMODE:
      if (rightMouseButtonHeld) {
        rightMouseButtonHeld = false;
        if (rightMouseInteractionActive) {
          rightMouseInteractionActive = false;
          g_plugin.PluginShellWindowProc(hWnd, WM_RBUTTONUP, 0, 0);
        }
      }
      if (uMsg == WM_CANCELMODE && GetCapture() == hWnd) {
        ReleaseCapture();
      }
      break;

    case WM_LBUTTONDOWN:
    case WM_NCLBUTTONDOWN:  // Left mouse button pressed
      if (rightMouseButtonHeld) {
        // Right + Left
        PostMessage(hWnd, WM_CLOSE, 0, 0);  // Close the window
      } else {
        return g_plugin.PluginShellWindowProc(hWnd, uMsg, wParam, lParam);
      }
      break;

    case WM_LBUTTONUP:
    case WM_NCLBUTTONUP:  // Left mouse button released
      // if (g_plugin.m_bEnableMouseInteraction) {
      return g_plugin.PluginShellWindowProc(hWnd, uMsg, wParam, lParam);
      //}
      // no special action on left button up in existing logic
      break;

    case WM_MBUTTONDOWN:
    case WM_NCMBUTTONDOWN:  // Middle mouse button clicked
      if (rightMouseButtonHeld) {
        // Right + Middle
        g_plugin.OpenMilkwaveRemote();
      } else {
        // Middle only: refresh the displayed track info/cover, and flash the preset
        // info as well so the click also answers "which preset is this" (Ctrl+F4).
        milkwave.doPollExplicit = true;
        g_plugin.FlashPresetInfo();
      }
      break;

    case WM_LBUTTONDBLCLK: {
      // If we're currently fullscreen, always exit fullscreen on a left-button double-click
      // anywhere in the client area (there is no title bar in fullscreen).
      if (fullscreen) {
        ToggleFullScreen(hWnd);
        return 0;
      }

      bool ctrlHeld = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
      if (ctrlHeld) {
        ToggleBorderlessWindow(hWnd);
        return 0;
      }

      // Determine position relative to window
      RECT rect;
      GetWindowRect(hWnd, &rect);
      int y = GET_Y_LPARAM(lParam) - rect.top;
      bool inTitle = (y <= TITLEBARWIDTH);

      // If plugin mouse interaction is enabled and the dblclick is in client area,
      // let the plugin handle it. Otherwise toggle fullscreen.
      if (g_plugin.m_bEnableMouseInteraction && !inTitle) {
        return g_plugin.PluginShellWindowProc(hWnd, uMsg, wParam, lParam);
      }

      ToggleFullScreen(hWnd);
      return 0;
    }

    case WM_RBUTTONDBLCLK: {
      // Double-clicking the right mouse button toggles borderless mode. This
      // was previously gated behind m_bEnableMouseInteraction: with the
      // default (interaction on) the message was forwarded to
      // PluginShellWindowProc, which has no WM_RBUTTONDBLCLK handler — so the
      // toggle never fired (defunct). Single-click WM_RBUTTONDOWN/UP still
      // reach the plugin for preset interaction.
      if (g_plugin.IsBorderlessFullscreen(hWnd)) {
        ToggleBorderlessFullscreen(hWnd, false);
      } else {
        ToggleBorderlessWindow(hWnd);
      }
      return 0;
    }

    case WM_USER_PIPE_IPC_MESSAGE: {
      // Received from pipe server — lParam is heap-allocated wchar_t*, wParam is dwData
      wchar_t* message = (wchar_t*)lParam;
      DWORD_PTR dwData = (DWORD_PTR)wParam;
      if (message) {
        if (dwData == 1) {
          g_plugin.LaunchMessage(message);
        } else if (dwData == (WM_USER + 108)) {  // WM_USER_SET_SPOUT_SENDER equivalent
          g_plugin.SetSpoutSender(message);
        }
        free(message);
      }
      return 0;
    }

    case WM_USER + 160:  // SIGNAL|FULLSCREEN
      ToggleFullScreen(hWnd);
      return 0;

    case WM_USER + 161:  // SIGNAL|WATERMARK
      ToggleWatermarkMode(hWnd);
      return 0;

    case WM_USER + 162:  // SIGNAL|BORDERLESS_FS
      ToggleBorderlessFullscreen(hWnd, false);
      return 0;

    case WM_USER_DESKTOP_MODE:  // SIGNAL|DESKTOP_MODE
      ToggleDesktopMode(hWnd);
      return 0;

    case WM_USER_DISCORD_PRESENCE:  // SIGNAL|DISCORD_PRESENCE
      g_plugin.ToggleDiscordPresence();
      return 0;

    case WM_USER_OPEN_REMOTE:  // SIGNAL|OPEN_REMOTE
      g_plugin.OpenMilkwaveRemote();
      return 0;

    default:
      return g_plugin.PluginShellWindowProc(hWnd, uMsg, wParam, lParam);
  }

  return DefWindowProc(hWnd, uMsg, wParam, lParam);
}

void RenderFrame() {
  {
    std::unique_lock<std::mutex> lock(pcmMutex);
    memcpy(pcmLeftOut, pcmLeftIn, SAMPLE_SIZE);
    memcpy(pcmRightOut, pcmRightIn, SAMPLE_SIZE);
    memset(pcmLeftIn, 0, SAMPLE_SIZE);
    memset(pcmRightIn, 0, SAMPLE_SIZE);
  }

  // Ctrl+Space and the middle mouse button ask for an explicit
  // refresh. Capture that here, because PollMediaInfo() clears the flag before we
  // get to display anything.
  const bool explicitPoll = milkwave.doPollExplicit;
  const bool explicitCoverPoll = milkwave.doPollCoverExplicit;
  const bool coverOnlyPoll = explicitCoverPoll && !explicitPoll;
  milkwave.PollMediaInfo();
  const bool coverUpdated = milkwave.coverUpdated;
  if (coverUpdated) {
    g_plugin.PostMessageToMilkwaveRemote(WM_USER_COVER_CHANGED);
    milkwave.coverUpdated = false;
  }
  if (milkwave.updated && milkwave.isSongChange && !explicitPoll &&
      g_plugin.m_ChangePresetWithSong && !g_plugin.m_bPresetLockedByUser &&
      !g_plugin.m_bPresetLockedByCode) {
    g_plugin.NextPreset(g_plugin.m_fBlendTimeAuto);
  }

  // The first track discovered after startup is not flagged as a song change.
  if (milkwave.updated && !explicitPoll && !explicitCoverPoll && g_plugin.m_DisplayCover &&
      (milkwave.isSongChange || g_plugin.m_DisplayCoverAlways) && milkwave.HasCurrentTrack()) {
    g_plugin.LaunchSprite(0, -1);
  }

  // An explicit poll (B, Ctrl+Space, middle mouse) shows the cover again whenever the cover
  // display is not off - also in "Song Change" mode, where it would otherwise only appear on
  // a track change.
  if (g_plugin.m_DisplayCover && milkwave.HasCurrentTrack()) {
    if (explicitPoll) {
      g_plugin.LaunchSprite(0, -1);
    } else if (explicitCoverPoll && coverUpdated && !milkwave.doPollCoverExplicit) {
      g_plugin.LaunchSprite(0, -1);
    }
  }

  const bool showSongInfo = explicitPoll || (milkwave.updated && g_plugin.m_SongInfoPollingEnabled && !coverOnlyPoll);
  if (showSongInfo) {
    wchar_t buf[512];

    // Convert wchar_t array to std::string
    std::wstring_convert<std::codecvt_utf8<wchar_t>> converter;
    std::string format = converter.to_bytes(g_plugin.m_SongInfoFormat);
    std::istringstream stream(format);
    std::vector<std::string> tokens;
    std::string token;

    // Split the string into tokens
    while (std::getline(stream, token, ';')) {
      tokens.push_back(token);
    }

    // remove existing song info display
    g_plugin.ClearErrors(ERR_MSG_BOTTOM_EXTRA_1);
    g_plugin.ClearErrors(ERR_MSG_BOTTOM_EXTRA_2);
    g_plugin.ClearErrors(ERR_MSG_BOTTOM_EXTRA_3);

    // The Always mode pins the info to the screen; other modes show it briefly.
    const float songInfoSeconds = g_plugin.m_bShowSongInfo ? kSongInfoPermanentSeconds : g_plugin.m_SongInfoDisplaySeconds;

    // Iterate over tokens in reverse order
    for (auto it = tokens.rbegin(); it != tokens.rend(); ++it) {
      std::string currentToken = *it;

      // Convert token to lowercase for case-insensitive comparison
      std::transform(currentToken.begin(), currentToken.end(), currentToken.begin(), ::tolower);

      if (currentToken == "artist") {
        if (milkwave.currentArtist.length() > 0) {
          wcscpy(buf, milkwave.currentArtist.c_str());
          g_plugin.AddError(buf, songInfoSeconds, ERR_MSG_BOTTOM_EXTRA_1, false);
        }
      } else if (currentToken == "title") {
        if (milkwave.currentTitle.length() > 0) {
          wcscpy(buf, milkwave.currentTitle.c_str());
          g_plugin.AddError(buf, songInfoSeconds, ERR_MSG_BOTTOM_EXTRA_2, false);
        }
      } else if (currentToken == "album") {
        if (milkwave.currentAlbum.length() > 0) {
          wcscpy(buf, milkwave.currentAlbum.c_str());
          g_plugin.AddError(buf, songInfoSeconds, ERR_MSG_BOTTOM_EXTRA_3, false);
        }
      }
    }
  }
  milkwave.updated = false;
  milkwave.doPollExplicit = false;

  g_plugin.PluginRender(
      (unsigned char*)pcmLeftOut,
      (unsigned char*)pcmRightOut);

  // A device reset or the re-parenting of the window drops the layered alpha, so the
  // opacity of the active mode is applied again once rendering is running.
  if (opacityReapplyPending) {
    opacityReapplyPending = false;
    if (renderWindow != nullptr && IsWindow(renderWindow)) {
      g_plugin.ApplyWindowOpacity(renderWindow, g_plugin.fOpacity);
    }
  }

  UpdateTaskbarPresetLockButton();
}

unsigned __stdcall CreateWindowAndRun(void* data) {
  HINSTANCE instance = (HINSTANCE)data;

#ifdef DEBUG
  _CrtSetDbgFlag(_CRTDBG_ALLOC_MEM_DF | _CRTDBG_LEAK_CHECK_DF);
  _CrtSetBreakAlloc(60);
#endif

  // SPOUT
  // Set Per Monitor awareness
  SetProcessDpiAwareness(PROCESS_PER_MONITOR_DPI_AWARE);  // older Windows versions: Entry Point Not Found Fix
  // SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE);

  // Sent by Explorer whenever a taskbar button for one of our windows is
  // created; the thumbnail toolbar buttons are added from its handler.
  taskbarButtonCreatedMessage = RegisterWindowMessageW(L"TaskbarButtonCreated");
  taskbarCreatedMessage = RegisterWindowMessageW(L"TaskbarCreated");

  // Register the windows class
  WNDCLASSW wndClass;
  wndClass.style = CS_DBLCLKS;
  wndClass.lpfnWndProc = StaticWndProc;
  wndClass.cbClsExtra = 0;
  wndClass.cbWndExtra = 0;
  wndClass.hInstance = instance;
  wndClass.hIcon = LoadIconW(instance, MAKEINTRESOURCEW(IDI_PLUGIN_ICON));
  wndClass.hCursor = LoadCursor(NULL, IDC_ARROW);
  wndClass.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
  wndClass.lpszMenuName = NULL;
  wndClass.lpszClassName = L"Direct3DWindowClass";

  if (!RegisterClassW(&wndClass)) {
    DWORD dwError = GetLastError();
    if (dwError != ERROR_CLASS_ALREADY_EXISTS) {
      return 0;
    }
  }

  // SPOUT
  // Make the window a fixed size
  // The sender resolution is independent - see SpoutWidth/SpoutHeight below
  int windowWidth = 1280;  // standalone version 1280x720
  int windowHeight = 720;

  RECT rc;
  SetRect(&rc, 0, 0, windowWidth, windowHeight);
  AdjustWindowRect(&rc, WS_OVERLAPPEDWINDOW, false);

  // SPOUT
  // Centre on the desktop work area
  int WindowPosLeft = 0;
  int WindowPosTop = 0;
  RECT WorkArea;
  SystemParametersInfo(SPI_GETWORKAREA, 0, (LPVOID)&WorkArea, 0);
  WindowPosLeft += ((WorkArea.right - WorkArea.left) - windowWidth) / 2;
  WindowPosTop += ((WorkArea.bottom - WorkArea.top) - windowHeight) / 2;

  // SPOUT
  // Remove minimize and maximize
  // DWORD dwStyle = (WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_THICKFRAME);

  // ===============================================
  // Enumerate other instances of BeatDrop to increment the title
  WCHAR VisualizerWindowTitle[256];
  // printf("Number of existing BeatDrops (%d)\n", nBeatDrops);

  bool freeTitleFound = false;
  nBeatDrops = 0;

  while (!freeTitleFound && nBeatDrops < 100) {
    if (nBeatDrops == 0) {
      lstrcpyW(VisualizerWindowTitle, L"Milkwave Visualizer");
    } else {
      swprintf_s(VisualizerWindowTitle, L"Milkwave Visualizer %d", nBeatDrops + 1);
    }

    // Check if a window with this title already exists
    HWND existing = FindWindowW(L"Direct3DWindowClass", VisualizerWindowTitle);
    if (existing != NULL) {
      nBeatDrops++;
      // Try next title
    } else {
      // No window with this title, so we can use it
      printf("New title [%S]\n", VisualizerWindowTitle);
      freeTitleFound = true;
    }
  }

  milkwave.LogInfo(L"CreateWindowAndRun: Creating window");

  // .Init is called once for the whole run; everything below is per window, because the window is
  // re-created when Desktop Mode loses its host (see desktopHostDestroyed).
  milkwave.Init(g_plugin.m_szBaseDir);
  milkwave.doPoll = g_plugin.m_SongInfoPollingEnabled;
  milkwave.doSaveCover = g_plugin.m_DisplayCover;

  // Window lifetime loop: normally one iteration. When Explorer destroys the desktop host our
  // render window dies with it, and the loop re-creates the window and re-attaches to Desktop Mode.
  for (;;) {
  if (g_plugin.m_WindowX == 0 || g_plugin.m_WindowY == 0 || g_plugin.m_WindowWidth == 0 || g_plugin.m_WindowHeight == 0) {
    RECT workArea{};
    if (!SystemParametersInfoW(SPI_GETWORKAREA, 0, &workArea, 0)) {
      workArea.left = 0;
      workArea.top = 0;
      workArea.right = GetSystemMetrics(SM_CXSCREEN);
      workArea.bottom = GetSystemMetrics(SM_CYSCREEN);
    }

    const int gapPx = 50;
    int spanWidth = workArea.right - workArea.left;
    int spanHeight = workArea.bottom - workArea.top;
    int defaultWidth = spanWidth > 0 ? spanWidth / 3 : 640;
    int defaultHeight = spanHeight > 0 ? spanHeight / 3 : 360;
    if (defaultWidth <= 0) {
      defaultWidth = 640;
    }
    if (defaultHeight <= 0) {
      defaultHeight = 360;
    }

    g_plugin.m_WindowWidth = defaultWidth;
    g_plugin.m_WindowHeight = defaultHeight;
    g_plugin.m_WindowX = (workArea.right - gapPx) - g_plugin.m_WindowWidth;
    g_plugin.m_WindowY = workArea.top + gapPx;
  }

  // Create the render window
  HWND hwnd = CreateWindowW(
      L"Direct3DWindowClass",
      VisualizerWindowTitle,
      WS_OVERLAPPEDWINDOW,  // SPOUT
      // dwStyle,
      g_plugin.m_WindowX,
      g_plugin.m_WindowY,
      g_plugin.m_WindowWidth,
      g_plugin.m_WindowHeight,
      0,
      NULL,
      instance,
      0);

  if (!hwnd) {
    milkwave.LogInfo(L"CreateWindowAndRun: No window handle!");
    DWORD dwError = GetLastError();
    return 0;
  }

  renderWindow = hwnd;

  if (!icon) {
    icon = LoadIconW(instance, MAKEINTRESOURCEW(IDI_PLUGIN_ICON));
  }

  SendMessageW(hwnd, WM_SETICON, ICON_BIG, (LPARAM)icon);
  SendMessageW(hwnd, WM_SETICON, ICON_SMALL, (LPARAM)icon);

  // window was closed in borderless fullscreen mode
  if (g_plugin.IsBorderlessFullscreen(hwnd)) {
    g_plugin.fOpacity = g_plugin.m_WindowWatermarkModeOpacity;
    g_plugin.SetOpacity(hwnd);
    if (!clickthrough) ToggleClickThrough(hwnd);
    g_plugin.m_bAlwaysOnTop = true;
    g_plugin.ToggleAlwaysOnTop(hwnd);
  } else {
    if (g_plugin.fOpacity < 1) {
      g_plugin.SetOpacity(hwnd);
    }
  }

  if (IsWindow(hwnd)) {
    ShowWindow(hwnd, SW_SHOW);
  } else {
    milkwave.LogInfo(L"CreateWindowAndRun: ShowWindow failed, window not created");
  }

  if (g_plugin.m_bAlwaysOnTop) {
    g_plugin.ToggleAlwaysOnTop(hwnd);
  }
  if (g_plugin.m_WindowBorderless && !borderless) {
    ToggleBorderlessWindow(hwnd);
  }

  // everything below is per window: it runs again when Desktop Mode loses its host window
  unsigned int frame = 0;

  // Milkwave: Moved to StartThreads()
  // g_plugin.PluginPreInitialize(0, 0);

  // SPOUT

  unsigned int BackbufferWidth = g_plugin.m_WindowWidth;
  unsigned int BackbufferHeight = g_plugin.m_WindowHeight;
  if (g_plugin.IsSpoutActiveAndFixed()) {
    BackbufferWidth = g_plugin.nSpoutFixedWidth;
    BackbufferHeight = g_plugin.nSpoutFixedHeight;
  }

  milkwave.LogInfo(L"CreateWindowAndRun: InitD3d");
  InitD3d(hwnd, BackbufferWidth, BackbufferHeight);

  milkwave.LogInfo(L"CreateWindowAndRun: PluginInitialize");
  g_plugin.PluginInitialize(
      pD3DDevice,
      &g_plugin.d3dPp,
      hwnd,
      // windowWidth,
      // windowHeight);
      BackbufferWidth,
      BackbufferHeight);

  // Start named pipe IPC server (replaces WM_COPYDATA)
  // Use WM_USER as signal base (Milkwave uses WM_USER+N, not WM_APP+N)
  g_pipeServer.Start(hwnd, WM_USER_PIPE_IPC_MESSAGE, WM_USER);

  // Right-click on the taskbar button -> "Flash Info", "Desktop Mode", "Watermark Mode" /
  // "Open Milkwave Remote"
  BuildTaskbarJumpList();

  // Desktop Mode was still active when the app was closed -> restore it. A taskbar
  // "Desktop Mode" task that could not reach a running instance also starts
  // this new process directly in Desktop Mode. The same applies after Explorer destroyed
  // the window we were attached to: retry briefly, because the replacement host is
  // (re-)created asynchronously by Explorer.
  if ((g_plugin.m_WindowDesktopMode || startInDesktopModeFromJumpList || desktopModeRestorePending) &&
      !g_plugin.m_bDesktopMode) {
    const int attempts = desktopModeRestorePending ? 8 : 1;
    for (int attempt = 0; attempt < attempts && !g_plugin.m_bDesktopMode; attempt++) {
      if (attempt > 0) {
        Sleep(250);
      }
      ToggleDesktopMode(hwnd, true, attempt + 1 < attempts);
    }
  }
  desktopModeRestorePending = false;
  startInDesktopModeFromJumpList = false;

  // A taskbar "Watermark Mode" task that could not reach a running instance starts a
  // fresh process: it is not in Watermark Mode yet, so toggling enters it.
  if (startInWatermarkModeFromJumpList) {
    ToggleWatermarkMode(hwnd);
    startInWatermarkModeFromJumpList = false;
  }

  if (startWithFlashInfoFromJumpList) {
    milkwave.doPollExplicit = true;
    g_plugin.FlashPresetInfo();
    startWithFlashInfoFromJumpList = false;
  }

  // Start TCP network server if enabled
  if (g_plugin.m_TcpEnabled) {
    if (StartNetworkServer(hwnd)) {
      milkwave.LogInfo(L"CreateWindowAndRun: TCP server started on port " + std::to_wstring(g_plugin.m_TcpPort));
    } else {
      milkwave.LogInfo(L"CreateWindowAndRun: TCP server failed to start");
    }
  }

  // TCP poll timer (50ms)
  SetTimer(hwnd, IDT_TCP_POLL, 50, NULL);

  MSG msg;
  msg.message = WM_NULL;

  try {
    milkwave.LogInfo(L"CreateWindowAndRun: Message loop starting");

    PeekMessage(&msg, NULL, 0U, 0U, PM_NOREMOVE);
    while (WM_QUIT != msg.message) {
      if (desktopHostDestroyed) {
        break;  // the window is gone; re-create it below instead of rendering into a dead handle
      }
      try {
        if (PeekMessage(&msg, NULL, 0U, 0U, PM_REMOVE) != 0) {
          TranslateMessage(&msg);
          DispatchMessage(&msg);
        } else if (!pauseRender) {
          GetAudioBuf(pcmLeftIn, pcmRightIn, SAMPLE_SIZE);
          RenderFrame();
        }
      } catch (const std::exception& e) {
        milkwave.LogException(L"Render loop", e, false);
      } catch (...) {
        milkwave.LogInfo(L"ERROR: Unknown non-standard exception in render loop");
      }
      frame++;
    }
  } catch (const std::exception& e) {
    milkwave.LogException(L"CreateWindowAndRun: Exception in main loop", e, true);
  }
  milkwave.LogInfo(L"CreateWindowAndRun: Message loop ended");

  // Per-window cleanup. When Explorer destroyed the desktop host the loop re-creates the window
  // and re-attaches, so the configuration is only written when the visualizer really exits.
  KillTimer(hwnd, IDT_TCP_POLL);
  g_tcpServer.Stop();
  g_pipeServer.Stop();
  if (!desktopHostDestroyed) {
    g_plugin.MyWriteConfig();
  } else {
    // A pending preset load/compile belongs to the window that just died; ask it to stop
    // instead of letting it finish against the device that is released below.
    g_plugin.CancelPendingPresetLoad();
  }
  g_plugin.PluginQuit();
  DeinitD3d();

  if (!desktopHostDestroyed) {
    break;
  }
  desktopHostDestroyed = false;
  milkwave.LogInfo(L"CreateWindowAndRun: re-creating the render window");
  }  // for (;;)

  // Release the SMTC objects and uninitialize this thread's WinRT apartment
  // before the render thread exits. Deferring this to the global destructor
  // would release them at process exit, after the apartment is gone, and
  // crash in winrt::impl::abi<...>::unconditional_release_ref().
  milkwave.Shutdown();

  threadRender = nullptr;
  threadId = 0;

  return 0;
}

void StartRenderThread(HINSTANCE instance) {
  threadRender = (HANDLE)_beginthreadex(
      nullptr,
      0,
      &CreateWindowAndRun,
      (void*)instance,
      0,
      &threadId);
}

static int StartAudioCaptureThread(HINSTANCE instance, int nestingLevel) {
  try {
    HRESULT hr = S_OK;

    hr = CoInitialize(NULL);
    if (FAILED(hr)) {
      ERR(L"CoInitialize failed: hr = 0x%08x", hr);
      return -__LINE__;
    }
    CoUninitializeOnExit cuoe;

    // argc==1 No additional params. Output disabled.
    // argc==3 Two additional params. Output file enabled (32bit IEEE 754 FLOAT).
    // argc==4 Three additional params. Output file enabled (LITTLE ENDIAN PCM).
    int argc = 1;
    // LPCWSTR argv[4] = { L"", L"--file", L"loopback-capture.wav", L"--int-16" };
    LPCWSTR argv[4] = {L"", L"", L"", L""};

    if (wcslen(g_plugin.m_szAudioDevice) > 0) {
      argc = 3;
      argv[1] = L"--device";
      argv[2] = g_plugin.m_szAudioDevice;
    };

    /*
    L"%ls [--device \"Device long name\"] [--file \"file name\"] [--int-16]\n"
      L"\n"
      L"    -? prints this message.\n"
      L"    --list-devices displays the long names of all active playback devices.\n"
      L"    --device captures from the specified device (default if omitted)\n"
      L"    --file saves the output to a file (%ls if omitted)\n"
      L"    --int-16 attempts to coerce data to 16-bit integer format",
     */

    hr = S_OK;

    CPrefs prefs(argc, argv, hr, g_plugin.m_nAudioDeviceRequestType);
    if (FAILED(hr)) {
      ERR(L"CPrefs::CPrefs constructor failed: hr = 0x%08x", hr);
      return -__LINE__;
    }
    if (S_FALSE == hr) {
      // nothing to do
      return 0;
    }

    // create a "loopback capture has started" event
    HANDLE hStartedEvent = CreateEvent(NULL, FALSE, FALSE, NULL);
    if (NULL == hStartedEvent) {
      ERR(L"CreateEvent failed: last error is %u", GetLastError());
      return -__LINE__;
    }
    CloseHandleOnExit closeStartedEvent(hStartedEvent);

    // create a "stop capturing now" event
    HANDLE hStopEvent = CreateEvent(NULL, FALSE, FALSE, NULL);
    if (NULL == hStopEvent) {
      ERR(L"CreateEvent failed: last error is %u", GetLastError());
      return -__LINE__;
    }
    CloseHandleOnExit closeStopEvent(hStopEvent);

    g_plugin.SetAudioDeviceDisplayName(prefs.m_szAudioDeviceDisplayName.c_str(), prefs.m_bIsRenderDevice);

    {
      const wchar_t* requestTypeText = L"auto";
      if (g_plugin.m_nAudioDeviceRequestType == 1) {
        requestTypeText = L"capture";
      } else if (g_plugin.m_nAudioDeviceRequestType == 2) {
        requestTypeText = L"render";
      }

      wchar_t configBuf[512];
      swprintf_s(
          configBuf,
          L"StartAudioCaptureThread: device='%ls' requestType=%ls isRender=%ls int16=%ls",
          prefs.m_szAudioDeviceDisplayName.c_str(),
          requestTypeText,
          prefs.m_bIsRenderDevice ? L"true" : L"false",
          prefs.m_bInt16 ? L"true" : L"false");
      milkwave.LogDebug(configBuf);
    }

    // create arguments for loopback capture thread
    LoopbackCaptureThreadFunctionArguments threadArgs;
    threadArgs.hr = E_UNEXPECTED;  // thread will overwrite this
    threadArgs.pMMDevice = prefs.m_pMMDevice;
    threadArgs.bIsRenderDevice = prefs.m_bIsRenderDevice;
    threadArgs.bInt16 = prefs.m_bInt16;
    threadArgs.hFile = prefs.m_hFile;
    threadArgs.hStartedEvent = hStartedEvent;
    threadArgs.hStopEvent = hStopEvent;
    threadArgs.nFrames = 0;
    threadArgs.pMilkwave = &milkwave;  // provide milkwave instance for logging from the capture thread

    milkwave.LogInfo(L"StartAudioCaptureThread: CreateThread LoopbackCaptureThreadFunction");
    hThreadLoopbackCapture = CreateThread(
        NULL, 0,
        LoopbackCaptureThreadFunction, &threadArgs,
        0, NULL);
    if (NULL == hThreadLoopbackCapture) {
      milkwave.LogInfo(L"StartAudioCaptureThread: CreateThread failed");
      ERR(L"CreateThread failed: last error is %u", GetLastError());
      return -__LINE__;
    }
    CloseHandleOnExit closeThread(hThreadLoopbackCapture);

    // wait for either capture to start or the thread to end
    HANDLE waitArray[2] = {hStartedEvent, hThreadLoopbackCapture};
    DWORD dwWaitResult;
    dwWaitResult = WaitForMultipleObjects(
        ARRAYSIZE(waitArray), waitArray,
        FALSE, INFINITE);

    if (WAIT_OBJECT_0 + 1 == dwWaitResult) {
      milkwave.LogInfo(L"StartAudioCaptureThread: Thread aborted before starting to loopback capture: hr = 0x%08x");
      ERR(L"Thread aborted before starting to loopback capture: hr = 0x%08x", threadArgs.hr);
      return -__LINE__;
    }

    if (WAIT_OBJECT_0 != dwWaitResult) {
      milkwave.LogInfo(L"StartAudioCaptureThread: Unexpected WaitForMultipleObjects return value");
      ERR(L"Unexpected WaitForMultipleObjects return value %u", dwWaitResult);
      return -__LINE__;
    }

    // at this point capture is running
    // wait for the user to press a key or for capture to error out

    // /*HANDLE thread =*/
    // StartRenderThread(instance);
    // WaitForSingleObject(threadRender, INFINITE);

    // NEED TO STOP CAPTURE
    //  at this point capture is running
    //  wait for the user to press a key or for capture to error out
    {
      WaitForSingleObjectOnExit waitForThread(hThreadLoopbackCapture);
      SetEventOnExit setStopEvent(hStopEvent);

      /*
      HANDLE hStdIn = GetStdHandle(STD_INPUT_HANDLE);

      if (INVALID_HANDLE_VALUE == hStdIn) {
          ERR(L"GetStdHandle returned INVALID_HANDLE_VALUE: last error is %u", GetLastError());
          return -__LINE__;
      }

      LOG(L"%s", L"Press Enter to quit...");

      HANDLE rhHandles[2] = { hThreadLoopbackCapture, hStdIn };
      */
      g_plugin.m_nAudioLoopState = 0;
      bool bKeepWaiting = true;
      while (bKeepWaiting) {
        if (threadRender == nullptr) {
          // render thread stopped
          bKeepWaiting = false;
        } else if (g_plugin.m_nAudioLoopState == 1) {
          // audio device changed
          bKeepWaiting = false;
          g_plugin.m_nAudioLoopState = 2;
        } else {
          Sleep(100);
        }
      }  // while
    }  // naked scope

    // at this point the thread is definitely finished

    // MessageBoxA(NULL, "capture loop finished", "loopback", MB_OK);

    DWORD exitCode;
    if (!GetExitCodeThread(hThreadLoopbackCapture, &exitCode)) {
      milkwave.LogInfo(L"StartAudioCaptureThread: GetExitCodeThread failed");
      ERR(L"GetExitCodeThread failed: last error is %u", GetLastError());
      return -__LINE__;
    }

    if (0 != exitCode) {
      milkwave.LogInfo(L"StartAudioCaptureThread: Loopback capture thread exit code unexpected");
      ERR(L"Loopback capture thread exit code is %u; expected 0", exitCode);
      return -__LINE__;
    }

    if (S_OK != threadArgs.hr) {
      ERR(L"Thread HRESULT is 0x%08x", threadArgs.hr);
      // return -__LINE__;
      // probably the device got disconnected, see handling for result > 0 below
      // if this is the topmost thread, do not return
      if (nestingLevel > 0) {
        return 1;
      }
    }
    // let prefs' destructor call mmioClose

    if (g_plugin.m_nAudioLoopState == 2) {
      g_plugin.AddNotificationAudioDevice();

      // not the best solution to build a thread tree like this, but too lazy/scared to refactor right now
      int result = StartAudioCaptureThread(instance, ++nestingLevel);
      if (result != 0) {
        ERR(L"StartAudioCaptureThread failed: %d", result);

        /*
        std::wstringstream ss;
        ss << L"STATUS=Device init \"" << g_plugin.m_szAudioDeviceDisplayName << "\" failed, reverting to \"" << g_plugin.m_szAudioDevicePrevious << "\"";
        statusMessage = ss.str();
        g_plugin.SendMessageToMilkwaveRemote(statusMessage.data());
        */

        // if result > 1, we probably encountered a disconnection error earlier (eg. Bluetooth headphone disconnection),
        // and the m_szAudioDevice was already set using Ctrl+D
        if (result < 0) {
          wcscpy_s(g_plugin.m_szAudioDevice, g_plugin.m_szAudioDevicePrevious);
          bool prevIsRender = (g_plugin.m_nAudioDevicePreviousType == 2);
          g_plugin.SetAudioDeviceDisplayName(g_plugin.m_szAudioDevicePrevious, prevIsRender);
          g_plugin.m_nAudioDeviceActiveType = g_plugin.m_nAudioDevicePreviousType;
        }

        std::wstring statusMessage = L"DEVICE=" + std::wstring(g_plugin.m_szAudioDevice);
        g_plugin.SendMessageToMilkwaveRemote(statusMessage.data());
        g_plugin.AddNotificationAudioDevice();
        result = StartAudioCaptureThread(instance, ++nestingLevel);
      }
    }
  } catch (const std::exception& e) {
    milkwave.LogException(L"StartAudioCaptureThread", e, true);
  }
  return 0;
}

unsigned __stdcall DoSetup(void* param) {
  bool manualTrigger = (param != nullptr);

  if (!manualTrigger) {
    Sleep(3000);  // wait for the render thread to initialize the plugin completely
  }

  if (manualTrigger || (g_plugin.m_ShaderCaching && g_plugin.m_ShaderPrecompileOnStartup)) {
    std::wstring cacheDir = std::wstring(g_plugin.m_szBaseDir) + L"cache";
    std::wstring compiledListPath = cacheDir + L"\\compiled.txt";

    // Abort if compiled.txt already exists
    if (!manualTrigger && std::filesystem::exists(compiledListPath)) {
      milkwave.LogInfo(L"Shader cache already exists, skipping precompilation");
      return -1;
    }

    // Open precompile.txt (always next to the executable, see the shader cache)
    fs::path precompilePath = fs::path(g_plugin.m_szBaseDir) / L"precompile.txt";
    std::ifstream file(precompilePath.wstring().c_str());
    if (!file.is_open()) {
      milkwave.LogInfo(L"Failed to open precompile.txt");
      return -1;
    }

    // Ensure the "cache" directory exists
    try {
      std::filesystem::create_directory(cacheDir);
    } catch (const std::filesystem::filesystem_error& e) {
      milkwave.LogException(L"Failed to create cache directory", e, false);
      return -1;
    }

    // Prepare output file for compiled shader list
    std::wofstream compiledList(compiledListPath);
    if (!compiledList.is_open()) {
      std::wstring msg = L"Precompile failed to create " + compiledListPath;
      wchar_t* writableMsg = &msg[0];  // Get non-const pointer to internal buffer
      g_plugin.AddNotification(writableMsg);
      return -1;
    }

    // Set UTF-8 locale for the output stream
    compiledList.imbue(std::locale(std::locale::empty(), new std::codecvt_utf8<wchar_t>));

    g_plugin.AddNotification(L"Precompiling shaders", 10 * 60);

    int compiledShaders = 0;
    std::string line;
    auto start = std::chrono::high_resolution_clock::now();
    while (std::getline(file, line)) {
      // Skip BOM if present (UTF-8)
      if (!line.empty() && line[0] == '\xEF' && line[1] == '\xBB' && line[2] == '\xBF') {
        line.erase(0, 3);
      }

      // Convert UTF-8 to wide string properly
      std::wstring wLine;
      if (!line.empty()) {
        int size_needed = MultiByteToWideChar(CP_UTF8, 0, &line[0], (int)line.size(), NULL, 0);
        wLine.resize(size_needed);
        MultiByteToWideChar(CP_UTF8, 0, &line[0], (int)line.size(), &wLine[0], size_needed);
      }

      // Trim whitespace
      wLine.erase(0, wLine.find_first_not_of(L" \t"));
      wLine.erase(wLine.find_last_not_of(L" \t") + 1);

      // Skip empty lines or comments
      if (wLine.empty() || wLine[0] == L'#') continue;

      // Check for wildcard
      if (!wLine.empty() && wLine.back() == L'*') {
        // Relative directories are relative to the application directory (see PrecompilePresetShaders)
        fs::path dirPath = wLine.substr(0, wLine.length() - 1);  // Remove '*'
        if (dirPath.is_relative()) dirPath = fs::path(g_plugin.m_szBaseDir) / dirPath;
        if (std::filesystem::exists(dirPath)) {
          for (const auto& entry : std::filesystem::directory_iterator(dirPath)) {
            if (entry.is_regular_file()) {
              PrecompilePresetShaders(entry.path().wstring(), compiledList, compiledShaders);
            }
          }
        }
      } else {
        PrecompilePresetShaders(wLine, compiledList, compiledShaders);
      }
    }

    file.close();
    compiledList.close();
    auto end = std::chrono::high_resolution_clock::now();
    auto duration = std::chrono::duration<double>(end - start);  // fractional seconds
    std::wstringstream ss;
    ss << std::fixed << std::setprecision(2) << duration.count();

    std::wstring message = L"Precompiling " + std::to_wstring(compiledShaders) + L" shaders completed in " + ss.str() + L"s";

    wchar_t szMessage[256];
    wcsncpy_s(szMessage, message.c_str(), _TRUNCATE);
    g_plugin.AddNotification(szMessage, 5);
    milkwave.LogInfo(message);
  }
  return 0;
}

void PrecompilePresetShaders(std::wstring& wLine, std::wofstream& compiledList, int& compiledShaders) {
  wchar_t szFile[MAX_PATH * 2];
  // Treat anything without a drive letter as relative
  if (wLine.find(L":\\") == std::wstring::npos) {
    lstrcpynW(szFile, g_plugin.m_szBaseDir, MAX_PATH * 2);
    int dirLen = lstrlenW(szFile);
    lstrcpynW(szFile + dirLen, wLine.c_str(), MAX_PATH * 2 - dirLen);
  } else {
    lstrcpynW(szFile, wLine.c_str(), MAX_PATH * 2);
  }

  // Compile the shader
  if (std::filesystem::exists(std::filesystem::path(szFile))) {
    auto start = std::chrono::high_resolution_clock::now();
    g_plugin.CompilePresetShadersToFile(szFile);
    auto end = std::chrono::high_resolution_clock::now();
    auto durationMs = std::chrono::duration_cast<std::chrono::milliseconds>(end - start).count();
    std::wstring warn = L" ";
    if (durationMs > 1000) {
      // if compilation took more than 1 second, add a warning
      warn = L"!";
    }
    compiledList << warn << std::setw(8) << std::setfill(L' ') << durationMs << " " << szFile << std::endl;
    compiledShaders++;
  }
}

void StartSetupThread(bool manualTrigger) {
  if (threadSetup != nullptr) {
    DWORD result = WaitForSingleObject(threadSetup, 0);
    if (result == WAIT_TIMEOUT) {
      milkwave.LogInfo(L"Precompilation already running");
      if (manualTrigger) g_plugin.AddNotification(L"Precompilation already running");
      return;
    }
    CloseHandle(threadSetup);
    threadSetup = nullptr;
  }

  HANDLE thread = (HANDLE)_beginthreadex(
      nullptr,
      0,
      &DoSetup,
      (void*)(manualTrigger ? 1 : 0),
      0,
      &threadId);

  if (thread) {
    SetThreadPriority(thread, THREAD_PRIORITY_BELOW_NORMAL);
    threadSetup = thread;
  }
}

static std::wstring GetApplicationVersion() {
  wchar_t modulePath[MAX_PATH];
  DWORD pathLength = GetModuleFileNameW(nullptr, modulePath, _countof(modulePath));
  if (pathLength == 0 || pathLength >= _countof(modulePath)) return L"unknown";

  DWORD versionInfoSize = GetFileVersionInfoSizeW(modulePath, nullptr);
  if (versionInfoSize == 0) return L"unknown";

  std::vector<BYTE> versionInfo(versionInfoSize);
  if (!GetFileVersionInfoW(modulePath, 0, versionInfoSize, versionInfo.data())) return L"unknown";

  LPVOID versionValue = nullptr;
  UINT versionValueSize = 0;
  if (!VerQueryValueW(versionInfo.data(), L"\\StringFileInfo\\040904b0\\FileVersion",
                      &versionValue, &versionValueSize) || versionValueSize == 0) {
    return L"unknown";
  }

  return static_cast<LPCWSTR>(versionValue);
}

int StartThreads(HINSTANCE instance) {
  try {
    // Milkwave: early init so we can read from settings
    g_plugin.PluginPreInitialize(0, 0);

    // early assignment so we can use logging
    // milkwave.Init() may only be called after the window is created due to threading issues
    milkwave.logLevel = g_plugin.m_LogLevel;
    g_plugin.milkwave = &milkwave;
    milkwave.SetLogDirectory(std::filesystem::path(g_plugin.m_szBaseDir) / L"log");

    milkwave.LogInfo(L"Visualizer startup: Version=" + GetApplicationVersion() +
             L" LogLevel=" + std::to_wstring(milkwave.logLevel) + L" BaseDir=" + g_plugin.m_szBaseDir);

    // D3DX9_43.dll is delay-loaded, so load and retain the app-local copy before
    // the first D3DX call. CheckDX9DLL also falls back to an installed runtime.
    if (!g_plugin.CheckDX9DLL()) {
      milkwave.LogInfo(L"DirectX 9 DLL (d3dx9_43.dll) not found, exiting");
      return -1;
    }

    milkwave.LogInfo(L"Starting render thread");
    StartRenderThread(instance);
    // WaitForSingleObject(threadRender, INFINITE);

    milkwave.LogInfo(L"Starting setup thread");
    StartSetupThread(false);

    if (g_plugin.m_bEnableAudioCapture) {
      milkwave.LogInfo(L"Starting audio capture thread");
      StartAudioCaptureThread(instance, 0);
    } else {
      milkwave.LogInfo(L"Audio capture disabled in settings");
      while (true) {
        Sleep(1000);
      }
    }

  } catch (const std::exception& e) {
    milkwave.LogException(L"StartThreads", e, true);
    return -1;
  }

  return 0;
}

void MilkwaveTerminateHandler() {
  try {
    // Re-throw the current exception to get its type/info
    std::exception_ptr exptr = std::current_exception();
    if (exptr) {
      try {
        std::rethrow_exception(exptr);
      } catch (const std::exception& e) {
        milkwave.LogException(L"Unhandled exception (std::terminate)", e, true);
      } catch (...) {
        milkwave.LogInfo(L"Unhandled non-std::exception in std::terminate");
      }
    } else {
      milkwave.LogInfo(L"std::terminate called with no active exception");
    }
  } catch (...) {
    // If logging itself throws, do nothing
  }
  std::abort();  // Ensure abnormal termination
}

void SeTranslatorFunction(unsigned int code, _EXCEPTION_POINTERS* ep) {
  try {
    std::ostringstream oss;
    oss << "SEH exception code0x" << std::hex << code;
    throw std::runtime_error(oss.str());
  } catch (...) {
    // If translator itself fails, rethrow as runtime_error
    throw std::runtime_error("SEH exception (unknown)");
  }
}

// A click on a taskbar jump list task starts a second process with
// "--<action>=<pid>". Ask the running instance to perform the action through
// its pipe and exit without starting another visualizer. If no instance answers,
// "Desktop Mode", "Watermark Mode" and "Flash Info" fall through to a normal
// start if there is no running instance. The arguments must match the JumpListArgument
// constants above.
static bool ForwardJumpListTask(LPCSTR cmdLine) {
  if (cmdLine == nullptr) {
    return false;
  }

  static const struct {
    const char* argument;
    const wchar_t* message;
  } jumpListTasks[] = {
      {"--flash-info=", L"FLASH_INFO"},
      {"--toggle-desktop-mode=", L"SIGNAL|DESKTOP_MODE"},
      {"--toggle-watermark-mode=", L"SIGNAL|WATERMARK"},
      {"--open-remote=", L"SIGNAL|OPEN_REMOTE"},
  };

  for (const auto& jumpListTask : jumpListTasks) {
    const char* marker = strstr(cmdLine, jumpListTask.argument);
    if (marker == nullptr) {
      continue;
    }
    const DWORD targetPid = (DWORD)strtoul(marker + strlen(jumpListTask.argument), nullptr, 10);
    const bool isDesktopModeTask = wcscmp(jumpListTask.message, L"SIGNAL|DESKTOP_MODE") == 0;
    const bool isWatermarkModeTask = wcscmp(jumpListTask.message, L"SIGNAL|WATERMARK") == 0;
    const bool isFlashInfoTask = wcscmp(jumpListTask.message, L"FLASH_INFO") == 0;
    bool forwarded = false;
    if (targetPid != 0) {
      // The click came from the taskbar, so Explorer owns the foreground - not this process and
      // not the running visualizer. This helper is the process Explorer started, so it may pass
      // the right on: the visualizer then takes the keyboard back when it leaves Desktop Mode
      // (see ToggleDesktopMode). Granted before the signal so it is already in place when the
      // running instance reacts.
      if (isDesktopModeTask) {
        AllowSetForegroundWindow(targetPid);
      }

      wchar_t pipeName[64];
      swprintf_s(pipeName, L"\\\\.\\pipe\\Milkwave_%u", targetPid);
      HANDLE hPipe = CreateFileW(pipeName, GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
      if (hPipe != INVALID_HANDLE_VALUE) {
        const DWORD messageBytes = (DWORD)(wcslen(jumpListTask.message) * sizeof(wchar_t));
        DWORD written = 0;
        forwarded = WriteFile(hPipe, jumpListTask.message, messageBytes, &written, nullptr) &&
                    written == messageBytes;
        CloseHandle(hPipe);
      }
    }

    if (!forwarded) {
      if (isDesktopModeTask) {
        // The taskbar keeps the task after the visualizer exits, but its PID then
        // points to a dead pipe. Continue starting normally and enter Desktop Mode.
        startInDesktopModeFromJumpList = true;
        return false;
      }
      if (isWatermarkModeTask) {
        // Same as above: no running visualizer, so start normally and enter Watermark Mode.
        startInWatermarkModeFromJumpList = true;
        return false;
      }
      if (isFlashInfoTask) {
        startWithFlashInfoFromJumpList = true;
        return false;
      }
      // No running visualizer answered. The Remote does not need one, so start it (or raise a
      // running instance) from here instead of exiting without doing anything.
      if (!OpenMilkwaveRemoteExternal()) {
        MessageBoxW(nullptr,
                    L"Could not start Milkwave Remote.\n\nMake sure MilkwaveRemote.exe is in the same folder as "
                    L"MilkwaveVisualizer.exe.",
                    L"Milkwave Visualizer", MB_OK | MB_ICONWARNING | MB_SETFOREGROUND);
      }
    }
    return true;
  }
  return false;
}

// A .milk file is passed as the first command line argument when Milkwave
// Visualizer is associated with .milk files in Windows. Returns the absolute
// path of the first existing .milk/.milk2 argument, or an empty string.
static bool IsPresetFileArgument(const wchar_t* arg) {
  const size_t len = wcslen(arg);
  if (len >= 6 && _wcsicmp(arg + len - 6, L".milk2") == 0) {
    return true;  // double preset
  }
  return len >= 5 && _wcsicmp(arg + len - 5, L".milk") == 0;
}

static std::wstring GetPresetFileFromCommandLine() {
  int argc = 0;
  LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
  if (argv == nullptr) {
    return std::wstring();
  }

  std::wstring presetFile;
  for (int i = 1; i < argc; i++) {
    const wchar_t* arg = argv[i];
    if (!IsPresetFileArgument(arg)) {
      continue;
    }
    if (GetFileAttributesW(arg) == INVALID_FILE_ATTRIBUTES) {
      continue;
    }
    wchar_t fullPath[MAX_PATH];
    if (GetFullPathNameW(arg, MAX_PATH, fullPath, nullptr) == 0) {
      continue;
    }
    presetFile = fullPath;
    break;
  }

  LocalFree(argv);
  return presetFile;
}

struct FindVisualizerContext {
  DWORD excludePid;
  DWORD foundPid;
  HWND foundHwnd;
  bool foundExactTitle;
};

static BOOL CALLBACK FindVisualizerWindowProc(HWND hwnd, LPARAM lParam) {
  auto* ctx = reinterpret_cast<FindVisualizerContext*>(lParam);

  wchar_t className[64];
  if (GetClassNameW(hwnd, className, _countof(className)) == 0 ||
      _wcsicmp(className, L"Direct3DWindowClass") != 0) {
    return TRUE;
  }

  DWORD pid = 0;
  GetWindowThreadProcessId(hwnd, &pid);
  if (pid == 0 || pid == ctx->excludePid) {
    return TRUE;
  }

  // Instances are titled "Milkwave Visualizer" or "Milkwave Visualizer <n>".
  wchar_t title[128];
  static const wchar_t kBaseTitle[] = L"Milkwave Visualizer";
  if (GetWindowTextW(hwnd, title, _countof(title)) == 0 ||
      wcsncmp(title, kBaseTitle, _countof(kBaseTitle) - 1) != 0) {
    return TRUE;
  }

  const bool bExactTitle = (title[_countof(kBaseTitle) - 1] == L'\0');
  if (ctx->foundPid == 0 || (bExactTitle && !ctx->foundExactTitle)) {
    ctx->foundPid = pid;
    ctx->foundHwnd = hwnd;
    ctx->foundExactTitle = bExactTitle;
  }
  return ctx->foundExactTitle ? FALSE : TRUE;  // the first instance wins
}

// ─── TCP network server (Ctrl+Shift+N / Ctrl+N and Remote command buttons) ─────
static bool StartNetworkServer(HWND hwnd) {
  // Determine PIN: clear-text TcpPIN takes precedence, otherwise use PinHash
  std::string pin;
  if (g_plugin.m_szTcpPIN[0] != L'\0') {
    int size = WideCharToMultiByte(CP_UTF8, 0, g_plugin.m_szTcpPIN, -1, nullptr, 0, nullptr, nullptr);
    if (size > 0) {
      pin.resize(size - 1);
      WideCharToMultiByte(CP_UTF8, 0, g_plugin.m_szTcpPIN, -1, &pin[0], size, nullptr, nullptr);
    }
  }
  return g_tcpServer.Start(g_plugin.m_TcpPort, pin,
                           [hwnd](TcpClientConnection& client, const std::wstring& msg) {
                             g_respondingTcpClient = &client;
                             wchar_t* copy = (wchar_t*)malloc((msg.size() + 1) * sizeof(wchar_t));
                             if (copy) {
                               wcscpy_s(copy, msg.size() + 1, msg.c_str());
                               PostMessageW(hwnd, WM_USER_PIPE_IPC_MESSAGE, 1, (LPARAM)copy);
                             }
                           });
}

// Ctrl+Shift+N and the Remote's "Toggle Network Server" button function.
void ToggleNetworkServer(HWND hwnd) {
  if (g_tcpServer.IsRunning()) {
    g_tcpServer.Stop();
    g_plugin.m_TcpEnabled = false;
    g_plugin.AddNotification(L"Network Server stopped");
  } else if (StartNetworkServer(hwnd)) {
    g_plugin.m_TcpEnabled = true;
    wchar_t buf[256];
    swprintf_s(buf, L"Network Server started on port %d", g_plugin.m_TcpPort);
    g_plugin.AddNotification(buf);
  } else {
    g_plugin.AddNotification(L"Network Server failed to start");
  }
  // Persist TcpEnabled to settings.ini
  WritePrivateProfileStringW(L"Network", L"TcpEnabled", g_plugin.m_TcpEnabled ? L"1" : L"0", g_plugin.GetConfigIniFile());
}

// Ctrl+N and the Remote's "Network Server Status" button function.
void ShowNetworkServerStatus() {
  const bool running = g_tcpServer.IsRunning();
  auto clients = g_tcpServer.GetConnectedClients();
  wchar_t buf[1024];
  if (running) {
    std::wstring clientList;
    for (const auto& c : clients) {
      int nameSize = MultiByteToWideChar(CP_UTF8, 0, c.deviceName.data(), (int)c.deviceName.size(), nullptr, 0);
      std::wstring wName(nameSize, 0);
      MultiByteToWideChar(CP_UTF8, 0, c.deviceName.data(), (int)c.deviceName.size(), &wName[0], nameSize);
      if (!clientList.empty()) clientList += L", ";
      clientList += wName;
    }
    if (clients.empty()) {
      swprintf_s(buf, L"Network Server: ON (port %d)\nNo clients connected  [CTRL+SHIFT+N to stop]",
                 g_tcpServer.GetPort());
    } else {
      swprintf_s(buf, L"Network Server: ON (port %d)\n%d client(s): %s  [CTRL+SHIFT+N to stop]",
                 g_tcpServer.GetPort(), (int)clients.size(), clientList.c_str());
    }
  } else {
    swprintf_s(buf, L"Network Server: OFF  [CTRL+SHIFT+N to start]");
  }
  g_plugin.AddError(buf, 8.0f, ERR_NOTIFY, false);
}

// Desktop Mode re-parents the render window below the desktop icons (or the wallpaper WorkerW),
// so it is no longer a top-level window and EnumWindows cannot see it. Search the children of
// every top-level window for the render window.
static BOOL CALLBACK FindNestedVisualizerWindowProc(HWND hwnd, LPARAM lParam) {
  if (GetWindow(hwnd, GW_CHILD) == nullptr) {
    return TRUE;
  }
  EnumChildWindows(hwnd, FindVisualizerWindowProc, lParam);
  return TRUE;
}

static DWORD FindRunningVisualizerPid(HWND* pHwndOut = nullptr) {
  FindVisualizerContext ctx{GetCurrentProcessId(), 0, nullptr, false};
  EnumWindows(FindVisualizerWindowProc, reinterpret_cast<LPARAM>(&ctx));
  if (ctx.foundPid == 0) {
    EnumWindows(FindNestedVisualizerWindowProc, reinterpret_cast<LPARAM>(&ctx));
  }
  if (pHwndOut != nullptr) {
    *pHwndOut = ctx.foundHwnd;
  }
  return ctx.foundPid;
}

// Opening a preset file is a deliberate user action, so the running visualizer
// should end up visible: restore it if minimized and raise it to the foreground.
// The process Explorer launched still owns the foreground right at this point,
// which is why this can work from a short-lived helper process.
static void BringVisualizerToFront(HWND hwnd) {
  if (hwnd == nullptr || !IsWindow(hwnd)) {
    return;
  }

  if (IsIconic(hwnd)) {
    ShowWindow(hwnd, SW_RESTORE);
  } else {
    ShowWindow(hwnd, SW_SHOW);
  }

  if (!SetForegroundWindow(hwnd)) {
    // Windows can still refuse the activation (e.g. another app owns the
    // foreground); nudge the user with a taskbar flash instead of failing.
    FLASHWINFO flashInfo = {};
    flashInfo.cbSize = sizeof(flashInfo);
    flashInfo.hwnd = hwnd;
    flashInfo.dwFlags = FLASHW_ALL | FLASHW_TIMERNOFG;
    flashInfo.uCount = 3;
    FlashWindowEx(&flashInfo);
  }
}

// Opening a .milk file while a visualizer runs must not start a second instance:
// send the file to the running one as an OPEN_PRESET= pipe message and let this process
// exit. Without a running instance the path is remembered so the engine loads it
// instead of the configured startup preset and switches the preset folder to the
// file's folder (see m_szCommandLinePreset).
// Returns true when the process should exit without starting a visualizer.
static bool ForwardPresetFileToRunningInstance() {
  const std::wstring presetFile = GetPresetFileFromCommandLine();
  if (presetFile.empty()) {
    return false;
  }

  HWND targetHwnd = nullptr;
  const DWORD targetPid = FindRunningVisualizerPid(&targetHwnd);
  if (targetPid != 0) {
    wchar_t pipeName[64];
    swprintf_s(pipeName, L"\\\\.\\pipe\\Milkwave_%u", targetPid);
    HANDLE hPipe = CreateFileW(pipeName, GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
    if (hPipe != INVALID_HANDLE_VALUE) {
      const std::wstring message = L"OPEN_PRESET=" + presetFile;
      DWORD written = 0;
      // UTF-16 including the terminating NUL, like the other pipe clients.
      WriteFile(hPipe, message.c_str(), (DWORD)((message.size() + 1) * sizeof(wchar_t)), &written, nullptr);
      CloseHandle(hPipe);
      // Desktop Mode: the render window is a non-activatable child of the desktop, so there is
      // nothing to raise - the preset simply replaces the wallpaper behind the icons.
      const bool desktopModeTarget =
          targetHwnd != nullptr && (GetWindowLongPtrW(targetHwnd, GWL_STYLE) & WS_CHILD) != 0;
      if (!desktopModeTarget) {
        // Tell the shell the target may take the foreground even though we are the
        // process that was granted it, then raise the visualizer ourselves.
        AllowSetForegroundWindow(targetPid);
        BringVisualizerToFront(targetHwnd);
      }
      OutputDebugStringW(L"Forwarded preset: ");
      OutputDebugStringW(presetFile.c_str());
      OutputDebugStringW(L"\n");
      return true;
    }
  }

  wcscpy_s(g_plugin.m_szCommandLinePreset, MAX_PATH, presetFile.c_str());
  return false;
}

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, PSTR szCmdLine, int iCmdShow) {
  if (ForwardJumpListTask(szCmdLine)) {
    return 0;
  }

  if (ForwardPresetFileToRunningInstance()) {
    return 0;
  }

  // Stable application ID so the taskbar treats the render window, the Desktop
  // Mode controller window and the jump list tasks as one application.
  SetCurrentProcessExplicitAppUserModelID(kMilkwaveAppUserModelId);

  std::set_terminate(MilkwaveTerminateHandler);
  api_orig_hinstance = hInstance;

  // Install SEH -> C++ translator so SEH (e.g., access violations) become catchable std::exception
  _set_se_translator(SeTranslatorFunction);

#ifdef _DEBUG
  // Resolve the Release folder relative to the executable location.
  // This avoids depending on whatever cwd the debugger starts with.
  wchar_t exePath[MAX_PATH];
  GetModuleFileNameW(NULL, exePath, MAX_PATH);

  fs::path fullPath(exePath);
  fs::path releaseDir = fullPath.parent_path().parent_path().parent_path().parent_path() / L"Release";

  std::wstring baseDir = releaseDir.wstring();
  if (!baseDir.empty() && baseDir.back() != L'\\') {
    baseDir.push_back(L'\\');
  }

  SetCurrentDirectoryW(baseDir.c_str());
  wcscpy_s(g_plugin.m_szBaseDir, baseDir.c_str());
  // swprintf(cwd, sizeof(cwd) / sizeof(cwd[0]), L"WinMain: WorkingDir=%s\n", cwd);
  OutputDebugStringW(g_plugin.m_szBaseDir);
  OutputDebugStringW(L"\n");
#else
  wchar_t exePath[MAX_PATH];
  GetModuleFileNameW(NULL, exePath, MAX_PATH);

  fs::path fullPath(exePath);
  fs::path exeDir = fullPath.parent_path();

  std::wstring baseDir = exeDir.wstring();
  if (!baseDir.empty() && baseDir.back() != L'\\') {
    baseDir += L'\\';
  }

  // Relative paths on the command line and in settings.ini (e.g. a relative startup
  // preset saved from an older run) are resolved against the Visualizer folder, not the
  // folder the launcher happened to start the process in.
  SetCurrentDirectoryW(baseDir.c_str());
  wcscpy_s(g_plugin.m_szBaseDir, MAX_PATH, baseDir.c_str());
#endif
  int res = 0;
  try {
    res = StartThreads(hInstance);
  } catch (const std::exception& e) {
    milkwave.LogException(L"WinMain", e, true);
  }
  milkwave.LogInfo(L"WinMain ended, result=" + std::to_wstring(res));
  return res;
}

static std::string title;

#ifdef DEBUG
struct _DEBUG_STATE {
  _DEBUG_STATE() {}

  ~_DEBUG_STATE() {
    _CrtDumpMemoryLeaks();
  }
};

_DEBUG_STATE ds;
#endif
