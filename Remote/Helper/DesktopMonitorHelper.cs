using System.Runtime.InteropServices;

namespace MilkwaveRemote.Helper {
  internal sealed class DesktopMonitorInfo {
    // GDI device name, the identifier the visualizer stores in DesktopModeMonitors (\\.\DISPLAY1).
    public string DeviceName = "";
    // "1: DELL U2412M (1920x1080) (Primary)", shown in the Remote's Desktop Mode list.
    public string Label = "";
    public bool IsPrimary;
  }

  // Enumerates the connected monitors for the Desktop Mode selection in the Remote. Uses
  // EnumDisplayMonitors directly (not Screen.AllScreens, which caches the list and may still
  // hand out the old monitors while a display change is being processed).
  internal static class DesktopMonitorHelper {
    private const int MONITORINFOF_PRIMARY = 0x00000001;

    [StructLayout(LayoutKind.Sequential)]
    private struct RECT {
      public int Left, Top, Right, Bottom;
    }

    [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)]
    private struct MONITORINFOEX {
      public int cbSize;
      public RECT rcMonitor;
      public RECT rcWork;
      public int dwFlags;
      [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 32)] public string szDevice;
    }

    [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)]
    private struct DISPLAY_DEVICE {
      public int cb;
      [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 32)] public string DeviceName;
      [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 128)] public string DeviceString;
      public int StateFlags;
      [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 128)] public string DeviceID;
      [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 128)] public string DeviceKey;
    }

    private delegate bool MonitorEnumProc(IntPtr hMonitor, IntPtr hdc, IntPtr lprcMonitor, IntPtr dwData);

    [DllImport("user32.dll")]
    private static extern bool EnumDisplayMonitors(IntPtr hdc, IntPtr lprcClip,
        MonitorEnumProc lpfnEnum, IntPtr dwData);

    [DllImport("user32.dll", CharSet = CharSet.Unicode)]
    private static extern bool GetMonitorInfo(IntPtr hMonitor, ref MONITORINFOEX lpmi);

    [DllImport("user32.dll", CharSet = CharSet.Unicode)]
    private static extern bool EnumDisplayDevices(string lpDevice, uint iDevNum,
        ref DISPLAY_DEVICE lpDisplayDevice, uint dwFlags);

    public static List<DesktopMonitorInfo> GetMonitors() {
      var monitors = new List<DesktopMonitorInfo>();
      MonitorEnumProc callback = (hMonitor, hdc, lprcMonitor, dwData) => {
        MONITORINFOEX info = new MONITORINFOEX();
        info.cbSize = Marshal.SizeOf<MONITORINFOEX>();
        if (GetMonitorInfo(hMonitor, ref info)) {
          int width = info.rcMonitor.Right - info.rcMonitor.Left;
          int height = info.rcMonitor.Bottom - info.rcMonitor.Top;
          string label = GetDisplayNumber(info.szDevice) + ": " + GetFriendlyName(info.szDevice) +
                         $" ({width}x{height})";
          bool isPrimary = (info.dwFlags & MONITORINFOF_PRIMARY) != 0;
          if (isPrimary) {
            label += " (Primary)";
          }
          monitors.Add(new DesktopMonitorInfo { DeviceName = info.szDevice, Label = label, IsPrimary = isPrimary });
        }
        return true;
      };
      EnumDisplayMonitors(IntPtr.Zero, IntPtr.Zero, callback, IntPtr.Zero);
      GC.KeepAlive(callback);  // the delegate must stay alive until EnumDisplayMonitors returns
      return monitors;
    }

    // Device name of the monitor Windows currently treats as primary, or "" when none was found.
    public static string GetPrimaryDeviceName() {
      foreach (DesktopMonitorInfo monitor in GetMonitors()) {
        if (monitor.IsPrimary) {
          return monitor.DeviceName;
        }
      }
      return "";
    }

    private static string GetFriendlyName(string deviceName) {
      DISPLAY_DEVICE device = new DISPLAY_DEVICE();
      device.cb = Marshal.SizeOf<DISPLAY_DEVICE>();
      if (EnumDisplayDevices(deviceName, 0, ref device, 0) && !string.IsNullOrWhiteSpace(device.DeviceString)) {
        return device.DeviceString.Trim();
      }
      return "Monitor";
    }

    private static string GetDisplayNumber(string deviceName) {
      const string prefix = @"\\.\DISPLAY";
      return deviceName.StartsWith(prefix, StringComparison.OrdinalIgnoreCase)
          ? deviceName.Substring(prefix.Length)
          : deviceName;
    }
  }
}
