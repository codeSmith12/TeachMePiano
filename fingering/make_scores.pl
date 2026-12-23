# best.txt of every score -> scores.txt: run in a folder with jobs.tsv (id, license, composer, title) and w/<id>/best.txt
# P id composer | title
# N hand start length pitch finger secondsPerBeat
use strict; my %stat; open my $O,'>','scores.txt'; open my $J,'<','jobs.tsv'; my @rep;
while(<$J>){ chomp; my($id,$lic,$comp,$title,$file)=split /\t/; open my $f,'<',"w/$id/best.txt" or next; my @parts=([]); my $lastT=-1e9; my @cur; my $key='';
 while(<$f>){ if(/^NOTE (\S+) (\S+) (\d+) (\d+) (\S+) (-?\d+) (\S+) (\d) \(([\d ]*)\)/){ my($t,$g,$st,$v,$tp,$p,$len,$tie,$fi)=($1,$2,$3,$4,$5,$6,$7,$8,$9); if($t<$lastT-0.5){push @parts,[]} $lastT=$t;
   if("$t $g $v" ne $key){@cur=();$key="$t $g $v"} my $n={t=>$t,g=>$g,s=>$st,v=>$v,tp=>$tp,p=>$p,len=>$len,tie=>$tie,f=>[split ' ',$fi]}; push @cur,$n; push @{$parts[-1]},$n }
  elsif(/^LOOSE (\S+) (\S+) (\d+) (\d+) \S+ \(([\d ]+)\)/){ next if "$1 $2 $4" ne $key; my @f=split ' ',$5; if(@cur==1){$cur[0]{f}=[$f[0]] if !@{$cur[0]{f}}} elsif(@f==@cur && !grep{@{$_->{f}}}@cur){ my @p=sort{$a->{p}<=>$b->{p}}@cur; $p[$_]{l}=[sort{$a<=>$b}@f],$p[$_]{i}=$_ for 0..$#p } else {$stat{chordskip}+=@f} } }
 my $k=0; for my $part(@parts){ $k++; my(%c,%sum); $c{$_->{s}}++,$sum{$_->{s}}+=$_->{p} for @$part; my @st=(sort{$c{$b}<=>$c{$a}}keys %c)[0,1]; if(!defined $st[1]){$stat{onestaff}++;next} $stat{otherstaff}+=@$part-$c{$st[0]}-$c{$st[1]}; @st=sort{$sum{$b}/$c{$b}<=>$sum{$a}/$c{$a}}@st; my %hand=($st[0]=>0,$st[1]=>1);
  my %held; my @out; for my $n(@$part){ next if !exists $hand{$n->{s}}; my $h=$hand{$n->{s}}; my $at=$n->{t}+$n->{g}*.5; my $e=$n->{t}+$n->{len}; my $q="$h $n->{p}"; my $cont=$held{$q}&&abs($held{$q}-$n->{t})<.01&&!$n->{g}; delete $held{$q} if $cont; $held{$q}=$e if $n->{tie}&&!$n->{g}; next if $cont;
    my $fi=0; if($n->{l}){my @f=@{$n->{l}};@f=reverse @f if $h;$fi=$f[$n->{i}]}elsif(@{$n->{f}}){$fi=$n->{f}[0]} $fi=0 if $fi<1||$fi>5; my $spb=$n->{tp}>0&&abs($n->{tp}-60)>.01?60/$n->{tp}:0.65; push @out,[$h,$at,$n->{len},$n->{p},$fi,$spb] }
  @out=sort{$a->[0]<=>$b->[0]||$a->[1]<=>$b->[1]||$a->[3]<=>$b->[3]}@out; my @m; for(@out){ if(@m&&$m[-1][0]==$_->[0]&&abs($m[-1][1]-$_->[1])<.01&&$m[-1][3]==$_->[3]){$m[-1][4]||=$_->[4]}else{push @m,$_} }
  # drop fingers that cannot belong to one hand's chord
  for(my $i=0;$i<@m;){ my $j=$i; $j++ while $j<@m&&$m[$j][0]==$m[$i][0]&&$m[$j][1]-$m[$i][1]<.05; my @c=@m[$i..$j-1]; my @l=grep{$_->[4]}@c; my $bad=@c>5||$c[-1][3]-$c[0][3]>17; my $d=$c[0][0]?-1:1; for(1..$#l){$bad=1 if $d*($l[$_][4]-$l[$_-1][4])<=0} if($bad&&@l){$stat{badchord}+=@l;$_->[4]=0 for @c} $i=$j }
  my $nf=grep{$_->[4]}@m; next if !$nf; print $O "P $id$k $comp | $title\n"; printf $O "N %d %s %s %d %d %s\n",$_->[0],(map{0+sprintf "%.4f",$_}@$_[1,2]),@$_[3,4],0+sprintf("%.4f",$_->[5]) for @m; $stat{$lic}+=$nf; $stat{"$lic pieces"}++; push @rep,sprintf "%s%d %5d notes %4d fingers  %s | %s",$id,$k,scalar @m,$nf,$comp,$title } }
print "$_ $stat{$_}\n" for sort keys %stat; open my $R,'>','rep.txt'; print $R "$_\n" for @rep;
