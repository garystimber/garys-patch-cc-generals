# rd.pl <rep>: orders of a replay as text: frame type player args
use strict;local $/;open F,'<:raw',$ARGV[0];my $d=<F>;
my $p=index($d,"US=");$p=index($d,"\0",$p)+1; # after the game options
my $q=index($d,"\0",$p);my $slot=substr($d,$p,$q-$p);$p=$q+1;
my @h=unpack("l<l<l<l<",substr($d,$p,16));$p+=16;warn "slot=$slot h=@h\n";
my @sz=(4,4,1,4,4,4,12,8,16,4,2);my @nm=qw(i r b o d t l p g s w);
while($p+13<=length $d){my($f,$t,$pl,$n)=unpack("L<l<l<C",substr($d,$p,13));$p+=13;my @a;for(1..$n){my($k,$c)=unpack("CC",substr($d,$p,2));$p+=2;push @a,($k)x$c}
 my @o;for my $k(@a){my $s=substr($d,$p,$sz[$k]);$p+=$sz[$k];my $v=$k==1?sprintf("%.9g",unpack"f<",$s):$k==6?join(',',map{sprintf"%.9g",$_}unpack"f<3",$s):$k==2?unpack("C",$s):$k==10?unpack("S<",$s):$k==7?join(',',unpack"l<2",$s):$k==8?join(',',unpack"l<4",$s):unpack("L<",$s);push @o,"$nm[$k]$v"}
 print "$f $t $pl @o\n"}
