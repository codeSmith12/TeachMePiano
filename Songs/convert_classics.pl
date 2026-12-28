# Makes the medium, hard and expert songs from MIDI files of the Mutopia Project (see CREDITS.md).
# Run:  perl Songs/convert_classics.pl folder-with-the-downloaded-files
# Then:  perl Songs/add_sections.pl   (puts the named sections back in)
#
# What it changes: names the two hands, sets a playable tempo where the file had none, adds a rest before
# an upbeat so that bars line up, plays first and second endings in the right order, moves notes that were
# printed on the other hand's staff, drops doubled notes, and evens out hands that are far apart in loudness. It never changes a pitch.
# Fingers printed in the scores are in fingerings.txt (song, beat, pitch, hand, finger) and go in as text events.
#
# Each line: our file name, theirs, level, title, tempo, rest before the start, and the parts to play
# in order (from-to, in quarter notes) if there are first and second endings. Tempo is in quarter notes
# a minute; 0 keeps the file's own.
use strict; use warnings;
my @songs = (
 ['OldFrenchSong',      '16OldFrenchSong',               'Medium', 'Old French Song (Tchaikovsky)',                   0, 1.5],
 ['ForeignLands',       'SchumannOp15No01',              'Medium', 'Of Foreign Lands and Peoples (Schumann)',         0, 0],
 ['BurgmullerArabesque','25EF-02',                       'Medium', 'Arabesque (Burgmuller)',                          0, 0, '0-20 4-18 20-54 22-52 54-'],
 ['PreludeInC',         'wtk1-prelude1',                 'Medium', 'Prelude in C (Bach)',                            66, 0],
 ['Gymnopedie1',        'gymnopedie_1',                  'Medium', 'Gymnopedie No. 1 (Satie)',                       72, 0, '0-117 0-93 117-'],
 ['PreludeInA',         'Chop-28-7',                     'Medium', 'Prelude in A, Op. 28 No. 7 (Chopin)',            80, 2],
 ['PreludeInEMinor',    'Chop-28-4',                     'Medium', 'Prelude in E minor, Op. 28 No. 4 (Chopin)',       0, 3],
 ['BurgmullerBallade',  '25EF-15',                       'Medium', 'Ballade (Burgmuller)',                          144, 0],
 ['SonatinaMinuet',     'LVB_Sonate_49no2_2',            'Medium', 'Minuet from Sonata No. 20 (Beethoven)',           0, 2],
 ['FurElise',           'fur_Elise_WoO59',               'Medium', 'Fur Elise (Beethoven)',                           0, 1, '0-12 0-11 12-34.5 13.5-33 34.5-'],

 ['Entertainer',        'entertainer',                   'Hard',   'The Entertainer (Joplin)',                        0, 0],
 ['WaltzInBMinor',      'w10-h-moll-cfi',                'Hard',   'Waltz in B minor, Op. 69 No. 2 (Chopin)',         0, 2, '0-193 97-190 193-'],
 ['TurkishMarch',       'KV331_3_RondoAllaTurca',        'Hard',   'Turkish March (Mozart)',                        126, 1, '0-192 176-191 192-'],
 ['RaindropPrelude',    'Chop-28-15',                    'Hard',   'Raindrop Prelude, Op. 28 No. 15 (Chopin)',        0, 0],
 ['PathetiqueAdagio',   'pathetique-2',                  'Hard',   'Pathetique Sonata, 2nd movement (Beethoven)',     0, 0],
 ['DebussyArabesque',   'debussy_Arabesque_1',           'Hard',   'Arabesque No. 1 (Debussy)',                     104, 0],
 ['MapleLeafRag',       'maple',                         'Hard',   'Maple Leaf Rag (Joplin)',                       100, 1.5],
 ['ClairDeLune',        'debussy_Ste_Bergamesq_Clair',   'Hard',   'Clair de Lune (Debussy)',                        78, 0],
 ['PathetiqueRondo',    'pathetique-3',                  'Hard',   'Pathetique Sonata, 3rd movement (Beethoven)',   200, 2.5],
 ['ImpromptuInEFlat',   'SchubertF-D899-2-Impromptu',    'Hard',   'Impromptu in E flat, Op. 90 No. 2 (Schubert)',    0, 0, '9-'],

 ['EtudeOp25No2',       'PS-chopin-25-02',               'Expert', 'Etude Op. 25 No. 2, The Bees (Chopin)',           0, 3],
 ['EtudeOp25No1',       'chopin-op-25-01',               'Expert', 'Etude Op. 25 No. 1, Aeolian Harp (Chopin)',       0, 3],
 ['EtudeOp10No9',       'chopin-op-10-09-wfi',           'Expert', 'Etude Op. 10 No. 9 (Chopin)',                     0, 0],
 ['FantaisieImpromptu', 'chopin_fantaisie-impromptu',    'Expert', 'Fantaisie-Impromptu (Chopin)',                    0, 0],
 ['RevolutionaryEtude', 'op-10-12-wfi',                  'Expert', 'Revolutionary Etude, Op. 10 No. 12 (Chopin)',     0, 0],
 ['BlackKeyEtude',      'chp-10-05',                     'Expert', 'Black Key Etude, Op. 10 No. 5 (Chopin)',        116, 0],
 ['AppassionataFinale', 'LVB_Sonate_57_3',               'Expert', 'Appassionata Sonata, 3rd movement (Beethoven)',   0, 0],
 ['EtudeOp10No2',       '10-02-i',                       'Expert', 'Etude Op. 10 No. 2, Chromatic (Chopin)',          0, 0],
 ['EtudeOp10No1',       'chp-10-01',                     'Expert', 'Etude Op. 10 No. 1, Waterfall (Chopin)',          0, 0],
 ['Ballade4',           'ballade-4',                     'Expert', 'Ballade No. 4 (Chopin)',                         72, 0],
);

# Notes printed on the other hand's staff. Gets [start, length, pitch, hand] in quarter notes, 0 = right hand.
my %fix = (
 # the left hand plays the bass, then jumps up to the chords
 Gymnopedie1  => sub { my $n = shift; my $bar = int ($n->[0] / 3 + .001); my $in = $n->[0] - 3 * $bar;
                       $n->[3] = 1 if $in > .9 && (abs ($n->[1] - 2) < .15 || (($bar == 37 || $bar == 45) && $n->[1] < 1.1)); },
 # the right hand plays every broken chord; the left only the long low notes
 EtudeOp10No1 => sub { my ($n, $all) = @_; my $on = $n->[0] - int ($n->[0] + .001) < .1;
                       my ($bass) = grep { $_->[3] == 1 && $_->[1] >= .3 && abs ($_->[0] - $n->[0]) < .01 && $_->[2] == $n->[2] - 12 } @$all;
                       # the file swaps two lengths where the right hand strikes a key the left is holding
                       if ($n->[3] == 1 && $on && $n->[1] < .3 && $bass) { $n->[1] = $bass->[1] }
                       elsif ($n->[1] < .3 || ! $on) { $n->[3] = 0; $n->[1] = .25 if $n->[1] > .3 } },
);

my $from = shift or die "usage: perl convert_classics.pl folder\n";
(my $here = $0) =~ s{[^/\\]*$}{};
$here ||= './';
my %printed;
if (open my $f, '<', "${here}fingerings.txt") { while (<$f>) { my ($song, @x) = split; push @{ $printed{$song} }, [@x] if @x == 4 } }
for (@songs) { convert (@$_) }

sub convert
{
    my ($name, $theirs, $level, $title, $bpm, $rest, $parts) = @_;
    my ($file) = grep { /(^|[\/\\]|__)\Q$theirs\E\.mid$/ } glob ("\"$from/*.mid\"");
    die "$theirs.mid is not in $from\n" unless $file;
    open my $in, '<:raw', $file or die; my $d = do { local $/; <$in> }; close $in;
    my ($tracks, $div) = unpack 'x10nn', $d;
    my $p = 8 + unpack ('x4N', $d);
    my (@hands, @tempo, @pedal, %seen, $meter);
    for my $t (1 .. $tracks)
    {
        my $len = unpack 'N', substr $d, $p + 4, 4;
        my $e = substr $d, $p + 8, $len; $p += 8 + $len;
        my ($i, $at, $status, $down, %on, @notes) = (0, 0, 0);
        my $number = sub { my $v = 0; my $b; do { $b = ord substr $e, $i++, 1; $v = $v * 128 + ($b & 127) } while $b & 128; $v };
        while ($i < $len)
        {
            $at += $number->();
            my $b = ord substr $e, $i, 1;
            if ($b & 128) { $i++ } else { $b = $status }
            if ($b == 255)
            {
                my $kind = ord substr $e, $i++, 1; my $l = $number->(); my $x = substr $e, $i, $l; $i += $l;
                push @tempo, [$at / $div, 6e7 / hex unpack 'H*', $x] if $kind == 0x51 && ! $seen{$at}++;
                $meter ||= $x if $kind == 0x58;
            }
            elsif ($b >= 240) { $i += $number->() }
            else
            {
                $status = $b; my $h = $b >> 4; my $ch = $b & 15;
                my ($x, $y) = unpack 'CC', substr $e, $i, 2; $i += $h == 12 || $h == 13 ? 1 : 2;
                if ($h == 9 && $y) { push @{ $on{"$ch.$x"} }, [$at / $div, $y] }
                elsif ($h == 8 || $h == 9) { if (my $o = pop @{ $on{"$ch.$x"} || [] }) { push @notes, [$o->[0], $at / $div - $o->[0], $x, 0, $o->[1]] } }
                elsif ($h == 11 && $x == 64)
                {
                    if ($y >= 64) { $down //= $at / $div }
                    elsif (defined $down) { push @pedal, [$down, $at / $div] if $at / $div > $down; undef $down }
                }
            }
        }
        push @hands, \@notes if @notes;
    }
    die "$theirs: expected two hands\n" unless @hands == 2;
    my @mean = map { my $s = 0; $s += $_->[2] for @$_; $s / @$_ } @hands;
    @hands = reverse @hands if $mean[0] < $mean[1];
    $_->[3] = 1 for @{ $hands[1] };
    my @notes = map { @$_ } @hands;
    if ($fix{$name}) { $fix{$name}->($_, \@notes) for @notes }

    share (\@notes);
    balance (\@notes);

    # one tempo, or the file's changes scaled to ours
    @tempo = sort { $a->[0] <=> $b->[0] } @tempo;
    @tempo = ([0, $bpm]) if $bpm;
    @tempo = ([0, 60]) unless @tempo;

    # put the parts in playing order
    my (@out, @newTempo, @newPedal); my $to = $rest;
    for my $part (split ' ', $parts || '0-')
    {
        my ($a, $b) = split /-/, $part; $b = 1e9 unless defined $b && $b ne '';
        # a grace note just before the beat belongs to the part that follows
        my $key = sub { my $n = shift; my $next = int ($n->[0] + 1); $n->[1] < .13 && $next - $n->[0] < .13 && $next == $_[0] ? $next : $n->[0] };
        for my $n (@notes) { my $k = $key->($n, $a) == $a ? $a : $key->($n, $b); push @out, [$n->[0] - $a + $to, @$n[1 .. 4]] if $k >= $a - .001 && $k < $b - .001 }
        my $first = 1; my @here = grep { $_->[0] <= $a } @tempo;
        push @newTempo, [@newTempo ? $to : 0, $here[-1][1]] if @here;
        push @newTempo, [$_->[0] - $a + $to, $_->[1]] for grep { $_->[0] > $a && $_->[0] < $b } @tempo;
        for (@pedal) { my $s = $_->[0] < $a ? $a : $_->[0]; my $e = $_->[1] > $b ? $b : $_->[1]; push @newPedal, [$s - $a + $to, $e - $a + $to] if $e > $s }
        $to += $b - $a;
    }
    my @tidyTempo; for (@newTempo) { push @tidyTempo, $_ if ! @tidyTempo || abs ($tidyTempo[-1][1] - $_->[1]) > .5 }

    # one key can only be struck once at a time by a hand
    my @hand = ([], []); my $dropped = 0;
    for my $n (sort { $a->[0] <=> $b->[0] || $a->[2] <=> $b->[2] || $b->[1] <=> $a->[1] } @out)
    {
        my ($last) = grep { $_->[2] == $n->[2] } reverse @{ $hand[$n->[3]] };
        if ($last && $n->[0] - $last->[0] < .02) { ++$dropped; next }
        $last->[1] = $n->[0] - $last->[0] if $last && $last->[0] + $last->[1] > $n->[0];
        push @{ $hand[$n->[3]] }, $n;
    }
    # join overlapping pedals
    my @joined; for (sort { $a->[0] <=> $b->[0] } @newPedal) { if (@joined && $_->[0] < $joined[-1][1]) { $joined[-1][1] = $_->[1] if $_->[1] > $joined[-1][1] } else { push @joined, [@$_] } }

    my $ticks = 480;
    my $track = sub
    {
        my ($called, @events) = @_; my $x = "\0\xff\x03" . chr (length $called) . $called; my $was = 0;
        for (sort { $a->[0] <=> $b->[0] || $a->[1] <=> $b->[1] } @events)
        {
            my $at = $_->[0]; my $gap = $at - $was; $was = $at;
            my $v = chr ($gap & 127); while ($gap >>= 7) { $v = chr (128 | $gap & 127) . $v }
            $x .= $v . $_->[2];
        }
        $x .= "\0\xff\x2f\0"; "MTrk" . pack ('N', length $x) . $x
    };
    my $tick = sub { int ($_[0] * $ticks + .5) };
    my @head = map { [$tick->($_->[0]), 1, "\xff\x51\x03" . substr pack ('N', int (6e7 / $_->[1] + .5)), 1] } @tidyTempo;
    unshift @head, [0, 0, "\xff\x58\x04$meter"] if $meter;
    my @body = ([], []);
    for my $h (0, 1) { for (@{ $hand[$h] }) {
        my ($s, $e) = ($tick->($_->[0]), $tick->($_->[0] + $_->[1])); $s = 0 if $s < 0; $e = $s + 1 if $e <= $s;
        push @{ $body[$h] }, [$s, 2, pack 'CCC', 0x90, $_->[2], $_->[4]], [$e, 0, pack 'CCC', 0x80, $_->[2], 0] } }
    push @{ $body[1] }, [$tick->($_->[0]), 1, "\xb0\x40\x7f"], [$tick->($_->[1]), 0, "\xb0\x40\0"] for @joined;
    for (@{ $printed{$name} || [] }) { my $text = "finger $_->[1] $_->[3]"; push @{ $body[$_->[2]] }, [$tick->($_->[0]), 1, "\xff\x01" . chr (length $text) . $text] }
    open my $o, '>:raw', "$here$name.mid" or die "$name: $!";
    print $o "MThd", pack ('Nnnn', 6, 1, 3, $ticks), $track->($title, @head), $track->('Right hand', @{ $body[0] }), $track->('Left hand', @{ $body[1] });
    close $o or die;
    printf "%-20s %-6s right %4d  left %4d  dropped %3d  pedal %3d  tempos %s\n", $name, $level, scalar @{ $hand[0] }, scalar @{ $hand[1] }, $dropped, scalar @joined, join ' ', map { sprintf '%.0f', $_->[1] } @tidyTempo;
}

# In some files a printed "soft" went to one hand only and was never taken back, so that hand could hardly be heard
# for the rest of the song. No hand is more than 15 softer than what the other one played last.
sub balance
{
    my $notes = shift;
    my @by = map { my $h = $_; [sort { $a->[0] <=> $b->[0] } grep { $_->[3] == $h } @$notes] } 0, 1;
    my @new;
    for my $h (0, 1)
    {
        my $other = $by[1 - $h]; next unless @$other; my $i = 0;
        for my $n (@{ $by[$h] })
        {
            ++$i while $i < $#$other && $other->[$i + 1][0] <= $n->[0] + .02;
            push @new, [$n, $other->[$i][4] - 15] if $n->[4] < $other->[$i][4] - 15;
        }
    }
    $_->[0][4] = $_->[1] for @new;
}

# Chords too wide for one hand, where the score prints both hands on one staff: gives the part that is
# out of reach to the other hand, if that hand is free to take it.
sub share
{
    my $notes = shift; my %at;
    push @{ $at{sprintf '%d %.2f', $_->[3], $_->[0]} }, $_ for @$notes;
    for my $chord (values %at)
    {
        my $h = $chord->[0][3]; my $when = $chord->[0][0]; my $up = $h ? 1 : -1;
        my @c = sort { $up * ($a->[2] <=> $b->[2]) } @$chord;           # from the hand's own side outwards
        next if abs ($c[-1][2] - $c[0][2]) <= 16;
        my @busy = map { $_->[2] } grep { $_->[3] != $h && $_->[0] < $when + .02 && $_->[0] + $_->[1] > $when + .02 } @$notes;
        my $keep;
        for my $k (1 .. $#c)
        {
            my @there = sort { $a <=> $b } @busy, map { $_->[2] } @c[$k .. $#c];
            if (abs ($c[$k - 1][2] - $c[0][2]) <= 12 && $there[-1] - $there[0] <= 12) { $keep = $k; last }
        }
        next unless $keep;
        $keep = 2 if $keep == 1 && @c > 2 && abs ($c[1][2] - $c[0][2]) == 12;     # octaves stay in one hand
        $_->[3] = 1 - $h for @c[$keep .. $#c];
    }
}
