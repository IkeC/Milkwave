using System.Text.Json.Serialization;

namespace MilkwaveRemote.Data {
  public class Settings {
    public Settings() {
    }

    public static int Panel1DefaultHeight = 256;
    public List<Style> Styles { get; set; } = new List<Style>();
    public List<String> LoadFilters { get; set; } = new List<String>();
    public Point RemoteWindowLocation { get; set; } = new Point(50, 50);
    public Size RemoteWindowSize { get; set; } = new Size(0, 0);
    public Size RemoteWindowCompactSize { get; set; } = new Size(0, 0);
    public int SplitterDistance1 { get; set; } = Panel1DefaultHeight;
    public bool DarkMode { get; set; } = true;
    public bool ShowTabsPanel { get; set; } = true;
    public bool ShowButtonPanel { get; set; } = true;
    public bool EnableSpriteButtonImage { get; set; } = true;
    public bool EnableColorButtonImages { get; set; } = true;
    public bool EnableMonitorCPU { get; set; } = true;
    public bool EnableMonitorGPU { get; set; } = true;
    public int MonitorPollingInterval { get; set; } = 1500;
    public bool CloseVisualizerWithRemote { get; set; } = false;
    public int SelectedTabIndex { get; set; } = 0;
    public bool ShaderFileChecked { get; set; } = true;
    public bool WrapChecked { get; set; } = true;
    public bool PresetLinkChecked { get; set; } = true;
    public decimal InputMixOpacity { get; set; } = 50M;
    public bool InputMixOnTop { get; set; } = true;
    public bool InputMixLumaActive { get; set; } = false;
    public decimal InputMixLumaThreshold { get; set; } = 15M;
    public decimal InputMixLumaSoftness { get; set; } = 25M;

    public decimal VisIntensity { get; set; } = 1.0M;
    public decimal VisShift { get; set; } = 0.0M;
    public int VisVersion { get; set; } = 1;

    // Last values used on the Message tab
    public string MessageText { get; set; } = "Hi from Milkwave Remote!";
    public string MessageFont { get; set; } = "Segoe UI";
    public decimal MessageFontSize { get; set; } = 25M;
    public string MessageColor { get; set; } = "";
    public decimal MessageBPM { get; set; } = 120M;
    public decimal MessageBeats { get; set; } = 8M;

    public bool MidiEnabled { get; set; } = true;
    public int MidiBufferDelay { get; set; } = 30;

    public string ShadertoyFilesDirectory { get; set; } = "";
    public int ShadertoyFileIndex { get; set; } = 1;

    public bool IsPresetMode { get; set; } = false;
    public int CurrentPresetBank { get; set; } = 1;
    public bool ControllerActive { get; set; } = false;

    [JsonIgnore]
    public string VisualizerPath { get; set; } = "";
    [JsonIgnore]
    public string VisualizerExe { get; set; } = "MilkwaveVisualizer.exe";
    [JsonIgnore]
    public string VisualizerDX12Path { get; set; } = "MDropDX12";
    [JsonIgnore]
    public string VisualizerExeDX12 { get; set; } = "MDropDX12.exe";
    public bool UseDX12 { get; set; } = false;
    public string WindowTitle { get; set; } = "";
  }
}
