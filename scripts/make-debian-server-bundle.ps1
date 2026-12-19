# Packages a ready-to-deploy Debian amd64 Docker Compose bundle for the headless Zero Hour dedicated server.
# Does NOT require installing the original Zero Hour game on the Debian VDS (extracts only logic-only data).
# Never modifies your Steam Zero Hour folder.
param(
  [string]$GameDir = '',
  [string]$IncludeMod = '',
  [switch]$UltraMinimal,
  [switch]$SkipArchive
)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$rel  = Join-Path $root 'build\win32-netcode\GeneralsMD\Release'

if (-not $GameDir) {
  $matchJson = Join-Path $root 'match.json'
  if (Test-Path $matchJson) {
    $cfg = Get-Content $matchJson -Raw | ConvertFrom-Json
    if ($cfg.gameDir -and (Test-Path (Join-Path $cfg.gameDir 'INIZH.big'))) {
      $GameDir = $cfg.gameDir
    }
  }
}
if (-not $GameDir) {
  $candidates = @(
    'C:\Program Files (x86)\Steam\steamapps\common\Command & Conquer Generals - Zero Hour',
    'D:\SteamLibrary\steamapps\common\Command & Conquer Generals - Zero Hour'
  )
  foreach ($c in $candidates) {
    if (Test-Path (Join-Path $c 'INIZH.big')) { $GameDir = $c; break }
  }
}
if (-not $GameDir -or -not (Test-Path (Join-Path $GameDir 'INIZH.big'))) {
  throw "Steam Zero Hour (INIZH.big) not found. Pass -GameDir '<path>'."
}
if (-not (Test-Path (Join-Path $rel 'generalszh.exe'))) {
  throw "generalszh.exe not found at $rel. Build z_generals (Release) first."
}

function Extract-BigSmallTextFiles {
  param([string]$BigPath, [string]$OutRoot)
  if (-not (Test-Path -LiteralPath $BigPath)) { return }
  $fs = [System.IO.File]::OpenRead($BigPath)
  try {
    $br = New-Object System.IO.BinaryReader($fs)
    $magic = [System.Text.Encoding]::ASCII.GetString($br.ReadBytes(4))
    if ($magic -ne 'BIGF' -and $magic -ne 'BIG4') { return }
    $readU32BE = {
      $b = $br.ReadBytes(4)
      [Array]::Reverse($b)
      return [BitConverter]::ToUInt32($b, 0)
    }
    $null = & $readU32BE
    $count = & $readU32BE
    $null = & $readU32BE
    for ($i = 0; $i -lt $count; $i++) {
      $off = & $readU32BE
      $sz  = & $readU32BE
      $bytes = New-Object System.Collections.Generic.List[byte]
      while ($true) {
        $c = $br.ReadByte()
        if ($c -eq 0) { break }
        $bytes.Add($c)
      }
      $name = [System.Text.Encoding]::ASCII.GetString($bytes.ToArray())
      $low = $name.ToLowerInvariant()
      if ($low.EndsWith('.csf') -or $low.EndsWith('.ini') -or $low.EndsWith('.str')) {
        $saved = $fs.Position
        $fs.Seek([long]$off, [System.IO.SeekOrigin]::Begin) | Out-Null
        $data = $br.ReadBytes([int]$sz)
        $fs.Seek($saved, [System.IO.SeekOrigin]::Begin) | Out-Null
        $dst = Join-Path $OutRoot ($name -replace '/', '\')
        New-Item -ItemType Directory -Force (Split-Path -Parent $dst) | Out-Null
        [System.IO.File]::WriteAllBytes($dst, $data)
      }
    }
  } finally {
    $fs.Dispose()
  }
}

$commit = (git -c safe.directory=* -C $root rev-parse --short HEAD).Trim()
$suffix = if ($IncludeMod) { "-with-mod" } elseif ($UltraMinimal) { "-minimal" } else { "" }
$bundleName = "ZeroHour-Debian-Server-$commit$suffix"
$out = Join-Path $root "build\ship\$bundleName"
if (Test-Path $out) { Remove-Item $out -Recurse -Force }

$binDir  = Join-Path $out 'bundle\bin'
$dataDir = Join-Path $out 'bundle\data'
$modsDir = Join-Path $out 'bundle\mods'
$logsDir = Join-Path $out 'logs'
New-Item -ItemType Directory -Force $binDir, $dataDir, (Join-Path $dataDir 'Data\Scripts'), $modsDir, $logsDir | Out-Null

# 1. Copy Docker Compose + Manager files
$dockerSrc = Join-Path $root 'docker\dedicated-server'
foreach ($f in 'Dockerfile','docker-compose.yml','.env.example','manager.js','README.md') {
  Copy-Item (Join-Path $dockerSrc $f) $out
}

# 2. Copy headless engine + GNS DLLs + 32-bit VC++ runtime DLLs (so Debian Wine needs zero winetricks)
foreach ($f in 'generalszh.exe','GameNetworkingSockets.dll','libcrypto-3.dll','libprotobuf.dll','abseil_dll.dll','z.dll') {
  Copy-Item (Join-Path $rel $f) $binDir
}
$sysWow = 'C:\Windows\SysWOW64'
foreach ($vc in 'msvcp140.dll','msvcp140_1.dll','msvcp140_2.dll','msvcp140_atomic_wait.dll','msvcp140_codecvt_ids.dll','vcruntime140.dll','vcruntime140_threads.dll','concrt140.dll') {
  $src = Join-Path $sysWow $vc
  if (Test-Path $src) { Copy-Item $src $binDir }
}

# 3. Copy logic-only Zero Hour data (skips >750 MB of textures, speech, audio, music, movies, Steam)
$bigList = @('INIZH.big','MapsZH.big','TerrainZH.big','PatchZH.big','PatchINI.big','PatchData.big')
if (-not $UltraMinimal) {
  # Including W3DZH keeps server-side weapon muzzle bone positions 100% authentic (181 MB; pass -UltraMinimal to omit for 67 MB bundle)
  $bigList += @('W3DZH.big','W3DEnglishZH.big')
}
foreach ($b in $bigList) {
  $src = Join-Path $GameDir $b
  if (Test-Path $src) { Copy-Item $src $dataDir }
}
Get-ChildItem (Join-Path $GameDir 'Data\Scripts') -File -ErrorAction SilentlyContinue | ForEach-Object {
  Copy-Item $_.FullName (Join-Path $dataDir 'Data\Scripts')
}
Extract-BigSmallTextFiles -BigPath (Join-Path $GameDir 'EnglishZH.big') -OutRoot $dataDir

# 4. Optional mod bundle (e.g. Contra X .gib folder)
if ($IncludeMod) {
  $modSrc = if ([System.IO.Path]::IsPathRooted($IncludeMod)) { $IncludeMod } else { Join-Path $GameDir $IncludeMod }
  if (-not (Test-Path -LiteralPath $modSrc)) {
    throw "Mod path not found: $modSrc"
  }
  $parentName = Split-Path -Leaf (Split-Path -Parent $modSrc)
  $leafName = Split-Path -Leaf $modSrc
  $modLabel = if ($parentName -and $parentName -ne 'GLM') { "$parentName $leafName" } else { $leafName }
  $modDst = Join-Path $modsDir $modLabel
  New-Item -ItemType Directory -Force $modDst | Out-Null
  Get-ChildItem -LiteralPath $modSrc -File | Where-Object { $_.Extension -in @('.big','.gib') } | ForEach-Object {
    Copy-Item -LiteralPath $_.FullName -Destination $modDst
  }
  Write-Host "Included mod '$modLabel' from $modSrc"
}

$totalMB = [math]::Round(((Get-ChildItem $out -Recurse -File | Measure-Object Length -Sum).Sum / 1MB), 1)
Write-Host "Staged Debian server folder: $out ($totalMB MB)"

if (-not $SkipArchive) {
  $tgz = Join-Path $root "build\ship\$bundleName.tar.gz"
  if (Test-Path $tgz) { Remove-Item $tgz -Force }
  Push-Location (Join-Path $root 'build\ship')
  try {
    & tar -czf "$bundleName.tar.gz" $bundleName
    if ($LASTEXITCODE -ne 0) { throw "tar -czf failed (exit $LASTEXITCODE)" }
  } finally {
    Pop-Location
  }
  $tgzMB = [math]::Round((Get-Item $tgz).Length / 1MB, 1)
  Write-Host "Packaged Debian server archive: $tgz ($tgzMB MB)"
}
