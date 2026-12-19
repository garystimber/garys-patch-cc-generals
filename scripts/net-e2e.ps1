# S2-06 end-to-end test: dedicated server + 2 netclients (one honest, one forger).
# Usage: powershell -ExecutionPolicy Bypass -File scripts/net-e2e.ps1 [-Exe ...] [-GameDir ...] [-Port 18089]
param(
  [string]$Exe = "$PSScriptRoot\..\build\win32-netcode\GeneralsMD\Release\generalszh.exe",
  [string]$GameDir = "C:\Program Files (x86)\Steam\steamapps\common\Command & Conquer Generals - Zero Hour",
  [int]$Port = 18089,
  [int]$Ticks = 900,
  [string]$WorkDir = "$PSScriptRoot\..\build\net-e2e"
)
$ErrorActionPreference = 'Stop'
New-Item -ItemType Directory -Force $WorkDir | Out-Null
$honest = Join-Path $WorkDir 'honest.txt'; $forger = Join-Path $WorkDir 'forger.txt'
@(
  'wait 60',
  'select $dozer',
  'move 1500 1500',
  'wait 900'
) | Set-Content $honest
@(
  'wait 90',
  'raw MSG_CREATE_SELECTED_GROUP bool:1 obj:144',
  'select $dozer',
  'raw MSG_DO_MOVETO loc:nan,100,0',
  'raw MSG_DO_MOVETO loc:999999,999999,0',
  'raw MSG_LOGIC_CRC int:1',
  'raw MSG_DEBUG_KILL_OBJECT obj:144',
  'repeat 200 raw MSG_DO_STOP',
  'wait 900'
) | Set-Content $forger

function Start-Exe($name, $argList) {
  $psi = New-Object System.Diagnostics.ProcessStartInfo
  $psi.FileName = $Exe; $psi.WorkingDirectory = $GameDir; $psi.Arguments = $argList
  $psi.UseShellExecute = $false; $psi.RedirectStandardOutput = $true; $psi.RedirectStandardError = $true
  $p = [System.Diagnostics.Process]::Start($psi)
  $out = Join-Path $WorkDir "$name.log"
  $job = [pscustomobject]@{ P=$p; Out=$out; T=$p.StandardOutput.ReadToEndAsync(); E=$p.StandardError.ReadToEndAsync() }
  return $job
}

$srv = Start-Exe 'server' ("-dedicated -map ""Tournament Desert"" -players human:china,human:usa -seed 1 -ticks $Ticks -port $Port -startTimeout 20")
Start-Sleep -Seconds 3
$c1 = Start-Exe 'honest' ("-netclient 127.0.0.1:$Port -name Honest -slot 0 -script ""$honest""")
$c2 = Start-Exe 'forger' ("-netclient 127.0.0.1:$Port -name Forger -slot 1 -script ""$forger""")
Start-Sleep -Seconds 12
if (-not $c2.P.HasExited) { $c2.P.Kill() }   # hard-kill forger mid-match
$null = $srv.P.WaitForExit(($Ticks / 30 + 60) * 1000)
foreach ($j in $srv,$c1,$c2) { if (-not $j.P.HasExited) { $j.P.Kill() }; ($j.T.Result + $j.E.Result) | Set-Content $j.Out }

$log = Get-Content $srv.Out
$fail = @()
function Need($pattern, $what) { if (-not ($log -match $pattern)) { $script:fail += $what } }
Need 'ACCEPT player=\d+ msgType=\d+' 'honest commands accepted'
Need 'Unauthorized'            'forged selection of enemy unit rejected'
Need 'non-finite'              'NaN location rejected'
Need 'outside map extent'      'out-of-map location rejected'
Need 'not whitelisted'         'MSG_LOGIC_CRC rejected'
Need 'InvalidMsgType'          'debug message type rejected'
Need 'RateLimited'             'rate limit enforced'
Need 'Client disconnected'     'forger disconnect detected'
Need "Completed: frame=$Ticks" 'match ran to completion'
# dozer must get closer to (1500,1500)
# The server-side unit-pos debug log was removed in S3-02; read the honest client's replicated snapshot state instead
# (dozer = id 144 on Tournament Desert seed 1, the only moving own object).
$pos = Get-Content (Join-Path $WorkDir 'honest.log') | Select-String 'id=144 pos=\(([-\d.]+),([-\d.]+)' | % { [pscustomobject]@{x=[double]$_.Matches[0].Groups[1].Value; y=[double]$_.Matches[0].Groups[2].Value} }
if ($pos.Count -ge 2) {
  $d0 = [math]::Sqrt([math]::Pow(1500-$pos[0].x,2)+[math]::Pow(1500-$pos[0].y,2)); $d1 = [math]::Sqrt([math]::Pow(1500-$pos[-1].x,2)+[math]::Pow(1500-$pos[-1].y,2))
  "[e2e] dozer distance to target: start=$([int]$d0) end=$([int]$d1)"
  if ($d1 -ge $d0 - 100) { $fail += 'dozer moved toward target' }
} else { $fail += 'dozer position samples present' }
$log | Select-String 'REJECT|summary|Completed' | Select -Last 12 | % { $_.Line }
if ($fail.Count) { "[e2e] FAIL: " + ($fail -join '; '); exit 1 } else { '[e2e] PASS'; exit 0 }
