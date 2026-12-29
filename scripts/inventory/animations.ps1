# state audit: every model state and animation. srv = server (or single player), cli = the window that is looked at (same port in single player)
param([string]$dir=".",[int]$srv=19210,[int]$cli=19211,[string]$list='u.txt',[string]$out='stt',[string]$phases='idle,move,damage,die',[int]$from=0,[int]$to=9999,[int]$n=100,[int]$gap=95,[int]$build=0,[switch]$first)
$ErrorActionPreference='Stop'; Import-Module "$PSScriptRoot\..\lib\Workshop.psm1" -Force; Set-WsPorts $srv $cli
if($first){ foreach($q in @(3,1850,300),@(3,100,2500),@(3,1850,1900),@(2,100,300),@(2,100,600)){Send-Ws spawn @{template='SupW_AmericaBarracks';owner=$q[0];x=$q[1];y=$q[2]}|Out-Null}; foreach($pp in 'SupW_AmericaSuperPowerPlant','SupW_AmericaPowerPlant'){ try{ Send-Ws spawn @{template=$pp;owner=2;x=1700;y=2300;count=3;spacing=1}|Out-Null; break }catch{} }; Send-Ws money @{owner=2;amount=900000}|Out-Null }
$f="$dir\$out.tsv"; if($from -eq 0){''|Out-File $f -Encoding ascii}
$u=@(Get-Content "$dir\$list"|?{$_}|%{[string]::Copy($_)}); Send-WsClient camera.lookAt @{x=1000;y=2100}|Out-Null
$cols=[math]::Floor(950/$gap)
for($b=$from;$b -lt [math]::Min($u.Count,$to);$b+=$n){ $names=@($u[$b..([math]::Min($b+$n,$u.Count)-1)]); $pairs=@(); $k=0
 foreach($t in $names){ $pairs+=,@($t,(600+$gap*($k%$cols)),(1620+$gap*[math]::Floor($k/$cols)),0,'',0,0); $k++ }
 $r=@(for($q=0;$q -lt $pairs.Count;$q+=25){Send-Ws auditSpawn @{append=($q -gt 0);attack=$false;build=$build;pairs=@($pairs[$q..([math]::Min($q+25,$pairs.Count)-1)])}|%{$_}|%{$_}}); $ids=@($r|%{$_.id}|?{$_})
 if(-not $build){Start-Sleep -m 700}
 foreach($ph in $phases -split ','){
  Invoke-WsRaw $srv 'anim.trace' @{ids=$ids;sum=$true}|Out-Null; if($cli -ne $srv){Invoke-WsRaw $cli 'anim.trace' @{ids=$ids;sum=$true}|Out-Null}
  switch($ph){
   'idle'{Start-Sleep -m 1500}
   'build'{Start-Sleep -m ($build*34+1200)}
   'move'{ try{Send-Ws order @{ids=$ids;action='moveby';dx=40;dy=30}|Out-Null}catch{}; Start-Sleep -m 2600 }
   'upgrade'{ Send-Ws produce @{ids=$ids;upgrades=$true}|Out-Null; Start-Sleep -m 2500 }
   'produce'{ Send-Ws produce @{ids=$ids}|Out-Null; Start-Sleep 16 }
   'sell'{ Send-Ws sell @{ids=$ids}|Out-Null; Start-Sleep 6 }
   'damage'{ $h=@{}; $oc=if($srv -ge 19300){'objects.list'}else{'server.objects'}; $set=@{}; $ids|%{$set["$_"]=1}; Invoke-WsRaw $srv $oc @{}|?{$set["$($_.id)"]}|%{$h[[int]$_.maxHealth]+=@($_.id)}
     foreach($w in 1,2){ foreach($m in @($h.Keys)){ if($m -gt 1){ try{Send-Ws damage @{ids=@($h[$m]);amount=($m*0.42)}|Out-Null}catch{} } }; Start-Sleep -m 900 } }
   'die'{ try{Send-Ws kill @{ids=$ids}|Out-Null}catch{}; Start-Sleep -m 3500 } }
  $s=@{};Invoke-WsRaw $srv 'anim.sum'|%{$_}|%{$s["$($_.id)"]=$_}; $c=$s; if($cli -ne $srv){$c=@{};Invoke-WsRaw $cli 'anim.sum'|%{$_}|%{$c["$($_.id)"]=$_}}
  $(for($i=0;$i -lt $names.Count;$i++){ $a=$s["$($r[$i].id)"]; $d=$c["$($r[$i].id)"]; "$($names[$i])`t$ph`t$($a.frames)`t$($a.flags)`t$($a.slide)/$($a.treadmill)`t$($d.frames)`t$($d.flags)`t$($d.slide)/$($d.treadmill)`t$($d.anims)" })|Out-File $f -Append -Encoding ascii }
 Send-Ws auditClear|Out-Null; Send-Ws clear|Out-Null; Start-Sleep -m 500 }
"done"
