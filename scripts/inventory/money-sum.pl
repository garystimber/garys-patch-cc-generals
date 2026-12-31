# sum.pl <money log>: income and spending per player, by source and per 2 minutes
use strict;my(%t,%m,%o);while(<>){chomp;my($f,$p,$s,$a,@c)=split/\t/;my $c="@c";next if $p<2;
 my $k=$f==0?'start money':$c=~/ScriptEngine|ScriptActions/?'bot script (free money)':$c=~/AIDock|SupplyCenter/?'supplies delivered':$c=~/HackInternet|AIStateMachine/?'hackers':$c=~/SpecialAbility.*|CashHack|becomingTeam/?'capture/steal/ability':$c=~/BuildAssistant::sell|updateSell|BuildAssistant::update/?'sold buildings':$c=~/buildObject|Dozer/?'buildings':$c=~/AutoDeposit/?'auto deposit':$c=~/SelfDestruct/?'surrender':"other: $c";
 $t{$p}{$s}{$k}[0]+=$a;$t{$p}{$s}{$k}[1]++;$m{$p}{$s}[int($f/3600)]+=$a if $f}
for my $p(sort keys %t){print "PLAYER $p\n";for my $s('+','-'){print "  $s\n";for(sort{$t{$p}{$s}{$b}[0]<=>$t{$p}{$s}{$a}[0]}keys %{$t{$p}{$s}}){printf"    %8d  x%-5d %s\n",@{$t{$p}{$s}{$_}},$_}printf"    per 2 min: %s\n",join' ',map{$_//0}@{$m{$p}{$s}||[]}}}
