# Shared helpers for the F2 checks. ASCII only, because PowerShell 5.1 reads scripts as ANSI.
$ErrorActionPreference = 'Stop'
$script:Repo = (Resolve-Path "$PSScriptRoot\..\..").Path
$script:Tmp = "$Repo\tests\tmp"
$script:Utf8 = New-Object Text.UTF8Encoding($false, $true)   # throws on invalid UTF-8
$script:Fails = 0
if (-not ('Qa' -as [type])) {
Add-Type -TypeDefinition @'
using System; using System.Collections.Generic; using System.Threading.Tasks; using System.IO; using System.Text; using System.Diagnostics; using System.Runtime.InteropServices;
public class QaResult { public int Exit; public bool TimedOut, Waiting; public byte[] Out; public byte[] Err; }
public static class Qa {
  static void Pump(Stream s, List<byte> to) {
    var b = new byte[4096]; int n;
    while ((n = s.Read(b, 0, b.Length)) > 0) lock (to) { for (int i = 0; i < n; i++) to.Add(b[i]); }
  }
  static bool AtWaitingLine(List<byte> o) {
    lock (o) { return Encoding.UTF8.GetString(o.ToArray()).Replace("\r\n", "\n").EndsWith("\nWaiting For Game...\n"); }
  }
  // Input is a pipe that stays open, so a program that waits for input times out. Since F3 the tracker
  // waits for a game after its waiting line: then Waiting is set and this ends it, by the process it started.
  public static QaResult Run(string exe, string cwd) {
    var i = new ProcessStartInfo(exe) { UseShellExecute=false, WorkingDirectory=cwd, CreateNoWindow=true,
      RedirectStandardInput=true, RedirectStandardOutput=true, RedirectStandardError=true };
    using (var p = Process.Start(i)) {
      var o = new List<byte>(); var e = new List<byte>(); var r = new QaResult(); var clock = Stopwatch.StartNew();
      var t1 = Task.Run(() => Pump(p.StandardOutput.BaseStream, o)); var t2 = Task.Run(() => Pump(p.StandardError.BaseStream, e));
      while (!p.WaitForExit(10)) {
        if (AtWaitingLine(o)) { r.Waiting = !p.WaitForExit(200); if (r.Waiting) p.Kill(); p.WaitForExit(); break; }
        if (clock.ElapsedMilliseconds > 60000) { r.TimedOut = true; p.Kill(); p.WaitForExit(); break; }
      }
      t1.Wait(); t2.Wait(); r.Exit = p.ExitCode; r.Out = o.ToArray(); r.Err = e.ToArray(); return r;
    }
  }
  [StructLayout(LayoutKind.Sequential, CharSet=CharSet.Unicode)] struct SI { public int cb; public string a,b,c; public int d,e,f,g,h,i,j,k; public short l,m; public IntPtr n,o,p,q; }
  [StructLayout(LayoutKind.Sequential)] struct PI { public IntPtr hp, ht; public int pid, tid; }
  [DllImport("kernel32", CharSet=CharSet.Unicode, SetLastError=true)] static extern bool CreateProcessW(string app, StringBuilder cmd, IntPtr a, IntPtr b, bool inh, uint flags, IntPtr env, string dir, ref SI si, out PI pi);
  // Starts a program suspended, as if paused in a debugger. Returns its process ID.
  public static int StartSuspended(string exe) {
    var si = new SI(); si.cb = Marshal.SizeOf(typeof(SI)); PI pi;
    if (!CreateProcessW(exe, null, IntPtr.Zero, IntPtr.Zero, false, 0x08000004, IntPtr.Zero, null, ref si, out pi)) throw new System.ComponentModel.Win32Exception();
    return pi.pid;
  }
}
'@
}
function Note($status, $name, $detail) {
    if ($status -eq 'FAIL') { $script:Fails++ }
    "$status | $name | $detail"
}
function Check($name, [bool]$ok, $detail) { if ($ok) { Note 'PASS' $name $detail } else { Note 'FAIL' $name $detail } }
function Utf($s) { ,$Utf8.GetBytes([string]$s) }
function Same($a, $b) { [Convert]::ToBase64String([IO.File]::ReadAllBytes($a)) -ceq [Convert]::ToBase64String([IO.File]::ReadAllBytes($b)) }
function Enter-Dev($arch = 'x86') { & 'C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\Tools\Launch-VsDevShell.ps1' -SkipAutomaticLocation -Arch $arch *> $null }
# Runs the tracker until it closes or reaches its waiting line. Out has LF line endings.
$script:Wait = "Waiting For Game...`n"
function RunTracker($exe, $cwd = (Get-Location -PSProvider FileSystem).Path) {
    [Environment]::CurrentDirectory = (Get-Location -PSProvider FileSystem).Path
    $r = [Qa]::Run($exe, $cwd)
    [pscustomobject]@{ Exit = $(if ($r.Waiting) { 'still waiting' } else { $r.Exit }); Waiting = $r.Waiting; TimedOut = $r.TimedOut
        Out = $Utf8.GetString($r.Out).Replace("`r`n", "`n"); Err = $Utf8.GetString($r.Err) }
}
# Runs a command line through cmd, saves all its output, and returns its exit code.
function Build($log, $commandLine) {
    cmd /c "$commandLine > `"$log`" 2>&1"
    $LASTEXITCODE
}
