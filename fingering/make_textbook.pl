srand(5); my $id=0; my @sp=(.6,.45,.3,.22,.15);
sub out { my($name,$h,$notes)=@_; my $s=$sp[$id%@sp]; printf "P syn%04d %s\n",$id++,$name; my $b=0; for my $c(@$notes){ my @p=ref $c->[0]?@$c:($c); printf "N %d %.4f 0.95 %d %d %.3f\n",$h,$b,$_->[0],$_->[1],$s for sort{$a->[0]<=>$b->[0]}@p; $b++ } }
my @maj=(0,2,4,5,7,9,11); my @min=(0,2,3,5,7,8,11);
my %r=((map{$_=>[[1,2,3,1,2,3,4],1,5]}0,7,2,9,4,11),5=>[[1,2,3,4,1,2,3],1,4],10=>[[4,1,2,3,1,2,3],2,4],3=>[[3,1,2,3,4,1,2],3,3],8=>[[3,4,1,2,3,1,2],3,3],1=>[[2,3,1,2,3,4,1],2,2],6=>[[2,3,4,1,2,3,1],2,2]);
my %l=((map{$_=>[[1,4,3,2,1,3,2],5,1]}0,7,2,9,4,5),11=>[[1,3,2,1,4,3,2],4,1],(map{$_=>[[3,2,1,4,3,2,1],3,3]}10,3,8,1),6=>[[4,3,2,1,3,2,1],4,4]);
for my $h(0,1){ for my $k(0..11){ for my $oct(1,2){ my($c,$s,$e)=@{($h?\%l:\%r)->{$k}}; my $base=($h?36:60)+$k; my @n=map{my $o=int($_/7);[$base+12*$o+$maj[$_%7],$_==0?$s:$_==7*$oct?$e:$c->[$_%7]]}0..7*$oct; out("scale",$h,\@n); out("scale down",$h,[reverse @n]) }}
 for my $k(9,4,2,7,0){ my($c,$s,$e)=@{($h?\%l:\%r)->{0}}; my $base=($h?36:60)+$k; my @n=map{my $o=int($_/7);[$base+12*$o+$min[$_%7],$_==0?$s:$_==14?$e:$c->[$_%7]]}0..14; out("minor scale",$h,\@n); out("minor scale down",$h,[reverse @n]) }
 # melodies that stay in one five-finger position
 for my $i(1..90){ my @s=$i%3?@maj:@min; my $k=(0,7,2,5,9,4,0,7)[rand 8]; my $base=($h?48:60)+$k; my($d,@m)=(int rand 5); while(1){ @m=();$d=int rand 5; for(1..14+int rand 10){push @m,$d;my $x=rand; my $st=$x<.25?0:$x<.75?1:$x<.92?2:4;$d+=rand()<.5?$st:-$st;$d=0 if $d<0;$d=4 if $d>4} last if grep({$_==0}@m)&&grep({$_==4}@m) } out("five fingers",$h,[map{[$base+$s[$_],$h?5-$_:$_+1]}@m]) }
 # triads, broken chords, waltz basses, one-octave arpeggios
 for my $k(0,5,7,2,9,4){ for my $third(3,4){ my $b=($h?48:60)+$k; my @t=($b,$b+$third,$b+7); my @f=$h?(5,3,1):(1,3,5); my @c=map{[$t[$_],$f[$_]]}0..2; out("triads",$h,[[@c],[@c],[@c],[@c]]); out("alberti",$h,[map{$c[$_]}(0,2,1,2)x3]); out("broken chord",$h,[map{$c[$_]}(0,1,2)x4]); out("waltz",$h,[([$c[0]],[$c[1],$c[2]],[$c[1],$c[2]])x3]) if $h;
   next if $third==3; my @a=([$t[0],$h?5:1],[$t[1],$h?4:2],[$t[2],$h?2:3],[$b+12,$h?1:5]); out("arpeggio",$h,[@a,reverse @a[0..2]]) } } }
