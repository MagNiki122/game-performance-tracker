# F3 S9: a real Ctrl+C event, sent by Windows to every program in a hidden console window of its own.
param([string]$Config = 'Debug', [switch]$Inner)
. "$PSScriptRoot\live.ps1"
$w = "$Tmp\ctrlc-$Config"; $report = "$w\report.txt"
if (-not $Inner) {
    if (Test-Path $w) { cmd /c rmdir /s /q "$w" }
    New-Item -ItemType Directory $w | Out-Null
    $p = Start-Process powershell.exe -WindowStyle Hidden -PassThru -ArgumentList "-NoProfile -ExecutionPolicy RemoteSigned -File `"$PSCommandPath`" -Config $Config -Inner"
    if (-not $p.WaitForExit(120000)) { Stop-Process -Id $p.Id -Force; 'FAIL | Ctrl+C window | timed out' }
    Get-Content $report -Encoding UTF8; return
}
trap { [IO.File]::AppendAllText($report, "FAIL | Ctrl+C script | $_`r`n"); exit 1 }
Add-Type -TypeDefinition @'
using System; using System.Diagnostics; using System.Runtime.InteropServices; using System.Threading;
public static class Key {
  [DllImport("kernel32", SetLastError=true)] static extern bool SetConsoleCtrlHandler(IntPtr h, bool add);
  [DllImport("kernel32", SetLastError=true)] static extern bool GenerateConsoleCtrlEvent(uint e, uint group);
  [DllImport("kernel32")] public static extern uint GetConsoleOutputCP();
  [DllImport("kernel32")] public static extern bool SetConsoleOutputCP(uint cp);
  // Starts a program in this console, waits, and presses Ctrl+C. Returns the seconds until it ended (or -1) and its exit code.
  public static string Press(string exe, string args, int wait, string outFile) {
    SetConsoleCtrlHandler(IntPtr.Zero, false); // Being ignored is inherited, so turn it off before starting the program.
    var i = new ProcessStartInfo(exe, args) { UseShellExecute=false, RedirectStandardOutput=!string.IsNullOrEmpty(outFile) };
    using (var p = Process.Start(i)) {
      string text = null; var t = new Thread(() => text = p.StandardOutput.ReadToEnd()); if (!string.IsNullOrEmpty(outFile)) t.Start();
      Thread.Sleep(wait);
      if (p.HasExited) return "ended early|" + p.ExitCode;
      SetConsoleCtrlHandler(IntPtr.Zero, true);
      var c = Stopwatch.StartNew();
      if (!GenerateConsoleCtrlEvent(0, 0)) return "event failed|" + Marshal.GetLastWin32Error();
      bool ended = p.WaitForExit(3000); double s = c.Elapsed.TotalSeconds; if (!ended) { p.Kill(); p.WaitForExit(); }
      if (!string.IsNullOrEmpty(outFile)) { t.Join(); System.IO.File.WriteAllText(outFile, text); }
      return (ended ? s.ToString("F3") : "-1") + "|" + p.ExitCode.ToString("X8");
    }
  }
}
'@
$n = "qa-ctrlc-$Config.exe"; $x = New-App "$w\app" "$Tmp\build\$Config\game-performance-tracker.exe" $n
$results = @(); $all = @(); $good = $true
foreach ($ms in 400, 700, 1000, 1500, 2000, 2500, 2900, 3050, 3300, 4500, 6200, 9100) {
    $r = [Key]::Press($x, '', $ms, "$w\out.txt").Split('|')
    $good = $good -and $r[0] -match '^[\d.]+$' -and [double]$r[0] -lt 1 -and (SameLines ([IO.File]::ReadAllText("$w\out.txt").TrimEnd()) (((Expected $n) -join "`r`n"))); $all += "$($r[0]) (after $ms ms)"
}
$results += Check 'S9 ends within 1 s, at 12 points in the wait, no extra output' $good "$($all -join ', '); exit code $($r[1])"
[void][Key]::SetConsoleOutputCP(437); $r = [Key]::Press($x, '', 1000, $null).Split('|')
$results += Check 'S9 with output on the console' ($r[0] -match '^[\d.]+$' -and [double]$r[0] -lt 1) "$($r[0]) s, exit code $($r[1])"
$results += "OBSERVED | code page after Ctrl+C (allowed by the spec's details) | 437 -> $([Key]::GetConsoleOutputCP())"
$s = New-Stand "$w\ignore" 'qa-ignore.exe'; $r = [Key]::Press($s, '20 --ignore', 1000, $null).Split('|')
$results += Check 'control: a program that ignores Ctrl+C is seen to survive it' ($r[0] -eq '-1') $r[0]
$results += "$Fails failures"
[IO.File]::WriteAllLines($report, [string[]]$results)
