# Runs the program tests and the project's own tests on an AddressSanitizer build (32-bit, because
# only the 32-bit runtime is installed). Also proves that a real memory error would be reported.
param([switch]$Quick) # -Quick skips the program tests.
. "$PSScriptRoot\common.ps1"
$d = "$Tmp\asan"; if (Test-Path $d) { cmd /c rmdir /s /q "$d" }
New-Item -ItemType Directory "$d\Asan", "$d\obj" | Out-Null
Enter-Dev
Set-Location "$d\obj"
$cc = 'cl /nologo /std:c++20 /EHsc /W4 /MD /Zi /Od /fsanitize=address'
$src = "$Repo\cpp"; $lib = "$src\src\game_detection.cpp $src\src\game_list.cpp $src\src\text.cpp $src\src\tracker.cpp"
$c = Build "$d\app.log" "$cc $src\src\main.cpp $lib /Fe:..\Asan\game-performance-tracker.exe"
$c2 = Build "$d\tests.log" "$cc /I $src\src $src\tests\*.cpp $lib /Fe:..\Asan\tracker-tests.exe advapi32.lib"
[IO.File]::WriteAllText("$d\obj\bad.cpp", "#include <cstdlib>`nint main(int argc, char**) { char* p = new char[4]; p[argc + 3] = 1; int r = p[argc]; delete[] p; return r; }`n")
$c3 = Build "$d\bad.log" "$cc bad.cpp /Fe:bad.exe"
Check 'ASan builds' ("$c$c2$c3" -eq '000') "exits $c $c2 $c3; warning lines: $(@(Select-String -Path "$d\app.log", "$d\tests.log" -Pattern '\bwarning\b').Count)"
$r = [Qa]::Run("$d\obj\bad.exe", "$d\obj")
Check 'ASan control: a deliberate overflow is reported' ($r.Exit -ne 0 -and [Text.Encoding]::ASCII.GetString($r.Err) -match 'heap-buffer-overflow') "exit $($r.Exit)"
Copy-Item "$src\games.txt" "$d\Asan"
$r = [Qa]::Run("$d\Asan\tracker-tests.exe", $d); $o = [Text.Encoding]::ASCII.GetString($r.Out)
Check 'ASan: project tests' ($r.Exit -eq 0 -and $r.Err.Length -eq 0) $o.Trim().Split("`n")[-1]
if (-not $Quick) { & "$PSScriptRoot\program-tests.ps1" -BuildFolder $d -Config Asan }
"$Fails failures in the ASan setup"
# The 64-bit runtime, which would match the real program.
$bat = 'C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat'
[IO.File]::WriteAllText("$d\obj\x64.cmd", "@call `"$bat`" >nul`r`n$cc bad.cpp /Fe:bad64.exe`r`n")
$c = Build "$d\x64.log" "$d\obj\x64.cmd"
"INFO | 64-bit ASan link | exit $c; $((Select-String -Path "$d\x64.log" -Pattern 'error' | Select-Object -First 1).Line)"
