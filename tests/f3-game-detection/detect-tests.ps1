# F3 S1 to S8 and E1 to E5 on the real program, with stand-ins. Expected results are from docs/specs/game-detection.md.
# Run prepare.ps1 and ..\f2-game-list\build-tests.ps1 -Part repo first.
param([string]$Config = 'Debug')
. "$PSScriptRoot\live.ps1"
$w = "$Tmp\detect-$Config"; if (Test-Path $w) { cmd /c rmdir /s /q "$w" }
$app = "$Tmp\build\$Config\game-performance-tracker.exe"; $c = $Config.ToLower()
$eA = [string][char]0xE9; $EAc = [string][char]0xC9; $jp = [string][char]0x65E5 + [char]0x672C; $pad = [char]::ConvertFromUtf32(0x1F3AE)
function Show($t) { "exit=$(if ($t.P.HasExited) { $t.P.ExitCode } else { 'still running' }) out=[$($t.Out -join '\n')] err=[$($t.Err -join '\n')]" }
try {
    # S3: 13 starts spread over the 3-second pause, at the same time. Phases just before and after 3 s are the boundary.
    $phases = 0.05, 0.25, 0.5, 0.75, 1.0, 1.5, 2.0, 2.5, 2.9, 2.97, 3.0, 3.03, 4.5
    $jobs = foreach ($i in 0..($phases.Count - 1)) {
        $n = "qa-$c-late-$i.exe"
        [Live]::Late((New-App "$w\late$i" $app $n), (New-Stand "$w\late$i" $n), $phases[$i])
    }
    $r = @($jobs | ForEach-Object { , $_.Result.Split('|') })
    $times = @($r | ForEach-Object { $_[0] })
    $ok = @(0..($r.Count - 1) | Where-Object { $r[$_][0] -ne 'never' -and [double]$r[$_][0] -lt 4 -and $r[$_][1] -eq '0' -and $r[$_][2] -eq '0' -and $r[$_][3] -ceq "Game Detected: qa-$c-late-$_.exe" })
    Check 'S2/S3 started during the wait, reported within 4 s' ($ok.Count -eq $phases.Count) "$($ok.Count) of $($phases.Count); seconds: $($times -join ', ')"

    # S4: already running, one after another.
    $n = "qa-$c-early.exe"; $x = New-App "$w\early" $app $n; $g = [Live]::Stand((New-Stand "$w\early" $n), '60'); Start-Sleep -Milliseconds 300
    $times = @(); $good = $true
    foreach ($i in 1..8) {
        $t = Track $x; $end = $t.Ends(8)
        $d = $t.When('Game Detected: ', 0) - $t.When('Waiting For Game...', 0); $times += '{0:F3}' -f $d
        $good = $good -and $end -and $d -lt 4 -and $t.P.ExitCode -eq 0 -and $t.Err.Count -eq 0 -and (SameLines $t.Out (Expected $n $n))
    }
    Check 'S1/S2/S4 already running, exact output, within 4 s' $good "seconds after the waiting line: $($times -join ', ')"
    [Live]::Stop($g)

    # S1: nothing listed is running. Also S8 (after warnings) and both kinds of redirected output.
    $quiet = Track (New-App "$w\quiet" $app "qa-$c-never.exe")
    $warn = New-App "$w\warn" $app @("qa-$c-w1.exe", 'bad line', "qa-$c-w2.exe"); $warned = Track $warn
    $fileApp = New-App "$w\file" $app "qa-$c-file.exe"
    $f = Start-Process $fileApp -WindowStyle Hidden -PassThru -RedirectStandardOutput "$w\file\out.txt" -RedirectStandardError "$w\file\err.txt"; [void]$f.Handle

    # S6: names that are only similar must not match. The tracker is started after them.
    $n = "qa-$c-whole.exe"; $x = New-App "$w\whole" $app $n
    $near = "my-$n", "$n.exe", "qa-$c-whole2.exe", "qa-$c-whole", "qa-$c-whole .exe", "qa-$c-whol.exe" | ForEach-Object { [Live]::Stand((New-Stand "$w\whole\near" $_), '60') }
    $whole = Track $x
    $accents = New-App "$w\acc" $app @("qa-$c-${EAc}.exe"); $gE = [Live]::Stand((New-Stand "$w\acc\near" "qa-$c-E.exe"), '60'); $acc = Track $accents

    # E3: runs for 1 second between two checks. E2: three copies. E1: only the launcher is running at first.
    $n3 = "qa-$c-short.exe"; $short = Track (New-App "$w\short" $app $n3); [void]$short.When('Waiting', 10); Start-Sleep -Milliseconds 700
    $s3 = New-Stand "$w\short\g" $n3; $brief = [Live]::Stand($s3, '1')
    Start-Sleep 7
    $f.Refresh()
    Check 'S1 keeps running, redirected to a pipe' (-not $quiet.P.HasExited -and $quiet.Err.Count -eq 0 -and (SameLines $quiet.Out (Expected "qa-$c-never.exe"))) (Show $quiet)
    $fs = [IO.File]::Open("$w\file\out.txt", 'Open', 'Read', 'ReadWrite'); $sr = New-Object IO.StreamReader $fs; $text = $sr.ReadToEnd(); $sr.Close()
    Check 'S1 redirected to a file: text is there before the wait ends' (-not $f.HasExited -and $text -ceq (((Expected "qa-$c-file.exe") -join "`r`n") + "`r`n")) $text.Replace("`r`n", '\n')
    Check 'S8 waits after a warning' (-not $warned.P.HasExited -and $warned.Err.Count -eq 1 -and $warned.Err[0] -match 'Line 2 .*bad line' -and (SameLines $warned.Out (Expected @("qa-$c-w1.exe", "qa-$c-w2.exe")))) (Show $warned)
    Check 'S6 similar names ignored for over 7 s' (-not $whole.P.HasExited -and @($near | Where-Object HasExited).Count -eq 0 -and $whole.Out[-1] -eq 'Waiting For Game...') "running: my-$n, $n.exe, ...whole2.exe, ...whole, '...whole .exe', ...whol.exe"
    Check 'S6 E is not the same letter as E with an accent' (-not $acc.P.HasExited -and $acc.Out[-1] -eq 'Waiting For Game...') ''
    Check 'E3 one-second game: the wait continues' ($brief.HasExited -and -not $short.P.HasExited -and $short.Out[-1] -eq 'Waiting For Game...') "missed, as allowed"
    # Each of them must still find its game now, or the checks above would prove nothing.
    [void][Live]::Stand((New-Stand "$w\whole" $n), '60'); [void][Live]::Stand($s3, '60'); [void][Live]::Stand((New-Stand "$w\warn" "qa-$c-w2.exe"), '60'); [void][Live]::Stand((New-Stand "$w\file" "qa-$c-file.exe"), '60')
    [void][Live]::Stand((New-Stand "$w\acc" "QA-$c-$eA.EXE"), '60')
    $done = @($whole, $short, $warned, $acc | ForEach-Object { $_.Ends(8) }); [void]$f.WaitForExit(8000)
    Check 'S6 the whole name is then found' ($whole.Out[-1] -ceq "Game Detected: $n") $whole.Out[-1]
    Check 'S6 accented letter in the other case, name as Windows shows it' ($acc.Out[-1] -ceq "Game Detected: QA-$c-$eA.EXE") $acc.Out[-1]
    Check 'E3 a later start is found' ($short.Out[-1] -ceq "Game Detected: $n3") $short.Out[-1]
    Check 'S8 found after a warning' ($warned.Out[-1] -ceq "Game Detected: qa-$c-w2.exe" -and $warned.P.ExitCode -eq 0) $warned.Out[-1]
    Check 'S2 found with output to files' ($f.ExitCode -eq 0 -and [IO.File]::ReadAllText("$w\file\out.txt").EndsWith("Game Detected: qa-$c-file.exe`r`n") -and (Get-Item "$w\file\err.txt").Length -eq 0) "exit $($f.ExitCode)"

    # S5 and E2: every start order of three listed games, already running.
    $names = "qa-$c-c.exe", "qa-$c-a.exe", "qa-$c-b.exe"; $res = @()
    foreach ($order in '0 1 2', '0 2 1', '1 0 2', '1 2 0', '2 0 1', '2 1 0') {
        $gs = $order.Split(' ') | ForEach-Object { $p = "$w\order\$($names[$_])"; if (-not (Test-Path $p)) { [void](New-Stand "$w\order" $names[$_]) }; [Live]::Stand($p, '60') }
        foreach ($list in @($names[0], $names[1], $names[2]), @($names[2], $names[1], $names[0])) {
            $x = New-App "$w\order\app$($list[0])" $app $list; $t = Track $x; [void]$t.Ends(8)
            $res += SameLines $t.Out (Expected $list $list[0])
        }
        $gs | ForEach-Object { [Live]::Stop($_) }
    }
    Check 'S5 highest in the list, 6 start orders and 2 list orders' ($res.Count -eq 12 -and $res -notcontains $false) "$(@($res -eq $true).Count) of 12"
    $x = New-App "$w\gap" $app $names; $t = Track $x; [void]$t.When('Waiting', 10); Start-Sleep -Milliseconds 500
    $gs = 2, 1, 0 | ForEach-Object { [Live]::Stand("$w\order\$($names[$_])", '60') }; [void]$t.Ends(8); $gs | ForEach-Object { [Live]::Stop($_) }
    Check 'S11 guide: several started before the next check, highest chosen' ($t.Out[-1] -ceq "Game Detected: $($names[0])") $t.Out[-1]
    $gs = 1..3 | ForEach-Object { [Live]::Stand("$w\order\$($names[1])", '60') }; $t = Track $x; [void]$t.Ends(8)
    Check 'E2 three copies, reported once' (SameLines $t.Out (Expected $names $names[1])) (Show $t); $gs | ForEach-Object { [Live]::Stop($_) }
    # E1: the launcher is lower in the list, starts first, and the real game follows 1 s after the report.
    $t = Track $x; [void]$t.When('Waiting', 10); $l = [Live]::Stand("$w\order\$($names[2])", '60'); $end = $t.Ends(8); $real = [Live]::Stand("$w\order\$($names[0])", '60'); Start-Sleep 1
    Check 'E1 launcher first: reported, then closed' ($end -and $t.P.ExitCode -eq 0 -and $t.Out[-1] -ceq "Game Detected: $($names[2])") (Show $t); [Live]::Stop($l); [Live]::Stop($real)

    # S6: the spelling Windows reports, checked against Windows' management service.
    $k = 0
    foreach ($pair in @("QA-$c-CASE.exe", "qa-$c-Case.EXE"), @("qa-$c pok${eA}mon $jp.exe", "QA-$c Pok${EAc}mon $jp.exe"), @("qa-$c-$pad.exe", "qa-$c-$pad.exe"), @("qa-$c-$('n' * 90).exe", "qa-$c-$('N' * 90).exe")) {
        $k++; $g = [Live]::Stand((New-Stand "$w\name$k\g" $pair[1]), '60'); $t = Track (New-App "$w\name$k" $app $pair[0]); [void]$t.Ends(8)
        $cim = (Get-CimInstance Win32_Process -Filter "ProcessId=$($g.Id)").Name
        Check "S6 case and letters, name $k" ($cim -ceq $pair[1] -and (SameLines $t.Out (Expected $pair[0] $cim))) "list '$($pair[0])', Windows '$cim', reported '$($t.Out[-1])'"; [Live]::Stop($g)
    }

    # A game whose process nobody may open, as strong protection would do. The tracker must not need to.
    $n = "qa-$c-deny.exe"; $g = [Live]::Stand((New-Stand "$w\deny" $n), '60 --deny'); Start-Sleep -Milliseconds 500
    $other = [Live]::Stand((New-Stand "$w\deny" "qa-$c-open.exe"), '60'); Start-Sleep -Milliseconds 300
    $blocked = [Live]::TryOpen($g.Id) -eq 5 -and [Live]::TryOpen($other.Id) -eq 0 # The second is an ordinary stand-in, as a control.
    $t = Track (New-App "$w\deny\app" $app $n); [void]$t.Ends(8)
    Check 'CLAUDE.md: found even though opening its process is refused' ($blocked -and (SameLines $t.Out (Expected $n $n))) "opening refused: $blocked; $($t.Out[-1])"

    # E4 and E5 in the copy with forced failures (simulated).
    if ($Config -eq 'Release') {
        $sim = @(); $k = 0
        foreach ($case in @('E5 always fails', 'S', $false, 1), @('E5 first entry always fails', 'F', $false, 1), @('E5 fails partway', 'N', $false, 1), @('E5 fails twice, then works', 'SS.', $true, 1),
            @('E5 works, fails, works, fails', '-S-S-', $false, 1), @('E4 the game has no readable name', 'B', $false, 0), @('E4 name unreadable twice, then readable', 'BB.', $true, 0)) {
            $k++; $n = "qa-forced-$k.exe"; $x = New-App "$w\forced$k" "$Tmp\tools\forced.exe" $n
            if ($case[1] -ne '-S-S-') { [void][Live]::Stand((New-Stand "$w\forced$k" $n), '60') }
            $env:QA_PLAN = $case[1]; $env:QA_NAME = $n; $env:QA_LOG = "$w\forced$k\log.txt"
            $sim += , @($case, (Track $x), $n, $env:QA_LOG)
        }
        Start-Sleep 14
        foreach ($s in $sim) {
            $case, $t, $n, $log = $s
            $at = @(Get-Content $log | ForEach-Object { [double]$_.Split(' ')[0] }); $gaps = @(for ($i = 1; $i -lt $at.Count; $i++) { ($at[$i] - $at[$i - 1]) / 1000 })
            $found = if ($case[2]) { $n } else { $null }
            $msg = if ($case[3]) { $t.Err.Count -eq 1 -and $t.Err[0] -match 'running programs' } else { $t.Err.Count -eq 0 }
            $state = if ($case[2]) { $t.P.HasExited -and $t.P.ExitCode -eq 0 } else { -not $t.P.HasExited -and $at.Count -ge 5 }
            Check "$($case[0]) (simulated)" ($msg -and $state -and (SameLines $t.Out (Expected $n $found))) "checks: $($at.Count), seconds apart: $(($gaps | ForEach-Object { '{0:F2}' -f $_ }) -join ', '); $(Show $t)"
        }
    }
    Check 'S1 first tracker still waiting at the end' (-not $quiet.P.HasExited -and $quiet.Out.Count -eq 4 -and $quiet.Err.Count -eq 0) "after $([int]([Live]::Now - $quiet.StartedAt)) s"
} finally { [Live]::StopAll(); if ($f -and -not $f.HasExited) { $f.Kill() } }
"$Fails failures"
