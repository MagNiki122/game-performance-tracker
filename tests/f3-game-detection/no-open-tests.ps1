# The CLAUDE.md rule: the tracker never opens a handle to a game, injects into it or reads its memory.
# Checks the program's imports, and every relevant call it makes while it runs, under api-trace. Also S7.
. "$PSScriptRoot\live.ps1"
$w = "$Tmp\noopen"; if (Test-Path $w) { cmd /c rmdir /s /q "$w" }
New-Item -ItemType Directory $w | Out-Null
Enter-Dev amd64
$ban = '^(OpenProcess|OpenThread|ReadProcessMemory|WriteProcessMemory|VirtualAllocEx.*|VirtualProtectEx|VirtualQueryEx|CreateRemoteThread.*|SetWindowsHookEx.*|QueueUserAPC.*|DuplicateHandle|DebugActiveProcess|CreateProcess.*|SuspendThread|K32.*|EnumProcess.*|MiniDump.*|Nt.*|Zw.*|Toolhelp32ReadProcessMemory|Module32.*|QueryFullProcessImageName.*|GetProcAddress|LoadLibrary.*)$'
# What the compiler itself adds to a program with an empty main(). Those calls don't come from the tracker.
[IO.File]::WriteAllText("$w\empty.cpp", "int main() {}`n"); Set-Location $w; [void](Build "$w\empty.log" 'cl /nologo /MDd /Zi /RTC1 empty.cpp')
$own = cmd /c "dumpbin /nologo /imports `"$w\empty.exe`"" | ForEach-Object { if ($_ -match '^\s+[0-9A-F]+ (\S+)\s*$') { $Matches[1] } }
"INFO | an empty Debug program imports GetProcAddress | $($own -contains 'GetProcAddress')"
foreach ($cfg in 'Debug', 'Release') {
    $exe = "$Tmp\build\$cfg\game-performance-tracker.exe"
    $dump = cmd /c "dumpbin /nologo /imports `"$exe`""; $dll = ''; $k32 = @(); $bad = @()
    foreach ($l in $dump) { if ($l -match '^\s+(\S+\.dll)\s*$') { $dll = $Matches[1] } elseif ($l -match '^\s+[0-9A-F]+ (\S+)\s*$') { if ($dll -eq 'KERNEL32.dll') { $k32 += $Matches[1] }; $name = $Matches[1]; if ($name -match $ban -and -not ($cfg -eq 'Debug' -and $own -contains $name)) { $bad += "$dll!$name" } } }
    Check "imports, $cfg`: nothing that opens or reads a process" ($k32 -contains 'CreateToolhelp32Snapshot' -and $bad.Count -eq 0) "found: [$($bad -join ', ')]; KERNEL32: $(($k32 | Sort-Object) -join ', ')"
    $man = cmd /c "mt -nologo -inputresource:`"$exe`";#1 -out:`"$w\$cfg.manifest`" 2>&1"
    Check "S7 $cfg program doesn't ask for administrator rights" ((Get-Content "$w\$cfg.manifest" -Raw) -match 'level=.asInvoker') 'manifest: asInvoker'
}
$me = New-Object Security.Principal.WindowsPrincipal([Security.Principal.WindowsIdentity]::GetCurrent())
Check 'S7 this session has no administrator rights' (-not $me.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)) 'every detection test ran like this'
try {
    # Control: the tracer notices a program that opens and reads another one.
    $n = 'qa-open.exe'; $s = New-Stand "$w\s" $n; $g = [Live]::Stand($s, '90'); Start-Sleep -Milliseconds 300
    & "$Tmp\tools\api-trace.exe" "$w\control.txt" 20 "$Tmp\tools\stand-in.exe" --open $g.Id; $code = $LASTEXITCODE
    $c = Get-Content "$w\control.txt"
    Check 'control: the tracer sees OpenProcess and ReadProcessMemory' ($code -eq 0 -and ($c -match "NtOpenProcess .*pid=$($g.Id)$") -and ($c -match 'NtReadVirtualMemory')) "$(@($c -like 'WATCH*').Count) calls watched"
    foreach ($cfg in 'Debug', 'Release') {
        # One run where the game is already running, and one where it starts after about 10 s of waiting.
        foreach ($case in 'running', 'later') {
            $n = "qa-trace-$cfg-$case.exe"; $x = New-App "$w\$cfg-$case" "$Tmp\build\$cfg\game-performance-tracker.exe" $n; $s = New-Stand "$w\$cfg-$case" $n
            if ($case -eq 'running') { $g = [Live]::Stand($s, '90'); Start-Sleep -Milliseconds 300 }
            $t = New-Object Live "$Tmp\tools\api-trace.exe", "`"$w\$n.txt`" 40 `"$x`"", $w
            if ($case -eq 'later') { [void]$t.When('Waiting', 20); Start-Sleep 10; $g = [Live]::Stand($s, '90') }
            [void]$t.Ends(45); $l = @(Get-Content "$w\$n.txt")
            $snap = @($l -match 'CALL .*CreateToolhelp32Snapshot' | ForEach-Object { [double]$_.Split(' ')[1] }); $other = @($l -like 'CALL*' | Where-Object { $_ -notmatch 'CreateToolhelp32Snapshot' })
            $gaps = @(for ($i = 1; $i -lt $snap.Count; $i++) { '{0:F2}' -f (($snap[$i] - $snap[$i - 1]) / 1000) })
            Check "calls made, $cfg, game $case" ($t.P.ExitCode -eq 0 -and $t.Out[-1] -ceq "Game Detected: $n" -and $snap.Count -ge 1 -and $other.Count -eq 0) "snapshots: $($snap.Count), seconds apart: [$($gaps -join ', ')]; other watched calls: $($other.Count) $(($other | Select-Object -First 4) -join ' / ')"
            [Live]::Stop($g)
        }
    }
    # S7 again as Windows' "Basic User", which has fewer rights than this session.
    $n = 'qa-basic.exe'; $x = New-App "$w\basic" "$Tmp\build\Release\game-performance-tracker.exe" $n; $g = [Live]::Stand((New-Stand "$w\basic" $n), '90')
    [IO.File]::WriteAllText("$w\basic\go.cmd", "@whoami /groups > `"$w\basic\groups.txt`"`r`n@`"$x`" > `"$w\basic\out.txt`" 2>&1`r`n@echo %errorlevel% > `"$w\basic\code.txt`"`r`n")
    $o = cmd /c "runas /trustlevel:0x20000 `"$w\basic\go.cmd`" 2>&1"
    for ($i = 0; $i -lt 100 -and -not (Test-Path "$w\basic\code.txt"); $i++) { Start-Sleep -Milliseconds 100 }
    if (Test-Path "$w\basic\code.txt") { Start-Sleep -Milliseconds 200; Check 'S7 works as a restricted basic user' ((Get-Content "$w\basic\out.txt")[-1] -ceq "Game Detected: $n") (Get-Content "$w\basic\out.txt")[-1] }
    else { "INFO | S7 as a restricted basic user | couldn't run: $o" }
} finally { [Live]::StopAll() }
Select-String -Path "$Repo\cpp\src\*" -Pattern 'OpenProcess|OpenThread|ProcessMemory|RemoteThread|SetWindowsHook|DuplicateHandle|TH32CS_|CreateProcess|GetProcAddress|LoadLibrary' | ForEach-Object { "SOURCE | $($_.Filename):$($_.LineNumber) | $($_.Line.Trim())" }
"$Fails failures"
