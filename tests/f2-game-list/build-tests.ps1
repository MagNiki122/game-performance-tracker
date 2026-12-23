# Build checks. Part 'repo' builds the real cpp/ into tests/tmp/build (F1 S15). Part 'clone' follows
# docs/building.md in a local clone whose path has a space. Part 'edge' changes a copy of cpp/.
param([ValidateSet('repo', 'clone', 'edge')][string]$Part, [switch]$TitleOnly) # -TitleOnly: in 'edge', only F1 E5 and S8.
. "$PSScriptRoot\common.ps1"
$env:MSBUILDDISABLENODEREUSE = '1'
$logs = "$Tmp\logs"; New-Item -ItemType Directory -Force $logs | Out-Null
$gen = '-G "Visual Studio 17 2022" -A x64'
$normal = "Game Performance Tracker`nGames in list: 3`nmarvel-Win64-Shipping.exe`nmarvelrivals.exe`nmarvel.exe`n$Wait"
function RunExe($exe) { $o = (& $exe) -join "`n"; [pscustomobject]@{ Out = $o; Exit = $LASTEXITCODE } }
function Warnings($log) { @(Select-String -Path $log -Pattern '\bwarning\b').Count }
function Bits($exe) { $b = [IO.File]::ReadAllBytes($exe); '{0:X4}' -f [BitConverter]::ToUInt16($b, [BitConverter]::ToInt32($b, 0x3C) + 4) }
function Fresh($path) { if (Test-Path $path) { cmd /c rmdir /s /q "$path" } }

# Builds both configurations and checks what F1 S1/S9/S10/S12 and F2 S2/S5/S17 ask for.
function Both($label, $root, $src, $out) {
    Set-Location $root
    $c = Build "$logs\$Part-prepare.log" "cmake -S $src -B $out $gen"
    Check "$label prepare step" ($c -eq 0 -and (Get-Content "$logs\$Part-prepare.log")[-1] -like '-- Build files have been written to:*') "exit $c"
    foreach ($cfg in 'Debug', 'Release') {
        $log = "$logs\$Part-$cfg.log"; $exe = "$root\$($out.Replace('/', '\'))\$cfg\game-performance-tracker.exe"
        $c = Build $log "cmake --build $out --config $cfg"
        $w = Warnings $log
        Check "$label F1 S1/S9 $cfg builds" ($c -eq 0 -and (Test-Path $exe) -and (Select-String -Path $log -SimpleMatch -Pattern 'game-performance-tracker.vcxproj ->' -Quiet)) "exit $c"
        Check "$label F1 S10 $cfg full build has no warnings" ($w -eq 0) "$w lines with 'warning'"
        Check "$label F1 S9 $cfg is 64-bit" ((Bits $exe) -eq '8664') (Bits $exe)
        Check "$label S2 $cfg copied list is identical" (Same "$root\$src\games.txt" ((Split-Path $exe) + '\games.txt')) ''
        $r = RunTracker $exe
        Check "$label S5 $cfg documented run step" ($r.Waiting -and $r.Out -ceq $normal) "exit $($r.Exit) [$($r.Out.Replace("`n", '\n'))]"
        $t = RunExe ((Split-Path $exe) + '\tracker-tests.exe')
        Check "$label S17 $cfg automated tests" ($t.Exit -eq 0 -and $t.Out -match 'PASS' -and $t.Out -notmatch '(?m)^FAIL') "exit $($t.Exit), $($t.Out.Split("`n")[-1])"
    }
}

if ($Part -eq 'repo') {
    $before = (git -C $Repo status --short) -join "`n"
    Fresh "$Tmp\build"
    Enter-Dev
    "INFO | tools | $((cmake --version)[0]); $((cmd /c 'cl 2>&1')[0]); SDK $env:WindowsSDKVersion"
    Both 'F1 S15' $Repo 'cpp' 'tests/tmp/build'
    foreach ($cfg in 'Debug', 'Release') {
        $cl = Get-ChildItem "$Tmp\build" -Recurse -Filter 'CL.command*.tlog' | Where-Object { $_.FullName -match "\\$cfg\\" } | ForEach-Object { Get-Content $_.FullName }
        $flags = @($cl | Where-Object { $_ -match '^/c ' -and $_ -match '\\CPP\\(SRC|TESTS)\\' })
        $good = @($flags | Where-Object { $_ -match '/W4' -and $_ -match '/std:c\+\+20' })
        Check "F1 S10/S12 $cfg every file uses /W4 and C++20" ($flags.Count -eq 8 -and $good.Count -eq 8) "$($flags.Count) compiled files, $($good.Count) with both flags"
        foreach ($p in 'game-performance-tracker', 'tracker-tests') {
            $dlls = (cmd /c "dumpbin /nologo /dependents `"$Tmp\build\$cfg\$p.exe`"") -match '^\s+\S+\.dll' | ForEach-Object { $_.Trim() }
            $other = @($dlls | Where-Object { $_ -notmatch '^(KERNEL32|ADVAPI32|MSVCP140D?(_ATOMIC_WAIT)?|VCRUNTIME140(_1)?D?|ucrtbased|api-ms-win-crt-.*)\.dll$' })
            Check "S16 $cfg $p uses only Windows and MSVC DLLs" ($dlls.Count -gt 0 -and $other.Count -eq 0) ($dlls -join ', ')
        }
    }
    $after = (git -C $Repo status --short) -join "`n"
    Check 'F1 S6/S15 git status unchanged by build and run' ($before -ceq $after) ''
}

if ($Part -eq 'clone') {
    $base = "$Tmp\my clone"; Fresh $base; New-Item -ItemType Directory $base | Out-Null
    cmd /c "git clone --quiet --no-hardlinks `"$Repo`" `"$base\game-performance-tracker`" 2>&1" | Out-Null
    $clone = "$base\game-performance-tracker"
    cmd /c "git -C `"$clone`" switch cpp-rewrite 2>&1" | Out-Null
    cmd /c rmdir /s /q "$clone\cpp"; New-Item -ItemType Directory "$clone\cpp" | Out-Null
    foreach ($f in 'CMakeLists.txt', 'games.txt', 'src', 'tests') { Copy-Item "$Repo\cpp\$f" "$clone\cpp" -Recurse }
    Copy-Item "$Repo\docs\building.md" "$clone\docs\building.md" -Force
    Set-Location $clone
    # F1 E1/E2: an ordinary terminal, before the developer environment is loaded.
    $has = [bool](Get-Command cmake -ErrorAction SilentlyContinue); $message = ''
    try { cmake -S cpp -B cpp/build } catch { $message = $_.Exception.Message }
    Check 'F1 E1/E2 ordinary PowerShell gives the documented error' (-not $has -and $message -like "The term 'cmake' is not recognized as the name of a cmdlet, function, script file, or operable program.*" -and -not (Test-Path cpp\build)) $message
    $before = (git status --short) -join "`n"
    Enter-Dev
    Both 'clone, path with a space:' $clone 'cpp' 'cpp/build'
    Check 'F1 S6 git status unchanged in the clone' ($before -ceq ((git status --short) -join "`n")) ''
    foreach ($cfg in 'Debug', 'Release') {
        $t = (Get-Item "cpp\build\$cfg\game-performance-tracker.exe").LastWriteTimeUtc
        $c = Build "$logs\clone-again-$cfg.log" "cmake --build cpp/build --config $cfg"
        Check "F1 S7 $cfg second build with no changes" ($c -eq 0 -and $t -eq (Get-Item "cpp\build\$cfg\game-performance-tracker.exe").LastWriteTimeUtc) "exit $c, program not rebuilt"
    }
    # S17: the tests must not need or change the real list, so lock it and the copies while they run.
    $files = 'cpp\games.txt', 'cpp\build\Debug\games.txt', 'cpp\build\Release\games.txt'
    $locks = $files | ForEach-Object { [IO.File]::Open("$clone\$_", 'Open', 'Read', 'None') }
    $t = RunExe '.\cpp\build\Debug\tracker-tests.exe'
    $locks | ForEach-Object { $_.Close() }
    Check 'S17 tests pass while every real list is locked' ($t.Exit -eq 0) "exit $($t.Exit), $($t.Out.Split("`n")[-1])"
    Remove-Item -Recurse -Force cpp/build
    $c = Build "$logs\clone-e7a.log" "cmake -S cpp -B cpp/build $gen"
    $c2 = Build "$logs\clone-e7b.log" 'cmake --build cpp/build --config Debug'
    $r = RunTracker '.\cpp\build\Debug\game-performance-tracker.exe'
    Check 'F1 E7 output deleted, then rebuilt' ($c -eq 0 -and $c2 -eq 0 -and $r.Out -ceq $normal) "exits $c, $c2"
}

if ($Part -eq 'edge') {
    $e = "$Tmp\edge"; Fresh $e; New-Item -ItemType Directory "$e\cpp" | Out-Null
    foreach ($f in 'CMakeLists.txt', 'games.txt', 'src', 'tests') { Copy-Item "$Repo\cpp\$f" "$e\cpp" -Recurse }
    Set-Location $e; Enter-Dev
    $real = "$e\cpp\games.txt"; $copy = "$e\cpp\build\Debug\games.txt"; $exe = "$e\cpp\build\Debug\game-performance-tracker.exe"
    $script:n = 0
    function B($cfg = 'Debug') { $script:n++; $script:log = "$logs\edge-$n.log"; Build $log "cmake --build cpp/build --config $cfg" }
    function Text($f, $s) { [IO.File]::WriteAllBytes($f, (Utf $s)) }
    function ErrorLine($pattern) { $m = Select-String -Path $log -Pattern $pattern | Select-Object -First 1; if ($m) { $m.Line.Trim() } else { '(none)' } }
    [void](Build "$logs\edge-prepare.log" "cmake -S cpp -B cpp/build $gen")

    if ($TitleOnly) { $c = B; Check 'edge copy builds' ($c -eq 0) "exit $c" } else {
    # E1 on a first build: no list, and no old copy.
    Move-Item $real "$e\saved.txt"
    $c = B; Check 'E1 list missing, first build' ($c -ne 0 -and (Select-String $log -Pattern 'error.*games\.txt' -Quiet)) "exit $c; $(ErrorLine 'error.*games\.txt')"
    Move-Item "$e\saved.txt" $real
    $c = @((B), (B 'Release')); Check 'edge copy builds' (($c -join ',') -eq '0,0') "exits $c"

    # S3
    $exeTime = (Get-Item $exe).LastWriteTimeUtc
    Text $real "first.exe`nsecond.exe`n"
    $c = B; $r = RunTracker $exe
    Check 'S3 changed real list reaches the copy' ($c -eq 0 -and (Same $real $copy) -and $r.Out -ceq "Game Performance Tracker`nGames in list: 2`nfirst.exe`nsecond.exe`n$Wait") "exit $c [$($r.Out.Replace("`n", '\n'))]"
    Check 'S3 without recompiling' ((Get-Item $exe).LastWriteTimeUtc -eq $exeTime -and -not (Select-String $log -Pattern '^\s+\w+\.cpp$' -Quiet)) 'program file untouched'
    Check 'S15 a Debug build leaves the Release list alone' (-not (Same $real "$e\cpp\build\Release\games.txt")) ''
    $c = B 'Release'; Check 'S3 Release build updates its own copy' ($c -eq 0 -and (Same $real "$e\cpp\build\Release\games.txt")) "exit $c"
    Text $real "older.exe`n"; (Get-Item $real).LastWriteTime = '2020-01-01'
    $c = B; Check 'S3 changed real list with an older date' ($c -eq 0 -and (Same $real $copy)) "exit $c"
    Text $real "OLDER.exe`n"; (Get-Item $real).LastWriteTime = (Get-Item $copy).LastWriteTime
    $c = B; Check 'S3 same size and date, different text' ($c -eq 0 -and (Same $real $copy)) "exit $c"
    Text $copy "mine.exe`n"; (Get-Item $copy).LastWriteTime = '2030-01-01'
    $c = B; Check 'S3 changed copy is replaced, even with a newer date' ($c -eq 0 -and (Same $real $copy)) "exit $c"
    Remove-Item $copy; $c = B; Check 'S3 deleted copy comes back' ($c -eq 0 -and (Same $real $copy)) "exit $c"

    # E1 with an old copy in place.
    Move-Item $real "$e\saved.txt"
    foreach ($cfg in 'Debug', 'Release') {
        $c = B $cfg; Check "E1 list missing, old copy present, $cfg" ($c -ne 0 -and (Select-String $log -Pattern 'error.*games\.txt' -Quiet)) "exit $c; $(ErrorLine 'error.*games\.txt')"
    }
    Move-Item "$e\saved.txt" $real
    # E2
    foreach ($share in 'None', 'Read') {
        Text $real "locked-$share.exe`n"
        $h = [IO.File]::Open($copy, 'Open', 'Read', $share); $c = B; $h.Close()
        Check "E2 copy locked (sharing: $share)" ($c -ne 0) "exit $c; $(ErrorLine 'error')"
    }
    $c = B; Check 'E2 builds again once unlocked' ($c -eq 0 -and (Same $real $copy)) "exit $c"

    }
    # F1 E5
    $main = "$e\cpp\src\main.cpp"; $tracker = "$e\cpp\src\tracker.h" # The title text is here.
    $savedMain = [IO.File]::ReadAllText($main); $savedTracker = [IO.File]::ReadAllText($tracker)
    $id = [Qa]::StartSuspended($exe)
    Text $tracker $savedTracker.Replace('Game Performance Tracker', 'Changed Title')
    $c = B; $line = ErrorLine 'LNK1168|LNK1104'
    Stop-Process -Id $id -Force; Wait-Process -Id $id -ErrorAction SilentlyContinue
    Check 'F1 E5 program in use' ($c -ne 0 -and $line -ne '(none)') "exit $c; $line"
    # F3 S11: the guide says a tracker that is waiting for a game blocks the build in the same way.
    $p = Start-Process $exe -WindowStyle Hidden -PassThru; Start-Sleep 1
    $c = B; $line = ErrorLine 'LNK1168|LNK1104'; $alive = -not $p.HasExited; Stop-Process -Id $p.Id -Force; $p.WaitForExit()
    Check 'F1 E5/F3 S11 tracker waiting for a game' ($alive -and $c -ne 0 -and $line -ne '(none)') "exit $c; $line"
    $c = B; $r = RunTracker $exe
    Check 'F1 S8 changed text is printed after a rebuild' ($c -eq 0 -and $r.Out.StartsWith("Changed Title`n")) "exit $c [$($r.Out.Split("`n")[0])]"
    Text $tracker $savedTracker
    if ($TitleOnly) { "$Fails failures"; return }
    # F1 S10, S12, E3
    Text $main ($savedMain + "`nstatic_assert(_MSVC_LANG == 202002L);`nvoid qaExtra(int neverUsed) {}`n")
    $c = B; Check 'F1 S10/S12 added warning shown, build succeeds, C++20 active' ($c -eq 0 -and (Select-String $log -Pattern 'main\.cpp\(\d+.*warning C4100' -Quiet)) "exit $c; $(ErrorLine 'warning C')"
    Text $main ($savedMain + "`nint broken = ;`n")
    $c = B; Check 'F1 E3 compile error' ($c -ne 0 -and (Select-String $log -Pattern 'main\.cpp\(\d+.*error C' -Quiet)) "exit $c; $(ErrorLine 'error C')"
    Text $main $savedMain
}
"$Fails failures"
