# Staged purchases and busy units, with real button clicks: turrets, group purchase, cancel, bunkers, battle plan, dozer, jets, humvee.
param([string]$dir=".",[int]$srv=19210,[int]$cli=19211,[string]$out)
$ErrorActionPreference='Stop'; Import-Module "$PSScriptRoot\..\lib\Workshop.psm1" -Force; Set-WsPorts $srv $cli
$net=$srv -ne $cli; $f="$dir\$out.tsv"; ''|Out-File $f -Encoding ascii; $L=[ordered]@{}
function Mk($label,$t,$x,$y,$o=2){ $r=@(Send-Ws auditSpawn @{append=$true;attack=$false;build=0;pairs=@(,@($t,$x,$y,0,'',0,0))}|%{$_}|%{$_}); $L[$label]=[int]$r[0].id }
function Dump($ph){ foreach($side in 'S','C'){ if($side -eq 'C' -and -not $net){continue}; $p=if($side -eq 'S'){$srv}else{$cli}; $ids=@($L.Values); $h=@{}
  Invoke-WsRaw $p 'logic.get' @{ids=$ids}|%{$_}|%{ if($_ -match '^id=(\d+)\t(.*)$'){$h[$Matches[1]]=$Matches[2]} }; foreach($k in $L.Keys){ "$k`t-`t$ph`t$side`t$($h["$($L[$k])"])"|Out-File $f -Append -Encoding ascii } } }
function Enter($ph){ $pp=@(); $nm=@(); foreach($u in 'inf6','ei5','hi5','burton'){ foreach($t in 'gun','bunker','emp','shaitan','helix','humvee','g1'){ $pp+=,@($L[$u],$L[$t]); $nm+="$u>$t" } }; foreach($side in 'S','C'){ if($side -eq 'C' -and -not $net){continue}; $p=if($side -eq 'S'){$srv}else{$cli}; $r=[string](Invoke-WsRaw $p 'logic.enter' @{pairs=$pp}); "enter`t-`t$ph`t$side`t"+((0..($nm.Count-1)|%{"$($nm[$_])=$($r[$_])"}) -join "`t")|Out-File $f -Append -Encoding ascii } }
function Press($ph,$labels,$button){ $r=@(Invoke-WsRaw $cli 'logic.click' @{clicks=@(,@(@($labels|%{$L[$_]}),$button))}|%{$_}); foreach($side in 'S','C'){ if($side -eq 'C' -and -not $net){continue}; "$($labels[0])`t$button`tpress$ph`t$side`tbar=$([int]$r[0].pressed) $($r[0].bar)"|Out-File $f -Append -Encoding ascii } }
if(-not $net){ Invoke-WsRaw $cli 'logic.play' @{player=2}|Out-Null }
Send-WsClient camera.lookAt @{x=1000;y=1900}|Out-Null; Send-Ws money @{owner=2;amount=900000}|Out-Null
$B='Boss_ChinaTankOverlord'; $c='Command_UpgradeChinaOverlord'
Mk 'gun' $B 650 1550; Mk 'bunker' $B 800 1550; Mk 'emp' 'Tank_ChinaTankEmperor' 950 1550; Mk 'shaitan' 'Tank_ChinaTankSuperOverlord' 1100 1550; Mk 'nuke' 'Nuke_ChinaTankOverlord' 1250 1550; Mk 'helix' 'Boss_ChinaVehicleHelix' 1400 1550
1..5|%{ Mk "g$_" $B (550+90*$_) 1750 }
Mk 'cancel' $B 1550 1550; Mk 'dozer' 'Boss_ChinaVehicleDozer' 1500 1800
1..6|%{ Mk "inf$_" 'Tank_ChinaInfantryRedguard' (770+15*$_) 1620 }; 1..5|%{ Mk "ei$_" 'Tank_ChinaInfantryRedguard' (920+15*$_) 1620 }
Mk 'burton' 'AirF_AmericaInfantryColonelBurton' 1200 1800; Mk 'hacker' 'Boss_ChinaInfantryHacker' 1300 1800; Mk 'raptor' 'Boss_AmericaJetRaptor' 600 2000; Mk 'tomahawk' 'Boss_AmericaVehicleTomahawk' 700 1950; Mk 'strat' 'Boss_AmericaStrategyCenter' 1400 2050; Mk 'react' 'Boss_ChinaPowerPlant' 1150 2100; Mk 'humvee' 'AmericaVehicleHumvee' 1000 1950
1..5|%{ Mk "hi$_" 'AmericaInfantryRanger' (980+12*$_) 1990 }
$foe=@(Send-Ws spawn @{template='AmericaTankCrusader';owner=3;x=1000;y=2350;count=1})|%{$_}|%{[int]$_}; $rock=@(Send-Ws spawn @{template='CivilianBunker01';owner=1;x=700;y=2250;count=1})|%{$_}|%{[int]$_}
Start-Sleep -m 1500; Dump 'a start'; Enter 'a start'
Press 1 @('gun') "${c}GattlingCannon"; Press 1 @('bunker') "${c}BattleBunker"; Press 1 @('emp') "${c}BattleBunker"; Press 1 @('shaitan') "${c}GaussCannon"; Press 1 @('nuke') "${c}NukeRL"; Press 1 @('helix') 'Command_UpgradeChinaHelixGattlingCannon'
Press 1 @('g1','g2','g3','g4','g5') "${c}PropagandaTower"; Start-Sleep -m 700
Press 1 @('cancel') "${c}GattlingCannon"; Press 2 @('gun') "${c}ECM"; Press 2 @('nuke') "${c}Irradiator"; Start-Sleep -m 700; Dump 'b queued'
Press 2 @('cancel') 'queue:0'; Invoke-WsRaw $cli 'logic.click' @{clicks=@(,@(@($L['dozer']),'build:Boss_ChinaWarFactory',1650,1900))}|Out-Null
Send-Ws order @{ids=@($L['hacker']);action='hack'}|Out-Null; Press 1 @('react') 'Command_Overcharge'; Press 1 @('strat') 'Command_InitiateBattlePlanBombardment'
Send-Ws order @{ids=@($L['tomahawk'],$L['raptor']);action='forceattack';target=$rock[0]}|Out-Null
Send-Ws order @{ids=@(1..5|%{$L["hi$_"]});action='enter';target=$L['humvee']}|Out-Null
Start-Sleep -m 4000; Dump 'c busy'; Start-Sleep -m 16000; Dump 'd built'; Enter 'd built'
Press 3 @('gun') "${c}ECM"; Press 3 @('g1','g2','g3','g4','g5') "${c}GattlingCannon"; Press 3 @('g1','gun') "${c}ECM"
Send-Ws order @{ids=@(1..6|%{$L["inf$_"]});action='enter';target=$L['bunker']}|Out-Null; Send-Ws order @{ids=@(1..5|%{$L["ei$_"]});action='enter';target=$L['emp']}|Out-Null
Start-Sleep -m 6000; Dump 'e loaded'; Enter 'e loaded'; Press 4 @('bunker') 'Command_Evacuate'; Press 4 @('emp') 'Command_TransportExit'; Press 4 @('humvee') 'Command_Evacuate'
Start-Sleep -m 4000; Dump 'f unloaded'; Enter 'f unloaded'; Press 5 @('bunker') 'Command_None'
Send-Ws auditClear|Out-Null; Send-Ws clear|Out-Null; "done"
