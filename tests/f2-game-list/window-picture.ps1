# Opens one visible terminal window for a few seconds, runs the program in it from a folder with
# non-English letters, and saves a picture of only that window to tests/tmp/window.png.
param([string]$BuildFolder, [switch]$Inner)
. "$PSScriptRoot\common.ps1"
$dir = "$Tmp\window\Jeux $([char]0xE9) $([char]0x65E5)$([char]0x672C)"
if ($Inner) {
    $Host.UI.RawUI.WindowTitle = 'QA-F2-WINDOW'
    Set-Location $dir
    & .\game-performance-tracker.exe
    Remove-Item games.txt
    & .\game-performance-tracker.exe
    $Host.UI.RawUI.WindowTitle = 'QA-F2-WINDOW'
    Start-Sleep 9
    return
}
if (Test-Path "$Tmp\window") { cmd /c rmdir /s /q "$Tmp\window" }
New-Item -ItemType Directory $dir | Out-Null
Copy-Item "$BuildFolder\Debug\game-performance-tracker.exe" $dir
[IO.File]::WriteAllBytes("$dir\games.txt", (Utf "Pok$([char]0xE9)mon Game.exe`n$([char]0x65E5)$([char]0x672C) QA-window.exe`n"))
Add-Type -ReferencedAssemblies System.Drawing -TypeDefinition @'
using System; using System.Drawing; using System.Runtime.InteropServices; using System.Text;
public static class Win {
  public struct R { public int L, T, Rt, B; }
  [DllImport("user32", CharSet=CharSet.Unicode)] public static extern IntPtr FindWindowW(string c, string t);
  [DllImport("user32", CharSet=CharSet.Unicode)] static extern int GetClassNameW(IntPtr h, StringBuilder s, int n);
  [DllImport("user32")] static extern bool GetWindowRect(IntPtr h, out R r);
  [DllImport("user32")] static extern bool PrintWindow(IntPtr h, IntPtr dc, uint f);
  public static string Save(IntPtr h, string file) {
    R r; GetWindowRect(h, out r);
    using (var b = new Bitmap(r.Rt - r.L, r.B - r.T)) { using (var g = Graphics.FromImage(b)) { var dc = g.GetHdc(); PrintWindow(h, dc, 2); g.ReleaseHdc(dc); } b.Save(file); }
    var s = new StringBuilder(200); GetClassNameW(h, s, 200); return s.ToString();
  }
}
'@
Copy-Item "$Tmp\tools\stand-in.exe" "$dir\$([char]0x65E5)$([char]0x672C) QA-window.exe" # Built by tests/f3-game-detection/prepare.ps1.
$stand = Start-Process "$dir\$([char]0x65E5)$([char]0x672C) QA-window.exe" 25 -WindowStyle Hidden -PassThru
$p = Start-Process powershell.exe -PassThru -ArgumentList "-NoProfile -ExecutionPolicy RemoteSigned -File `"$PSCommandPath`" -Inner"
$h = [IntPtr]::Zero
for ($i = 0; $i -lt 40 -and $h -eq [IntPtr]::Zero; $i++) { Start-Sleep -Milliseconds 200; $h = [Win]::FindWindowW([NullString]::Value, 'QA-F2-WINDOW') }
Start-Sleep 3
if ($h -eq [IntPtr]::Zero) { "window not found; exited: $($p.HasExited)"; Get-Process | Where-Object { $_.Id -eq $p.Id -or $_.Name -match 'WindowsTerminal|OpenConsole' } | ForEach-Object { "$($_.Name) $($_.Id) [$($_.MainWindowTitle)]" } } else { "window class: $([Win]::Save($h, "$Tmp\window.png"))" }
[void]$p.WaitForExit(20000)
if (-not $stand.HasExited) { Stop-Process -Id $stand.Id -Force }
