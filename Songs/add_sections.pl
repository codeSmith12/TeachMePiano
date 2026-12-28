# Puts the sections of sections.txt into the songs, as markers. Run it again after changing that file, or after
# convert_classics.pl or make_songs.ps1:  perl Songs/add_sections.pl
# It replaces the markers a song has, and changes nothing else.
use strict; use warnings;
(my $here = $0) =~ s{[^/\\]*$}{}; $here ||= './';
my (%sections, @order);
open my $f, '<', "${here}sections.txt" or die "sections.txt: $!";
while (<$f>)
{
    s/\s+$//; next if /^#/ || $_ eq '';
    /^(\w+) (\d+)(?:\+([\d.]+))? (.+)$/ or die "cannot read: $_\n";
    push @order, $1 unless $sections{$1};
    push @{ $sections{$1} }, [$2, $3 || 0, $4];
}
for my $song (@order)
{
    open my $in, '<:raw', "$here$song.mid" or die "$song: $!"; my $d = do { local $/; <$in> }; close $in;
    my $ticks = unpack 'x12n', $d;
    my $len = unpack 'x18N', $d;
    my $e = substr $d, 22, $len;                    # the first track
    my ($i, $at, $status, $bar) = (0, 0, 0, 4);
    my @events;                                     # when, bytes
    my $number = sub { my $v = 0; my $b; do { $b = ord substr $e, $i++, 1; $v = $v * 128 + ($b & 127) } while $b & 128; $v };
    while ($i < $len)
    {
        $at += $number->();
        my $from = $i; my $b = ord substr $e, $i, 1;
        if ($b >= 240)
        {
            $i++; my $kind = $b == 255 ? ord substr $e, $i++, 1 : 0;
            my $l = $number->(); my $x = substr $e, $i, $l; $i += $l;
            $bar = 4 * ord ($x) / 2 ** ord (substr $x, 1, 1) if $kind == 0x58;
            push @events, [$at, substr $e, $from, $i - $from] unless $kind == 6;
            next;
        }
        if ($b & 128) { $status = $b; $i++; $from++ }
        $i += ($status >> 4) == 12 || ($status >> 4) == 13 ? 1 : 2;
        push @events, [$at, chr ($status) . substr $e, $from, $i - $from];
    }
    my $was = -1;
    for (@{ $sections{$song} })
    {
        my ($n, $beat, $name) = @$_; my $when = int ((($n - 1) * $bar + $beat) * $ticks + .5);
        die "$song: $name is not after the one before\n" if $when <= $was || $beat >= $bar; $was = $when;
        # before the notes that start with it, and before the end of the track, which may have to move
        my $k = 0; ++$k while $k < $#events && ($events[$k][0] < $when || $events[$k][0] == $when && ord ($events[$k][1]) == 255);
        splice @events, $k, 0, [$when, "\xff\x06" . chr (length $name) . $name];
        $events[-1][0] = $when if $events[-1][0] < $when;
    }
    my $x = ''; $was = 0;
    for (@events)
    {
        my $gap = $_->[0] - $was; $was = $_->[0];
        my $v = chr ($gap & 127); while ($gap >>= 7) { $v = chr (128 | $gap & 127) . $v }
        $x .= $v . $_->[1];
    }
    open my $o, '>:raw', "$here$song.mid" or die "$song: $!";
    print $o substr ($d, 0, 18), pack ('N', length $x), $x, substr $d, 22 + $len;
    close $o or die;
    printf "%-20s %d sections\n", $song, scalar @{ $sections{$song} };
}
