# Zero Hour local co-op launcher (PowerShell, no Node.js required).
# Reads match.json, starts a hidden dedicated server, waits until it listens, then starts the local client(s).
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$exe  = Join-Path $root 'build\win32-netcode\GeneralsMD\Release\generalszh.exe'
$cfg  = Get-Content (Join-Path $root 'match.json') -Raw | ConvertFrom-Json

if (-not (Test-Path $exe)) { throw "Missing build: $exe" }
if (-not (Test-Path (Join-Path $cfg.gameDir 'INIZH.big'))) { throw "gameDir does not look like a Zero Hour install: $($cfg.gameDir)" }

$humans = @()
for ($i = 0; $i -lt $cfg.players.Count; $i++) { if ($cfg.players[$i] -like 'human:*') { $humans += $i } }
if ($humans.Count -lt 1 -or $humans[0] -ne 0) { throw 'First slot must be human.' }

# Free UDP port on loopback.
$sock = New-Object System.Net.Sockets.UdpClient(0)
$port = ([System.Net.IPEndPoint]$sock.Client.LocalEndPoint).Port
$sock.Close()

$stamp = Get-Date -Format 'yyyyMMdd-HHmmss'
$logDir = Join-Path $root "build\match-logs\$stamp-ps"
New-Item -ItemType Directory -Force $logDir | Out-Null
Write-Host "Map: $($cfg.map) | Slots: $($cfg.players -join ', ') | Port: $port"
Write-Host "Logs: $logDir"

$serverLog = Join-Path $logDir 'server.log'
$mapArg = '"' + $cfg.map + '"'
$serverArgs = @('-dedicated','-map',$mapArg,'-players',($cfg.players -join ','),'-seed',"$($cfg.seed)",'-ticks','0','-port',"$port",'-startTimeout','90')
$server = Start-Process -FilePath $exe -ArgumentList $serverArgs -WorkingDirectory $cfg.gameDir -WindowStyle Hidden -RedirectStandardOutput $serverLog -RedirectStandardError (Join-Path $logDir 'server.err.log') -PassThru

$deadline = (Get-Date).AddSeconds(30)
while ((Get-Date) -lt $deadline) {
  if ($server.HasExited) { throw "Server exited early. See $serverLog" }
  if ((Test-Path $serverLog) -and (Select-String -Path $serverLog -Pattern "Listening on UDP port $port " -Quiet)) { break }
  Start-Sleep -Milliseconds 300
}
if (-not (Select-String -Path $serverLog -Pattern "Listening on UDP port $port " -Quiet)) { throw 'Server did not start listening within 30 seconds.' }
Write-Host 'Server ready. Starting game window(s)...'

$clients = @()
foreach ($slot in $humans) {
  $name = if ($slot -eq 0) { $cfg.name } else { "$($cfg.name)$($slot+1)" }
  $cArgs = @('-connect',"127.0.0.1:$port",'-name',$name,'-slot',"$slot",'-win','-xres',"$($cfg.width)",'-yres',"$($cfg.height)")
  $clients += Start-Process -FilePath $exe -ArgumentList $cArgs -WorkingDirectory $cfg.gameDir -RedirectStandardOutput (Join-Path $logDir "client$slot.log") -RedirectStandardError (Join-Path $logDir "client$slot.err.log") -PassThru
}

Write-Host 'Match running. Close the game window(s) to finish; the server stops automatically.'
foreach ($c in $clients) { $c.WaitForExit() }
if (-not $server.HasExited) { Stop-Process -Id $server.Id -Force }
Write-Host 'Done.'
