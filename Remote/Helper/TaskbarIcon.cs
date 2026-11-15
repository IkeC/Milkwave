using System.Runtime.InteropServices;

namespace MilkwaveRemote.Helper {

  /// <summary>
  /// Keeps the icon of the main window valid.
  /// Windows draws a taskbar button with the icon the window reports at the moment the button is
  /// created. WinForms only sends the icons while the window handle is created, so a taskbar button
  /// that appears later than the window leaves the button with the generic application icon on some
  /// systems: when the Remote is started together with Windows (the shell is still starting), when
  /// explorer.exe restarted, or after the icon size changed with the display scaling. The icons are
  /// therefore sent again on "TaskbarButtonCreated", the message Windows sends for a new button.
  /// </summary>
  internal sealed class TaskbarIcon {
    private const int WM_SETICON = 0x0080;
    private const int WM_SETTINGCHANGE = 0x001A;
    private const int ICON_SMALL = 0;
    private const int ICON_BIG = 1;
    private const int GCLP_HICON = -14;
    private const int GCLP_HICONSM = -34;
    private const int SPI_SETICONMETRICS = 0x002E;
    private const int SPI_SETICONS = 0x0058;

    [DllImport("user32.dll", CharSet = CharSet.Unicode)]
    private static extern uint RegisterWindowMessage(string messageName);

    [DllImport("user32.dll")]
    private static extern IntPtr SendMessage(IntPtr hWnd, int message, IntPtr wParam, IntPtr lParam);

    [DllImport("user32.dll", EntryPoint = "SetClassLongPtr")]
    private static extern IntPtr SetClassLongPtr(IntPtr hWnd, int index, IntPtr newLong);

    private static readonly int taskbarButtonCreatedMessage = (int)RegisterWindowMessage("TaskbarButtonCreated");

    private readonly Form form;
    private Icon smallIcon;
    private Icon bigIcon;
    private Size smallIconSize;
    private Size bigIconSize;

    public TaskbarIcon(Form form) {
      this.form = form;
      form.HandleCreated += (sender, e) => Apply();
      form.HandleDestroyed += (sender, e) => ReleaseIcons();
    }

    /// <summary>
    /// Handles the messages with which Windows asks for the icon again. Called from the form's
    /// WndProc, after the base implementation has run.
    /// </summary>
    public void ProcessMessage(ref Message m) {
      try {
        if (taskbarButtonCreatedMessage != 0 && m.Msg == taskbarButtonCreatedMessage) {
          // A new taskbar button exists: give it the icons while it is drawn for the first time.
          Apply();
        } else if (m.Msg == WM_SETTINGCHANGE
                   && ((int)m.WParam == SPI_SETICONMETRICS || (int)m.WParam == SPI_SETICONS)) {
          // The system icon sizes changed (theme or display scaling).
          Apply();
        }
      } catch (Exception ex) {
        Program.LogToFile($"Taskbar icon: {ex.Message}");
      }
    }

    private void Apply() {
      if (!form.IsHandleCreated || form.Icon == null) {
        return;
      }

      try {
        // Derive both icons from the form's multi-size .ico so every size is taken from the file
        // instead of being stretched from a single bitmap.
        Size smallSize = SystemInformation.SmallIconSize;
        if (smallIcon == null || smallIconSize != smallSize) {
          ReleaseSmallIcon();
          smallIcon = new Icon(form.Icon, smallSize);
          smallIconSize = smallSize;
        }

        Size bigSize = SystemInformation.IconSize;
        if (bigIcon == null || bigIconSize != bigSize) {
          ReleaseBigIcon();
          bigIcon = new Icon(form.Icon, bigSize);
          bigIconSize = bigSize;
        }

        IntPtr handle = form.Handle;
        SendMessage(handle, WM_SETICON, ICON_BIG, bigIcon.Handle);
        SendMessage(handle, WM_SETICON, ICON_SMALL, smallIcon.Handle);
        // While no icon is set on the window itself, Windows falls back to the icon of the window
        // class, which WinForms leaves empty.
        SetClassLongPtr(handle, GCLP_HICON, bigIcon.Handle);
        SetClassLongPtr(handle, GCLP_HICONSM, smallIcon.Handle);
      } catch (Exception ex) {
        Program.LogToFile($"Taskbar icon: {ex.Message}");
      }
    }

    private void ReleaseIcons() {
      ReleaseSmallIcon();
      ReleaseBigIcon();
    }

    private void ReleaseSmallIcon() {
      if (smallIcon != null) {
        smallIcon.Dispose();
        smallIcon = null;
      }
      smallIconSize = Size.Empty;
    }

    private void ReleaseBigIcon() {
      if (bigIcon != null) {
        bigIcon.Dispose();
        bigIcon = null;
      }
      bigIconSize = Size.Empty;
    }
  }
}
