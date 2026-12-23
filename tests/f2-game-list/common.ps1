# Shared helpers for the F2 checks. ASCII only, because PowerShell 5.1 reads scripts as ANSI.
$ErrorActionPreference = 'Stop'
$script:Repo = (Resolve-Path "$PSScriptRoot\..\..").Path
$script:Tmp = "$Repo\tests\tmp"
$script:Utf8 = New-Object Text.UTF8Encoding($false, $true)   # throws on invalid UTF-8
$script:Fails = 0
if (-not ('Qa' -as [type])) {
Add-Type -TypeDefinition @'
using System; using System.IO; using System.Text; using System.Diagnostics; using System.Runtime.InteropServices;
public class QaResult { public int Exit; public bool TimedOut; public byte[] Out; public byte[] Err; }
public static class Qa {
  // Input is a pipe that stays open, so a program that waits for input times out.
  public static QaResult Run(string exe, string cwd) {
    var i = new ProcessStartInfo(exe) { UseShellExecute=false, WorkingDirectory=cwd, CreateNoWindow=true,
      RedirectStandardInput=true, RedirectStandardOutput=true, RedirectStandardError=true };
    using (var p = Process.Start(i)) {
      var o = new MemoryStream(); var e = new MemoryStream();
      var t1 = p.StandardOutput.BaseStream.CopyToAsync(o); var t2 = p.StandardError.BaseStream.CopyToAsync(e);
      var r = new QaResult();
      if (!p.WaitForExit(30000)) { r.TimedOut = true; p.Kill(); p.WaitForExit(); }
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
function Enter-Dev { & 'C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\Tools\Launch-VsDevShell.ps1' -SkipAutomaticLocation *> $null }
# Runs a command line through cmd, saves all its output, and returns its exit code.
function Build($log, $commandLine) {
    cmd /c "$commandLine > `"$log`" 2>&1"
    $LASTEXITCODE
}
