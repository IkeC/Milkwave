using System.ComponentModel;
using System.Runtime.InteropServices;

namespace MilkwaveRemote.Helper {
  public class FlatTabControl : TabControl {
    #region Public Properties

    [Description("Color for a decorative line"), Category("Appearance")]
    public Color LineColor { get; set; } = SystemColors.Highlight;

    private Color borderColor = SystemColors.ControlDark;
    private Color selectTabColor = SystemColors.ControlLight;
    private Color selectedForeColor = SystemColors.HighlightText;
    private Color backColor = SystemColors.Control;

    [Description("Color for all Borders"), Category("Appearance")]
    public Color BorderColor {
      get => borderColor;
      set {
        borderColor = value;
        InvalidateScrollButtons();
      }
    }

    [Description("Back color for selected Tab"), Category("Appearance")]
    public Color SelectTabColor {
      get => selectTabColor;
      set {
        selectTabColor = value;
        InvalidateScrollButtons();
      }
    }

    [Description("Fore Color for Selected Tab"), Category("Appearance")]
    public Color SelectedForeColor {
      get => selectedForeColor;
      set {
        selectedForeColor = value;
        InvalidateScrollButtons();
      }
    }

    [Description("Back Color for un-selected tabs"), Category("Appearance")]
    public Color TabColor { get; set; } = SystemColors.ControlLight;

    [Description("Background color for the whole control"), Category("Appearance"), Browsable(true)]
    public override Color BackColor {
      get => backColor;
      set {
        backColor = value;
        InvalidateScrollButtons();
        Invalidate();
      }
    }

    [Description("Fore Color for all Texts"), Category("Appearance")]
    public override Color ForeColor { get; set; } = SystemColors.ControlText;

    [Description("Shows a Close Button on each tab"), Category("Appearance")]
    public bool ShowTabCloseButton { get; set; } = true;

    [Description("Color for the Close Button on each tab"), Category("Appearance")]
    public Color TabCloseColor { get; set; }

    #endregion Public Properties

    protected override void InitLayout() {
      SetStyle(ControlStyles.AllPaintingInWmPaint, true);
      SetStyle(ControlStyles.DoubleBuffer, true);
      SetStyle(ControlStyles.ResizeRedraw, true);
      SetStyle(ControlStyles.SupportsTransparentBackColor, true);
      SetStyle(ControlStyles.UserPaint, true);
      base.InitLayout();

      TabCloseColor = ForeColor;
    }

    protected override void OnCreateControl() {
      base.OnCreateControl();
      Appearance = TabAppearance.Buttons;
      SizeMode = TabSizeMode.Fixed;
      // DPI-aware tab height and width
      float dpi = DeviceDpi;
      if (dpi < 96f) {
        dpi = 96f; // Ensure minimum DPI
      }

      int baseHeight = 20;
      int baseWidth = 73;
      int scaledHeight = Math.Max(baseHeight, (int)(baseHeight * dpi / 96f));
      int scaledWidth = Math.Max(baseWidth, (int)(baseWidth * dpi / 96f));

      ItemSize = new Size(scaledWidth, scaledHeight);
      DrawMode = TabDrawMode.OwnerDrawFixed;
    }

    protected override void OnHandleCreated(EventArgs e) {
      base.OnHandleCreated(e);
      // The scroll buttons of the previous handle cannot be painted any more.
      ReleaseScrollButtonPainter();
      EnsureScrollButtonPainter();
    }

    protected override void Dispose(bool disposing) {
      if (disposing) {
        ReleaseScrollButtonPainter();
      }
      base.Dispose(disposing);
    }

    protected override void OnPaint(PaintEventArgs e) {
      EnsureScrollButtonPainter();
      base.OnPaint(e);
      DrawControl(e.Graphics);
    }


    private delegate bool PreRemoveTab(int indx);
    private PreRemoveTab? PreRemoveTabPage;
    private bool OverCloseTab = false;

    protected override void OnMouseClick(MouseEventArgs e) {
      // Reacts to the Click on the Close Tab Button:
      if (ShowTabCloseButton) {
        Point p = e.Location;
        for (int i = 0; i < TabCount; i++) {
          Rectangle r = GetTabRect(i);
          r.Offset(6, 8);
          r.Width = 12;
          r.Height = 12;
          if (r.Contains(p)) {
            CloseTab(i);
          }
        }
      }
    }
    protected override void OnMouseMove(MouseEventArgs e) {
      /* Hightlighs the Close Button when the Mouse is over it  */
      if (ShowTabCloseButton) {
        Point p = e.Location;
        for (int i = 0; i < TabCount; i++) {
          Rectangle r = GetTabRect(i);
          r.Offset(6, 8);
          r.Width = 12;
          r.Height = 12;

          OverCloseTab = r.Contains(p); //<- Mouse is over the Close button

          if (OverCloseTab) {
            DrawTab(CreateGraphics(), TabPages[i], i);
          } else {
            if (TabCloseColor == Color.Red) {
              DrawTab(CreateGraphics(), TabPages[i], i);
            }
          }
        }
      }
      //base.OnMouseMove(e);
    }
    private void CloseTab(int i) {
      if (PreRemoveTabPage != null) {
        bool closeIt = PreRemoveTabPage(i);
        if (!closeIt)
          return;
      }
      TabPages.Remove(TabPages[i]);
    }

    internal void DrawControl(Graphics g) {
      try {
        if (!Visible) {
          return;
        }

        Rectangle clientRectangle = ClientRectangle;
        clientRectangle.Inflate(2, 2);

        // Whole Control Background:
        using (Brush bBackColor = new SolidBrush(BackColor)) {
          g.FillRectangle(bBackColor, ClientRectangle);
        }

        Region region = g.Clip;

        for (int i = 0; i < TabCount; i++) {
          DrawTab(g, TabPages[i], i);
          // tab content
          TabPages[i].BackColor = TabColor;
        }

        g.Clip = region;

        using (Pen border = new Pen(BorderColor)) {
          // does nothing??
          g.DrawRectangle(border, clientRectangle);

          if (SelectedTab != null) {
            clientRectangle.Offset(1, 1);
            clientRectangle.Width -= 2;
            clientRectangle.Height -= 2;
            g.DrawRectangle(border, clientRectangle);
            clientRectangle.Width -= 1;
            clientRectangle.Height -= 1;
            g.DrawRectangle(border, clientRectangle);
          }
        }

        // Draw a 1 px white border around the tab content area
        if (SelectedTab != null) {
          Rectangle contentRectangle = DisplayRectangle;

          // Milkwave customization
          contentRectangle.X -= 3;
          contentRectangle.Y -= 1;
          contentRectangle.Width += 5;
          contentRectangle.Height += 3;

          using (Pen border = new Pen(BorderColor, 1)) {
            g.DrawRectangle(border, contentRectangle);
          }
        }
      } catch { }
    }


    internal void DrawTab(Graphics g, TabPage customTabPage, int nIndex) {
      Rectangle tabRect = GetTabRect(nIndex);
      Rectangle tabTextRect = GetTabRect(nIndex);
      bool isSelected = SelectedIndex == nIndex;
      Point[] points;

      if (Alignment == TabAlignment.Top) {
        points = new[]
        {

          new Point(tabRect.Left+3, tabRect.Bottom),
          new Point(tabRect.Left+3, tabRect.Top + 0),
          new Point(tabRect.Left + 0, tabRect.Top),
          new Point(tabRect.Right - 0, tabRect.Top),
          new Point(tabRect.Right, tabRect.Top + 0),
          new Point(tabRect.Right, tabRect.Bottom),
          new Point(tabRect.Left+3, tabRect.Bottom)
        };
      } else {
        points = new[]
        {
          new Point(tabRect.Left, tabRect.Top),
          new Point(tabRect.Right, tabRect.Top),
          new Point(tabRect.Right, tabRect.Bottom - 0),
          new Point(tabRect.Right - 0, tabRect.Bottom),
          new Point(tabRect.Left + 0, tabRect.Bottom),
          new Point(tabRect.Left, tabRect.Bottom - 0),
          new Point(tabRect.Left, tabRect.Top)
        };
      }

      // Draws the Tab Header:
      Color HeaderColor = isSelected ? SelectTabColor : BackColor;
      using (Brush brush = new SolidBrush(HeaderColor)) {
        // g.FillPolygon(brush, points);
        // g.DrawPolygon(new Pen(HeaderColor), points);
        tabRect.Height += 1;
        tabRect.Width -= 1;
        g.FillRectangle(brush, tabRect);
        if (isSelected) {
          Point TopLeft = new Point(tabRect.Left - 1, tabRect.Top);
          Point TopRight = new Point(tabRect.Left - 1 + tabRect.Width, tabRect.Top);
          Point BottomLeft = new Point(tabRect.Left - 1, tabRect.Top + tabRect.Height);
          Point BottomRight = new Point(tabRect.Left - 1 + tabRect.Width, tabRect.Top + tabRect.Height);

          //g.DrawRectangle(new Pen(BorderColor), tabRect);
          g.DrawLine(new Pen(BorderColor), TopLeft, TopRight);
          g.DrawLine(new Pen(BorderColor), TopLeft, BottomLeft);
          g.DrawLine(new Pen(BorderColor), TopRight, BottomRight);

          /*
          g.DrawLine(new Pen(BackColor),
            new Point(tabRect.Left, tabRect.Top), new Point(tabRect.Left + 3, tabRect.Top));
          g.DrawLine(new Pen(Color.DodgerBlue),
            new Point(tabRect.Left + 3, tabRect.Top), new Point(tabRect.Left + tabRect.Width, tabRect.Top));
          */
        }
      }

      // Draws a Close Button:
      if (ShowTabCloseButton) {
        Rectangle r = tabTextRect;
        r = GetTabRect(nIndex);
        r.Offset(6, 8); //Vertically Centered
        r.Height = 5;
        r.Width = 5;

        // If Mouse is over the CloseButton, it Draws it in Red, otherwise uses default Color:
        TabCloseColor = OverCloseTab ? Color.Red : ForeColor;
        Brush b = new SolidBrush(TabCloseColor);
        Pen p = new Pen(b);

        // Draws an X:
        g.DrawLine(p, r.X, r.Y, r.X + r.Width, r.Y + r.Height);
        g.DrawLine(p, r.X + r.Width, r.Y, r.X, r.Y + r.Height);

      }

      // Draws the Title of the Tab:
      Rectangle rectangleF = tabTextRect;
      rectangleF.Y += 1; // Horizontally Centered
      TextRenderer.DrawText(g, customTabPage.Text, Font, rectangleF, isSelected ? SelectedForeColor : ForeColor);
    }

    #region Tab Scroll Buttons

    // The scroll arrows of a tab strip are a native msctls_updown32 child window that is painted
    // by the current Windows visual style. That style has no dark variant, so the window is
    // subclassed and repainted with the tab colors. It keeps handling its own input, so the
    // scrolling behavior is unchanged.

    private const string ScrollButtonsClassName = "msctls_updown32";
    private const int WM_PAINT = 0x000F;
    private const int WM_ERASEBKGND = 0x0014;
    private const int WM_PRINT = 0x0317;
    private const int WM_PRINTCLIENT = 0x0318;

    private ScrollButtonPainter? scrollButtonPainter;

    [StructLayout(LayoutKind.Sequential)]
    private struct NativeRect {
      public int Left, Top, Right, Bottom;
    }

    [StructLayout(LayoutKind.Sequential)]
    private struct NativePoint {
      public int X, Y;
    }

    [StructLayout(LayoutKind.Sequential)]
    private struct NativePaintStruct {
      public IntPtr DeviceContext;
      public int Erase;
      public NativeRect PaintRect;
      public int Restore;
      public int IncUpdate;
      [MarshalAs(UnmanagedType.ByValArray, SizeConst = 32)]
      public byte[] Reserved;
    }

    [DllImport("user32.dll", CharSet = CharSet.Unicode)]
    private static extern IntPtr FindWindowEx(IntPtr parent, IntPtr after, string className, string? windowName);

    [DllImport("user32.dll")]
    private static extern IntPtr BeginPaint(IntPtr window, out NativePaintStruct paint);

    [DllImport("user32.dll")]
    private static extern bool EndPaint(IntPtr window, ref NativePaintStruct paint);

    [DllImport("user32.dll")]
    private static extern bool GetClientRect(IntPtr window, out NativeRect rect);

    [DllImport("user32.dll")]
    private static extern bool GetCursorPos(out NativePoint point);

    [DllImport("user32.dll")]
    private static extern bool ScreenToClient(IntPtr window, ref NativePoint point);

    [DllImport("user32.dll")]
    private static extern bool InvalidateRect(IntPtr window, IntPtr rect, bool erase);

    private void InvalidateScrollButtons() {
      if (scrollButtonPainter != null && scrollButtonPainter.Handle != IntPtr.Zero) {
        InvalidateRect(scrollButtonPainter.Handle, IntPtr.Zero, true);
      }
    }

    private void EnsureScrollButtonPainter() {
      if (scrollButtonPainter != null || !IsHandleCreated) {
        return;
      }

      IntPtr scrollButtons = FindWindowEx(Handle, IntPtr.Zero, ScrollButtonsClassName, null);
      if (scrollButtons == IntPtr.Zero) {
        return;
      }

      scrollButtonPainter = new ScrollButtonPainter(this);
      scrollButtonPainter.AssignHandle(scrollButtons);
      InvalidateRect(scrollButtons, IntPtr.Zero, true);
    }

    private void ReleaseScrollButtonPainter() {
      if (scrollButtonPainter == null) {
        return;
      }

      scrollButtonPainter.ReleaseHandle();
      scrollButtonPainter = null;
    }

    private sealed class ScrollButtonPainter : NativeWindow {
      private readonly FlatTabControl owner;

      public ScrollButtonPainter(FlatTabControl owner) {
        this.owner = owner;
      }

      protected override void WndProc(ref Message message) {
        switch (message.Msg) {
          case WM_PAINT: {
            IntPtr deviceContext = BeginPaint(message.HWnd, out NativePaintStruct paint);
            if (deviceContext != IntPtr.Zero) {
              using (Graphics graphics = Graphics.FromHdc(deviceContext)) {
                Draw(graphics, message.HWnd);
              }
            }
            EndPaint(message.HWnd, ref paint);
            return;
          }
          case WM_ERASEBKGND:
            message.Result = (IntPtr)1;
            return;
          case WM_PRINT:
          case WM_PRINTCLIENT:
            if (message.WParam != IntPtr.Zero) {
              using (Graphics graphics = Graphics.FromHdc(message.WParam)) {
                Draw(graphics, message.HWnd);
              }
            }
            return;
        }

        base.WndProc(ref message);
      }

      private void Draw(Graphics graphics, IntPtr window) {
        if (!GetClientRect(window, out NativeRect client)) {
          return;
        }

        int width = client.Right - client.Left;
        int height = client.Bottom - client.Top;
        if (width < 2 || height < 2) {
          return;
        }

        using (Brush background = new SolidBrush(owner.BackColor)) {
          graphics.FillRectangle(background, 0, 0, width, height);
        }

        // Highlighting is derived from the current cursor position because the native control
        // invalidates itself for hover, pressed and captured states.
        NativePoint cursor;
        bool hasCursor = GetCursorPos(out cursor) && ScreenToClient(window, ref cursor)
          && cursor.Y >= 0 && cursor.Y < height;

        int half = width / 2;
        DrawButton(graphics, new Rectangle(0, 0, half, height), false, hasCursor && cursor.X >= 0 && cursor.X < half);
        DrawButton(graphics, new Rectangle(half, 0, width - half, height), true, hasCursor && cursor.X >= half);
      }

      private void DrawButton(Graphics graphics, Rectangle bounds, bool pointsRight, bool highlighted) {
        using (Brush background = new SolidBrush(highlighted ? owner.SelectTabColor : owner.BackColor)) {
          graphics.FillRectangle(background, bounds);
        }
        using (Pen border = new Pen(owner.BorderColor)) {
          graphics.DrawRectangle(border, bounds.X, bounds.Y, bounds.Width - 1, bounds.Height - 1);
        }

        int size = Math.Max(2, Math.Min(bounds.Width, bounds.Height) / 4);
        int centerX = bounds.X + bounds.Width / 2;
        int centerY = bounds.Y + bounds.Height / 2;
        Point[] arrow = pointsRight
          ? new[] {
              new Point(centerX - size / 2, centerY - size),
              new Point(centerX + size, centerY),
              new Point(centerX - size / 2, centerY + size)
            }
          : new[] {
              new Point(centerX + size / 2, centerY - size),
              new Point(centerX - size, centerY),
              new Point(centerX + size / 2, centerY + size)
            };
        using (Brush arrowBrush = new SolidBrush(owner.SelectedForeColor)) {
          graphics.FillPolygon(arrowBrush, arrow);
        }
      }
    }

    #endregion Tab Scroll Buttons
  }
}
