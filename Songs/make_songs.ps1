# Writes the built-in beginner songs as MIDI files, next to this script.
# Run:  powershell -ExecutionPolicy Bypass -File Songs\make_songs.ps1
# Then:  perl Songs/add_sections.pl   (Hot Cross Buns and Ode to Joy have their sections in sections.txt)
#
# The tunes are traditional or old enough to be in the public domain; the arrangements were
# written for this app. To add a song, add it here, to CMakeLists.txt and to Source\BuiltInSongs.h.
#
# Notation: E4 is one beat, E4*2 two beats, r a rest, C3+G3 notes together, | ends a bar. C4 = middle C.
# Sections: bar number = name.

$songs = @(
@{ File='HotCrossBuns'; Bpm=90; Beats=4; Sections=[ordered]@{}
   Right='E4 D4 C4*2 | E4 D4 C4*2 | C4*.5 C4*.5 C4*.5 C4*.5 D4*.5 D4*.5 D4*.5 D4*.5 | E4 D4 C4*2 |
          E4 D4 C4*2 | E4 D4 C4*2 | C4*.5 C4*.5 C4*.5 C4*.5 D4*.5 D4*.5 D4*.5 D4*.5 | E4 D4 C4*2'
   Left ='C3*4 | C3*4 | C3*2 G3*2 | G3*2 C3*2 | C3*4 | C3*4 | C3*2 G3*2 | G3*2 C3*2' }

@{ File='MaryHadALittleLamb'; Bpm=100; Beats=4; Sections=[ordered]@{ 1='First line'; 5='Second line' }
   Right='E4 D4 C4 D4 | E4 E4 E4*2 | D4 D4 D4*2 | E4 G4 G4*2 | E4 D4 C4 D4 | E4 E4 E4 E4 | D4 D4 E4 D4 | C4*4'
   Left ='C3*4 | C3*4 | G3*4 | C3*4 | C3*4 | C3*4 | G3*4 | C3*4' }

@{ File='AuClairDeLaLune'; Bpm=100; Beats=4; Sections=[ordered]@{ 1='Part A'; 5='Part A again'; 9='Part B'; 13='Part A, last time' }
   Right='C4 C4 C4 D4 | E4*2 D4*2 | C4 E4 D4 D4 | C4*4 | C4 C4 C4 D4 | E4*2 D4*2 | C4 E4 D4 D4 | C4*4 |
          D4 D4 D4 D4 | A3*2 A3*2 | D4 C4 B3 A3 | G3*4 | C4 C4 C4 D4 | E4*2 D4*2 | C4 E4 D4 D4 | C4*4'
   Left ='C3*4 | C3*2 G3*2 | C3*2 G3*2 | C3*4 | C3*4 | C3*2 G3*2 | C3*2 G3*2 | C3*4 |
          D3*4 | D3*4 | D3*4 | B2*4 | C3*4 | C3*2 G3*2 | C3*2 G3*2 | C3*4' }

@{ File='LightlyRow'; Bpm=105; Beats=4; Sections=[ordered]@{ 1='Part A'; 9='Part B'; 13='Part A again' }
   Right='G4 E4 E4*2 | F4 D4 D4*2 | C4 D4 E4 F4 | G4 G4 G4*2 | G4 E4 E4 E4 | F4 D4 D4 D4 | C4 E4 G4 G4 | E4*4 |
          D4 D4 D4 D4 | D4 E4 F4*2 | E4 E4 E4 E4 | E4 F4 G4*2 | G4 E4 E4*2 | F4 D4 D4*2 | C4 E4 G4 G4 | C4*4'
   Left ='C3*4 | G3*4 | C3*4 | C3*4 | C3*4 | G3*4 | C3*4 | C3*4 |
          G3*4 | G3*4 | C3*4 | C3*4 | C3*4 | G3*4 | C3*2 G3*2 | C3*4' }

@{ File='TwinkleTwinkle'; Bpm=95; Beats=4; Sections=[ordered]@{ 1='Part A'; 5='Part B'; 9='Part A again' }
   Right='C4 C4 G4 G4 | A4 A4 G4*2 | F4 F4 E4 E4 | D4 D4 C4*2 | G4 G4 F4 F4 | E4 E4 D4*2 | G4 G4 F4 F4 | E4 E4 D4*2 |
          C4 C4 G4 G4 | A4 A4 G4*2 | F4 F4 E4 E4 | D4 D4 C4*2'
   Left ='C3*4 | F3*2 E3*2 | D3*2 C3*2 | G3*2 C3*2 | E3*2 D3*2 | C3*2 G3*2 | E3*2 D3*2 | C3*2 G3*2 |
          C3*4 | F3*2 E3*2 | D3*2 C3*2 | G3*2 C3*2' }

@{ File='FrereJacques'; Bpm=100; Beats=4; Sections=[ordered]@{ 1='Lines 1 and 2'; 5='Lines 3 and 4' }
   Right='C4 D4 E4 C4 | C4 D4 E4 C4 | E4 F4 G4*2 | E4 F4 G4*2 |
          G4*.5 A4*.5 G4*.5 F4*.5 E4 C4 | G4*.5 A4*.5 G4*.5 F4*.5 E4 C4 | C4 G3 C4*2 | C4 G3 C4*2'
   Left ='C3*2 G3*2 | C3*2 G3*2 | C3*2 G3*2 | C3*2 G3*2 | C3*2 G3*2 | C3*2 G3*2 | C3*4 | C3*4' }

@{ File='LondonBridge'; Bpm=105; Beats=4; Sections=[ordered]@{ 1='First line'; 5='Second line' }
   Right='G4*1.5 A4*.5 G4 F4 | E4 F4 G4*2 | D4 E4 F4*2 | E4 F4 G4*2 | G4*1.5 A4*.5 G4 F4 | E4 F4 G4*2 | D4*2 G4*2 | E4 C4*3'
   Left ='C3+E3*4 | C3+E3*4 | D3+G3*4 | C3+E3*4 | C3+E3*4 | C3+E3*4 | D3+G3*4 | C3+E3*4' }

@{ File='WhenTheSaints'; Bpm=130; Beats=4; Sections=[ordered]@{ 1='Lines 1 and 2'; 5='Line 3'; 9='Line 4'; 13='Last line' }
   Right='r C4 E4 F4 | G4*4 | r C4 E4 F4 | G4*4 | r C4 E4 F4 | G4*2 E4*2 | C4*2 E4*2 | D4*4 |
          r E4 E4 D4 | C4*3 C4 | E4*2 G4 G4 | G4 F4*3 | r*2 E4 F4 | G4*2 E4*2 | C4*2 D4*2 | C4*4'
   Left ='r*4 | C3+G3*4 | C3+G3*4 | C3+G3*4 | C3+G3*4 | C3+G3*4 | C3+G3*4 | D3+G3*4 |
          C3+G3*4 | C3+G3*4 | C3+E3*4 | F3+A3*4 | F3+A3*4 | C3+G3*4 | C3+G3*2 D3+G3*2 | C3+E3*4' }

@{ File='JingleBells'; Bpm=120; Beats=4; Sections=[ordered]@{ 1='First half'; 9='Second half' }
   Right='E4 E4 E4*2 | E4 E4 E4*2 | E4 G4 C4*1.5 D4*.5 | E4*4 | F4 F4 F4*1.5 F4*.5 | F4 E4 E4 E4*.5 E4*.5 | E4 D4 D4 E4 | D4*2 G4*2 |
          E4 E4 E4*2 | E4 E4 E4*2 | E4 G4 C4*1.5 D4*.5 | E4*4 | F4 F4 F4*1.5 F4*.5 | F4 E4 E4 E4*.5 E4*.5 | G4 G4 F4 D4 | C4*4'
   Left ='C3*2 G3*2 | C3*2 G3*2 | C3*2 G3*2 | C3*2 G3*2 | F3*2 A3*2 | C3*2 G3*2 | D3*2 A3*2 | G3*2 D3*2 |
          C3*2 G3*2 | C3*2 G3*2 | C3*2 G3*2 | C3*2 G3*2 | F3*2 A3*2 | C3*2 G3*2 | G3*2 D3*2 | C3*4' }

@{ File='AmazingGrace'; Bpm=80; Beats=3; Sections=[ordered]@{ 1='First half'; 9='Second half' }
   Right='r*2 G3 | C4*2 E4*.5 C4*.5 | E4*2 D4 | C4*2 A3 | G3*2 G3 | C4*2 E4*.5 C4*.5 | E4*2 D4 | G4*3 |
          r*2 E4 | G4*2 E4*.5 C4*.5 | E4*2 D4 | C4*2 A3 | G3*2 G3 | C4*2 E4*.5 C4*.5 | E4*2 D4 | C4*3'
   Left ='r*3 | C3+E3*3 | C3+E3*3 | C3+F3*3 | C3+E3*3 | C3+E3*3 | C3+E3*3 | D3+G3*3 |
          G3*3 | C3+E3*3 | C3+E3*3 | C3+F3*3 | C3+E3*3 | C3+E3*3 | D3+G3*3 | C3+E3*3' }
)

$ticks = 480
$steps = @{ C=0; D=2; E=4; F=5; G=7; A=9; B=11 }

function Get-VarLength([int]$n) {
    $out = @($n -band 127)
    while ($n = $n -shr 7) { $out = @(($n -band 127) -bor 128) + $out }
    $out
}

function Get-BigEndian([int]$n, [int]$size) { for ($i = $size - 1; $i -ge 0; $i--) { ($n -shr (8 * $i)) -band 255 } }

# events: tick, order at the same tick (note-offs first), bytes
function Get-Track($events) {
    $bytes = @(); $last = 0
    foreach ($e in ($events | Sort-Object { $_.Tick }, { $_.Order })) {
        $bytes += Get-VarLength ($e.Tick - $last)
        $bytes += $e.Bytes
        $last = $e.Tick
    }
    $bytes += 0, 0xFF, 0x2F, 0
    [Text.Encoding]::ASCII.GetBytes('MTrk') + (Get-BigEndian $bytes.Count 4) + $bytes
}

function Get-Meta([int]$type, [string]$text) {
    $t = [Text.Encoding]::ASCII.GetBytes($text)
    @(0xFF, $type) + (Get-VarLength $t.Count) + $t
}

function Get-Hand($song, $name, $channel, $velocity) {
    $events = @(@{ Tick=0; Order=0; Bytes=(Get-Meta 3 "$name hand") })
    $bar = 0
    foreach ($text in ($song[$name] -split '\|')) {
        $at = 0.0
        foreach ($token in (-split $text)) {
            if ($token -cnotmatch '^(r|[A-G]#?\d(?:\+[A-G]#?\d)*)(?:\*([\d.]+))?$') { throw "$($song.File), $name hand, bar $($bar + 1): cannot read '$token'" }
            $what = $Matches[1]
            $beats = if ($Matches[2]) { [double]::Parse($Matches[2], [Globalization.CultureInfo]::InvariantCulture) } else { 1.0 }
            $on = [int](($bar * $song.Beats + $at) * $ticks); $off = [int]($on + $beats * $ticks)
            if ($what -cne 'r') {
                foreach ($n in ($what -split '\+')) {
                    $pitch = $steps[$n.Substring(0, 1)] + $(if ($n.Contains('#')) { 1 } else { 0 }) + 12 * ([int]$n.Substring($n.Length - 1) + 1)
                    $events += @{ Tick=$on;  Order=2; Bytes=@((0x90 + $channel), $pitch, $velocity) }
                    $events += @{ Tick=$off; Order=1; Bytes=@((0x80 + $channel), $pitch, 0) }
                }
            }
            $at += $beats
        }
        if ($at -ne $song.Beats) { throw "$($song.File), $name hand, bar $($bar + 1): has $at beats, not $($song.Beats)" }
        $bar++
    }
    @{ Bars=$bar; Track=(Get-Track $events) }
}

foreach ($song in $songs) {
    $right = Get-Hand $song 'Right' 0 84
    $left  = Get-Hand $song 'Left'  1 64
    if ($right.Bars -ne $left.Bars) { throw "$($song.File): right hand has $($right.Bars) bars, left has $($left.Bars)" }
    $setup = @(
        @{ Tick=0; Order=0; Bytes=@(0xFF, 0x51, 3) + (Get-BigEndian ([int](60000000 / $song.Bpm)) 3) }
        @{ Tick=0; Order=0; Bytes=@(0xFF, 0x58, 4, $song.Beats, 2, 24, 8) })
    foreach ($b in $song.Sections.GetEnumerator()) { $setup += @{ Tick=([int]$b.Key - 1) * $song.Beats * $ticks; Order=1; Bytes=(Get-Meta 6 $b.Value) } }
    $file = [Text.Encoding]::ASCII.GetBytes('MThd') + (Get-BigEndian 6 4) + (Get-BigEndian 1 2) + (Get-BigEndian 3 2) + (Get-BigEndian $ticks 2)
    $file += (Get-Track $setup) + $right.Track + $left.Track
    [IO.File]::WriteAllBytes((Join-Path $PSScriptRoot "$($song.File).mid"), [byte[]]$file)
    "$($song.File).mid  $($right.Bars) bars"
}
