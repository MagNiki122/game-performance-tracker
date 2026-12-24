# Builds the experiment, then runs it idle and at full CPU load. Usage: run.ps1 -OutputFolder <folder> [-Seconds 600]
param([Parameter(Mandatory)][string]$OutputFolder, [int]$Seconds = 600)
$vs = & "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -latest -property installationPath
& "$vs\Common7\Tools\Launch-VsDevShell.ps1" -SkipAutomaticLocation -Arch amd64 | Out-Null
New-Item -ItemType Directory -Force $OutputFolder | Out-Null
$src = Resolve-Path "$PSScriptRoot\..\..\cpp\src"
Push-Location $OutputFolder
try {
    cl /nologo /std:c++20 /EHsc /W4 /O2 /MD /I $src "$PSScriptRoot\timing.cpp" "$src\game_detection.cpp" "$src\text.cpp" /Fe:timing.exe
    if ($LASTEXITCODE -ne 0) { throw 'The build failed.' }
    $battery = Get-CimInstance Win32_Battery | Select-Object -First 1
    "Power: battery status $($battery.BatteryStatus) (2 = plugged in), charge $($battery.EstimatedChargeRemaining)%. Running programs: $(@(Get-Process).Count)"
    "=== idle, $Seconds seconds, started $(Get-Date -Format HH:mm:ss)"
    cmd /c ".\timing.exe $Seconds > idle.txt 2> idle-summary.txt"; "exit $LASTEXITCODE"; Get-Content idle-summary.txt
    "=== full load, $Seconds seconds, started $(Get-Date -Format HH:mm:ss)"
    $load = Start-Process "$OutputFolder\timing.exe" -ArgumentList 'load', ($Seconds + 10) -PassThru -WindowStyle Hidden
    try {
        Start-Sleep 3
        cmd /c ".\timing.exe $Seconds > load.txt 2> load-summary.txt"; "exit $LASTEXITCODE"; Get-Content load-summary.txt
        "load still running at the end: $(-not $load.HasExited)"
    }
    finally { if (-not $load.HasExited) { Stop-Process -Id $load.Id } }
    "=== finished $(Get-Date -Format HH:mm:ss)"
}
finally { Pop-Location }
