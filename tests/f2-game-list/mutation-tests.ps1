# Checks that the project's automated tests can fail (S17). Breaks a copy of the code in one way
# at a time, builds the project's tests against it, and expects a FAIL line and a non-zero exit code.
param([string]$Only = '.') # A pattern for the mutant names to run, such as 's7-c1|s7-del'.
. "$PSScriptRoot\common.ps1"
$base = "$Tmp\mutants"; if (Test-Path $base) { cmd /c rmdir /s /q "$base" }
$g = 'src\game_list.cpp'; $t = 'src\tracker.cpp'; $d3 = 'src\game_detection.cpp'
$mutants = @(
    @('none', 'control: code not broken', $g, '', ''),
    @('s7-pipe', 'S7: | allowed', $g, '\\/:*?\"<>|"', '\\/:*?\"<>"'),
    @('s7-control', 'S7: control characters allowed', $g, 'if (controlCharacterLength(name, i) > 0)', 'if (false)'),
    @('s7-c1', 'S7: only U+0080-009F allowed', $g, 'if (byte == 0xC2 &&', 'if (false && byte == 0xC2 &&'),
    @('s7-del', 'S7: only U+007F allowed', $g, 'byte < 0x20 || byte == 0x7F', 'byte < 0x20'),
    @('s7-ending', 'S7: .exe not required', $g, 'return "it doesn''t end in .exe";', 'return {};'),
    @('s7-endcase', 'S7: .EXE rejected', $g, '!sameIgnoringCase(name.substr(name.size() - ending.size()), ending)', '!name.ends_with(ending)'),
    @('s7-line', 'S7: line numbers start at 0', $g, 'lineNumber = 1;', 'lineNumber = 0;'),
    @('s8-tab', 'S8: tabs not trimmed', $g, '(" \t")', '(" ")'),
    @('s8-dup', 'S8: duplicates kept', $g, 'if (!isDuplicate)', 'if (true)'),
    @('s8-dupcase', 'S8: duplicates must match case', $g, 'return sameIgnoringCase(known, name);', 'return known == name;'),
    @('s9-comment', 'S9: comments not ignored', $g, " || name.front() == '#'", ''),
    @('s9-later', 'S9: # later starts a comment', $g, 'trim(line);', 'trim(line.substr(0, line.find(''#'')));'),
    @('s10-bom', 'S10: byte order mark kept', $g, 'if (content.starts_with(byteOrderMark))', 'if (false)'),
    @('s10-cr', 'S10: CR kept', $g, "if (line.ends_with('\r'))", 'if (false)'),
    @('e6-last', 'E6: last line without ending lost', $g, 'text.remove_prefix(end == std::string_view::npos ? text.size() : end + 1);', 'if (end == std::string_view::npos) return; text.remove_prefix(end + 1);'),
    @('s11-missing', 'S11: missing reported as another error', $g, 'if (error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND)', 'if (false)'),
    @('s11-path', 'S11: message without the path', $g, 'looked for it here: {}", shownPath)', 'looked for it here")'),
    @('s12-utf8', 'S12: invalid UTF-8 accepted', $g, 'if (!isValidUtf8(text))', 'if (false)'),
    @('s13-empty', 'S13: empty list accepted', $g, 'if (list.names.empty())', 'if (false)'),
    @('s14-exit', 'S14: stop exits with 0', $t, 'return 1;', 'return 0;'),
    @('s14-output', 'S14: errors go to normal output', $t, 'err << "Error: "', 'out << "Error: "'),
    @('s5-title', 'S5: title missing', $t, 'out << titleLine << std::flush;', ''),
    @('s5-titletext', 'S5: title text changed', 'src\tracker.h', '"Game Performance Tracker\n"', '"Game Performance tracker\n"'),
    @('s5-oneread', 'S5: reading stops after one read', $g, 'while (bytesRead > 0);', 'while (false);'),
    @('s12-denied', 'S12: access denied reported as locked', $g, 'return "access to it is denied";', 'return "another program has locked it";'),
    @('s12-deniedmissing', 'S12: access denied reported as missing', $g, 'if (error == ERROR_FILE_NOT_FOUND', 'if (error == ERROR_ACCESS_DENIED || error == ERROR_FILE_NOT_FOUND'),
    @('e7-path', 'E7: path shown in the ANSI code page', $g, 'toUtf8(file.wstring())', 'file.string()'),
    @('s7-a0', 'S7: U+00A0 treated as a control character', $g, '<= 0x9F)', '<= 0xA0)'),
    # F3, docs/specs/game-detection.md
    @('f3-wait', 'F3 S1: waiting line missing', $t, 'out << "Waiting For Game...\n" << std::flush;', ''),
    @('f3-flush', 'F3 S1: waiting line not flushed', $t, '"Waiting For Game...\n" << std::flush;', '"Waiting For Game...\n";'),
    @('f3-text', 'F3 S2: other wording', $t, '"Game Detected: "', '"Game detected: "'),
    @('f3-exit', 'F3 S2: other exit code', $t, 'return 0;', 'return 2;'),
    @('f3-pause5', 'F3 S3: checks every 5 seconds', $t, 'seconds(3)', 'seconds(5)'),
    @('f3-pause4', 'F3 S3: checks every 4 seconds, so just over the limit', $t, 'seconds(3)', 'seconds(4)'),
    @('f3-order', 'F3 S5: Windows order wins', $d3, 'if (sameIgnoringCase(game, program))', 'for (const std::string& other : games) if (sameIgnoringCase(other, program))'),
    @('f3-case', 'F3 S6: case matters', $d3, 'sameIgnoringCase(game, program)', 'game == program'),
    @('f3-end', 'F3 S6: matches the end of a name', $d3, 'sameIgnoringCase(game, program)', 'program.ends_with(game) || sameIgnoringCase(game, program)'),
    @('f3-start', 'F3 S6: matches the start of a name', $d3, 'sameIgnoringCase(game, program)', 'program.starts_with(game) || sameIgnoringCase(game, program)'),
    @('f3-listname', "F3 S6: shows the list's spelling", $d3, 'return program;', 'return game;'),
    @('f3-stopwaits', 'F3 S8: waiting line after a stop', $t, 'err << "Error: "', 'out << "Waiting For Game...\n"; err << "Error: "'),
    @('f3-warnmany', 'F3 E5: message repeated', $d3, 'warned = true;', ''),
    @('f3-nowarn', 'F3 E5: no message', $d3, 'else if (!warned)', 'else if (false)'),
    @('f3-giveup', 'F3 E5: gives up after a failure', $d3, 'warned = true;', 'return {};'),
    @('f3-oneprogram', 'F3 S2: only the first program is read', $d3, 'while (found)', 'if (found)'),
    @('f3-midway', 'F3 E5: Windows failing midway not noticed', $d3, 'if (GetLastError() != ERROR_NO_MORE_FILES)', 'if (false)')
)
$mutants = @($mutants | Where-Object { $_[0] -match "^(none|$Only)" })
$jobs = foreach ($m in $mutants) {
    $d = "$base\$($m[0])"; New-Item -ItemType Directory "$d\src", "$d\tests" | Out-Null
    Copy-Item "$Repo\cpp\src\*" "$d\src"; Copy-Item "$Repo\cpp\tests\*" "$d\tests"
    if ($m[3]) {
        $code = [IO.File]::ReadAllText("$d\$($m[2])")
        if (-not $code.Contains($m[3])) { throw "mutant $($m[0]): text to change not found" }
        [IO.File]::WriteAllText("$d\$($m[2])", $code.Replace($m[3], $m[4]))
    }
    , $m
}
Enter-Dev
$pending = [Collections.Queue]::new(); $jobs | ForEach-Object { $pending.Enqueue($_) }
$running = @()
while ($pending.Count -or @($running | Where-Object { -not $_.HasExited }).Count) {
    if ($pending.Count -and @($running | Where-Object { -not $_.HasExited }).Count -lt 6) {
        $m = $pending.Dequeue(); $d = "$base\$($m[0])"
        $running += Start-Process cmd -PassThru -WindowStyle Hidden -WorkingDirectory $d -ArgumentList '/c', 'cl /nologo /std:c++20 /EHsc /W4 /MDd /I src tests\*.cpp src\game_detection.cpp src\game_list.cpp src\text.cpp src\tracker.cpp /Fe:t.exe advapi32.lib > build.log 2>&1'
    } else { Start-Sleep -Milliseconds 100 }
}
# The tests wait for real programs, so several copies run at once. One that hangs is ended after 60 seconds.
$runs = @{}; $todo = [Collections.Queue]::new(); $mutants | ForEach-Object { if (Test-Path "$base\$($_[0])\t.exe") { $todo.Enqueue($_[0]) } }
while ($todo.Count -or @($runs.Values | Where-Object { -not $_.HasExited }).Count) {
    if ($todo.Count -and @($runs.Values | Where-Object { -not $_.HasExited }).Count -lt 8) {
        $n = $todo.Dequeue(); $p = Start-Process "$base\$n\t.exe" -PassThru -WindowStyle Hidden -WorkingDirectory "$base\$n" -RedirectStandardOutput "$base\$n\out.txt"
        [void]$p.Handle; $runs[$n] = $p
    } else { Start-Sleep -Milliseconds 100 }
    $runs.Values | Where-Object { -not $_.HasExited -and ((Get-Date) - $_.StartTime).TotalSeconds -gt 60 } | ForEach-Object { $_.Kill() } # Its exit code is then -1.
}
foreach ($m in $mutants) {
    $d = "$base\$($m[0])"
    if (-not (Test-Path "$d\t.exe")) { Note 'NOT TESTED' "mutant $($m[1])" ((Get-Content "$d\build.log") -join ' / '); continue }
    $o = @(Get-Content "$d\out.txt"); $c = $runs[$m[0]].ExitCode
    $f = @($o | Where-Object { $_ -like 'FAIL*' })
    $detail = "exit $c, $($o[-1]); $(($f | Select-Object -First 2 | ForEach-Object { $_.Substring(6) }) -join '; ')"
    if ($m[0] -eq 'none') { Check $m[1] ($c -eq 0 -and $f.Count -eq 0) $detail }
    elseif ($c -eq -1) { Note 'HUNG' "the tests never finished - $($m[1])" "ended after 60 s; last line: $($o[-1]); FAIL lines: $($f.Count)" }
    elseif ($c -ne 0 -and $f.Count -gt 0) { Note 'PASS' "caught - $($m[1])" $detail }
    else { Note 'MISSED' "not caught - $($m[1])" $detail }
}
"$Fails failures"
