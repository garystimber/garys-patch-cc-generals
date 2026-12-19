# Builds a zip a friend unpacks anywhere to join co-op lobbies (Online VDS or Local).
# Bundles 32-bit VC++ x86 runtime DLLs app-local (needs only their own Steam Zero Hour) and asserts RTS_TEST_API is compiled OUT.
param(
  [string]$VdsServer = '',
  # Public release: never pre-fill a server from this PC's launcher.json.
  [switch]$Public
)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
if (-not $VdsServer -and -not $Public) {
  $hostLauncherJson = Join-Path $root 'launcher.json'
  if (Test-Path $hostLauncherJson) {
    try {
      $hc = Get-Content $hostLauncherJson -Raw | ConvertFrom-Json
      if ($hc.onlineServer) { $VdsServer = [string]$hc.onlineServer }
    } catch { }
  }
}
$rel  = Join-Path $root 'build\win32-netcode\GeneralsMD\Release'
$exe  = Join-Path $rel 'generalszh.exe'
if (-not (Test-Path $exe)) { throw "Missing production executable: $exe" }

# Security gate: friend builds MUST NOT include RTS_TEST_API.
$exeAscii = [System.Text.Encoding]::ASCII.GetString([System.IO.File]::ReadAllBytes($exe))
if ($exeAscii.IndexOf('ZH_TEST_API_BUILD_ENABLED', [System.StringComparison]::Ordinal) -ge 0) {
  throw "REFUSING TO PACKAGE: $exe was built WITH RTS_TEST_API enabled! Rebuild build/win32-netcode with RTS_BUILD_OPTION_TEST_API=OFF."
}
$psi = New-Object System.Diagnostics.ProcessStartInfo
$psi.FileName = $exe
$psi.Arguments = '-testApi 1 -headless'
$psi.WorkingDirectory = $rel
$psi.UseShellExecute = $false
$psi.RedirectStandardOutput = $true
$psi.RedirectStandardError = $true
$psi.CreateNoWindow = $true
$proc = [System.Diagnostics.Process]::Start($psi)
$probeOut = $proc.StandardOutput.ReadToEnd()
$probeErr = $proc.StandardError.ReadToEnd()
if (-not $proc.WaitForExit(10000)) {
  try { $proc.Kill() } catch { }
  throw "REFUSING TO PACKAGE: $exe -testApi 1 -headless did not exit immediately (expected refusal)."
}
if ($proc.ExitCode -eq 0 -or (($probeOut + $probeErr) -notmatch 'not enabled')) {
  throw "REFUSING TO PACKAGE: $exe did not refuse -testApi cleanly (exit=$($proc.ExitCode), out='$probeOut', err='$probeErr')."
}
$launcherBuild = Join-Path $root 'tools\CoopLauncher\build-launcher.ps1'
$launcherExe   = Join-Path $root 'build\launcher\ZeroHourCoopLauncher.exe'
if (Test-Path $launcherBuild) {
  & $launcherBuild | Out-Null
}
$commit = (git -c safe.directory=* -C $root rev-parse --short HEAD).Trim()
$name = "ZeroHour-Coop-Friend-$commit"
$out  = Join-Path $root "build\ship\$name"
if (Test-Path $out) { Remove-Item $out -Recurse -Force }
New-Item -ItemType Directory -Force (Join-Path $out 'scripts') | Out-Null
foreach ($f in 'generalszh.exe','GameNetworkingSockets.dll','libcrypto-3.dll','libprotobuf.dll','abseil_dll.dll','z.dll') { Copy-Item (Join-Path $rel $f) $out }
# Bundle app-local 32-bit VC++ runtime DLLs (B5: clean Windows PCs work without installing vc_redist.x86.exe)
$sysWow = 'C:\Windows\SysWOW64'
$vcDlls = @('msvcp140.dll','msvcp140_1.dll','msvcp140_2.dll','msvcp140_atomic_wait.dll','msvcp140_codecvt_ids.dll','vcruntime140.dll','vcruntime140_threads.dll','concrt140.dll')
foreach ($vc in $vcDlls) {
  $src = Join-Path $sysWow $vc
  if (Test-Path $src) { Copy-Item $src $out }
}
foreach ($reqVc in 'vcruntime140.dll','msvcp140.dll','msvcp140_atomic_wait.dll') {
  if (-not (Test-Path (Join-Path $out $reqVc))) { throw "Missing required 32-bit VC++ runtime DLL: $reqVc in $sysWow" }
}
if (Test-Path $launcherExe) { Copy-Item $launcherExe $out }
Copy-Item (Join-Path $root 'scripts\join-match.ps1') (Join-Path $out 'scripts')
Copy-Item (Join-Path $root 'scripts\mod-stage.ps1') (Join-Path $out 'scripts')
Copy-Item (Join-Path $root 'Join Game.cmd') $out
@'
{
  "server": "",
  "name": "Player",
  "slot": 1,
  "spectate": false,
  "width": 1280,
  "height": 720,
  "windowed": true,
  "gameDir": "",
  "mod": "",
  "modAddons": []
}
'@ | Set-Content (Join-Path $out 'join.json')
# Pre-seed 1-page lobby launcher config (NEVER includes host adminToken; empty clientId auto-generates per friend PC)
$safeVds = ($VdsServer -replace '\\', '\\\\' -replace '"', '\"')
@"
{
  "mode": "online",
  "playerName": "Player",
  "clientId": "",
  "onlineServer": "$safeVds",
  "localServer": "",
  "localHostPort": 8088,
  "gameDir": "",
  "width": 1280,
  "height": 720,
  "windowed": true,
  "autoLaunch": true
}
"@ | Set-Content (Join-Path $out 'launcher.json')
@"
========================================================================
  C&C Generals: Zero Hour — Co-op Lobby Client (Protocol v16, $commit)
========================================================================

You do NOT need Git, Node.js, Visual Studio, or any source code.
This folder will NOT modify or overwrite your Steam Zero Hour files.

------------------------------------------------------------------------
WHAT YOU NEED BEFORE PLAYING (one-time setup)
------------------------------------------------------------------------
1. Steam copy of Command & Conquer Generals - Zero Hour already installed
   (plus the same GenLauncher Contra X version if playing Contra X).

2. Microsoft Visual C++ x86 runtime DLLs are already bundled inside this
   folder, so no separate installer is normally required.

------------------------------------------------------------------------
HOW TO PLAY (3 steps)
------------------------------------------------------------------------
Step 1 — Unzip to its own folder (e.g. C:\ZeroHourCoop\)
  - Do NOT extract inside your Steam Zero Hour folder.
  - Do NOT run directly from inside the zip preview.

Step 2 — Open ZeroHourCoopLauncher.exe (1-Page Lobby Launcher)
  - Top toggle switches between:
      * ONLINE — connects to the public white-IP VDS server.
      * LOCAL  — discovers local LAN lobbies, connects via ZeroTier IP,
                 OR click "+ Host Local Lobby" to host your own local
                 lobby where YOU are the Admin!
  - Enter your nickname in the top bar ("Name:").
  - In ONLINE mode: enter the VDS white IP:8088 (if not already filled)
    and click "Connect".

Step 3 — Pick a Slot & Ready Up!
  - Click "Join Slot" on any open human slot in the lobby.
  - Pick your Faction / General and Team, then click "Ready Up".
  - When the Admin clicks "START MATCH", your Zero Hour window launches
    automatically (with Auto-launch checked) — or click "JOIN / LAUNCH GAME".
  - Disconnected mid-match? Click "REJOIN MATCH" to jump right back in!

------------------------------------------------------------------------
TROUBLESHOOTING
------------------------------------------------------------------------
* Game closes instantly (exit -1073741515 / 0xC0000135):
  Install the 32-bit Visual C++ x86 runtime:
  https://aka.ms/vs/17/release/vc_redist.x86.exe

* "Mod Missing" badge in the lobby:
  Install the exact same mod version (e.g. Contra 10.0.2 Beta 2 Patch 1)
  via GenLauncher, then click "Set Zero Hour..." in the top bar to rescan.

* Need help? Click "Logs" in the top bar to view client/server logs.

Source: GPL-3.0 fork of TheSuperHackers/GeneralsGameCode, commit $commit.
"@ | Set-Content (Join-Path $out 'README.txt')
$zip = "$out.zip"; if (Test-Path $zip) { Remove-Item $zip }
Compress-Archive -Path "$out\*" -DestinationPath $zip
"$zip $([math]::Round((Get-Item $zip).Length/1MB,1)) MB"
