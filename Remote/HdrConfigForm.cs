using MilkwaveRemote.Helper;

namespace MilkwaveRemote {
  internal sealed class HdrConfigValues {
    public decimal PaperWhiteNits { get; set; }
    public decimal PeakNits { get; set; }
    public decimal HighlightStrength { get; set; } = 1.0m;
    public decimal Compression { get; set; } = 1.0m;
    public decimal TitleBrightness { get; set; } = 1.5m;
    public decimal LyricsBrightness { get; set; } = 1.5m;

    public static HdrConfigValues Defaults => new();
  }

  internal sealed class HdrConfigForm : Form {
    private readonly NumericUpDown[] values;
    private readonly ToolTip toolTip;
    private readonly DarkModeCS darkMode;

    public HdrConfigForm(
      HdrConfigValues initialValues,
      bool useDarkMode,
      Action<HdrConfigValues> applySettings) {
      Text = "HDR Configuration";
      StartPosition = FormStartPosition.CenterParent;
      FormBorderStyle = FormBorderStyle.FixedDialog;
      MinimizeBox = false;
      MaximizeBox = false;
      ShowInTaskbar = false;
      ClientSize = new Size(460, 306);
      Padding = new Padding(0, 0, 0, 12);
      AutoScaleMode = AutoScaleMode.Font;
      darkMode = new DarkModeCS(this) {
        ColorMode = useDarkMode ? DarkModeCS.DisplayMode.DarkMode : DarkModeCS.DisplayMode.ClearMode
      };
      toolTip = new ToolTip();

      string[] labels = {
        "Reference white (nits)",
        "Display peak (nits)",
        "Highlight strength",
        "Highlight compression",
        "Title/custom message brightness",
        "Lyrics brightness"
      };
      string[] explanations = {
        "Reference white luminance in nits. Set to 0 to use the value reported by Windows.",
        "Maximum display luminance in nits. Set to 0 to follow display metadata; when both values are nonzero, peak must be at least reference white.",
        "Scales preset colors above SDR white before mapping them into HDR headroom. Set to 0 to disable highlight expansion.",
        "Controls highlight roll-off. Higher values compress over-range highlights more; lower values preserve more peak brightness.",
        "Linear brightness multiplier for titles, notifications, and custom messages in HDR.",
        "Linear brightness multiplier for the lyrics overlay in HDR."
      };
      decimal[] minimums = { 0m, 0m, 0m, 0.25m, 0.1m, 0.1m };
      decimal[] maximums = { 1000m, 10000m, 4m, 4m, 4m, 4m };
      decimal[] increments = { 1m, 1m, 0.05m, 0.05m, 0.05m, 0.05m };
      decimal[] initial = ToArray(initialValues);
      decimal[] defaults = ToArray(HdrConfigValues.Defaults);

      var table = new TableLayoutPanel {
        Dock = DockStyle.Top,
        ColumnCount = 2,
        RowCount = labels.Length,
        Height = labels.Length * 39 + 12,
        Padding = new Padding(12, 12, 12, 0)
      };
      table.ColumnStyles.Add(new ColumnStyle(SizeType.Percent, 68));
      table.ColumnStyles.Add(new ColumnStyle(SizeType.Percent, 32));
      for (int i = 0; i < labels.Length; i++)
        table.RowStyles.Add(new RowStyle(SizeType.Absolute, 39));

      values = new NumericUpDown[labels.Length];
      for (int i = 0; i < labels.Length; i++) {
        var label = new Label {
          Text = labels[i],
          AutoSize = true,
          Anchor = AnchorStyles.Left,
          TextAlign = ContentAlignment.MiddleLeft
        };
        int fieldIndex = i;
        toolTip.SetToolTip(label, explanations[i] + "\r\nDouble-click to restore this field's default.");
        label.DoubleClick += (_, _) => {
          values[fieldIndex].Value = Math.Clamp(
            defaults[fieldIndex], values[fieldIndex].Minimum, values[fieldIndex].Maximum);
        };
        table.Controls.Add(label, 0, i);
        values[i] = new NumericUpDown {
          Minimum = minimums[i],
          Maximum = maximums[i],
          Increment = increments[i],
          DecimalPlaces = i < 2 ? 0 : 2,
          Value = Math.Clamp(initial[i], minimums[i], maximums[i]),
          ThousandsSeparator = true,
          Width = 145,
          Anchor = AnchorStyles.Left
        };
        toolTip.SetToolTip(values[i], explanations[i]);
        table.Controls.Add(values[i], 1, i);
      }

      var reset = new Button { Text = "Reset defaults", AutoSize = true };
      reset.Click += (_, _) => SetValues(HdrConfigValues.Defaults);
      var apply = new Button { Text = "Apply", AutoSize = true };
      apply.Click += (_, _) => {
        if (values[0].Value > 0 && values[1].Value > 0 && values[1].Value < values[0].Value) {
          MessageBox.Show(this, "Display peak must be at least reference white.",
            "HDR Configuration", MessageBoxButtons.OK, MessageBoxIcon.Information);
          return;
        }
        var settings = new HdrConfigValues {
          PaperWhiteNits = values[0].Value,
          PeakNits = values[1].Value,
          HighlightStrength = values[2].Value,
          Compression = values[3].Value,
          TitleBrightness = values[4].Value,
          LyricsBrightness = values[5].Value
        };
        applySettings(settings);
      };
      var close = new Button { Text = "Close", AutoSize = true, DialogResult = DialogResult.Cancel };
      var buttons = new FlowLayoutPanel {
        Dock = DockStyle.Bottom,
        Height = 48,
        FlowDirection = FlowDirection.RightToLeft,
        Padding = new Padding(8)
      };
      buttons.Controls.Add(close);
      buttons.Controls.Add(apply);
      buttons.Controls.Add(reset);
      Controls.Add(table);
      Controls.Add(buttons);
      darkMode.ApplyTheme(useDarkMode);
      AcceptButton = apply;
      CancelButton = close;
    }

    protected override void Dispose(bool disposing) {
      if (disposing)
        toolTip.Dispose();
      base.Dispose(disposing);
    }

    private void SetValues(HdrConfigValues settings) {
      decimal[] numbers = ToArray(settings);
      for (int i = 0; i < values.Length; i++)
        values[i].Value = Math.Clamp(numbers[i], values[i].Minimum, values[i].Maximum);
    }

    private static decimal[] ToArray(HdrConfigValues settings) {
      return new[] {
        settings.PaperWhiteNits,
        settings.PeakNits,
        settings.HighlightStrength,
        settings.Compression,
        settings.TitleBrightness,
        settings.LyricsBrightness
      };
    }
  }
}
