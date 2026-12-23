# Runs the real program on many lists. Expected results come from docs/specs/game-list.md.
param([string]$BuildFolder, [string]$Config)
. "$PSScriptRoot\common.ps1"
$work = "$Tmp\program-$Config"
if (Test-Path $work) { cmd /c rmdir /s /q "$work" }
New-Item -ItemType Directory "$work\app", "$work\elsewhere" | Out-Null
$exe = "$work\app\game-performance-tracker.exe"; $list = "$work\app\games.txt"
Copy-Item "$BuildFolder\$Config\game-performance-tracker.exe" $exe
$title = 'Game Performance Tracker'
$eAcute = [string][char]0xE9; $EAcuteUp = [string][char]0xC9; $japan = [string][char]0x65E5 + [char]0x672C

function Parse($r) {
    $err = $Utf8.GetString($r.Err)
    [pscustomobject]@{ Exit = $r.Exit; TimedOut = $r.TimedOut; Out = $Utf8.GetString($r.Out).Replace("`r`n", "`n"); Err = $err
        ErrLines = @($err.Replace("`r`n", "`n").Split("`n") | Where-Object { $_ -ne '' }) }
}
function Start-App($exePath = $exe, $cwd = "$work\app") { Parse ([Qa]::Run($exePath, $cwd)) }
function Show($r) { "exit=$($r.Exit) out=[$($r.Out.Replace("`n", '\n'))] err=[$($r.Err.Trim().Replace("`r`n", '\n'))]" }
# Each warning is @(line number, text, reason pattern). The wording isn't in the spec, so only the parts S7 asks for are checked.
function WarningsOk($lines, $warnings) {
    if ($lines.Count -ne $warnings.Count) { return $false }
    for ($i = 0; $i -lt $warnings.Count; $i++) {
        $w = $warnings[$i]
        if ($lines[$i] -notmatch "(?<!\d)$($w[0])(?!\d)") { return $false }
        if ($w[1] -ne $null -and -not $lines[$i].Contains($w[1])) { return $false }
        $rest = if ($w[1]) { $lines[$i].Replace($w[1], '') } else { $lines[$i] }
        if ($rest -notmatch $w[2]) { return $false }
    }
    $true
}
function Loads($name, [byte[]]$bytes, $names, $warnings = @()) {
    [IO.File]::WriteAllBytes($list, $bytes)
    $r = Start-App
    $want = "$title`nGames in list: $(@($names).Count)`n" + ((@($names) | ForEach-Object { "$_`n" }) -join '')
    $ok = -not $r.TimedOut -and $r.Exit -eq 0 -and $r.Out -ceq $want -and (WarningsOk $r.ErrLines $warnings)
    $d = Show $r; if ($d.Length -gt 330) { $d = $d.Substring(0, 330) + '...' }
    Check $name $ok $d
}
# $reason is a loose pattern for what the message must say.
function Stops($name, $bytes, $reason, $warnings = @(), $exePath = $exe, $cwd = "$work\app", $path = $list) {
    if ($null -ne $bytes) { [IO.File]::WriteAllBytes($list, [byte[]]$bytes) }
    $r = Start-App $exePath $cwd
    $stop = if ($r.ErrLines.Count) { $r.ErrLines[-1] } else { '' }
    $before = if ($r.ErrLines.Count -gt 1) { @($r.ErrLines[0..($r.ErrLines.Count - 2)]) } else { @() }
    $ok = -not $r.TimedOut -and $r.Exit -eq 1 -and $r.Out -ceq "$title`n" -and $stop.Contains($path) -and
        $stop.Replace($path, '') -match $reason -and (WarningsOk $before $warnings)
    $d = Show $r; if ($d.Length -gt 420) { $d = $d.Substring(0, 420) + '...' }
    Check $name $ok $d
}
$noExe = '\.exe'; $missing = "missing|not found|doesn't exist"; $noNames = 'no (usable )?names|empty'

# S5, S6
Loads 'S5 three names' (Utf "marvelrivals.exe`nmarvel-Win64-Shipping.exe`nmarvel.exe`n") @('marvelrivals.exe', 'marvel-Win64-Shipping.exe', 'marvel.exe')
Loads 'S6 edited list used on next start' (Utf "zeta.exe`nalpha.exe`n") @('zeta.exe', 'alpha.exe')
Loads 'S5 one name, exactly at the minimum' (Utf "Solo.exe`n") @('Solo.exe')
Copy-Item "$BuildFolder\$Config\games.txt" $list -Force
$r = Start-App
Check 'S1/S5 list made by the build' ($r.Exit -eq 0 -and $r.Err -eq '' -and $r.Out -ceq "$title`nGames in list: 3`nmarvelrivals.exe`nmarvel-Win64-Shipping.exe`nmarvel.exe`n") (Show $r)

# S7
foreach ($c in '\', '/', ':', '*', '?', '"', '<', '>', '|') {
    Loads "S7/E10 forbidden character $c" (Utf "good.exe`nba${c}d.exe`nlast.exe`n") @('good.exe', 'last.exe') @(, @(2, "ba${c}d.exe", ('contain|allowed|invalid|' + [regex]::Escape($c))))
}
Loads 'S7 full path' (Utf "C:\Games\a.exe`nb.exe`n") @('b.exe') @(, @(1, 'C:\Games\a.exe', '\w'))
foreach ($n in 'marvel', 'marvel.ex', 'marvel.exe.', 'marvelexe', 'marvel.exe2', 'marvel.exe.txt') {
    Loads "S7 not ending in .exe: $n" (Utf "$n`nb.exe`n") @('b.exe') @(, @(1, $n, $noExe))
}
Loads 'S7 any case of .exe accepted' (Utf "a.EXE`nb.Exe`nc.eXe`nd.exe`n") @('a.EXE', 'b.Exe', 'c.eXe', 'd.exe')
Loads 'S7 name that is only .exe is not a bad entry' (Utf ".exe`n") @('.exe')
foreach ($code in 0x00, 0x01, 0x08, 0x0B, 0x0C, 0x1B, 0x1F, 0x7F) {
    Loads ("S7 control character 0x{0:X2}" -f $code) (Utf "a$([char]$code)b.exe`ngood.exe`n") @('good.exe') @(, @(1, $null, 'control'))
}
Loads 'S7 C1 control character U+0085' (Utf "a$([char]0x85)b.exe`ngood.exe`n") @('good.exe') @(, @(1, $null, 'control'))
Loads 'S7 just above the control range: U+0020 and U+00A0 inside' (Utf "a b.exe`na$([char]0xA0)b.exe`n") @('a b.exe', "a$([char]0xA0)b.exe")
Loads 'S7 tab inside a name is a control character' (Utf "a`tb.exe`ngood.exe`n") @('good.exe') @(, @(1, $null, 'control'))
Loads 'S7 line numbers count blanks and comments, CRLF' (Utf "`r`n# c`r`n`t `r`nbad1`r`na.exe`r`n`r`nbad2`r`n") @('a.exe') @(@(4, 'bad1', $noExe), @(7, 'bad2', $noExe))
Loads 'S7 each bad entry warned, even repeats' (Utf "bad`nbad`na.exe`n") @('a.exe') @(@(1, 'bad', $noExe), @(2, 'bad', $noExe))
Loads 'S7 non-English bad entry' (Utf "Pok${eAcute}mon`na.exe`n") @('a.exe') @(, @(1, "Pok${eAcute}mon", $noExe))

# S8
Loads 'S8 spaces and tabs trimmed' (Utf " `t a.exe`t `n`tb.exe`n") @('a.exe', 'b.exe')
Loads 'S8 blank lines ignored' (Utf "`n   `n`t`t`na.exe`n`n `t `nb.exe`n`n") @('a.exe', 'b.exe')
Loads 'S8 duplicates: first kept, any case' (Utf "Game.exe`nother.exe`ngame.EXE`nGAME.exe`nGame.exe`n Other.exe `n") @('Game.exe', 'other.exe')
Loads 'S8 duplicates with accents' (Utf "${EAcuteUp}clair.exe`n${eAcute}CLAIR.EXE`n") @("${EAcuteUp}clair.exe")
Loads 'S8 similar names are not duplicates' (Utf "a.exe`naa.exe`na .exe`n${eAcute}.exe`ne.exe`n") @('a.exe', 'aa.exe', 'a .exe', "${eAcute}.exe", 'e.exe')

# S9
Loads 'S9 comments' (Utf "# C:\x ? * |`n`t  #b.exe`n#`na.exe`n") @('a.exe')
Loads 'S9 comment with a control character' (Utf "# a$([char]1)b`na.exe`n") @('a.exe')
Loads 'S9 hash later in a line' (Utf "marvel.exe # main game`nb.exe`n") @('b.exe') @(, @(1, 'marvel.exe # main game', $noExe))
Loads 'S9 hash inside a usable name' (Utf "a#1.exe`n") @('a#1.exe')

# S10, E6
$bom = [byte[]](0xEF, 0xBB, 0xBF)
Loads 'S10 byte order mark, LF' ($bom + (Utf "a.exe`nb.exe`n")) @('a.exe', 'b.exe')
Loads 'S10 byte order mark, CRLF' ($bom + (Utf "a.exe`r`nb.exe`r`n")) @('a.exe', 'b.exe')
Loads 'S10 byte order mark, then comment' ($bom + (Utf "# note`na.exe`n")) @('a.exe')
Loads 'S10 no mark, CRLF' (Utf "a.exe`r`nb.exe`r`n") @('a.exe', 'b.exe')
Loads 'S10 mixed line endings' (Utf "a.exe`r`nb.exe`nc.exe`r`n") @('a.exe', 'b.exe', 'c.exe')
Loads 'E6 no final line ending' (Utf "a.exe`nb.exe") @('a.exe', 'b.exe')
Loads 'E6 one name, no line ending' (Utf 'a.exe') @('a.exe')
Loads 'E9 non-English names and inner spaces' (Utf "Pok${eAcute}mon Game.exe`n$japan.exe`n$([char]::ConvertFromUtf32(0x1F3AE)).exe`n") @("Pok${eAcute}mon Game.exe", "$japan.exe", "$([char]::ConvertFromUtf32(0x1F3AE)).exe")
$many = 1..1000 | ForEach-Object { "game-$eAcute-$_.exe" }
Loads 'S5 1000 names, longer than one read' (Utf (($many -join "`n") + "`n")) $many
foreach ($pad in 4094, 4095, 4096) {
    Loads "S10 two-byte letter starting at byte $pad" (Utf ('#' + ('x' * ($pad - 2)) + "`n$eAcute.exe`n")) @("$eAcute.exe")
}

# S11, S4, E3
Remove-Item $list
Stops 'S11 missing list' $null $missing
[IO.File]::WriteAllBytes("$work\elsewhere\games.txt", (Utf "decoy.exe`n"))
Stops 'E3 missing list, another games.txt in the start folder' $null $missing @() $exe "$work\elsewhere"
[IO.File]::WriteAllBytes($list, (Utf "real.exe`n"))
$want = "$title`nGames in list: 1`nreal.exe`n"
$r = Start-App $exe "$work\elsewhere"; Check 'S4 started from a folder with a decoy list' ($r.Out -ceq $want -and $r.Exit -eq 0 -and $r.Err -eq '') (Show $r)
$r = Start-App $exe 'C:\Windows'; Check 'S4 started from C:\Windows' ($r.Out -ceq $want -and $r.Exit -eq 0) (Show $r)
Push-Location "$work\elsewhere"
$o = (& '..\app\game-performance-tracker.exe') -join "`n"; $c = $LASTEXITCODE
$old = $env:PATH; $env:PATH = "$work\app;$old"; $o2 = (& 'game-performance-tracker') -join "`n"; $c2 = $LASTEXITCODE; $env:PATH = $old
Pop-Location
Check 'S4 started by relative path' ("$o`n" -ceq $want -and $c -eq 0) $o.Replace("`n", '\n')
Check 'S4 started by name through PATH' ("$o2`n" -ceq $want -and $c2 -eq 0) $o2.Replace("`n", '\n')

# S12, E4, E11
$enc = 'UTF-?8|encod'
$bad = [ordered]@{
    'ANSI accent in a name' = (Utf "a.exe`n") + [byte[]](0x50, 0xE9, 0x2E, 0x65, 0x78, 0x65, 0x0A)
    'ANSI accent only in a comment' = (Utf "a.exe`n# caf") + [byte[]](0xE9, 0x0A)
    'UTF-16 LE with mark' = [Text.Encoding]::Unicode.GetPreamble() + [Text.Encoding]::Unicode.GetBytes("a.exe`r`n")
    'UTF-16 BE with mark' = [Text.Encoding]::BigEndianUnicode.GetPreamble() + [Text.Encoding]::BigEndianUnicode.GetBytes("a.exe`r`n")
    'cut-off character at the end' = (Utf "a.exe`n#") + [byte[]](0xC3)
    'overlong form' = (Utf "a.exe`n#") + [byte[]](0xC0, 0xAF, 0x0A)
    'surrogate' = (Utf "a.exe`n#") + [byte[]](0xED, 0xA0, 0x80, 0x0A)
    'above U+10FFFF' = (Utf "a.exe`n#") + [byte[]](0xF4, 0x90, 0x80, 0x80, 0x0A)
    'invalid byte after the first 4096' = (Utf ("a.exe`n#" + ('x' * 9000))) + [byte[]](0xFF, 0x0A)
}
foreach ($k in $bad.Keys) { Stops "S12 $k" $bad[$k] $enc }
Loads 'S12 highest valid character U+10FFFF is accepted' (Utf "$([char]::ConvertFromUtf32(0x10FFFF)).exe`n") @("$([char]::ConvertFromUtf32(0x10FFFF)).exe")
foreach ($e in @(@('LE', [Text.Encoding]::Unicode), @('BE', [Text.Encoding]::BigEndianUnicode))) {
    [IO.File]::WriteAllBytes($list, $e[1].GetBytes("a.exe`r`nb.exe`r`n"))
    $r = Start-App
    Check "E11 UTF-16 $($e[0]) without mark" ($r.Exit -eq 1 -and $r.Out -ceq "$title`n" -and $r.ErrLines[-1].Contains($list)) (Show $r)
}
[IO.File]::WriteAllBytes($list, (Utf "a.exe`n"))
$h = [IO.File]::Open($list, 'Open', 'Read', 'None')
Stops 'E4 locked by another program' $null 'lock|in use|another'
$h.Close()
$h = [IO.File]::Open($list, 'Open', 'ReadWrite', 'ReadWrite'); $h.Lock(0, 100)
Stops 'E4 part of the file locked' $null 'lock|in use|another'
$h.Unlock(0, 100)
$r = Start-App; $h.Close()
Check 'S12 merely open for writing elsewhere still loads' ($r.Exit -eq 0 -and $r.Out -ceq "$title`nGames in list: 1`na.exe`n") (Show $r)
foreach ($right in 'R', 'F') {
    icacls $list /deny "*S-1-1-0:($right)" | Out-Null
    Stops "E4 access denied ($right)" $null 'denied|access|permission'
    icacls $list /remove:d '*S-1-1-0' | Out-Null
}
Remove-Item $list; New-Item -ItemType Directory $list | Out-Null
Stops 'E4 games.txt is a folder' $null 'folder|directory|denied'
Remove-Item $list

# S13, E5
Stops 'E5 0 bytes' ([byte[]]@()) $noNames
Stops 'E5 only a byte order mark' $bom $noNames
Stops 'E5 only blank lines' (Utf "`r`n  `n`t`n") $noNames
Stops 'E5 only comments' (Utf "# a.exe`n # b`n") $noNames
Stops 'S13 every entry bad, warnings first' (Utf "bad`n`na?.exe`n") $noNames @(@(1, 'bad', $noExe), @(3, 'a?.exe', '\w'))

# E7
$dir = "$work\Jeux $eAcute $japan"
New-Item -ItemType Directory $dir | Out-Null; Copy-Item $exe $dir
$e7 = "$dir\game-performance-tracker.exe"
Stops 'E7 missing list, path bytes are correct UTF-8' $null $missing @() $e7 $work "$dir\games.txt"
[IO.File]::WriteAllBytes("$dir\games.txt", (Utf "a.exe`n"))
$r = Start-App $e7 $work; Check 'E7 loads from the folder' ($r.Exit -eq 0 -and $r.Out -ceq "$title`nGames in list: 1`na.exe`n") (Show $r)
[IO.File]::WriteAllBytes("$dir\games.txt", [byte[]](0xFF))
Stops 'E7 invalid list, path readable' $null $enc @() $e7 $work "$dir\games.txt"
"$Fails failures"
