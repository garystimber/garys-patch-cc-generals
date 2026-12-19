# Join a friend's Zero Hour co-op server (no Node.js needed). Settings: join.json next to this script's folder.
param([switch]$Headless, [int]$AutoQuitFrames = 0, [string]$Config = '')
$ErrorActionPreference = 'Stop'
$here = Split-Path -Parent $PSScriptRoot
if (-not (Test-Path (Join-Path $here 'join.json'))) { $here = $PSScriptRoot }
if (-not $Config) { $Config = Join-Path $here 'join.json' }
if (-not (Test-Path $Config)) { throw "join.json not found at $Config. Extract the full zip first before running Join Game.cmd." }
$cfg = Get-Content $Config -Raw | ConvertFrom-Json
$exe = Join-Path $here 'generalszh.exe'
if (-not (Test-Path $exe)) { $exe = Join-Path $here 'build\win32-netcode\GeneralsMD\Release\generalszh.exe' }
if (-not (Test-Path $exe)) { throw "generalszh.exe not found next to Join Game.cmd. Extract the entire zip folder first." }

function Find-ZeroHourDir {
  param([string]$Configured)
  $candidates = New-Object System.Collections.Generic.List[string]
  if ($Configured) { $candidates.Add($Configured) }

  # 1. Classic EA / Steam registry key
  foreach ($regKey in @(
    'HKLM:\SOFTWARE\WOW6432Node\Electronic Arts\EA Games\Command and Conquer Generals Zero Hour',
    'HKLM:\SOFTWARE\Electronic Arts\EA Games\Command and Conquer Generals Zero Hour'
  )) {
    $regVal = (Get-ItemProperty $regKey -ErrorAction SilentlyContinue).InstallPath
    if ($regVal) { $candidates.Add($regVal.TrimEnd('\')) }
  }

  # 2. Steam library folders (from Steam registry + libraryfolders.vdf + common drives)
  $steamRoots = New-Object System.Collections.Generic.List[string]
  foreach ($sKey in @('HKCU:\Software\Valve\Steam', 'HKLM:\SOFTWARE\WOW6432Node\Valve\Steam')) {
    $sp = (Get-ItemProperty $sKey -ErrorAction SilentlyContinue).SteamPath
    if (-not $sp) { $sp = (Get-ItemProperty $sKey -ErrorAction SilentlyContinue).InstallPath }
    if ($sp) { $steamRoots.Add(($sp -replace '/', '\').TrimEnd('\')) }
  }
  foreach ($fallback in @('C:\Program Files (x86)\Steam', 'C:\Program Files\Steam', 'C:\Steam', 'D:\Steam', 'D:\SteamLibrary', 'E:\SteamLibrary')) {
    $steamRoots.Add($fallback)
  }
  $libs = New-Object System.Collections.Generic.HashSet[string]([StringComparer]::OrdinalIgnoreCase)
  foreach ($sr in $steamRoots) {
    if (-not $sr -or -not (Test-Path $sr)) { continue }
    [void]$libs.Add($sr)
    $vdf = Join-Path $sr 'steamapps\libraryfolders.vdf'
    if (Test-Path $vdf) {
      foreach ($m in [regex]::Matches((Get-Content $vdf -Raw), '"path"\s+"([^"]+)"')) {
        $p = ($m.Groups[1].Value -replace '\\\\', '\').TrimEnd('\')
        if ($p) { [void]$libs.Add($p) }
      }
    }
  }
  $zhNames = @(
    'Command & Conquer Generals - Zero Hour',
    'Command and Conquer Generals Zero Hour',
    'Command and Conquer Generals - Zero Hour'
  )
  foreach ($lib in $libs) {
    foreach ($zn in $zhNames) {
      $candidates.Add((Join-Path $lib "steamapps\common\$zn"))
    }
  }

  foreach ($c in $candidates) {
    if ($c -and (Test-Path (Join-Path $c 'INIZH.big'))) { return $c }
  }
  return $null
}

$gameDir = Find-ZeroHourDir -Configured $cfg.gameDir
if (-not $gameDir) {
  throw 'Zero Hour install (INIZH.big) not found automatically. Open join.json in Notepad and set "gameDir" to your Steam Zero Hour folder (use double backslashes \\).'
}
if (-not $cfg.server) { throw 'Missing "server" address in join.json (example: "10.147.17.5:8088").' }
$name   = if ($cfg.name) { "$($cfg.name)".Trim() } else { 'Friend' }
if (-not $name) { $name = 'Friend' }
$nameArg = '"' + ($name -replace '"', '') + '"'
$width  = if ($cfg.width) { [int]$cfg.width } else { 1280 }
$height = if ($cfg.height) { [int]$cfg.height } else { 720 }

$modArg = @()
$modSpec = if ($cfg.PSObject.Properties['mod'] -and $cfg.mod) { "$($cfg.mod)".Trim() } else { '' }
$modAddons = if ($cfg.PSObject.Properties['modAddons'] -and $cfg.modAddons) { @($cfg.modAddons) } else { @() }
if ($modSpec) {
  $stager = Join-Path $PSScriptRoot 'mod-stage.ps1'
  if (-not (Test-Path $stager)) { throw "Missing mod-stage.ps1 next to join-match.ps1." }
  $stagedMod = & $stager -GameDir $gameDir -Mod $modSpec -Addons $modAddons
  if ($stagedMod) {
    $modArg = @('-mod', ('"' + $stagedMod + '"'))
    Write-Host "Mod active: $modSpec"
  }
}

$logDir = Join-Path $here ("logs\" + (Get-Date -Format 'yyyyMMdd-HHmmss'))
New-Item -ItemType Directory -Force $logDir | Out-Null
Write-Host "Zero Hour folder: $gameDir"
Write-Host "Joining $($cfg.server) as $name (slot $($cfg.slot)). Logs: $logDir"
$args2 = @('-connect',$cfg.server,'-name',$nameArg,'-slot',"$($cfg.slot)")
if ($modArg.Count -gt 0) { $args2 += $modArg }
if ($Headless) { $args2 += @('-headless','-autoQuitFrames',"$AutoQuitFrames") } else { $args2 += @('-win','-xres',"$width",'-yres',"$height") }
$p = Start-Process -FilePath $exe -ArgumentList $args2 -WorkingDirectory $gameDir -RedirectStandardOutput (Join-Path $logDir 'client.log') -RedirectStandardError (Join-Path $logDir 'client.err.log') -PassThru
$null = $p.Handle
$p.WaitForExit()
$rc = $p.ExitCode
Write-Host "Game closed (exit $rc)."
if ($rc -eq -1073741515 -or $rc -eq 3221225781) {
  Write-Host 'ERROR: Missing 32-bit Visual C++ runtime (DLL not found). Install: https://aka.ms/vs/17/release/vc_redist.x86.exe'
}
$clientLog = Join-Path $logDir 'client.log'
if (Test-Path $clientLog) {
  Select-String -Path $clientLog -Pattern 'rejected|Disconnected|mismatch|Summary' | Select-Object -Last 4 | ForEach-Object { Write-Host $_.Line }
}
exit $rc
