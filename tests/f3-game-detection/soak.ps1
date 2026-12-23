# Long wait: memory, handles and processor time of waiting trackers. The 'fast' copies check about every
# millisecond instead of every 3 seconds, to repeat the check many more times (a changed program, so simulated).
param([int]$Seconds = 360)
. "$PSScriptRoot\live.ps1"
$w = "$Tmp\soak"; if (Test-Path $w) { cmd /c rmdir /s /q "$w" }
try {
    $runs = foreach ($k in @('Debug', "$Tmp\build\Debug\game-performance-tracker.exe"), @('Release', "$Tmp\build\Release\game-performance-tracker.exe"), @('fast Release', "$Tmp\tools\fast.exe"), @('fast Debug', "$Tmp\tools\fast-debug.exe")) {
        [pscustomobject]@{ Name = $k[0]; T = (Track (New-App "$w\$($k[0])" $k[1] 'qa-soak-never.exe')); S = New-Object Collections.ArrayList }
    }
    $end = [Live]::Now + $Seconds
    while ([Live]::Now -lt $end) {
        foreach ($r in $runs) { $r.T.P.Refresh(); [void]$r.S.Add(@($r.T.P.HandleCount, $r.T.P.PrivateMemorySize64, $r.T.P.WorkingSet64, $r.T.P.TotalProcessorTime.TotalSeconds)) }
        Start-Sleep 5
    }
    foreach ($r in $runs) {
        $s = $r.S; $n = $s.Count; $from = [int]($n / 5); $late = @($s | Select-Object -Skip $from)
        $h = $late | ForEach-Object { $_[0] } | Measure-Object -Minimum -Maximum; $m = $late | ForEach-Object { $_[1] / 1KB } | Measure-Object -Minimum -Maximum
        $first = ($late[0..4] | ForEach-Object { $_[1] / 1KB } | Measure-Object -Average).Average; $last = ($late[-5..-1] | ForEach-Object { $_[1] / 1KB } | Measure-Object -Average).Average
        $k = [int](($n - $from) / 8); $med = 0..7 | ForEach-Object { $q = @($late[($_ * $k)..(($_ + 1) * $k - 1)] | ForEach-Object { $_[1] / 1KB } | Sort-Object); [int]$q[$q.Count / 2] }
        # Level: no more handles at the end than after the warm-up, and under 200 KB more private memory.
        Check "level over $Seconds s, $($r.Name)" (-not $r.T.P.HasExited -and $s[-1][0] -le $late[0][0] -and ($last - $first) -lt 200 -and $r.T.Out.Count -eq 4 -and $r.T.Err.Count -eq 0) (("handles {0}-{1}; private memory {2:F0}-{3:F0} KB, start to end {4:+0;-0;0} KB; working set {5:F1} MB; processor time {6:F2} s" -f $h.Minimum, $h.Maximum, $m.Minimum, $m.Maximum, ($last - $first), ($s[-1][2] / 1MB), $s[-1][3]) + "; medians in 8 equal parts: $($med -join ', ') KB")
    }
} finally { [Live]::StopAll() }
"$Fails failures"
