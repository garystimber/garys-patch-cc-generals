# S3-04 snapshot test: human:china (netclient) vs ai_hard:usa, clean and lossy runs in parallel.
param(
  [string]$Exe = "$PSScriptRoot\..\build\win32-netcode\GeneralsMD\Release\generalszh.exe",
  [string]$GameDir = 'C:\Program Files (x86)\Steam\steamapps\common\Command & Conquer Generals - Zero Hour',
  [int]$Ticks = 9000,
  [string]$Map = 'Tournament Desert',
  [string]$WorkDir = "$PSScriptRoot\..\build\snapshot-test"
)
$ErrorActionPreference = 'Stop'
New-Item -ItemType Directory -Force $WorkDir | Out-Null
function Start-Exe($name, $argList) {
  $psi = New-Object System.Diagnostics.ProcessStartInfo
  $psi.FileName = $Exe; $psi.WorkingDirectory = $GameDir; $psi.Arguments = $argList
  $psi.UseShellExecute = $false; $psi.RedirectStandardOutput = $true; $psi.RedirectStandardError = $true
  $p = [System.Diagnostics.Process]::Start($psi)
  [pscustomobject]@{ Name=$name; P=$p; Out=(Join-Path $WorkDir "$name.log"); T=$p.StandardOutput.ReadToEndAsync(); E=$p.StandardError.ReadToEndAsync() }
}
$runs = @(@{n='clean'; port=18101; extra=''}, @{n='lossy'; port=18102; extra='-netloss 5 -netlag 100'})
$procs = @()
foreach ($r in $runs) {
  $procs += Start-Exe "$($r.n)-server" ("-dedicated -map ""$Map"" -players human:china,ai_hard:usa -seed 7 -ticks $Ticks -port $($r.port) -startTimeout 30")
}
Start-Sleep -Seconds 3
foreach ($r in $runs) { $procs += Start-Exe "$($r.n)-client" ("-netclient 127.0.0.1:$($r.port) -name Tester -slot 0 $($r.extra)") }
$deadline = (Get-Date).AddSeconds($Ticks / 30 + 90)
foreach ($x in $procs) { $left = [int](($deadline - (Get-Date)).TotalMilliseconds); if ($left -gt 0) { $null = $x.P.WaitForExit($left) } }
foreach ($x in $procs) { if (-not $x.P.HasExited) { $x.P.Kill() }; ($x.T.Result + $x.E.Result) | Set-Content $x.Out }
$fail = @()
foreach ($r in $runs) {
  $s = Get-Content (Join-Path $WorkDir "$($r.n)-server.log"); $c = Get-Content (Join-Path $WorkDir "$($r.n)-client.log")
  $bw = $s | Select-String 'SnapStats .* bw=([\d.]+) KB/s' | % { [double]$_.Matches[0].Groups[1].Value }
  $sz = $s | Select-String 'SnapStats .* max=(\d+) B' | % { [int]$_.Matches[0].Groups[1].Value }
  $sum = $c | Select-String 'hashMismatches=(\d+)' | Select -Last 1
  $objs = $s | Select-String 'DrawableDiag frame=\d+ objects=(\d+)' | % { [int]$_.Matches[0].Groups[1].Value }
  $avg = if ($bw) { ($bw | Measure -Average).Average } else { -1 }
  "[$($r.n)] objects(max)=$(($objs | Measure -Maximum).Maximum) bw avg=$([math]::Round($avg,2)) KB/s max=$(($bw | Measure -Maximum).Maximum) KB/s snapshot max=$(($sz | Measure -Maximum).Maximum) B"
  "[$($r.n)] client: " + $(if ($sum) { $sum.Line.Trim() } else { '(no summary)' })
  $s | Select-String 'Frame (3000|6000|9000):' | % { "[$($r.n)] " + $_.Line.Trim() }
  if (-not ($s -match "Completed: frame=$Ticks")) { $fail += "$($r.n): server did not complete" }
  if (-not $sum) { $fail += "$($r.n): no client summary" }
  if ($r.n -eq 'clean' -and $sum -and $sum.Matches[0].Groups[1].Value -ne '0') { $fail += 'clean: hash mismatches' }
  if ($avg -gt 60) { $fail += "$($r.n): avg bandwidth > 60 KB/s" }
}
if ($fail.Count) { '[snapshot-test] FAIL: ' + ($fail -join '; '); exit 1 } else { '[snapshot-test] PASS'; exit 0 }