# buys upgrades and dumps everything about the unit. list: unit<TAB>button<TAB>seconds, button "-" = only look.
# -click presses the real button in the client (paced: the server takes 60 commands a second), otherwise AIGroup::queueUpgrade directly.
param([string]$dir=".",[int]$srv=19210,[int]$cli=19211,[string]$list,[string]$out,[int]$n=250,[int]$gap=62,[switch]$click)
$ErrorActionPreference='Stop'; Import-Module "$PSScriptRoot\..\lib\Workshop.psm1" -Force; Set-WsPorts $srv $cli
$net=$srv -ne $cli; $f="$dir\$out.tsv"; ''|Out-File $f -Encoding ascii
$rows=@(Get-Content "$dir\$list"|?{$_}|%{,@($_.Split("`t"))}); $cols=[math]::Floor(950/$gap)
Send-WsClient camera.lookAt @{x=1000;y=2100}|Out-Null
function Dump($ph,$ids){ foreach($side in @('S','C')){ if($side -eq 'C' -and -not $net){continue}; $p=if($side -eq 'S'){$srv}else{$cli}; $h=@{}; for($q=0;$q -lt $ids.Count;$q+=60){ Invoke-WsRaw $p 'logic.get' @{ids=@($ids[$q..([math]::Min($q+60,$ids.Count)-1)])}|%{$_}|%{ if($_ -match '^id=(\d+)\t(.*)$'){$h[$Matches[1]]=$Matches[2]} } }
  for($i=0;$i -lt $ids.Count;$i++){ $r=$rows[$b+$i]; "$($r[0])`t$($r[1])`t$ph`t$side`t$($h["$($ids[$i])"])" } } }
for($b=0;$b -lt $rows.Count;$b+=$n){ $e=[math]::Min($b+$n,$rows.Count)-1; $pairs=@(); $k=0; $wait=0; $buy=$false
 Send-Ws money @{owner=2;amount=900000}|Out-Null
 foreach($r in $rows[$b..$e]){ $pairs+=,@($r[0],(600+$gap*($k%$cols)),(1500+$gap*[math]::Floor($k/$cols)),0,'',0,0); $k++; if([double]$r[2] -gt $wait){$wait=[double]$r[2]}; if($r[1] -ne '-'){$buy=$true} }
 $rs=@(for($q=0;$q -lt $pairs.Count;$q+=25){Send-Ws auditSpawn @{append=($q -gt 0);attack=$false;build=0;pairs=@($pairs[$q..([math]::Min($q+25,$pairs.Count)-1)])}|%{$_}|%{$_}}); $ids=@($rs|%{[int]$_.id})
 Start-Sleep -m 1500; $o=@(Dump 'start' $ids)
 if($buy){ $res=@(); $step=if($click -and $net){5}else{50}
  for($q=0;$q -lt $ids.Count;$q+=$step){ $last=[math]::Min($q+$step,$ids.Count)-1; $cl=@(); for($i=$q;$i -le $last;$i++){ if($click -and $net){$cl+=,@(@($ids[$i]),$rows[$b+$i][1])}else{$cl+=,@($ids[$i],$rows[$b+$i][1])} }
   if($click -and $net){ $res+=@(Invoke-WsRaw $cli 'logic.click' @{clicks=$cl}|%{$_}|%{"$([int]$_.pressed) $($_.bar)"}); Start-Sleep -m 230 } else { $res+=@(Send-Ws buy @{pairs=$cl}|%{$_}|%{"$_"}) } }
  for($i=0;$i -lt $ids.Count;$i++){ $o+="$($rows[$b+$i][0])`t$($rows[$b+$i][1])`tclick`t$(if($net){'C'}else{'S'})`t$($res[$i])" }
  Start-Sleep -m 700; $o+=@(Dump 'queued' $ids); Start-Sleep -m ([int]($wait*1000)+1500); $o+=@(Dump 'done' $ids) }
 $o|Out-File $f -Append -Encoding ascii
 Send-Ws auditClear|Out-Null; Send-Ws clear|Out-Null; Start-Sleep -m 700 }
"done"
