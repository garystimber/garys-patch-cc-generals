# Stages a GenLauncher mod (e.g. Contra X .gib files) or custom .big folder into a reversed-priority
# -mod directory using zero-copy NTFS hardlinks (fallback to copy only if cross-volume).
# Never modifies the Steam Zero Hour install folder.
param(
  [Parameter(Mandatory = $true)][string]$GameDir,
  [string]$Mod = '',
  [string[]]$Addons = @()
)
$ErrorActionPreference = 'Stop'

if (-not $Mod -or -not $Mod.Trim()) {
  return ''
}

$modSpec = $Mod.Trim()
if ([System.IO.Path]::IsPathRooted($modSpec)) {
  $modPath = $modSpec
} else {
  $modPath = Join-Path $GameDir $modSpec
}
if (-not (Test-Path -LiteralPath $modPath)) {
  throw "Mod path not found: $modPath (make sure this mod is installed in GenLauncher / Zero Hour)."
}

# Single .big file -> pass directly to -mod (no staging needed)
if ((Test-Path -LiteralPath $modPath -PathType Leaf) -and $modPath -like '*.big' -and (-not $Addons -or $Addons.Count -eq 0)) {
  return $modPath
}

# Collect archive files in GenLauncher native load order (lowest -> highest priority).
# Note: BIGFileSystem::loadMods() loads -mod directories with overwrite=TRUE in ascending filename order,
# so the LAST file alphabetically wins. Sorting each tier descending makes "!!" override "!" just like retail/GenLauncher.
$ordered = New-Object System.Collections.Generic.List[string]

function Add-ArchiveTier {
  param([string]$TierPath)
  if (-not $TierPath -or -not (Test-Path -LiteralPath $TierPath)) { return }
  if (Test-Path -LiteralPath $TierPath -PathType Leaf) {
    if ($TierPath -match '\.(big|gib)$') { $ordered.Add($TierPath) }
    return
  }
  $items = Get-ChildItem -LiteralPath $TierPath -File -ErrorAction SilentlyContinue |
    Where-Object { $_.Extension -in @('.big', '.gib') } |
    Sort-Object Name -Descending
  foreach ($it in $items) { $ordered.Add($it.FullName) }
}

Add-ArchiveTier -TierPath $modPath
if ($Addons) {
  foreach ($a in $Addons) {
    if (-not $a -or -not $a.Trim()) { continue }
    $aPath = if ([System.IO.Path]::IsPathRooted($a.Trim())) { $a.Trim() } else { Join-Path $GameDir $a.Trim() }
    if (-not (Test-Path -LiteralPath $aPath)) {
      throw "Mod addon/patch not found: $aPath"
    }
    Add-ArchiveTier -TierPath $aPath
  }
}

if ($ordered.Count -eq 0) {
  throw "No .big or .gib archive files found in mod path: $modPath"
}

# Deterministic signature includes source paths + lengths + timestamps so updated mods automatically get a fresh dir
$manifestLines = New-Object System.Collections.Generic.List[string]
$idx = 1
foreach ($src in $ordered) {
  $fi = Get-Item -LiteralPath $src
  $dstName = "{0:D3}_{1}.big" -f $idx, [System.IO.Path]::GetFileNameWithoutExtension($src)
  $manifestLines.Add("$dstName|$($fi.FullName.ToLowerInvariant())|$($fi.Length)|$($fi.LastWriteTimeUtc.Ticks)")
  $idx++
}
$manifestText = ($manifestLines -join "`n")
$sha = [System.Security.Cryptography.SHA256]::Create()
$hashBytes = $sha.ComputeHash([System.Text.Encoding]::UTF8.GetBytes($manifestText))
$sig = ([BitConverter]::ToString($hashBytes) -replace '-', '').Substring(0, 12).ToLowerInvariant()

$gameRoot = [System.IO.Path]::GetPathRoot($GameDir)
$localRoot = [System.IO.Path]::GetPathRoot($env:LOCALAPPDATA)
$stageBase = if ($gameRoot -and $localRoot -and ($gameRoot.Equals($localRoot, [StringComparison]::OrdinalIgnoreCase))) {
  Join-Path $env:LOCALAPPDATA 'ZeroHourCoop\ModStage'
} else {
  Join-Path $GameDir '.ZeroHourCoopStage'
}

$stageDir = Join-Path $stageBase $sig
try {
  New-Item -ItemType Directory -Force -Path $stageDir | Out-Null
} catch {
  $stageDir = Join-Path (Join-Path $env:LOCALAPPDATA 'ZeroHourCoop\ModStage') $sig
  New-Item -ItemType Directory -Force -Path $stageDir | Out-Null
}

# Reuse immediately if already staged with identical manifest (safe for concurrent server + client + spectator!)
$manifestFile = Join-Path $stageDir '_manifest.txt'
$allPresent = $false
if (Test-Path -LiteralPath $manifestFile) {
  $existing = (Get-Content -LiteralPath $manifestFile -Raw -ErrorAction SilentlyContinue)
  if ($existing -and ($existing.Trim() -eq $manifestText.Trim())) {
    $allPresent = $true
    foreach ($line in $manifestLines) {
      $dstName = ($line -split '\|')[0]
      if (-not (Test-Path -LiteralPath (Join-Path $stageDir $dstName))) { $allPresent = $false; break }
    }
  }
}
if ($allPresent) {
  return $stageDir
}

# Otherwise populate cleanly (use a unique suffix if any file in $stageDir is locked by another running process)
try {
  Get-ChildItem -LiteralPath $stageDir -File -ErrorAction Stop | Remove-Item -Force -ErrorAction Stop
} catch {
  $stageDir = "${stageDir}_$PID"
  New-Item -ItemType Directory -Force -Path $stageDir | Out-Null
  $manifestFile = Join-Path $stageDir '_manifest.txt'
}

$idx = 1
foreach ($src in $ordered) {
  $baseName = [System.IO.Path]::GetFileNameWithoutExtension($src)
  $dst = Join-Path $stageDir ("{0:D3}_{1}.big" -f $idx, $baseName)
  $linked = $false
  try {
    New-Item -ItemType HardLink -Path $dst -Target $src | Out-Null
    $linked = $true
  } catch {
    $linked = $false
  }
  if (-not $linked) {
    Copy-Item -LiteralPath $src -Destination $dst -Force
  }
  $idx++
}
Set-Content -LiteralPath $manifestFile -Value $manifestText -Encoding UTF8

return $stageDir
