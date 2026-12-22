# Compiles tools/CoopLauncher into build/launcher/ZeroHourCoopLauncher.exe (.NET Framework 4.8 WPF, zero external deps).
$ErrorActionPreference = 'Stop'
$srcDir  = $PSScriptRoot
$root    = Split-Path -Parent (Split-Path -Parent $srcDir)
$outDir  = Join-Path $root 'build\launcher'
$outExe  = Join-Path $outDir 'ZeroHourCoopLauncher.exe'
$icoPath = Join-Path $outDir 'launcher.ico'

New-Item -ItemType Directory -Force $outDir | Out-Null

# Generate a crisp custom tactical dark+gold star .ico (no external copyrighted assets)
Add-Type -AssemblyName System.Drawing
$bmp = New-Object System.Drawing.Bitmap 64, 64
$g = [System.Drawing.Graphics]::FromImage($bmp)
$g.SmoothingMode = [System.Drawing.Drawing2D.SmoothingMode]::AntiAlias
$g.Clear([System.Drawing.Color]::Transparent)
$bgBrush = New-Object System.Drawing.SolidBrush ([System.Drawing.Color]::FromArgb(255, 17, 21, 27))
$ringPen = New-Object System.Drawing.Pen ([System.Drawing.Color]::FromArgb(255, 234, 179, 8)), 4
$g.FillEllipse($bgBrush, 3, 3, 58, 58)
$g.DrawEllipse($ringPen, 5, 5, 54, 54)
# 5-point gold General's star
$pts = New-Object 'System.Drawing.PointF[]' 10
for ($i = 0; $i -lt 10; $i++) {
  $r = if ($i % 2 -eq 0) { 21.0 } else { 8.8 }
  $ang = (-90.0 + $i * 36.0) * [Math]::PI / 180.0
  $pts[$i] = New-Object System.Drawing.PointF ([float](32.0 + $r * [Math]::Cos($ang)), [float](33.0 + $r * [Math]::Sin($ang)))
}
$starBrush = New-Object System.Drawing.SolidBrush ([System.Drawing.Color]::FromArgb(255, 250, 204, 21))
$g.FillPolygon($starBrush, $pts)
$g.Dispose()
# Write PNG-compressed ICO (supported on Windows Vista/7/10/11)
$msPng = New-Object System.IO.MemoryStream
$bmp.Save($msPng, [System.Drawing.Imaging.ImageFormat]::Png)
$pngBytes = $msPng.ToArray()
$bmp.Dispose()
$fs = [System.IO.File]::Create($icoPath)
$bw = New-Object System.IO.BinaryWriter $fs
$bw.Write([uint16]0); $bw.Write([uint16]1); $bw.Write([uint16]1) # ICO header, 1 image
$bw.Write([byte]64); $bw.Write([byte]64); $bw.Write([byte]0); $bw.Write([byte]0)
$bw.Write([uint16]1); $bw.Write([uint16]32)
$bw.Write([uint32]$pngBytes.Length); $bw.Write([uint32]22)
$bw.Write($pngBytes)
$bw.Close(); $fs.Close()

# Prefer VS 2022 Roslyn csc.exe (supports modern C# syntax while targeting .NET Framework 4.8 WPF)
$roslyn = Get-ChildItem "C:\Program Files (x86)\Microsoft Visual Studio\2022", "C:\Program Files\Microsoft Visual Studio\2022" -Recurse -Filter "csc.exe" -ErrorAction SilentlyContinue |
  Where-Object { $_.FullName -like "*\Roslyn\csc.exe" } | Select-Object -First 1 -ExpandProperty FullName
$fwDir = "C:\Windows\Microsoft.NET\Framework64\v4.0.30319"
$csc = if ($roslyn) { $roslyn } else { Join-Path $fwDir "csc.exe" }
if (-not (Test-Path $csc)) { throw "No C# compiler found." }

$wpfDir = Join-Path $fwDir "WPF"
$refs = @(
  (Join-Path $fwDir "mscorlib.dll"),
  (Join-Path $fwDir "System.dll"),
  (Join-Path $fwDir "System.Core.dll"),
  (Join-Path $fwDir "System.Xaml.dll"),
  (Join-Path $fwDir "System.Web.Extensions.dll"),
  (Join-Path $fwDir "System.IO.Compression.dll"),
  (Join-Path $fwDir "System.IO.Compression.FileSystem.dll"),
  (Join-Path $wpfDir "WindowsBase.dll"),
  (Join-Path $wpfDir "PresentationCore.dll"),
  (Join-Path $wpfDir "PresentationFramework.dll")
)

# Launcher version: CI passes LAUNCHER_VERSION (v0.1.<run>); local builds use tools/CoopLauncher/VERSION.
$version = $env:LAUNCHER_VERSION
if (-not $version) { $version = "v" + (Get-Content (Join-Path $srcDir "VERSION") -Raw).Trim() }
if ($version -notmatch '^v[0-9][0-9A-Za-z.\-]*$') { throw "Bad launcher version: $version" }
$buildInfo = Join-Path $outDir "BuildInfo.g.cs"
Set-Content -Path $buildInfo -Encoding UTF8 -Value "namespace ZeroHourCoopLauncher { internal static class BuildInfo { public const string Version = `"$version`"; } }"

$csFiles = @(
  $buildInfo,
  (Join-Path $srcDir "Loc.cs"),
  (Join-Path $srcDir "Updater.cs"),
  (Join-Path $srcDir "Models.cs"),
  (Join-Path $srcDir "SystemHelper.cs"),
  (Join-Path $srcDir "VdsClient.cs"),
  (Join-Path $srcDir "LocalLobbyServer.cs"),
  (Join-Path $srcDir "LanDiscovery.cs"),
  (Join-Path $srcDir "MapPreview.cs"),
  (Join-Path $srcDir "Theme.cs"),
  (Join-Path $srcDir "Replays.cs"),
  (Join-Path $srcDir "MainWindow.cs"),
  (Join-Path $srcDir "Program.cs")
)

$argsList = @(
  "/nologo",
  "/target:winexe",
  "/optimize+",
  "/platform:anycpu",
  "/nostdlib+",
  "/out:$outExe",
  "/win32icon:$icoPath",
  "/win32manifest:$(Join-Path $srcDir 'app.manifest')"
)
foreach ($r in $refs) { $argsList += "/reference:$r" }
$argsList += $csFiles

Write-Host "Building ZeroHourCoopLauncher.exe with $csc ..."
& $csc @argsList
if ($LASTEXITCODE -ne 0) { throw "Compilation failed (exit $LASTEXITCODE)" }
$kb = [math]::Round((Get-Item $outExe).Length / 1KB, 1)
Write-Host "Built: $outExe ($kb KB)"
