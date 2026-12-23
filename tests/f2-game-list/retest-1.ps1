# First limited retest of F2, after the fixes that followed the first QA report.
# Run build-tests.ps1 -Part repo and asan-tests.ps1 -Quick first: this uses their output.
. "$PSScriptRoot\common.ps1"
$w = "$Tmp\retest"; if (Test-Path $w) { cmd /c rmdir /s /q "$w" }
New-Item -ItemType Directory $w | Out-Null
$build = "$Tmp\build"; $title = "Game Performance Tracker`r`n"; $wait2 = "Waiting For Game...`r`n"
$e = [string][char]0xE9; $jp = [string][char]0x65E5 + [char]0x672C
function Go($exe) { $r = [Qa]::Run($exe, $w); [pscustomobject]@{ Waiting = $r.Waiting; Exit = $(if ($r.Waiting) { "still waiting" } else { $r.Exit }); Out = $Utf8.GetString($r.Out); Err = $Utf8.GetString($r.Err) } }
function Show($r) { "exit=$($r.Exit) out=[$($r.Out.Replace("`r`n", '\n'))] err=[$($r.Err.Replace("`r`n", '\n'))]" }
Enter-Dev

# The project's tests with TEMP set to other folders. A watcher proves the folder was used.
foreach ($cfg in 'Debug', 'Release') {
    foreach ($n in 'plain', "caf$e", $jp, "Jeux $e $jp") {
        $d = "$w\temp $cfg $n"; New-Item -ItemType Directory $d | Out-Null
        $watch = New-Object IO.FileSystemWatcher $d; [void](Register-ObjectEvent $watch Created -SourceIdentifier qa); $watch.EnableRaisingEvents = $true
        $old = $env:TEMP, $env:TMP; $env:TEMP = $d; $env:TMP = $d
        $r = Go "$build\$cfg\tracker-tests.exe"
        $env:TEMP, $env:TMP = $old; Start-Sleep -Milliseconds 300
        $used = @(Get-Event -SourceIdentifier qa -ErrorAction SilentlyContinue).Count
        Unregister-Event qa; Get-Event | Remove-Event; $watch.Dispose()
        $lines = @($r.Out.Trim() -split "`r`n"); $p = @($lines -like 'PASS*').Count
        Check "S17 $cfg tests with TEMP '$n'" ($r.Exit -eq 0 -and $lines[-1] -eq "$p passed, 0 failed" -and $used -ge 1 -and @(Get-ChildItem $d -Force).Count -eq 0) "exit $($r.Exit), $($lines[-1]); folder used: $($used -ge 1), left empty: $(@(Get-ChildItem $d -Force).Count -eq 0)"
    }
}

# Control characters (S7, E13). The same source with the previous printable() is the "before" version.
$previous = @'
std::string printable(std::string_view text)
{
    std::string result;
    for (std::size_t i = 0; i < text.size();)
    {
        const std::size_t length = controlCharacterLength(text, i);
        if (length == 0)
            result += text[i++];
        for (std::size_t end = i + length; i < end; ++i)
            result += std::format("\\x{:02X}", static_cast<unsigned char>(text[i]));
    }
    return result;
}

'@.Replace("`r`n", "`n")
New-Item -ItemType Directory "$w\old", "$w\nofolder" | Out-Null
foreach ($d in 'old', 'nofolder') { Copy-Item "$Repo\cpp\src\*" "$w\$d" }
$code = [IO.File]::ReadAllText("$w\old\game_list.cpp").Replace("`r`n", "`n")
$from = $code.IndexOf('std::string printable('); $to = $code.IndexOf("// Why a line can't be used")
[IO.File]::WriteAllText("$w\old\game_list.cpp", $code.Substring(0, $from) + $previous + $code.Substring($to))
$m = [IO.File]::ReadAllText("$w\nofolder\main.cpp"); if (-not $m.Contains('if (length == 0)')) { throw 'main.cpp changed' }
[IO.File]::WriteAllText("$w\nofolder\main.cpp", $m.Replace('if (length == 0)', 'if (true)'))
foreach ($d in 'old', 'nofolder') {
    Set-Location "$w\$d"
    $c = Build "$w\$d.log" 'cl /nologo /std:c++20 /EHsc /MD main.cpp game_detection.cpp game_list.cpp text.cpp tracker.cpp /Fe:t.exe'
    if ($c -ne 0) { throw "couldn't build $d" }
}
Set-Location $w
$controls = @(0..0x1F | Where-Object { $_ -ne 10 }) + 0x7F + @(0x80..0x9F)
function Code($n) { if ($n -lt 0x80) { '\x{0:X2}' -f $n } else { '\xC2\x{0:X2}' -f $n } }
$text = New-Object Text.StringBuilder; $want = New-Object Text.StringBuilder; $script:line = 0
function Add($raw, $shown) { $script:line++; [void]$text.Append("$raw`n"); [void]$want.Append("Warning: Line $line skipped: `"$shown`": it contains a control character.`r`n") }
foreach ($n in $controls) {
    $c = [string][char]$n; $k = Code $n
    if ($n -ne 9) { Add "$c$e.exe" "$k$e.exe" }                    # start (a tab there is trimmed, S8)
    Add "a$c$jp.exe" "a$k$jp.exe"                                  # middle
    if ($n -ne 9 -and $n -ne 13) { Add "a.exe$c" "a.exe$k" }      # end (a CR there is a line ending)
    Add "a$c$c$c.exe" "a$k$k$k.exe"                                # several in a row
}
Add "$([char]0x1B)$([char]0x85)$([char]0x80)$([char]1)a$([char]0xA0)$([char]0x9F)$([char]0x7F)" "\x1B\xC2\x85\xC2\x80\x01a$([char]0xA0)\xC2\x9F\x7F"
Add "$([char]1)$([char]2)" '\x01\x02'
[void]$text.Append("good.exe`n")
$bytes = Utf $text.ToString()
$exes = [ordered]@{ Debug = "$build\Debug"; Release = "$build\Release"; 'ASan 32-bit' = "$Tmp\asan\Asan"; 'previous printable()' = "$w\old" }
foreach ($k in $exes.Keys) {
    $d = "$w\run-$($k -replace '\W')"; New-Item -ItemType Directory $d | Out-Null
    $src = if ($k -like 'prev*') { "$w\old\t.exe" } else { "$($exes[$k])\game-performance-tracker.exe" }
    Copy-Item $src "$d\t.exe"; [IO.File]::WriteAllBytes("$d\games.txt", $bytes)
    $r = Go "$d\t.exe"
    Check "S7/E13 $line control-character lines, $k" ($r.Waiting -and $r.Out -ceq "${title}Games in list: 1`r`ngood.exe`r`n$wait2" -and $r.Err -ceq $want.ToString()) "exit $($r.Exit), $(@($r.Err -split "`r`n").Count - 1) warnings, exact match: $($r.Err -ceq $want.ToString())"
}

# Output, line rules in building.md, and E12 to E14.
$err = "The game list "
foreach ($cfg in 'Debug', 'Release') {
    $d = "$w\app $cfg $e $jp"; New-Item -ItemType Directory $d | Out-Null; $l = "$d\games.txt"
    Copy-Item "$build\$cfg\game-performance-tracker.exe" $d; $x = "$d\game-performance-tracker.exe"
    function Case($name, $s, $out, $errText = '') {
        [IO.File]::WriteAllBytes($l, (Utf $s)); $r = Go $x
        Check "$name, $cfg" ($r.Waiting -and $r.Out -ceq "$title$out$wait2" -and $r.Err -ceq $errText) (Show $r)
    }
    $r = Go $x; Check "S11/S14 stop: missing list, $cfg" ($r.Exit -eq 1 -and $r.Out -ceq $title -and $r.Err.Contains('The game list is missing') -and $r.Err.Contains($l)) (Show $r)
    Copy-Item "$build\$cfg\games.txt" $l; $r = Go $x
    Check "S5 normal output, $cfg" ($r.Waiting -and $r.Err -eq '' -and $r.Out -ceq "${title}Games in list: 3`r`nmarvel-Win64-Shipping.exe`r`nmarvelrivals.exe`r`nmarvel.exe`r`n$wait2") (Show $r)
    Case 'Guide/S7 .exe in upper or lower case' "a.EXE`nb.Exe`n" "Games in list: 2`r`na.EXE`r`nb.Exe`r`n"
    Case 'Guide/S9 spaces and tabs before #' "  # x`n`t#y.exe`n `t # z`na.exe`n" "Games in list: 1`r`na.exe`r`n"
    $bom = [string][char]0xFEFF
    Case 'Guide/S10 UTF-8 with BOM, Windows line endings' "${bom}a.exe`r`nb.exe`r`n" "Games in list: 2`r`na.exe`r`nb.exe`r`n"
    Case 'Guide/S10 UTF-8 with BOM, Unix line endings' "${bom}a.exe`nb.exe`n" "Games in list: 2`r`na.exe`r`nb.exe`r`n"
    Case 'Guide/S10 no BOM, both line endings' "a.exe`r`nb.exe`n" "Games in list: 2`r`na.exe`r`nb.exe`r`n"
    Case 'E14 two marks, first line is a name' "$bom${bom}a.exe`nb.exe`n" "Games in list: 2`r`n${bom}a.exe`r`nb.exe`r`n"
    foreach ($first in '# note', '') {
        [IO.File]::WriteAllBytes($l, (Utf "$bom$bom$first`na.exe`n")); $r = Go $x
        "OBSERVED | E14 two marks, first line is '$first', $cfg | " + (Show $r).Replace($bom, '<U+FEFF>')
    }
}
Copy-Item "$w\nofolder\t.exe" "$w\nofolder-t.exe"; $r = Go "$w\nofolder-t.exe"
Check 'Guide: folder error (simulated)' ($r.Exit -eq 1 -and $r.Out -ceq $title -and $r.Err.Contains("Windows didn't say which folder the program is in")) (Show $r)

# The commands in step 8 of building.md, with only the build folder changed.
Set-Location $Repo
$guide = [IO.File]::ReadAllText("$Repo\docs\building.md")
$step8 = [regex]::Match($guide, '(?s)## 8\. .*?(?=\n## )').Value
$cmds = @([regex]::Matches($step8, '(?m)^\.\\cpp\\build\\\S+') | ForEach-Object { $_.Value })
Check 'Guide: step 8 has a Debug and a Release command' ($cmds.Count -eq 2) ($cmds -join ' ; ')
foreach ($c in $cmds) {
    $o = Invoke-Expression $c.Replace('.\cpp\build', '.\tests\tmp\build'); $x = $LASTEXITCODE
    Check "Guide: $c" ($x -eq 0 -and $o[-1] -match '^\d+ passed, 0 failed$') "exit $x, $($o[-1])"
}

# E12, in the build folder under tests/tmp.
foreach ($cfg in 'Debug', 'Release') {
    $l = "$build\$cfg\games.txt"; Remove-Item $l; New-Item -ItemType Directory $l | Out-Null
    $c = Build "$w\e12-$cfg.log" "cmake --build tests/tmp/build --config $cfg"
    $in = (Test-Path "$l\games.txt") -and (Same "$Repo\cpp\games.txt" "$l\games.txt")
    $r = Go "$build\$cfg\game-performance-tracker.exe"
    Check "E12 folder named games.txt, $cfg" ($c -eq 0 -and $in) "build exit $c, list inside the folder: $in; then the program: $(Show $r)"
}
"$Fails failures"
