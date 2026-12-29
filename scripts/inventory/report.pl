# report.pl <folder>: one line per unit from the results of unit-inventory.ps1, as Markdown.
# report.pl <folder> --again <step>: the units of an animation step that looked different and are worth a second run.
use strict; use warnings;
my $dir = shift // '.';
my %timing = map { $_ => 1 } qw(IS_FIRING_WEAPON IS_AIMING_WEAPON IS_BRAKING AIRBORNE_TARGET STEALTHED DETECTED);

# logic files: unit, button, phase, side, key=value...
sub logic {
	my ($file, $orig) = @_; my %r;
	open my $f, '<', "$dir/$file" or return \%r;
	while (<$f>) {
		s/[\r\n]+$//; my ($u, $b, $ph, $side, @kv) = split /\t/; next if !$ph || $ph eq 'click';
		my %h; for (@kv) { my ($k, $v) = split /=/, $_, 2; $h{$k} = $v // '' } next if !%h;
		$h{st} = join ' ', grep { !$timing{$_} } split / /, $h{st} // '';
		s/:c-?\d+\/\d+// for grep { defined } @h{qw(w0 w1 w2 rw)};   # shots left differ by the moment
		delete @h{qw(mc hp dmg)};
		delete $h{ex} if ($h{dis} // '') =~ /UNMANNED/; # nobody owns it, so nobody is told; sent once somebody takes it
		$r{$u}{$b}{$ph}{$orig ? 'O' : $side} = \%h;
	}
	return \%r;
}
sub merge { my ($o, $s) = @_; for my $u (keys %$s) { for my $b (keys %{$s->{$u}}) { for my $p (keys %{$s->{$u}{$b}}) { $o->{$u}{$b}{$p}{O} = $s->{$u}{$b}{$p}{O} } } } $o }
sub differs { my ($c, $o) = @_; return grep { ($c->{$_} // '') ne ($o->{$_} // '') } sort keys %$o }

# animation files: unit, phase, server frames, server states, x, client frames, client states, ...
sub states { my %h; for (split / /, $_[0] // '') { $h{$1} = $2 if /^(\w+)=(\d+)\// } \%h }
sub animations {
	my %r;
	for my $file (@_) {
		open my $f, '<', "$dir/$file" or next;
		while (<$f>) {
			s/[\r\n]+$//; my @c = split /\t/, $_, -1; next if !$c[1] || !$c[2] || !$c[5];
			my ($s, $w) = (states($c[3]), states($c[6]));
			my @bad = ((grep { $s->{$_} >= 8 && !exists $w->{$_} } keys %$s), (grep { $w->{$_} >= 8 && !exists $s->{$_} && !/AWAITING/ } keys %$w));
			$r{$c[0]}{$c[1]} = join ' ', sort @bad;
		}
	}
	return \%r;
}

if (@ARGV && $ARGV[0] eq '--again') {
	my $r = animations("o_$ARGV[1].tsv");
	for my $u (sort keys %$r) { print "$u\n" if grep { $_ } values %{$r->{$u}} }
	exit;
}

my $look = merge(logic('o_look.tsv', 0), logic('s_look.tsv', 1));
my $buy = merge(logic('o_buy.tsv', 0), logic('s_buy.tsv', 1));
my $anim = animations('o_animations.tsv', 'o_animations_again.tsv', 'o_buildings.tsv', 'o_buildings_again.tsv');
my $att = animations('o_attacks.tsv', 'o_attacks_again.tsv');

my (%rows, %sum);
sub count { my ($what, $ok) = @_; $sum{$what}[0]++ if $ok; $sum{$what}[1]++ }
open my $f, '<', "$dir/units.tsv" or die "units.tsv: $!";
while (<$f>) {
	s/[\r\n]+$//; my ($u, $side, $type) = split /\t/; next if !$type;
	my $l = $look->{$u}{'-'}{start}; my ($logic, $set, $guns) = ('gone at once', '', '');
	if ($l && $l->{C} && $l->{O}) {
		$set = $l->{C}{cs} // ''; $guns = join ', ', grep { $_ && $_ ne '-' } map { my $w = $l->{C}{$_} // ''; $w =~ s/:.*//; $w } qw(w0 w1 w2);
		my @d = differs($l->{C}, $l->{O});
		$logic = !@d ? 'same' : (grep { $_ eq 't' } @d) ? 'random variant' : 'differs: ' . join ' ', @d;
		count('State, buttons, weapons', $logic !~ /differs/);
	}
	my (@ok, @bad);
	for my $b (sort keys %{$buy->{$u} // {}}) {
		my $p = $buy->{$u}{$b}; my @d;
		for my $ph (qw(queued done)) { push @d, differs($p->{$ph}{C}, $p->{$ph}{O}) if $p->{$ph}{C} && $p->{$ph}{O} }
		(my $n = $b) =~ s/^Command_(?:Upgrade|Construct)?//; $n =~ s/^(?:ChinaOverlord|ChinaHelix|America(?:Vehicle)?|China|GLA)(?=[A-Z])//;
		if (@d) { my %x = map { $_ => 1 } @d; push @bad, "$n (" . join(' ', sort keys %x) . ')' } else { push @ok, $n }
		count('Purchases', !@d);
	}
	my $a = $anim->{$u}; my @ab = map { $a->{$_} ? "$_: $a->{$_}" : () } sort keys %{$a // {}};
	count('Animation states', !$a->{$_}) for keys %{$a // {}};
	my $t = $att->{$u}; count('Attack states', !$t->{attack}) if $t;
	push @{$rows{$side || 'No side'}}, join ' | ', "| $u", $type, $set || '-', $guns || '-', (join(', ', @ok) || '-') . (@bad ? '; **differs:** ' . join ', ', @bad : ''), $logic,
		!$a ? '-' : @ab ? join('; ', @ab) : 'same', (!$t ? '-' : $t->{attack} ? $t->{attack} : 'same') . ' |';
}
print "| Check | Same as the original |\n|---|---|\n";
printf "| %s | %d of %d |\n", $_, $sum{$_}[0] // 0, $sum{$_}[1] for grep { $sum{$_} } ('State, buttons, weapons', 'Purchases', 'Animation states', 'Attack states');
for my $side (sort keys %rows) {
	print "\n### $side (", scalar @{$rows{$side}}, ")\n\n| Unit | Type | Command set | Weapons | Can buy, works as in the original | State | Move, damage, death (or build, damage, sell) | Attack |\n|---|---|---|---|---|---|---|---|\n";
	print "$_\n" for sort @{$rows{$side}};
}
