# Workshop: a sandbox match to check unit animations, particles and status looks through the real netcode
# (authoritative server + render-only client). Spawn and drive units with scripts/lib/Workshop.psm1.
# Needs the QA build (preset win32-netcode-qa, RTS_TEST_API); friend builds compile the test API out.
#
#   .\scripts\workshop.ps1 -Mod "$env:LOCALAPPDATA\ZeroHourCoop\ModStage\<stage>"   # Contra (staged by the launcher)
#   Import-Module .\scripts\lib\Workshop.psm1
#   Send-Ws players
#   Show-WsSide -Side America -X 600 -Y 600
#
# Player 0 is you (the client). Player 1 is an easy AI to shoot at; owner -1 spawns neutral objects.
param(
    [string]$Exe = "$PSScriptRoot\..\build\win32-netcode-qa\GeneralsMD\Release\generalszh.exe",
    [string]$ServerExe = "",   # for example the 64-bit server
    [string]$GameDir = "",
    [string]$Mod = "",
    [string]$ClientMod = "",
    [string]$Map = "maps\tournament desert\tournament desert.map",
    [string]$Players = "human:america,easy:china",
    [int]$Port = 8110,
    [int]$ServerApi = 19110,
    [int]$ClientApi = 19111,
    [int]$Width = 1280,
    [int]$Height = 900,
    [switch]$NoClient
)
$ErrorActionPreference = 'Stop'
$Exe = (Resolve-Path $Exe).Path
$ServerExe = if ($ServerExe) { (Resolve-Path $ServerExe).Path } else { $Exe }
if (-not $GameDir) {
    $steam = 'C:\Program Files (x86)\Steam\steamapps\common\Command & Conquer Generals - Zero Hour'
    $reg = Get-ItemProperty 'HKLM:\SOFTWARE\WOW6432Node\Electronic Arts\EA Games\Command and Conquer Generals Zero Hour' -ErrorAction SilentlyContinue
    if ($reg -and $reg.InstallPath -and (Test-Path $reg.InstallPath)) { $GameDir = $reg.InstallPath } elseif (Test-Path $steam) { $GameDir = $steam }
}
if (-not (Test-Path (Join-Path $GameDir 'INIZH.big'))) { throw "Zero Hour folder not found; pass -GameDir" }

$logs = Join-Path $PSScriptRoot "..\build\workshop"
New-Item -ItemType Directory -Force $logs | Out-Null
$modArg = if ($Mod) { " -mod `"$Mod`"" } else { "" }

$srvArgs = "-dedicated -map `"$Map`" -players $Players -seed 1 -port $Port -startTimeout 600 -testApi $ServerApi$modArg"
$srv = Start-Process $ServerExe -WorkingDirectory $GameDir -ArgumentList $srvArgs -RedirectStandardOutput "$logs\server.log" -RedirectStandardError "$logs\server.err" -PassThru -WindowStyle Hidden
Write-Host "Server pid $($srv.Id), API 127.0.0.1:$ServerApi, log $logs\server.log"
Start-Sleep 6

if (-not $NoClient) {
    $cm = if ($ClientMod) { " -clientMod `"$ClientMod`"" } else { "" }
    $cliArgs = "-connect 127.0.0.1:$Port -name Workshop -slot 0 -win -xres $Width -yres $Height -testApi $ClientApi$modArg$cm"
    $cli = Start-Process $Exe -WorkingDirectory $GameDir -ArgumentList $cliArgs -RedirectStandardOutput "$logs\client.log" -RedirectStandardError "$logs\client.err" -PassThru
    Write-Host "Client pid $($cli.Id), API 127.0.0.1:$ClientApi, log $logs\client.log"
}
Write-Host "Ready when the client shows the map. Then: Import-Module $PSScriptRoot\lib\Workshop.psm1"
