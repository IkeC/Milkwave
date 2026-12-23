using System.Diagnostics;
using System.IO.Pipes;
using System.Runtime.InteropServices;
using System.Text;

namespace MilkwaveRemote.Helper {

  /// <summary>
  /// Named pipe client for communicating with Milkwave visualizers.
  /// Replaces WM_COPYDATA / EnumWindows / FindWindow IPC.
  /// Pipe name convention: \\.\pipe\Milkwave_{PID}
  /// </summary>
  public class PipeClient : IVisualizerClient {
    [DllImport("kernel32.dll", SetLastError = true)]
    private static extern IntPtr OpenProcess(uint dwDesiredAccess, bool bInheritHandle, int dwProcessId);

    [DllImport("kernel32.dll", SetLastError = true, CharSet = CharSet.Unicode)]
    private static extern bool QueryFullProcessImageName(IntPtr hProcess, uint dwFlags, StringBuilder lpExeName, ref uint lpdwSize);

    [DllImport("kernel32.dll", SetLastError = true)]
    private static extern bool CloseHandle(IntPtr hObject);

    private const uint PROCESS_QUERY_LIMITED_INFORMATION = 0x1000;

    private NamedPipeClientStream? _pipe;
    private CancellationTokenSource? _cts;
    private Task? _readTask;
    private readonly object _writeLock = new();
    private int _connectedPid;

    /// <summary>Fires on the thread pool when a message is received from the visualizer.</summary>
    public event Action<string>? MessageReceived;

    /// <summary>Fires when the pipe disconnects.</summary>
    public event Action? Disconnected;

    public bool IsConnected => _pipe?.IsConnected == true;
    public int ConnectedPid => _connectedPid;

    /// <summary>
    /// Get the full exe path for a process by PID using QueryFullProcessImageName.
    /// Works cross-architecture (64-bit .NET querying 32-bit processes).
    /// </summary>
    private static string GetProcessExePath(int pid) {
      IntPtr hProcess = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, false, pid);
      if (hProcess == IntPtr.Zero)
        return "";
      try {
        var sb = new StringBuilder(1024);
        uint size = (uint)sb.Capacity;
        if (QueryFullProcessImageName(hProcess, 0, sb, ref size))
          return sb.ToString();
        return "";
      } finally {
        CloseHandle(hProcess);
      }
    }

    /// <summary>
    /// Discover all running visualizer instances that have a pipe server.
    /// Checks for existing Milkwave_* pipes without connecting (preserves the connection slot).
    /// Returns list of (PID, processName, exePath) tuples.
    /// </summary>
    public static List<(int pid, string name, string exePath)> DiscoverVisualizers() {
      var result = new List<(int, string, string)>();

      try {
        // Enumerate all active Milkwave_* pipes
        var pipeFiles = Directory.GetFiles(@"\\.\pipe\", "Milkwave_*");
        foreach (var pipePath in pipeFiles) {
          // Extract PID from pipe name (e.g. "\\.\pipe\Milkwave_12345" → 12345)
          string fileName = Path.GetFileName(pipePath);
          if (fileName.StartsWith("Milkwave_") &&
              int.TryParse(fileName.Substring("Milkwave_".Length), out int pid)) {
            try {
              var proc = Process.GetProcessById(pid);
              string windowTitle = proc.MainWindowTitle;
              string displayName = string.IsNullOrWhiteSpace(windowTitle) ? proc.ProcessName : windowTitle;
              string exePath = GetProcessExePath(pid);
              result.Add((pid, displayName, exePath));
            } catch {
              // Process no longer exists — stale pipe, skip
            }
          }
        }
      } catch {
        // Pipe enumeration failed — fall back to process scan
        var names = new[] { "MDropDX12", "MilkwaveVisualizer", "Milkdrop2PcmVisualizer" };
        foreach (var name in names) {
          try {
            foreach (var proc in Process.GetProcessesByName(name)) {
              string exePath = GetProcessExePath(proc.Id);
              result.Add((proc.Id, proc.ProcessName, exePath));
            }
          } catch { }
        }
      }

      return result;
    }

    /// <summary>
    /// True when a discovered visualizer is still there: its process is running and its pipe
    /// still exists. Connecting to an instance that was closed in the meantime waits out the
    /// whole connect timeout, which is why a Multi-send must check this first.
    /// </summary>
    public static bool IsVisualizerAlive(int pid) {
      try {
        using var proc = Process.GetProcessById(pid);
        if (proc.HasExited)
          return false;
      } catch {
        return false; // process no longer exists
      }

      try {
        return File.Exists($@"\\.\pipe\Milkwave_{pid}");
      } catch {
        return true; // pipe lookup failed - let Connect() decide
      }
    }

    /// <summary>
    /// Connect to a visualizer by PID.
    /// </summary>
    /// <param name="timeoutMs">Connect timeout. Fan-out sends use a short one so a
    /// vanishing instance cannot freeze the UI for seconds.</param>
    public bool Connect(int pid, int timeoutMs = 2000) {
      Disconnect();

      try {
        string pipeName = $"Milkwave_{pid}";
        _pipe = new NamedPipeClientStream(".", pipeName, PipeDirection.InOut, PipeOptions.Asynchronous);
        _pipe.Connect(timeoutMs);
        _pipe.ReadMode = PipeTransmissionMode.Message;
        _connectedPid = pid;

        // Start async read loop
        _cts = new CancellationTokenSource();
        _readTask = Task.Run(() => ReadLoop(_cts.Token));

        return true;
      } catch {
        _pipe?.Dispose();
        _pipe = null;
        _connectedPid = 0;
        return false;
      }
    }

    /// <summary>
    /// Send a text message to the visualizer via the pipe.
    /// Thread-safe.
    /// </summary>
    public bool Send(string message) {
      if (_pipe == null || !_pipe.IsConnected)
        return false;

      try {
        // UTF-16 encoding (wchar_t) with null terminator — matches C++ ReadFile expectations
        byte[] bytes = Encoding.Unicode.GetBytes(message + "\0");
        lock (_writeLock) {
          _pipe.Write(bytes, 0, bytes.Length);
          _pipe.Flush();
        }
        return true;
      } catch {
        return false;
      }
    }

    /// <summary>
    /// Send a SIGNAL message (replaces PostMessage for WM_USER+N signals).
    /// </summary>
    public bool SendSignal(string signalName) {
      return Send($"SIGNAL|{signalName}");
    }

    /// <summary>
    /// Send a Spout sender name (replaces WM_COPYDATA with dwData=WM_SETSPOUTSENDER).
    /// </summary>
    public bool SendSpoutSender(string senderName) {
      return Send($"SPOUT_SENDER={senderName}");
    }

    public void Disconnect() {
      _cts?.Cancel();

      try {
        _pipe?.Dispose();
      } catch { }

      _pipe = null;
      _connectedPid = 0;

      try {
        _readTask?.Wait(1000);
      } catch { }

      _readTask = null;
      _cts?.Dispose();
      _cts = null;
    }

    public void Dispose() {
      Disconnect();
      GC.SuppressFinalize(this);
    }

    private void ReadLoop(CancellationToken ct) {
      byte[] buffer = new byte[65536]; // 64KB buffer
      var pending = new List<byte>(8192);

      try {
        while (!ct.IsCancellationRequested && _pipe != null && _pipe.IsConnected) {
          int bytesRead = 0;
          try {
            bytesRead = _pipe.Read(buffer, 0, buffer.Length);
          } catch (IOException) {
            break; // pipe broken
          } catch (ObjectDisposedException) {
            break; // pipe disposed externally
          } catch (OperationCanceledException) {
            break;
          }

          if (bytesRead == 0)
            break; // pipe closed

          // Messages are UTF-16 and terminated by '\0', but a single read can return
          // several messages or only part of one. Reassemble here: a partial message would
          // otherwise reach the form with empty values (eg. a numeric field parsing '').
          for (int i = 0; i < bytesRead; i++) {
            pending.Add(buffer[i]);
          }

          int start = 0;
          for (int i = 0; i + 1 < pending.Count; i += 2) {
            if (pending[i] != 0 || pending[i + 1] != 0) {
              continue;
            }
            if (i > start) {
              string message = Encoding.Unicode.GetString(pending.GetRange(start, i - start).ToArray());
              if (!string.IsNullOrEmpty(message)) {
                try {
                  MessageReceived?.Invoke(message);
                } catch {
                  // Don't let handler exceptions kill the read loop
                }
              }
            }
            start = i + 2;
          }

          if (start > 0) {
            pending.RemoveRange(0, start);
          } else if (pending.Count > 4 * 1024 * 1024) {
            pending.Clear(); // never received a terminator, drop the garbage
          }
        }
      } catch {
        // Connection lost
      }

      Disconnected?.Invoke();
    }
  }
}
