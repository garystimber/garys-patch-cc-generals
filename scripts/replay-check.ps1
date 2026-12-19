# TheSuperHackers @feature S1-05 replay regression check script.
param(
    [string]$ExePath = "$PSScriptRoot\..\build\win32\GeneralsMD\Release\generalszh.exe",
    [string]$GameDir = "C:\Program Files (x86)\Steam\steamapps\common\Command & Conquer Generals - Zero Hour",
    [string]$UserDataSource = "",
    [string]$TempReplayDir = "$PSScriptRoot\..\build\replay-check",
    [int]$Jobs = 4,
    [int]$TimeoutSeconds = 600
)

Set-StrictMode -Version Latest
$ErrorActionPreference = "Stop"

if (-not $UserDataSource) {
    $repoRoot = Split-Path -Parent $PSScriptRoot
    $UserDataSource = Join-Path $repoRoot "GeneralsReplays\GeneralsZH\1.04"
}

if (-not (Test-Path -LiteralPath $ExePath)) {
    Write-Error "Executable not found: $ExePath"
    exit 1
}
if (-not (Test-Path -LiteralPath $GameDir)) {
    Write-Error "Game directory not found: $GameDir"
    exit 1
}

$replaysSrc = Join-Path $UserDataSource "Replays"
if (-not (Test-Path -LiteralPath $replaysSrc)) {
    Write-Error "Replays directory not found: $replaysSrc (run: git submodule update --init GeneralsReplays)"
    exit 1
}

# Stage replays into a temp folder so the Steam game directory stays strictly read-only.
New-Item -ItemType Directory -Path $TempReplayDir -Force | Out-Null
Get-ChildItem -LiteralPath $TempReplayDir -Force -ErrorAction SilentlyContinue | Remove-Item -Recurse -Force
Copy-Item -Path (Join-Path $replaysSrc "*") -Destination $TempReplayDir -Recurse -Force

# Stage custom replay maps into UserDataDir\Maps if present (matches CI reusable-check-replays.yml).
$mapsSrc = Join-Path $UserDataSource "Maps"
if (Test-Path -LiteralPath $mapsSrc) {
    $userMapsDir = Join-Path $env:USERPROFILE "Documents\Command and Conquer Generals Zero Hour Data\Maps"
    New-Item -ItemType Directory -Path $userMapsDir -Force | Out-Null
    Copy-Item -Path (Join-Path $mapsSrc "*") -Destination $userMapsDir -Recurse -Force
}

$replayPattern = Join-Path $TempReplayDir "*.rep"
$arguments = ('-useCwd -jobs {0} -headless -replay "{1}"' -f $Jobs, $replayPattern)
Write-Host "[ReplayCheck] Exe: $ExePath"
Write-Host "[ReplayCheck] GameDir (read-only CWD): $GameDir"
Write-Host "[ReplayCheck] Args: $arguments"

$psi = New-Object System.Diagnostics.ProcessStartInfo
$psi.FileName = $ExePath
$psi.WorkingDirectory = $GameDir
$psi.Arguments = $arguments
$psi.UseShellExecute = $false
$psi.RedirectStandardOutput = $true
$psi.RedirectStandardError = $true
$psi.CreateNoWindow = $true

$proc = New-Object System.Diagnostics.Process
$proc.StartInfo = $psi
[void]$proc.Start()
$stdoutTask = $proc.StandardOutput.ReadToEndAsync()
$stderrTask = $proc.StandardError.ReadToEndAsync()

$exited = $proc.WaitForExit($TimeoutSeconds * 1000)
if (-not $exited) {
    try { $proc.Kill() } catch {}
    $proc.Dispose()
    Write-Host "[ReplayCheck] FAIL: timed out after $TimeoutSeconds s"
    exit 124
}

$exitCode = $proc.ExitCode
$stdoutText = $stdoutTask.GetAwaiter().GetResult()
$stderrText = $stderrTask.GetAwaiter().GetResult()
$proc.Dispose()

$lines = @()
if ($stdoutText) { $lines += ($stdoutText -split "`r?`n") }

$results = @()
$current = $null
foreach ($rawLine in $lines) {
    $line = $rawLine.Trim()
    if ($line -match '^(?:\d+/\d+\s+)?Simulating Replay "(.+)"$') {
        if ($current) { $results += $current }
        $current = [PSCustomObject]@{
            Replay   = Split-Path -Leaf $Matches[1]
            Status   = "PASS"
            Detail   = ""
            GameTime = ""
        }
    }
    elseif ($current -and $line -match '^CRC Mismatch in Frame (\d+)') {
        $current.Status = "MISMATCH"
        $current.Detail = "Frame $($Matches[1])"
    }
    elseif ($current -and $line -match '^Cannot open replay') {
        $current.Status = "ERROR"
        $current.Detail = "Cannot open replay"
    }
    elseif ($current -and $line -match 'Game Time:\s*(\S+)') {
        $current.GameTime = $Matches[1]
    }
    elseif ($current -and $line -eq "Error!") {
        if ($current.Status -eq "PASS") {
            $current.Status = "ERROR"
            $current.Detail = "Non-zero exit"
        }
    }
}
if ($current) { $results += $current }

Write-Host ""
Write-Host "=== Replay Summary ==="
foreach ($r in $results) {
    $detailStr = if ($r.Detail) { " ($($r.Detail))" } else { "" }
    $timeStr = if ($r.GameTime) { " [GameTime=$($r.GameTime)]" } else { "" }
    Write-Host ("  [{0,-8}] {1}{2}{3}" -f $r.Status, $r.Replay, $detailStr, $timeStr)
}

if ($stderrText -and $stderrText.Trim().Length -gt 0) {
    Write-Host ""
    Write-Host "=== STDERR ==="
    Write-Host $stderrText.Trim()
}

$total = $results.Count
$passed = @($results | Where-Object { $_.Status -eq "PASS" }).Count
$failed = $total - $passed

Write-Host ""
if ($exitCode -eq 0 -and $failed -eq 0 -and $total -gt 0) {
    Write-Host ("[ReplayCheck] PASS: {0}/{1} replays passed (exit={2})" -f $passed, $total, $exitCode)
    exit 0
}
else {
    Write-Host ("[ReplayCheck] FAIL: {0}/{1} passed, {2} failed (exit={3})" -f $passed, $total, $failed, $exitCode)
    if ($exitCode -eq 0) { exit 1 }
    exit $exitCode
}
