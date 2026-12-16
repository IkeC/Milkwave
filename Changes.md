## v4.3 (unreleased)
* Visualizer
  - Fixed "preset not found" error when changing presets very fast
  - Dropping a preset onto the window no longer freezes the Visualizer: the drop used to rescan the dropped file's preset folder on the UI thread (every preset in the folder is opened and its header parsed, seconds for folders with thousands of files), and a DirectX device reset could wait for a background shader compile without a limit. That folder scan now runs in the background, and waiting for the shader compile is bounded; scans that take longer than half a second are written to the Visualizer log
  - Opening a preset from Explorer (also into a running Visualizer) or dropping one onto the window re-reads that preset's folder, also when it already is the current one: presets that were deleted from it outside the Visualizer no longer stay in the preset list, and the opened preset stays selected in the rebuilt list
  - Fixed a black startup when Windows started the Release Visualizer from a different working directory and settings.ini stored a relative startup preset: the working directory is now set to the Visualizer folder, and a missing startup preset falls back to a random preset instead of leaving the scene black, with the missing path written to the Visualizer log
  - Fixed messages and song titles not showing when the render quality is below 100%
  - Fixed the album cover being pixelated when the render quality is below 100%
  - Added medium and large DVD Video cover modes that bounce off screen edges at a reduced speed; Fullscreen fit avoids the Desktop Mode taskbar and comes before Fullscreen (Move) in the C-key cycle
  - Fullscreen (Move) cover now starts completely filling the screen and drifts randomly in x and y while slowly zooming in and out, so no part of the preset shows through; in Always mode a new cover replaces the old one in place without restarting the motion
  - Taskbar thumbnail opacity buttons change the window opacity by 20% of its current value per click ("Reduce Opacity" / "Increase Opacity") instead of stepping by 5%
  - Black Mode (Ctrl+F12) presents the finished frame once, like a normal preset frame: it used to present the clear-only frame mid-frame as well, so every second refresh showed a blank image, which made the album cover motion look less smooth than with a preset
  - Desktop Mode (Ctrl+F9) can cover a specific monitor; Shift+F9 cycles all monitors, the primary monitor and each connected monitor
  - Watermark Mode (Ctrl+Shift+F9) leaves Desktop Mode first, so switching from Desktop Mode to Watermark Mode works instead of leaving a broken window
  - The taskbar right-click menu offers "Watermark Mode" after "Desktop Mode" (it toggles the running Visualizer, and starts one when none is running, like "Desktop Mode")
  - Optional Discord Rich Presence (on by default; Ctrl+Alt+Q or `DISCORD_PRESENCE=0|1` toggles it): shows the Milkwave Visualizer icon/name and the running preset in Discord, linked to the Milkwave GitHub page. Saved as `[Milkwave] DiscordPresence` in settings.ini
  - Fixed Desktop Mode sometimes showing a completely black preset: the D3D device reset done when Desktop Mode re-attaches to the desktop window (or when fullscreen is toggled without a size change) released every resource created in the default pool - preset render targets and textures, the fonts, the full-resolution text overlay and the HDR presenter's surfaces - and nothing re-created them because the device pointer and the buffer size stayed the same. The reset now re-creates them like a window resize does, and Desktop Mode no longer resets the device when only the desktop host changed and the size stayed the same
  - Always On Top (F7) stays enabled across fullscreen, borderless fullscreen and multi-monitor stretch; entering fullscreen used to switch it off and the window came back without it
  - Releases ship the precompiled shader cache of the slowest presets, so they start without the compile delay on first use
  - The first preset of a session (a `.milk` file opened from Explorer, or the configured startup preset) now also compiles in the background: a preset that needs more than a moment shows the "Compiling <name>" notification on a dark window instead of a frozen, empty Visualizer with no feedback, and ESC cancels it. A cached or quick preset still applies before the first frame is presented, so normal starts do not flash a black window
  - Animation time can be slowed down or sped up (Ctrl+T / Ctrl+Shift+T, 0–4x in steps of 0.05) and reset to normal speed (Ctrl+Alt+T), without jumps in the running animation; `SET_TIME` sets the animation clock directly and the N-key monitor shows the speed factor. Notifications, messages, song titles, preset info, lyrics, the album cover and the cross-fade between presets keep their real-time timing, so slowing the animation no longer stretches how long they stay on screen, how fast the cover moves or how long a preset transition takes. The factor is saved as `[Settings] fTimeFactor` and applied on the next start, and every change is sent to the Remote so its Time box stays in sync
  - Viusalizer HDR output (Ctrl+Alt+H)
  - HDR output follows the display by default: `bHdrEnabled=detect` in settings.ini enables HDR only when Windows reports the Visualizer's display as HDR, and an explicit `0`/`1` (written when you toggle HDR) overrides it
  - Fixed the HDR image staying black: when the preset resolution differs from the display, the scene is rendered into a separate texture that was only copied to the presented image by the text-overlay pass, so starting HDR without that pass left the surface permanently empty. The presenter now fills it itself  - A failed HDR start is retried once instead of falling back to SDR for the rest of the session (the D3D9 device is often reset right after the window opens), an HDR presentation that stalls for a few seconds falls back to SDR, and the HDR surface only covers the window after it has really presented a few frames; the step that failed is written to the Visualizer log
  - Changing the render quality no longer flashes the window to full opacity or brightness with HDR output enabled in Desktop Mode or Watermark Mode: the DirectX device reset discarded the layered window opacity and destroyed the HDR presenter, exposing the SDR window. The opacity is restored immediately, and the last HDR frame stays visible until the rebuilt presenter takes over
  - The HDR presenter is rebuilt after every DirectX device reset (window resize, fullscreen toggle); a reset used to leave it holding destroyed textures, so the HDR image stayed black until the window was moved again
  - The HDR present window is a plain child window again (not a layered one): a layered window is composed from its layered surface, which a swap chain does not update, so the HDR image stayed black until the window was moved. Window opacity is applied by the HDR shader instead
  - Window opacity now also dims the HDR output in Desktop Mode; Windows ignores the layered window alpha for the HDR presenter's swap chain, so 1% used to stay fully opaque
  - The HDR presenter's swap chain is kept on the DWM composition path (layered child), so window opacity applies to the live image and not only to screenshots/recordings; Windows could promote the flip-model child to a hardware overlay plane that ignored the alpha
  - The Desktop Mode HDR fade is applied perceptually (encoded space) like the SDR window's layered alpha, so dimmed HDR no longer keeps its highlights brighter than SDR at the same opacity
  - Window opacity maps perceptually onto the 8-bit layered-window alpha (1% = alpha byte 1, 2% = alpha byte 2, 100% = 255) instead of the old linear scaling that made 1% already alpha 2
  - Lyrics search picks the best LRCLIB match (synced over plain lyrics, then closest duration and matching album) instead of the first search result
  - Fixed blurry messages, song titles and lyrics with HDR output enabled at a render quality below 100%
  - Ctrl+Alt+C cycles the cover style (Corner small/medium/large, Fullscreen, Fullscreen (Move), DVD Video medium/large), like C does
  - The album cover display mode (Always / Song Change / Off) is one settings.ini key, `CoverDisplayMode`; the obsolete `DisplayCover` / `DisplayCoverWhenPressingB` switches are migrated automatically and the default is "Song Change"
  - Album cover border: width in pixels (0-16, 2 px by default) and color, drawn around every cover style and fading with the cover opacity (settings.ini: `CoverBorder`, `CoverBorderColorR/G/B`)
  - The album cover no longer inherits the preset's texture sampler state: it is always drawn filtered and with clamped addressing, so the outer texel row/column stops mixing with the opposite edge (a flickering rim while the cover moves) and point-filtered presets no longer make it crawl
  - B shows the song info again, like Ctrl+Space, and re-shows the cover unless the cover display is off; Ctrl+B still cycles the song info display mode
  - The DVD Video cover styles move 30% faster
  - The N-key info monitor draws all of its text in a smaller font (75% of the system font), so the overlay covers less of the preset

* Remote
  - Startup UI Optimization
  - Multi mode notices when one of the Visualizers was closed: the closed instance is dropped from the instance list (also when the dropdown is opened) instead of making every following command wait out the pipe connect timeout on its dead pipe, which looked like a frozen Remote
  - Preset filter (Ctrl+F) only applies with 3 or more characters
  - Tabs hidden by the visualizer's ShowTab* settings no longer flash up briefly when the Remote starts
  - Fixed the "Control txtMidi1Label missing" status bar error when the MIDI tab (or any other tab hidden by ShowTab*) is hidden at startup
  - The taskbar icon no longer falls back to the generic application icon when Windows creates the taskbar button after the window (start with Windows, explorer.exe restart, changed display scaling)
  - Desktop Mode list shows "All Monitors" and every connected monitor, refreshed when a monitor is added or removed (falling back to the primary monitor)
  - "Reset Time", "Slow Down Time", "Speed Up Time" and "Normal Time Speed" commands (Ctrl+T / Ctrl+Shift+T / Ctrl+Alt+T); Ctrl+T no longer saves tags
  - The Time factor is saved to the Visualizer's _settings.ini_ (`[Settings] fTimeFactor`) and reused on the next start; the Time box steps in 0.05 like the Visualizer shortcuts, changes made in the Visualizer update this box, the Remote's own value comes back on connect, and a change made here shows the new factor as a notification in the Visualizer
  - The Time, FPS and Frame tooltips on the Settings tab now explain exactly what each factor scales, and that none of them speeds up feedback-loop animation (blur, decay, motion blur)
  - Tab scroll arrows follow the dark theme instead of staying light
  - HDR Active and Config controls; calibration applies immediately and saves to the Visualizer's `settings.ini`
  - Preset row: "Song" moved before the lock toggle, which is now "Time"; "Time" and "Song" are mutually exclusive (both unchecked = preset locked) and the interval number box sits right next to "Time" without the "After" label
  - Cover style selector moved from the Settings tab to the bottom-right of the Preset tab, next to the "Cover" display dropdown
  - Cover opacity number box next to the style selector dims the cover in the Visualizer (1–100%, 90% by default, settings.ini:CoverOpacity)
  - Cover border width and color controls on the Settings tab next to the text border controls (0–16px, 2px by default, settings.ini:CoverBorder/CoverBorderColorR/G/B)
  - The quick tag buttons sit in their own borderless panel, so the right-aligned controls of the Preset tab ("Change", "Song", "Time", interval) are no longer drawn between them in a narrow window

* TODO
  - No Remote icon
  - Precompile?
  
## v4.2 (2026-11-01)

* Visualizer
  - 20 new audio-reactive Shader presets, each with three versions and mouse support, tagged with "42"
  - Improved reading of audio buffer, reducing average audio latency by 0.15 s
  - Improved Desktop Mode (Ctrl+F9) can cover all monitors, primary or current monitor (Shift+F9)
  - Double-clicking a `.milk` file while Desktop Mode is active replaces the preset in the running instance (no second window)
  - Taskbar right-click menu offers "Toggle Desktop Mode" and "Open Milkwave Remote"
  - Taskbar thumbnail toolbar with buttons for previous/next preset, opacity and preset lock
  - Album art in bottom corner (small, medium, large) or fullscreen, fading with the song title
  - Flash info (Ctrl+Space) only shows the album cover while a track is playing, no leftover cover otherwise
  - Flash preset info on preset change with configurable duration (Ctrl+F4)
  - Lyrics lookup retries temporary LRCLIB failures (busy/rate limited)
  - Lyrics keep the same size at every render quality setting
  - Lyrics clear the line on screen when playback stops or pauses (only a playing track shows lyrics)
  - `.milk` Windows file association support
  - Messages, notifications, menus, song titles and lyrics stay sharp when preset render quality is lowered
  - Uncompiled shader presets now compile in the background while the current preset keeps playing
  - Updated projectm-eval to v1.0.8

* Remote
  - Bottom panel button functions assignable from context menu (middle-click or Ctrl+left-click; right-click functions via Ctrl+right-click)
  - "Open Milkwave Remote" starts the Remote from the Visualizer's folder only (no instance from an unrelated Milkwave folder any more)
  - "Textborder" setting outlines all messages and notifications with configurable color
  - "Show/Hide Tabs" submenu in the "Milkwave" menu turns each tab on or off individually (saved as the ShowTab* keys in _settings.ini_)
  - Lyrics text outline and background box options with configurable color
  - Preset transition selector; T in the Visualizer cycles Random and the fixed transition types
  - Preset change and info buttons with improved locking logic dependency
  - "Audio" Test button plays the simulated band sequence from `audio-test.txt` and stops with live audio restored
  - "Invert" preset output
 
## v4.1 (2026-09-10)

* Lyrics support
  - Automatic lookup, download and caching of synced lyrics (LRC) for the current track (Ctrl+L)
  - Dedicated Remote "Lyrics" tab: on/off, manual file loading, font, color, position, zoom, fade, width, time offset, auto-scale and burn-in effects
* Visualizer IPC multi-client support (by @shanevbg)
* Configurable Remote tab visibility
* Updated presets

## v4.0 (2026-04-19)

* [MDropDX12](https://github.com/shanevbg/MDropDX12) Visualizer support (experimental)
  - Milkwave DirectX 12 Visualizer fork by @shanevbg (included)
  - Start Milkwave Visualizer or MDropDX12 instances from the Remote
  - Communication based on Milkwave IPC Protocol (MIP)
* Network Mode
  - Control Milkwave Visualizer or MDropDX12 on remote PCs (MIP over TCP)
  - Press Ctrl-N in Visualizer, see Manual for details
* Multi Mode
  - Send commands to multiple Visualizers simultaneously
  - Supports local and network connections
* Support for equalizer shader presets (FFT)
  - Adjust EQ Attack, EQ Decay and EQ Boost on Settings tab
* New preset: IkeC - Equalizer
  - 5 different versions (switch on Settings tab)
  - Band peak marking and mouse support (Right-click)
  - Supports Intensity and Shift parameters
* 100 new shader-based "Basic" presets
  - Simple and calm presets eg. for mixing
* Basic .milk2 file support
* Visualizer menu font can be configured from Remote
* Visualizer help (F1) adjusts to window size
* Restructured Remote tabs and controls
* Improved transitions quality
* Global stability improvements

## v3.5 (2026-03-01)

* "Input" tab
  - Mix Visualizer output with Webcam or Spout senders
  - Choose layer order and blending mode (luma key, opacity)
* Controller support
  - Trigger Visualizer functions with a game controller
  - Fully configurable: Assign any scriptable action to any button
* "Preset mode" for button panel
  - Assign up to 45 presets to buttons for quick access
  - Right-click button to assign current preset (with screenshot capture)
  - Left-click to send preset to Visualizer
* "Settings" tab
  - Set preset auto change time, lock and random
  - Automatically change Hue over time (color cycle)
  - Open bundled Milkwave Message Editor (by @shanevbg)
  - Run shader precompilation and clear cache
* Toggle color/monochrome display for button images
* Visualizer updates
  - Save screenshot (Ctrl+X)
  - Key bindings to alter Quality (Ctrl+Q) and Hue (Ctrl+H)
  - Stability improvements and bug fixes

## v3.4 (2025-11-22)

* Remote: Display current sprite preview image on button
* Select new sprite by right-clicking sprite button
* Fix: Audio capture not working on some systems (#16)
* Fix: Inconsistent display of switched audio device
* Fix: Setting Spout output to Fixed causing high GPU load
* New presets
  - Del + IkeC - glooper
  - Shane + IkeC - Apollonian Structure
  - SnoopethDuckDuck + IkeC - Breeze

## v3.3 (2025-10-31)

* Settings Tab: Shift Hue/Saturation/Brightness of the entire output
* Presets Tab: Filter preset list (Ctrl+F)
* Mouse interaction mode (Ctrl+M) (base by @OfficialIncubo)
* "Auto" quality setting for constant perceived quality on different window sizes
* Option to disable audio capture (bEnableAudioCapture=0)
* Fix: Restored amp functionality
* New or modified presets
  - New: diatribes + IkeC - Vibe Ride
  - New: lara - MilkDrop2077 - Flexi Romanesco Uncompressed (mouse)
  - Mouse support: Kali + IkeC - Fractal Land
  - Mouse support: chronos + IkeC - Astral Jelly Journey

## v3.2 (2025-10-03)

* MIDI Tab: MIDI automation for up to 50 controls
* Window independent Spout output (#14)
* Adjust render quality from Remote
* CPU/GPU monitoring
* HiRes audio support (by @OfficialIncubo)
* 5 new shader-based presets
  - chronos + IkeC - Astral Jelly Journey
  - diatribes + IkeC - Deep Cloud Mix
  - diatribes + IkeC - Neon Chill
  - Kali + IkeC - Fractal Land
  - kasari39 + IkeC - Phantom Star for CineShader

## v3.1 (2025-09-04)

* 10 new shader-based presets in Milkwave/Shader directory
* All 30 Milkwave shader presets now react to audio input
* New "vis_intensity", "vis_shift" and "vis_version" preset variables
* Adjust "Intensity", "Shift" and "Version" live from Remote for supported presets (eg. *Milkwaves shader presets)
* Set default audio device using Ctrl+D (eg. after disconnecting Bluetooth headphones)
* Draw a background box for text messages with custom transparency and color using box_* *message parameters
* New message parameter "fadeout" (also for custom messages)
* New shortcuts: Ctrl+B for toggling button panel, Ctrl+O for opening Visualizer window
* Press Windows Media "Play/Pause" and "Stop" keys from script
* Force soft preset transition type using "Mixtype" in settings.ini
* Miscellaneous stability improvements

## v3.0.2 (2025-08-26)

* Pretty code formatting for HLSL shader code in Shader tab
* Shader-based "Heartfelt" preset added to Milkwave/Shader
* Fix: Visualizer crashing when using "Link" button in Milkwave Remote "Preset" tab
* Improved shader precompile notification and error messages

## v3.0.1 (2025-08-18)

* settings.ini: LogLevel=2 for verbose application logging
* Shader precompiler can now handle multibyte-encoded filenames

## v3.0 (2025-08-17)

* Shader Tab: Convert GLSL shader code to HLSL and send it to the Visualizer instantly
* 20 new presets in Milkwave/Shader directory
* Shader precompiling and caching (configurable)
* New preset variables: bass_smooth, mid_smooth, treb_smooth, vol_smooth
* AMD GPU detection and support for PSVersion=4 (by @OfficialIncubo)
* New waveform, transitions and updated presets (by @OfficialIncubo)
* Age filter: Only load presets modified within the last X days
* Ctrl+Click on labels "Preset" or "Running" to open preset file in editor
* Improved scaling of tab heights with high DPI displays

## v2.3 (2025-07-13)

* Settings Tab: Change internal time, FPS and frame counters (#13)
* Replaced expression evaluation library ns-eel2 with projectM-eval (by @kblaschke)
* Fix: Visualizer crashing when resizing or going fullscreen with more than one sprite displayed (by @kblaschke)
* Option to disable saving last used preset as startup preset (bEnablePresetStartupSavingOnClose=0)
* Option to only load presets containing a specific text
* Many new and updated presets (by @OfficialIncubo)

## v2.2 (2025-06-21)

* Support for input devices (eg. microphones)
* Show current audio device (Ctrl+D)
* Remote: Allow including subdirs when loading directories
* Set window to fixed dimensions from config (Ctrl+Shift+F2) (#10)
* Fix: startx/starty not always working correctly (#11)
* Screen-dependent render mode feature (by @OfficialIncubo)

## v2.1 (2025-06-13)

* Display multiple messages at once (#9)
  - Move text around using start and end coordinates (startx, starty, movetime)
  - Adjust the "burn in"-time of messages
* Improved font proportional display and handling of font message coordinates
* Save and restore "Always on top" window state
* New script file commands (see script-default.txt for details)

## v2.0 (2025-05-26)

* Tabbed interface
* Preset tagging with dynamic buttons
* Tag-based playlists
* More live wave manipulation options
* Live font manipulation
* Pixel shader: MinPSVersion, MaxPSVersion with Up Arrow indicator

## v1.6 (2025-04-29)

* Improved performance: 30% -> 5% CPU usage on test system
* Black mode (Ctrl+F12): Hides all preset rendering
* Script file lines as drop down list in Remote
  - Select lines from default or custom script file
  - Send timed, randomly or manually
* New Remote buttons: Song info, transparency, watermark mode, 88, 99 (sprites)
* New Visualizer mouse controls: 
  - Middle Mouse Button: Song Info
  - Right+Left Mouse Button: Close Visualizer
  - Right+Middle Mouse Button: Open Remote
* Additional quicksave folder: Ctrl+Shift+S saves to presets\Quicksave2
* New configuration options:
  - Show cover when requesting song info
  - Choose corner for song info
  - Close Visualizer when closing Remote
  - Hide notifications in Visualizer when Remote is active
* Help screen now two pages

## v1.5 (2025-04-26)

- Windowed clickthrough fullscreen ("watermark mode") (Ctrl+Shift+F9)
* Display current track information and artwork (eg. from Spotify or YouTube)
* Font and color customization options
* Improved device and window handling

## v1.4 (2025-04-19)

* Basic wave manipulation
* Show notifications (only) in Remote

## v1.3 (2025-04-17)

* On-the-fly audio device selection

## v1.2 (2025-04-14)

* Double-line text with auto-wrap option
* Remote: Signal amplification

## v1.1 (2025-04-11)

* Remote: Select preset files and send them to the visualizer
* Show the currently playing Visualizer preset in the Remote window
 
## v1.0 (2025-04-07)

* Customize message text, color, font size, position and other parameters
* Save named style presets for quick access
* Automatically send messages and set parameters from a file at configurable intervals
* Send common key combinations using buttons
* Save and restore Remote and Visualizer window positions