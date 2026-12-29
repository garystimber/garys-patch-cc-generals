# Unit inventory: compares every buildable unit and building with the original game - command set, buttons, upgrades,
# weapons, reload, passengers, disabled states, purchases (turrets, drones, mines...), and all animations.
#
# Three windows run the same orders: our server and client, and the original single-player path (a replay window that takes
# over player 2). Needs the QA build (preset win32-netcode-qa) and the perl of Git for Windows. Takes about 6 minutes.
#
#   .\scripts\inventory\unit-inventory.ps1 -Mod "$env:LOCALAPPDATA\ZeroHourCoop\ModStage\<stage>"
#   .\scripts\inventory\unit-inventory.ps1 -Steps buy,cases -Mod ...       # only purchases
#
# Steps: look (state of everything), buy (every purchase of every unit), cases (real clicks), animations, buildings, attacks.
# Results: build\inventory\*.tsv, <step>.txt (differences) and report.md (one line per unit).
param(
    [string]$Mod = "",
    [string[]]$Steps = @('look', 'buy', 'cases', 'animations', 'buildings', 'attacks'),
    [string]$Exe = "$PSScriptRoot\..\..\build\win32-netcode-qa\GeneralsMD\Release\generalszh.exe",
    [string]$GameDir = "C:\Program Files (x86)\Steam\steamapps\common\Command & Conquer Generals - Zero Hour",
    [string]$Perl = "$env:ProgramFiles\Git\usr\bin\perl.exe",
    [string]$Players = "human:usa_superweapon@1,human:china@2",
    [string]$Out = "$PSScriptRoot\..\..\build\inventory",
    [switch]$KeepOpen,      # leave the windows open for more runs
    [switch]$Attach         # use windows left open by -KeepOpen
)
$ErrorActionPreference = 'Stop'
$Steps = @($Steps | ForEach-Object { $_ -split ',' } | Where-Object { $Mod -or $_ -ne 'cases' }) # the staged scene uses Contra units
$Exe = (Resolve-Path $Exe).Path
New-Item -ItemType Directory -Force $Out | Out-Null; $Out = (Resolve-Path $Out).Path
$srv = 19210; $cli = 19211; $org = 19341; $port = 8210
Import-Module "$PSScriptRoot\..\lib\Workshop.psm1" -Force
$modArg = if ($Mod) { " -mod `"$Mod`"" } else { "" }
$map = 'maps\tournament desert\tournament desert.map'
$docs = Join-Path ([Environment]::GetFolderPath('MyDocuments')) 'Command and Conquer Generals Zero Hour Data'
$started = @()

function Start-Game([string]$arguments, [string]$log) {
    $p = Start-Process $Exe -ArgumentList $arguments -WorkingDirectory $GameDir -PassThru -RedirectStandardOutput "$Out\$log.log" -RedirectStandardError "$Out\$log.err"
    $script:started += $p; $p
}
function Wait-Game([int]$api) {
    for ($i = 0; $i -lt 90; $i++) { try { if ((Invoke-WsRaw $api 'ws.heights' @{ nx = 1; ny = 1 }).extent[2] -gt 0) { return } } catch {}; Start-Sleep -Milliseconds 700 }
    throw "no match on test port $api, see $Out"
}
# Runs one script against our pair and against the original at the same time.
function Invoke-Both([string]$script, [string]$name, [string]$more) {
    $jobs = foreach ($side in @("-srv $srv -cli $cli -out o_$name", "-srv $org -cli $org -out s_$name")) {
        $log = "$Out\" + ($side -replace '.*-out ', '') + '.log'
        Start-Process powershell -ArgumentList "-NoProfile -ExecutionPolicy Bypass -File `"$PSScriptRoot\$script.ps1`" -dir `"$Out`" $side $more" -PassThru -WindowStyle Hidden -RedirectStandardOutput $log -RedirectStandardError "$log.err"
    }
    $jobs | Wait-Process
    foreach ($e in Get-ChildItem "$Out\?_$name.log.err") { if ($e.Length -gt 0) { throw "$($e.Name): $((Get-Content $e.FullName -TotalCount 3) -join ' ')" } }
}

try {
    if (-not $Attach) {
        $tag = if ($Mod) { 'mod' } else { 'vanilla' }
        $kept = "$Out\qa-inventory-$tag.rep"; $replay = "$docs\Replays\qa-inventory-$tag.rep" # copied there only while the test runs
        if (-not (Test-Path $kept)) {
            Write-Host 'Recording an empty match for the original window...'
            $p = Start-Game "-dedicated -map `"$map`" -players $Players -seed 1 -ticks 50000 -port 8160 -startTimeout 1 -fast$modArg" 'record'; $p.WaitForExit()
            Move-Item "$docs\ServerReplays\Match_8160.rep" $kept
        }
        Copy-Item $kept $replay -Force
        Start-Game "-dedicated -map `"$map`" -players $Players -seed 1 -port $port -startTimeout 12 -testApi $srv$modArg" 'server' | Out-Null
        Start-Sleep 2
        Start-Game "-connect 127.0.0.1:$port -name QA -slot 0 -win -xres 800 -yres 600 -testApi $cli$modArg" 'client' | Out-Null
        Start-Game "-useCwd -loadreplay `"$replay`" -win -xres 800 -yres 600 -testApi $org$modArg" 'original' | Out-Null
        Wait-Game $srv; Wait-Game $org; Start-Sleep 4
        '' | Out-File "$Out\empty.tsv" -Encoding ascii
        foreach ($a in $srv, $org) { foreach ($u in 'Upgrade_InfantryCaptureBuilding', 'Upgrade_GLARadarVanScan') { try { Invoke-WsRaw $a 'ws.upgrade' @{ owner = 2; name = $u } | Out-Null } catch {} } }
        Invoke-Both 'animations' 'first' '-first -list empty.tsv' # a base for both players, so nobody is defeated
    }

    # What there is to test, from the game itself.
    $all = @(Invoke-WsRaw $srv 'ws.templates' @{} | ForEach-Object { $_ } | Where-Object { $_.name -notlike 'CINE_*' -and $_.name -ne 'AmericaAircraftCarrier' }) # campaign props crash when spawned
    $all | ForEach-Object { "$($_.name)`t$($_.side)`t$($_.category)" } | Out-File "$Out\units.tsv" -Encoding ascii
    $all | ForEach-Object { "$($_.name)`t-`t0" } | Out-File "$Out\look.lst" -Encoding ascii
    $all | Where-Object category -ne 'structure' | ForEach-Object name | Out-File "$Out\animations.lst" -Encoding ascii
    $all | Where-Object category -eq 'structure' | ForEach-Object name | Out-File "$Out\buildings.lst" -Encoding ascii
    $known = @{}; $all | ForEach-Object { $known[$_.name] = $true }
    Invoke-WsRaw $srv 'ws.purchases' @{} | ForEach-Object { $_ } | Where-Object { $known[$_.Split("`t")[0]] } | Sort-Object { [double]$_.Split("`t")[2] } | Out-File "$Out\buy.lst" -Encoding ascii

    # An animation step is repeated for the units that differed: models load during the first run and the client is a moment late.
    function Invoke-Audit([string]$script, [string]$name, [string]$more) {
        Invoke-Both $script $name "-list $name.lst $more"
        Remove-Item "$Out\?_${name}_again.tsv" -ErrorAction SilentlyContinue
        $again = @(& $Perl "$PSScriptRoot\report.pl" $Out --again $name)
        if ($again.Count) { $again | Out-File "$Out\${name}_again.lst" -Encoding ascii; Invoke-Both $script "${name}_again" "-list ${name}_again.lst $more" }
    }

    foreach ($s in $Steps) {
        $t0 = Get-Date
        switch ($s) {
            'look'       { Invoke-Both 'logic' $s '-list look.lst' }
            'buy'        { Invoke-Both 'logic' $s '-list buy.lst' }
            'cases'      { Invoke-Both 'cases' $s '' }
            'animations' { Invoke-Audit 'animations' $s '-phases move,damage,die -n 140 -gap 95' }
            'buildings'  { Invoke-Audit 'animations' $s '-phases build,damage,sell -build 45 -n 140 -gap 95' }
            'attacks'    {
                $armed = @(Get-Content "$Out\o_look.tsv" | Where-Object { $_ -match "`tS`t" -and $_ -match "`tw[012]=[A-Za-z]" } | ForEach-Object { $_.Split("`t")[0] })
                $armed | Out-File "$Out\attacks.lst" -Encoding ascii
                Invoke-Audit 'attacks' $s '-n 131 -sec 5 -ys 30'
            }
            default      { throw "unknown step $s" }
        }
        $cmp = if ($s -in 'look', 'buy', 'cases') { 'compare-logic.pl' } else { 'compare-animations.pl' }
        & $Perl "$PSScriptRoot\$cmp" "$Out\o_$s.tsv" "$Out\s_$s.tsv" | Out-File "$Out\$s.txt" -Encoding ascii
        "{0,-11}{1,4:n0} s  {2}" -f $s, ((Get-Date) - $t0).TotalSeconds, (Get-Content "$Out\$s.txt" -TotalCount 1)
    }
    & $Perl "$PSScriptRoot\report.pl" $Out | Out-File "$Out\report.md" -Encoding ascii
    "report: $Out\report.md"
} finally {
    if (-not $KeepOpen) {
        $started | Where-Object { -not $_.HasExited } | ForEach-Object { Stop-Process $_ -Force; $_.WaitForExit() }
        Remove-Item "$docs\Replays\qa-inventory-*.rep", "$docs\ServerReplays\Match_$port.rep" -ErrorAction SilentlyContinue
    }
}
