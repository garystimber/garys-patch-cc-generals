# invcmp.pl ours original : S/C = our server / our client, O = original. fields that differ, grouped
my($f,$g)=@ARGV;my(%d);
sub rd{my($f,$orig)=@_;open F,$f;while(<F>){s/[\r\n]+$//;my($u,$b,$p,$s,@r)=split/\t/;next unless$p;$s='O'if$orig;if($p eq'click'){$d{"$u\t$b"}{$p}{$s}={click=>join"\t",@r};next}my%h;for(@r){my($k,$v)=split/=/,$_,2;$h{$k}=$v}$d{"$u\t$b"}{$p}{$s}=\%h}}
rd($f,0);rd($g,1);my%skip=map{$_=>1}split/,/,($ENV{SKIP}//'mc');my(%G,$n,%nd);
for my$k(sort keys%d){for my$p(sort keys%{$d{$k}}){next if $p eq'click'||$p=~/^press/;my$x=$d{$k}{$p}or next;$n++;for my$pair($ENV{SC}?(['C','S']):(['S','O'],['C','O'])){my($a,$b)=@{$x}{@$pair};if(!$a||!$b){next}
 next if !%$a && !%$b;if(!%$a||!%$b){push@{$G{"$p $pair->[0]!=$pair->[1] missing object ".(%$a?'org':'ours')}},$k;next}
 for my$q(sort keys%$b){next if$skip{$q};my($v,$w)=($a->{$q},$b->{$q});next if$v eq$w;$nd{$k}=1;
  if($q eq'bt'||$q eq'st'||$q eq'up'||$q eq'mc'){my%A=map{$_=>1}split/[ ,]/,$v;my%B=map{$_=>1}split/[ ,]/,$w;$v=join' ',grep{!$B{$_}}sort keys%A;$w=join' ',grep{!$A{$_}}sort keys%B}
  push@{$G{"$p $pair->[0]!=$pair->[1] $q"}},"$k [".substr($v,0,150)." | ".substr($w,0,150)."]"}}}}
print"$n unit-button-phases, unit-buttons with a difference: ".keys(%nd)." of ".keys(%d)."\n";my$m=$ENV{M}//4;for(sort{@{$G{$b}}<=>@{$G{$a}}}keys%G){my@l=@{$G{$_}};print"$_: ".@l."\n";print"    $_\n"for@l[0..($#l<$m-1?$#l:$m-1)]}
