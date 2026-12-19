# TheSuperHackers @feature S1-03 dedicated server soak & determinism verification script.
param(
    [string]$Map = "Tournament Desert",
    [string]$Players = "ai_hard:china,ai_hard:usa",
    [int]$Seed = 12345,
    [int]$Ticks = 9000,
    [string]$ExePath = "$PSScriptRoot\..\build\win32\GeneralsMD\Release\generalszh.exe",
    [string]$GameDir = "C:\Program Files (x86)\Steam\steamapps\common\Command & Conquer Generals - Zero Hour",
    [double]$MaxWsGrowthPct = 10.0
)

Set-StrictMode -Version Latest
$ErrorActionPreference = "Stop"

if (-not (Test-Path -LiteralPath $ExePath)) {
    Write-Error "Executable not found: $ExePath"
    exit 1
}
if (-not (Test-Path -LiteralPath $GameDir)) {
    Write-Error "Game directory not found: $GameDir"
    exit 1
}

function Invoke-DedicatedRun {
    param([int]$RunIndex)

    Write-Host "[Soak] Run $RunIndex : map='$Map' players='$Players' seed=$Seed ticks=$Ticks (-fast)"
    $psi = New-Object System.Diagnostics.ProcessStartInfo
    $psi.FileName = $ExePath
    $psi.WorkingDirectory = $GameDir
    $psi.Arguments = ('-dedicated -map "{0}" -players "{1}" -seed {2} -ticks {3} -fast' -f $Map, $Players, $Seed, $Ticks)
    $psi.UseShellExecute = $false
    $psi.RedirectStandardOutput = $true
    $psi.RedirectStandardError = $true
    $psi.CreateNoWindow = $true

    $proc = New-Object System.Diagnostics.Process
    $proc.StartInfo = $psi
    [void]$proc.Start()
    $stdoutTask = $proc.StandardOutput.ReadToEndAsync()
    $stderrTask = $proc.StandardError.ReadToEndAsync()
    $proc.WaitForExit()
    $exitCode = $proc.ExitCode
    $stdoutText = $stdoutTask.GetAwaiter().GetResult()
    $stderrText = $stderrTask.GetAwaiter().GetResult()
    $proc.Dispose()

    $output = @()
    if ($stdoutText) { $output += ($stdoutText -split "`r?`n") }
    if ($stderrText) { $output += ($stderrText -split "`r?`n") }

    if ($exitCode -ne 0) {
        Write-Host "[Soak] Run $RunIndex FAILED with exit code $exitCode"
        $output | ForEach-Object { Write-Host $_ }
        exit $exitCode
    }

    $midFrame = $null
    $midPeakKB = $null
    $bestDist = [int]::MaxValue
    $finalFrame = $null
    $finalCrc = $null
    $wallSec = $null
    $endPeakKB = $null

    foreach ($lineObj in $output) {
        $line = "$lineObj"
        if ($line -match '^\[Dedicated\] Frame (\d+):.*peak_ws_kb=(\d+)') {
            $frame = [int]$Matches[1]
            $wsKB = [long]$Matches[2]
            $dist = [Math]::Abs($frame - 1000)
            if ($dist -lt $bestDist) {
                $bestDist = $dist
                $midFrame = $frame
                $midPeakKB = $wsKB
            }
        }
        elseif ($line -match '^\[Dedicated\] Completed: frame=(\d+) crc=(0x[0-9A-Fa-f]+) wall=([0-9.]+) s peak_ws_kb=(\d+)') {
            $finalFrame = [int]$Matches[1]
            $finalCrc = "0x" + $Matches[2].Substring(2).ToUpperInvariant()
            $wallSec = [double]$Matches[3]
            $endPeakKB = [long]$Matches[4]
        }
    }

    if (-not $finalCrc -or -not $endPeakKB -or -not $midPeakKB) {
        Write-Host "[Soak] Run $RunIndex missing expected [Dedicated] telemetry lines."
        $output | ForEach-Object { Write-Host $_ }
        exit 1
    }

    $growthPct = (($endPeakKB - $midPeakKB) / [double]$midPeakKB) * 100.0
    $summary = "[Soak] Run {0} result: frame={1} crc={2} wall={3:F2}s peak_ws@{4}={5:F2}MB peak_ws@end={6:F2}MB growth={7:F2}%" -f $RunIndex, $finalFrame, $finalCrc, $wallSec, $midFrame, ($midPeakKB / 1024.0), ($endPeakKB / 1024.0), $growthPct
    Write-Host $summary

    return [PSCustomObject]@{
        RunIndex   = $RunIndex
        FinalFrame = $finalFrame
        CRC        = $finalCrc
        WallSec    = $wallSec
        MidFrame   = $midFrame
        MidPeakKB  = $midPeakKB
        EndPeakKB  = $endPeakKB
        GrowthPct  = $growthPct
    }
}

$run1 = Invoke-DedicatedRun -RunIndex 1
$run2 = Invoke-DedicatedRun -RunIndex 2

$failed = $false

if ($run1.CRC -ne $run2.CRC) {
    Write-Host ("[Soak] FAIL: CRC mismatch! Run1={0} vs Run2={1}" -f $run1.CRC, $run2.CRC)
    $failed = $true
}
else {
    Write-Host ("[Soak] CRC match: {0}" -f $run1.CRC)
}

foreach ($r in @($run1, $run2)) {
    if ($r.GrowthPct -gt $MaxWsGrowthPct) {
        Write-Host ("[Soak] FAIL: Run {0} working set growth {1:F2}% exceeds {2:F2}% limit" -f $r.RunIndex, $r.GrowthPct, $MaxWsGrowthPct)
        $failed = $true
    }
}

if ($failed) {
    exit 1
}

Write-Host "[Soak] PASS"
exit 0
