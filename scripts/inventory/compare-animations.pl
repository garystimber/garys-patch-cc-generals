# real.pl ours original : A) states our window shows differently from our own server, B) animations that differ although both games were in the same states
sub rd{my%r;open F,$_[0];while(<F>){chomp;my@c=split/\t/,$_,-1;next unless$c[1];$r{"$c[1]\t$c[0]"}=\@c}\%r}
my($o,$g)=map{my$x=$_;rd($x)}@ARGV[0,1];
sub fl{my%h;for(split/ /,$_[0]){/(\w+)=(-?\d+)\/(\d+)/&&($h{$1}=$2)}\%h}
sub nm{my$x=$_[0];$x=~s{(_(?:ID|ST|IDLE|STAND|TN|AT)\w{0,2})$}{_IDLE*};$x=~s{(_[A-Z]+?)[A-H0-9]$}{$1*};$x}
sub an{my%h;for(split/ /,$_[0]){/^(\S+):(\d+):(-?\d+):(-?\d+)$/&&($h{nm($1)}+=$3)}\%h}
my(%A,%B,%d,$n,$same,$ok);
for my$k(sort keys%$o){my($p,$u)=split/\t/,$k;my$a=$o->{$k};next unless$a->[2]&&$a->[5];$n++;my($s,$c)=(fl($a->[3]),fl($a->[6]));my$bad=0;
 for(keys%$s){if($s->{$_}>=8&&!exists$c->{$_}){push@{$A{"$p $_ missing"}},$u;$bad=1}}
 for(keys%$c){if($c->{$_}>=8&&!exists$s->{$_}&&$_!~/AWAITING/){push@{$A{"$p $_ extra"}},$u;$bad=1}}
 $ok++unless$bad;my$b=$g->{$k}or next;next unless$b->[5];my$t=fl($b->[3]);my$eq=1;for(keys%$s,keys%$t){$eq=0if$_!~/TURRET/&&abs(($s->{$_}//0)-($t->{$_}//0))>6}next unless$eq;$same++;
 my($x,$y)=(an($a->[8]),an($b->[8]));for(keys%$y){push@{$B{"$p missing"}},"$u:$_($y->{$_})"if$y->{$_}>=8&&!exists$x->{$_}}for(keys%$x){push@{$B{"$p extra"}},"$u:$_($x->{$_})"if$x->{$_}>=8&&!exists$y->{$_}}}
print"$n unit-phases; states same as our server: $ok; same states in both games: $same\n";for my$h(\%A,\%B){print"--\n";for(sort{@{$h->{$b}}<=>@{$h->{$a}}}keys%$h){my@l=@{$h->{$_}};print"$_: ".@l."  ".join(', ',@l[0..($#l<11?$#l:11)])."\n"}}
# C) flicker: more switches on our screen than on our server
sub rs{my%h;for(split/ /,$_[0]){/(\w+)=(-?\d+)\/(\d+)/&&($h{$1}=$3)}\%h}
my%F;for my$k(keys%$o){my$a=$o->{$k};next unless$a->[2]&&$a->[5];my($s,$c)=(rs($a->[3]),rs($a->[6]));for(keys%$c){push@{$F{$_}},$k if$c->{$_}>($s->{$_}//0)+1&&$_!~/FIRING|TURRET|RELOAD/}}
print"-- flicker\n";print"$_: ".@{$F{$_}}."  ".join(', ',map{s/\t/ /r}(@{$F{$_}})[0..4])."\n"for sort{@{$F{$b}}<=>@{$F{$a}}}keys%F;
