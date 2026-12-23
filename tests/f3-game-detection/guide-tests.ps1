# F3 S11: what docs/building.md says, checked against the real program.
. "$PSScriptRoot\live.ps1"
$w = "$Tmp\guide"; if (Test-Path $w) { cmd /c rmdir /s /q "$w" }
Set-Location $Repo
$g = [IO.File]::ReadAllText("$Repo\docs\building.md").Replace("`r`n", "`n")
try {
    foreach ($cfg in 'Debug', 'Release') {
        $t = Track "$Tmp\build\$cfg\game-performance-tracker.exe"; [void]$t.When('Waiting', 10); Start-Sleep 1
        Check "guide: the output shown in step 6 is exact, $cfg" (-not $t.P.HasExited -and $g.Contains("``````\n$($t.Out -join "`n")`n``````".Replace('\n', "`n"))) ($t.Out -join '\n')
    }
    Check 'guide: detected line, Ctrl+C, list order, closing before a build, 3 seconds, no administrator' ($g -match '(?m)^Game Detected: marvel-Win64-Shipping\.exe$' -and $g -match 'press Ctrl\+C' -and $g -match 'Order matters' -and $g -match 'waiting for a game, close it first' -and $g -match 'checks every 3 seconds' -and $g -match "doesn't need administrator") 'all present'
    $cmds = @([regex]::Matches([regex]::Match($g, '(?s)## 8\. .*?(?=\n## )').Value, '(?m)^\.\\cpp\\build\\\S+') | ForEach-Object { $_.Value })
    $before = [IO.File]::ReadAllBytes("$Repo\cpp\games.txt")
    foreach ($c in $cmds) {
        $s = [Live]::Now; $o = Invoke-Expression $c.Replace('.\cpp\build', '.\tests\tmp\build'); $x = $LASTEXITCODE
        Check "guide: $c" ($cmds.Count -eq 2 -and $x -eq 0 -and $o[-1] -match '^\d+ passed, 0 failed$') ("exit $x, $($o[-1]), {0:F1} s (the guide says about 5)" -f ([Live]::Now - $s))
        if ($c -match 'Debug') { $o | Where-Object { $_ -match 'PASS  (S[1-8][,:]|E\d: (several|it keeps|an empty|Windows))' } | Select-Object -Last 14 }
    }
    Check 'S10 the real list is unchanged and no stand-in is left' (([Convert]::ToBase64String($before) -ceq [Convert]::ToBase64String([IO.File]::ReadAllBytes("$Repo\cpp\games.txt"))) -and -not (Get-Process | Where-Object { $_.Name -like 'stand-in-*' })) ''
    Check 'guide: no leftover mention of the old test program' ($g -notmatch 'game-list-tests') ''
} finally { [Live]::StopAll() }
"$Fails failures"
