# inc.pl <dir>: every money module of every object, grouped by identical values
use File::Find; my @f; find(sub{push @f,$File::Find::name if /\.ini$/i},@ARGV); my %x; my %cost;
for my $f(@f){open F,$f or next; my($o,$m);while(<F>){s/;.*//;s/\/\/.*//;
 if(/^\s*(Object|ChildObject|ObjectReskin)\s+([^\s=]+)/i){$o=$2;$m=undef;next}
 next unless $o;
 if(/^\s*BuildCost\s*=\s*(\S+)/i){$cost{$o}//=$1}
 if(/=\s*(SupplyTruckAIUpdate|ChinookAIUpdate|WorkerAIUpdate|SupplyWarehouseDockUpdate|SupplyCenterDockUpdate|AutoDepositUpdate|HackInternetAIUpdate|OCLUpdate|MoneyCrateCollide|CashHackSpecialPower|CashBountyPower|SalvageCrateCollide)\b/i){$m=$1;next}
 if(/^\s*End\b/i){$m=undef}
 if($m && /^\s*(MaxBoxes|SupplyCenterActionDelay|SupplyWarehouseActionDelay|UpgradedSupplyBoost|StartingBoxes|DepositTiming|DepositAmount|InitialCaptureBonus|UpgradedBoost|ActualMoney|CashUpdateDelay\w*|\w+CashAmount|OCL|MinDelay|MaxDelay|MoneyProvided|MoneyAmount|UpgradeMoneyAmount|Bounty|MinMoney|MaxMoney)\s*=\s*(.+?)\s*$/i){$x{"$o\t$m"}.=" $1=$2"}
}}
my %v; for(sort keys %x){my($o,$m)=split/\t/; next if $m=~/OCLUpdate/i && $x{$_}!~/supply|money|crate|drop/i; $v{"$m\t$x{$_}"}.=" $o".($cost{$o}?"(\$$cost{$o})":"")}
print "$_\n      ".substr($v{$_},0,700)."\n" for sort keys %v;
