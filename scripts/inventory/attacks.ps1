# Attack test: every armed unit attacks a target; model states and animations on the server and in the window.
param([string]$dir=".",[int]$srv=19210,[int]$cli=19211,[string]$list='abil.tsv',[string]$out='ab',[string]$target='SupW_AmericaVehicleDozer',[int]$sec=9,[int]$n=40,[int]$from=0,[int]$to=9999,[int]$dist=110,[int]$ys=40,[switch]$fx)
$ErrorActionPreference='Stop'; Import-Module "$PSScriptRoot\..\lib\Workshop.psm1" -Force; Set-WsPorts $srv $cli
$f="$dir\$out.tsv"; ''|Out-File $f -Encoding ascii; if($fx){''|Out-File "$dir\$out.fx.tsv" -Encoding ascii}
$u=@(Get-Content "$dir\$list"|?{$_}|%{[string]::Copy($_)}); Send-WsClient camera.lookAt @{x=1000;y=2100}|Out-Null
for($b=$from;$b -lt [math]::Min($u.Count,$to);$b+=$n){ if($fx){Invoke-WsRaw $cli 'fx.sum'|Out-Null}; $rows=@($u[$b..([math]::Min($b+$n,$u.Count)-1)]); $pairs=@(); $k=0
 foreach($t in $rows){ $x=620+230*($k%4); $y=1620+$ys*[math]::Floor($k/4); $pairs+=,@([string]::Copy($t.Split("`t")[0]),$x,$y,0,$target,($x+$dist),$y); $k++ }
 $r=@(for($q=0;$q -lt $pairs.Count;$q+=20){Send-Ws auditSpawn @{append=($q -gt 0);attack=$true;pairs=@($pairs[$q..([math]::Min($q+20,$pairs.Count)-1)])}|%{$_}|%{$_}}); $ids=@($r|%{$_.id}|?{$_}); Start-Sleep -m 1200
 Invoke-WsRaw $srv 'anim.trace' @{ids=$ids;sum=$true}|Out-Null; if($cli -ne $srv){Invoke-WsRaw $cli 'anim.trace' @{ids=$ids;sum=$true}|Out-Null}
 $res=@($rows|%{"attack"})
 Start-Sleep $sec
 $s=@{};Invoke-WsRaw $srv 'anim.sum'|%{$_}|%{$s["$($_.id)"]=$_}; $c=$s; if($cli -ne $srv){$c=@{};Invoke-WsRaw $cli 'anim.sum'|%{$_}|%{$c["$($_.id)"]=$_}}
 $(for($i=0;$i -lt $rows.Count;$i++){ $a=$s["$($r[$i].id)"]; $d=$c["$($r[$i].id)"]; "$($rows[$i].Replace("`t",'/'))`t$($res[$i])`t$($a.frames)`t$($a.flags)`t$($a.slide)/$($a.treadmill)`t$($d.frames)`t$($d.flags)`t$($d.slide)/$($d.treadmill)`t$($d.anims)" })|Out-File $f -Append -Encoding ascii
 if($fx){(Invoke-WsRaw $cli 'fx.sum').list -split ' '|?{$_}|%{"$b`t"+$_.Replace("=","`t")}|Out-File "$dir\$out.fx.tsv" -Append -Encoding ascii}
 Send-Ws auditClear|Out-Null; Send-Ws clear|Out-Null; Start-Sleep -m 500 }
