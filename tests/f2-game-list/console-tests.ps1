# E7 and E9 in a real console window: starts the program without redirecting it, then reads the
# console's screen buffer. Also checks the terminal's code page before and after.
# Run without -Inner. It starts itself again in a hidden console window of its own.
param([string]$BuildFolder, [string]$Config, [switch]$Inner)
. "$PSScriptRoot\common.ps1"
$work = "$Tmp\console-$Config"; $report = "$work\report.txt"
if (-not $Inner) {
    if (Test-Path $work) { cmd /c rmdir /s /q "$work" }
    New-Item -ItemType Directory $work | Out-Null
    Copy-Item "$Tmp\tools\stand-in.exe" "$work\$([char]0x65E5)$([char]0x672C) QA.exe" # Built by tests/f3-game-detection/prepare.ps1.
    $p = Start-Process powershell.exe -WindowStyle Hidden -PassThru -ArgumentList "-NoProfile -ExecutionPolicy RemoteSigned -File `"$PSCommandPath`" -BuildFolder `"$BuildFolder`" -Config $Config -Inner"
    if (-not $p.WaitForExit(60000)) { Stop-Process -Id $p.Id -Force; 'FAIL | console window | timed out' }
    Get-Content $report -Encoding UTF8
    return
}
trap { [IO.File]::AppendAllText($report, "FAIL | console script | $_`r`n"); exit 1 }
Add-Type -TypeDefinition @'
using System; using System.Text; using System.Runtime.InteropServices;
public static class Con {
  [StructLayout(LayoutKind.Sequential)] public struct COORD { public short X, Y; }
  [DllImport("kernel32")] public static extern uint GetConsoleOutputCP();
  [DllImport("kernel32")] public static extern uint GetConsoleCP();
  [DllImport("kernel32")] public static extern bool SetConsoleOutputCP(uint cp);
  [DllImport("kernel32", CharSet=CharSet.Unicode, SetLastError=true)] static extern IntPtr CreateFileW(string n, uint a, uint s, IntPtr p, uint d, uint f, IntPtr t);
  [DllImport("kernel32", CharSet=CharSet.Unicode, SetLastError=true)] static extern bool ReadConsoleOutputCharacterW(IntPtr h, [Out] char[] b, uint n, COORD c, out uint read);
  [DllImport("kernel32")] static extern bool CloseHandle(IntPtr h);
  public static string Row(int y, int width) {
    IntPtr h = CreateFileW("CONOUT$", 0xC0000000, 3, IntPtr.Zero, 3, 0, IntPtr.Zero);
    var b = new char[width]; uint n; var c = new COORD(); c.Y = (short)y;
    if (!ReadConsoleOutputCharacterW(h, b, (uint)width, c, out n)) throw new System.ComponentModel.Win32Exception();
    CloseHandle(h); return new string(b, 0, (int)n).TrimEnd(' ', '\0');
  }
}
'@
$eAcute = [string][char]0xE9; $japan = [string][char]0x65E5 + [char]0x672C
$Host.UI.RawUI.BufferSize = New-Object Management.Automation.Host.Size(400, 300)
$stand = Start-Process "$work\$japan QA.exe" 55 -WindowStyle Hidden -PassThru # A running stand-in, so that the tracker closes normally.
$dir = "$work\Jeux $eAcute $japan"; New-Item -ItemType Directory $dir | Out-Null
$exe = "$dir\game-performance-tracker.exe"; $list = "$dir\games.txt"
Copy-Item "$BuildFolder\$Config\game-performance-tracker.exe" $exe
$results = @()
foreach ($cp in 437, 1252, 65001) {
    [void][Con]::SetConsoleOutputCP($cp)
    foreach ($case in 'loads', 'missing', 'warning') {
        Remove-Item $list -ErrorAction SilentlyContinue
        if ($case -eq 'loads') { [IO.File]::WriteAllBytes($list, (Utf "Pok${eAcute}mon Game.exe`n$japan QA.exe`n")) }
        if ($case -eq 'warning') { [IO.File]::WriteAllBytes($list, (Utf "$japan $eAcute`n")) }
        [Console]::Clear()
        $in = [Con]::GetConsoleCP(); $out = [Con]::GetConsoleOutputCP()
        & $exe
        $code = $LASTEXITCODE
        $in2 = [Con]::GetConsoleCP(); $out2 = [Con]::GetConsoleOutputCP()
        $rows = @(0..9 | ForEach-Object { [Con]::Row($_, 400) } | Where-Object { $_ -ne '' })
        $seen = $rows -join ' // '
        if ($case -eq 'loads') { $ok = $code -eq 0 -and ($rows -join "`n") -ceq "Game Performance Tracker`nGames in list: 2`nPok${eAcute}mon Game.exe`n$japan QA.exe`nWaiting For Game...`nGame Detected: $japan QA.exe" }
        else { $ok = $code -eq 1 -and $rows[0] -ceq 'Game Performance Tracker' -and $rows[-1].Contains($list) }
        if ($case -eq 'warning') { $ok = $ok -and $rows[1].Contains("$japan $eAcute") }
        $results += Check "E7/E9 on screen, code page $cp, $case" $ok "exit $code [$seen]"
        $results += Check "code page $cp unchanged, $case" ($in -eq $in2 -and $out -eq $out2 -and $out -eq $cp) "output $out -> $out2, input $in -> $in2"
    }
}
if (-not $stand.HasExited) { Stop-Process -Id $stand.Id -Force }
$results += "$Fails failures"
[IO.File]::WriteAllLines($report, [string[]]$results)
