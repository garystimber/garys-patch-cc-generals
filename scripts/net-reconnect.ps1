# S6-01 reconnect regression: client A plays then quits mid-match; client B rejoins the running match into the idle slot.
param(
  [string]$Exe = "$PSScriptRoot\..\build\win32-netcode\GeneralsMD\Release\generalszh.exe",
  [string]$GameDir = 'C:\Program Files (x86)\Steam\steamapps\common\Command & Conquer Generals - Zero Hour',
  [int]$Port = 18160,
  [string]$WorkDir = "$PSScriptRoot\..\build\reconnect"
)
$ErrorActionPreference = 'Stop'
New-Item -ItemType Directory -Force $WorkDir | Out-Null
function S($a,$name){ $psi=New-Object System.Diagnostics.ProcessStartInfo; $psi.FileName=$Exe; $psi.WorkingDirectory=$GameDir; $psi.Arguments=$a; $psi.UseShellExecute=$false; $psi.RedirectStandardOutput=$true; $psi.RedirectStandardError=$true; $p=[System.Diagnostics.Process]::Start($psi); [pscustomobject]@{P=$p;L=(Join-Path $WorkDir "$name.log");T=$p.StandardOutput.ReadToEndAsync()} }
$s = S "-dedicated -map ""Tournament Desert"" -players human:china@1,ai_hard:usa@2 -seed 42 -ticks 1800 -port $Port -startTimeout 25" 'server'
Start-Sleep 3
$a = S "-connect 127.0.0.1:$Port -name First -slot 0 -headless -autoQuitFrames 300" 'clientA'
$null=$a.P.WaitForExit(60000); $a.T.Result | Set-Content $a.L
Start-Sleep 4
$b = S "-connect 127.0.0.1:$Port -name Again -slot 0 -headless -autoQuitFrames 1500" 'clientB'
$null=$s.P.WaitForExit(120000)
foreach($x in $s,$b){ if(-not $x.P.HasExited){$x.P.Kill()}; $x.T.Result | Set-Content $x.L }
$srv = Get-Content $s.L; $cb = Get-Content $b.L
$fail=@()
if (-not ($srv -match 'Reconnect: slot=0')) { $fail += 'server did not accept reconnect' }
if (-not ($cb -match 'First FULL snapshot applied')) { $fail += 'client B got no full snapshot' }
$sum = $cb | Select-String 'hashMismatches=(\d+)' | Select -Last 1
if (-not $sum -or $sum.Matches[0].Groups[1].Value -ne '0') { $fail += 'client B hash mismatches' }
if ($fail.Count) { '[reconnect] FAIL: ' + ($fail -join '; '); exit 1 } else { '[reconnect] PASS ' + $sum.Line.Trim(); exit 0 }
