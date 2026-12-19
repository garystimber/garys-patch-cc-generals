# Host a co-op match for friends (no Node.js needed).
# Uses match.json; human slots after slot 0 are filled by friends who run "Join Game.cmd".
param([switch]$Headless, [int]$AutoQuitFrames = 0, [string]$Config = '')
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$exe  = Join-Path $root 'build\win32-netcode\GeneralsMD\Release\generalszh.exe'
if (-not $Config) { $Config = Join-Path $root 'match.json' }
$cfg  = Get-Content $Config -Raw | ConvertFrom-Json
$port = if ($cfg.port) { [int]$cfg.port } else { 8088 }
if (-not (Test-Path $exe)) { throw "Missing build: $exe" }
if (-not (Test-Path (Join-Path $cfg.gameDir 'INIZH.big'))) { throw "gameDir is not a Zero Hour install: $($cfg.gameDir)" }
if ($cfg.players[0] -notlike 'human:*') { throw 'Slot 0 must be human (that is you).' }
$friendSlots = @(); for ($i = 1; $i -lt $cfg.players.Count; $i++) { if ($cfg.players[$i] -like 'human:*') { $friendSlots += $i } }

$modArg = @()
$modSpec = if ($cfg.PSObject.Properties['mod'] -and $cfg.mod) { "$($cfg.mod)".Trim() } else { '' }
$modAddons = if ($cfg.PSObject.Properties['modAddons'] -and $cfg.modAddons) { @($cfg.modAddons) } else { @() }
if ($modSpec) {
  $stager = Join-Path $PSScriptRoot 'mod-stage.ps1'
  $stagedMod = & $stager -GameDir $cfg.gameDir -Mod $modSpec -Addons $modAddons
  if ($stagedMod) {
    $modArg = @('-mod', ('"' + $stagedMod + '"'))
    Write-Host "Mod active: $modSpec -> $stagedMod"
  }
}

$logDir = Join-Path $root ("build\match-logs\" + (Get-Date -Format 'yyyyMMdd-HHmmss') + '-host')
New-Item -ItemType Directory -Force $logDir | Out-Null
Write-Host "Hosting: $($cfg.map) | Slots: $($cfg.players -join ', ') | UDP port $port"
Write-Host 'Friends connect to one of these addresses (use the ZeroTier one over the internet):'
Get-NetIPAddress -AddressFamily IPv4 -ErrorAction SilentlyContinue | Where-Object { $_.IPAddress -notlike '127.*' -and $_.IPAddress -notlike '169.254.*' } |
  ForEach-Object { Write-Host ("  {0}:{1}   ({2})" -f $_.IPAddress, $port, $_.InterfaceAlias) }
foreach ($s in $friendSlots) { Write-Host "  friend slot $s -> in join.json set ""slot"": $s" }
Write-Host 'Windows may ask to allow generalszh.exe through the firewall: allow it on Private networks.'

$serverLog = Join-Path $logDir 'server.log'
$mapArg = '"' + $cfg.map + '"'
$serverArgs = @('-dedicated','-map',$mapArg,'-players',($cfg.players -join ','),'-seed',"$($cfg.seed)",'-ticks',"$([Math]::Max(0,$AutoQuitFrames+600))",'-port',"$port",'-startTimeout','900')
if (-not $AutoQuitFrames) { $serverArgs[8] = '0' }
if ($modArg.Count -gt 0) { $serverArgs += $modArg }
$server = Start-Process -FilePath $exe -ArgumentList $serverArgs -WorkingDirectory $cfg.gameDir -WindowStyle Hidden -RedirectStandardOutput $serverLog -RedirectStandardError (Join-Path $logDir 'server.err.log') -PassThru
$deadline = (Get-Date).AddSeconds(30)
while ((Get-Date) -lt $deadline -and -not (Select-String -Path $serverLog -Pattern "Listening on UDP port $port " -Quiet -ErrorAction SilentlyContinue)) {
  if ($server.HasExited) { Start-Sleep -Milliseconds 300; Get-Content $serverLog -Tail 3 | ForEach-Object { Write-Host "  server: $_" }; throw "Server stopped before it started listening. See $serverLog" }
  Start-Sleep -Milliseconds 300
}
if (-not (Select-String -Path $serverLog -Pattern "Listening on UDP port $port " -Quiet)) { throw 'Server did not start listening within 30 seconds.' }
Write-Host 'Server ready. Starting your game window; the match begins when every friend has joined (or after 15 min).'

$nameArg = '"' + (("$($cfg.name)").Trim() -replace '"', '') + '"'
$cArgs = @('-connect',"127.0.0.1:$port",'-name',$nameArg,'-slot','0')
if ($modArg.Count -gt 0) { $cArgs += $modArg }
if ($Headless) { $cArgs += @('-headless','-autoQuitFrames',"$AutoQuitFrames") } else { $cArgs += @('-win','-xres',"$($cfg.width)",'-yres',"$($cfg.height)") }
$client = Start-Process -FilePath $exe -ArgumentList $cArgs -WorkingDirectory $cfg.gameDir -RedirectStandardOutput (Join-Path $logDir 'client0.log') -RedirectStandardError (Join-Path $logDir 'client0.err.log') -PassThru
$client.WaitForExit()
if (-not $server.HasExited) { Stop-Process -Id $server.Id -Force }
Write-Host "Done. Logs: $logDir"
