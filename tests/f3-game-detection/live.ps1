# Shared helpers for the F3 checks: a tracker that keeps running while its lines are timed as they arrive.
. "$PSScriptRoot\..\f2-game-list\common.ps1"
if (-not ('Live' -as [type])) {
Add-Type -TypeDefinition @'
using System; using System.Collections.Generic; using System.Diagnostics; using System.IO; using System.Linq; using System.Text; using System.Threading; using System.Threading.Tasks;
public class Line { public double At; public string Text; }
public class Live {
  [System.Runtime.InteropServices.DllImport("kernel32", SetLastError=true)] static extern IntPtr OpenProcess(uint access, bool inherit, int id);
  [System.Runtime.InteropServices.DllImport("kernel32")] static extern bool CloseHandle(IntPtr h);
  // Asks for the least access there is. Returns 0 if Windows allows it, or its error code (5 is access denied).
  public static int TryOpen(int id) { var h = OpenProcess(0x1000, false, id); if (h == IntPtr.Zero) return System.Runtime.InteropServices.Marshal.GetLastWin32Error(); CloseHandle(h); return 0; }
  public static readonly Stopwatch Clock = Stopwatch.StartNew();
  public static double Now { get { return Clock.Elapsed.TotalSeconds; } }
  static readonly List<Process> started = new List<Process>();
  public Process P; public double StartedAt; readonly List<Line> o = new List<Line>(), e = new List<Line>();
  Task t1, t2;
  static void Read(StreamReader r, List<Line> to) { string s; while ((s = r.ReadLine()) != null) lock (to) to.Add(new Line { At = Now, Text = s }); }
  static Process Begin(ProcessStartInfo i) { lock (started) { var p = Process.Start(i); started.Add(p); return p; } }
  public Live(string exe, string args, string cwd) {
    var i = new ProcessStartInfo(exe, args) { UseShellExecute=false, CreateNoWindow=true, WorkingDirectory=cwd, RedirectStandardOutput=true, RedirectStandardError=true,
      StandardOutputEncoding=new UTF8Encoding(false), StandardErrorEncoding=new UTF8Encoding(false) };
    StartedAt = Now; P = Begin(i);
    t1 = Task.Factory.StartNew(() => Read(P.StandardOutput, o), TaskCreationOptions.LongRunning); t2 = Task.Factory.StartNew(() => Read(P.StandardError, e), TaskCreationOptions.LongRunning);
  }
  public string[] Out { get { lock (o) return o.Select(l => l.Text).ToArray(); } }
  public string[] Err { get { lock (e) return e.Select(l => l.Text).ToArray(); } }
  // When the first line starting with this arrived, or -1 if it didn't within the time.
  public double When(string start, double seconds) {
    double end = Now + seconds;
    do { lock (o) { var l = o.FirstOrDefault(x => x.Text.StartsWith(start)); if (l != null) return l.At; } Thread.Sleep(2); } while (Now < end);
    return -1;
  }
  public bool Ends(double seconds) { if (!P.WaitForExit((int)(seconds * 1000))) return false; Task.WaitAll(new[] { t1, t2 }, 3000); return true; }
  public static Process Stand(string exe, string args) { return Begin(new ProcessStartInfo(exe, args) { UseShellExecute=false, CreateNoWindow=true, WorkingDirectory=Path.GetDirectoryName(exe) }); }
  public static void Stop(Process p) { try { if (!p.HasExited) { p.Kill(); p.WaitForExit(); } } catch (InvalidOperationException) {} }
  public static void StopAll() { lock (started) { foreach (var p in started) Stop(p); started.Clear(); } }
  // S3: starts a tracker, then the stand-in this long after the waiting line. Returns seconds from just before the start to the report.
  public static Task<string> Late(string tracker, string stand, double phase) {
    return Task.Factory.StartNew(() => {
      var t = new Live(tracker, "", Path.GetDirectoryName(tracker)); double w = t.When("Waiting For Game...", 20); if (w < 0) return "no waiting line";
      while (Now < w + phase) Thread.Sleep(1);
      double s = Now; var g = Stand(stand, "60"); double d = t.When("Game Detected: ", 15); bool ended = t.Ends(5); int code = ended ? t.P.ExitCode : -1; Stop(g); Stop(t.P);
      return string.Join("|", new[] { d < 0 ? "never" : (d - s).ToString("F3"), code.ToString(), t.Err.Length.ToString(), t.Out.Last() });
    }, TaskCreationOptions.LongRunning);
  }
}
'@
}
# Makes a folder with the program and a list, and returns the program's path.
function New-App($folder, $source, $names) {
    New-Item -ItemType Directory -Force $folder | Out-Null
    Copy-Item $source "$folder\game-performance-tracker.exe"
    [IO.File]::WriteAllBytes("$folder\games.txt", (Utf ((@($names) -join "`n") + "`n")))
    "$folder\game-performance-tracker.exe"
}
function New-Stand($folder, $name) { New-Item -ItemType Directory -Force $folder | Out-Null; Copy-Item "$Tmp\tools\stand-in.exe" "$folder\$name"; "$folder\$name" }
function Track($exe) { New-Object Live $exe, '', (Split-Path $exe) }
# The exact normal output (S1, S2).
function Expected($names, $found) { @('Game Performance Tracker', "Games in list: $(@($names).Count)") + @($names) + 'Waiting For Game...' + $(if ($found) { "Game Detected: $found" }) }
function SameLines($a, $b) { (@($a) -join "`n") -ceq (@($b) -join "`n") }
