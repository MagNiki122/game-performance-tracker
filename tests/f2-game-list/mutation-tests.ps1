# Checks that the project's automated tests can fail (S17). Breaks a copy of the code in one way
# at a time, builds the project's tests against it, and expects a FAIL line and a non-zero exit code.
param([string]$Only = '.') # A pattern for the mutant names to run, such as 's7-c1|s7-del'.
. "$PSScriptRoot\common.ps1"
$base = "$Tmp\mutants"; if (Test-Path $base) { cmd /c rmdir /s /q "$base" }
$g = 'src\game_list.cpp'; $t = 'src\tracker.cpp'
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
    @('s7-a0', 'S7: U+00A0 treated as a control character', $g, '<= 0x9F)', '<= 0xA0)')
)
$mutants = @($mutants | Where-Object { $_[0] -match "^(none|$Only)" })
$jobs = foreach ($m in $mutants) {
    $d = "$base\$($m[0])"; New-Item -ItemType Directory "$d\src", "$d\tests" | Out-Null
    Copy-Item "$Repo\cpp\src\*" "$d\src"; Copy-Item "$Repo\cpp\tests\game_list_tests.cpp" "$d\tests"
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
        $running += Start-Process cmd -PassThru -WindowStyle Hidden -WorkingDirectory $d -ArgumentList '/c', 'cl /nologo /std:c++20 /EHsc /W4 /MDd /I src tests\game_list_tests.cpp src\game_list.cpp src\tracker.cpp /Fe:t.exe advapi32.lib > build.log 2>&1'
    } else { Start-Sleep -Milliseconds 100 }
}
foreach ($m in $mutants) {
    $d = "$base\$($m[0])"
    if (-not (Test-Path "$d\t.exe")) { Note 'NOT TESTED' "mutant $($m[1])" ((Get-Content "$d\build.log") -join ' / '); continue }
    $o = & "$d\t.exe"; $c = $LASTEXITCODE
    $f = @($o | Where-Object { $_ -like 'FAIL*' })
    $detail = "exit $c, $($o[-1]); $(($f | Select-Object -First 2 | ForEach-Object { $_.Substring(6) }) -join '; ')"
    if ($m[0] -eq 'none') { Check $m[1] ($c -eq 0 -and $f.Count -eq 0) $detail }
    elseif ($c -ne 0 -and $f.Count -gt 0) { Note 'PASS' "caught - $($m[1])" $detail }
    else { Note 'MISSED' "not caught - $($m[1])" $detail }
}
"$Fails failures"
