# Falling Notes: handoff from a Claude chat (Dec 22, 2026)

## Goal
A piano learning app: standalone desktop app (JUCE, C++), with a built-in song library
from beginner to expert. Intended to help people learn; open source under AGPLv3 (see LICENSE).

## Decisions so far
- Library: users bring their own MIDI, plus public domain pieces (own or properly licensed
  arrangements). Do not ship modern copyrighted songs.
- Must work when a MIDI file does not separate left and right hands.
- A song is one MIDI file, or two: left hand and right hand (Source/HandFiles.h). The owner does not want
  a way to choose tracks in files with more than two; the two busiest are the hands.
- Users should be able to load a piano VST.
- The Max for Live device in max-device/ is the testbed for new ideas. A JUCE plugin
  version may replace it later.
- Owner is on Windows. Ableton Live Suite user.

## State of the app (version 0.1)
Builds and runs on Windows (Visual Studio 2026, CMake). The owner has used Wait for me with a
MIDI keyboard and loaded VST3 plugins. ASIO and reopening a real plugin with its saved settings
are unconfirmed. Hand splitting matches the JavaScript version (92.6% on one song).
Done: MIDI open, falling notes, hand auto-split and click-to-switch, play/speed, hand select,
mute my part, arrow-key note stepping, Wait for me, built-in pianos, VST3/AU load
from a list of installed plugins, volume (0 to 400%), song library window, saved plugin settings,
last piano and volume reopened at start, section buttons, section and 2-bar looping,
memory test and timed test (grading matches the device on 600 random performances each, except that
notes hit just before stopping a timed test count in the total). Key times allow for output latency.
Progress for each song (Source/Progress.h): each whole playthrough with Play, Wait for me or a test is marked and saved. A run is
only compared with ones of the same kind and hands that were at least as fast. Practice time counts while keys are being played.
With both hands, each gets its own score; a wrong key goes to the hand with the nearest written note (handOfWrongKey).
Switched hands are saved there too, by start and pitch (HandFix), and put back when the song is opened.
Metronome while practicing (Engine::click), with a count-in that the audio side ends exactly in time.
3 second countdown before Play, result card with fireworks at the end, practice session timer that never interrupts playing.
Finger numbers and hands overlay, each with a switch. The device still has its own, older fingering method.

Velocity range slider for the player's own keys (softest and hardest, spread evenly between).
The song's sustain pedal (controller 64) lengthens the song's own notes (Note::ring), so that it does not
affect the player's keys. It is shown at the right, and is never required.
Five colour themes (Source/Theme.h), glow, sparks and smoke (Source/Effects.h), each effect with a switch.
Drawing measured at 60 frames a second with 1,480 sparks on the owner's PC.

41 built-in songs. The 30 medium, hard and expert ones are public domain Mutopia Project files, adapted by
Songs/convert_classics.pl (credits in Songs/CREDITS.md). Check the license in each source file before adding more.
Songs can change tempo (Song::bpmAt) and have bars that are not whole beats (3/8, 9/8). A change of time signature
partway through is not supported: the last one is used for the whole song.

Scales (Source/Scales.h): made as songs, progress kept under "scale:" names. Fingers are the usual textbook ones, set as printed.
Melodic minor is left out: its fingers differ going up and coming down.

Built-in pianos (Source/Pianos.h): Bright grand, Dark grand and Soft felt are one set of recordings (Salamander Grand Piano V3, CC BY 3.0:
keep the credit in Piano/CREDITS.md, README and the piano panel) with different filters, velocity layers and reverb. 8 MB in the app, 146 MB
of memory while used, freed when a plugin loads. Always measure at full velocity too: the owner plays loud (62 to 127) and heard crackling
when only 0.7 was measured. Source/Limiter.h is last in the chain, after the volume, for plugins too. Voiced by measuring only: adjust PianoStyle::all() to the owner's ears.

Learning by heart (Source/Fading.h): scales only, as a first try before songs. Notes fade in five levels, changed automatically with
a manual override. Hints only when asked for, never by themselves (owner's choice). A hidden note must not be given away by
the other hand, a lit key, sparks or the hands overlay. Ideas for later: hide often missed notes more, a daily mix, speed steps.

Fingering: 11 built-in songs carry the fingers printed in their scores (Songs/fingerings.txt, 3,849 of them, stored as
"finger pitch number" text events). fingerHand keeps those and estimates the rest, from hand-written costs plus
weights learned from 10,328 printed fingers in 69 public domain scores (fingering/README.md). On 23 more pieces, kept out
of the learning, it matches 60.2% (52.9% with the costs alone; two pianists agree on about 71%). Better on 21 of the 23, but worse on
most of Hanon's exercises. Those 23 have now been looked at, so a new version needs fresh ones for a fair test.
Always check simple tunes too: learning from scores alone dropped them from 97% to 83%, fixed with textbook examples.
Learned weights must not outweigh reach: chords wider than the fingers can stretch have a firm extra cost.
Trained models: the PIG dataset is for nonprofit academic use only, so do not use models trained on it.

## Still to port from max-device/falling_notes.js
Nothing from the original list. The device also has zoom, octave shift, a hit/miss score while
playing, choosing which track is which hand (not wanted in the app), and hiding a hand; the app does not.

## Also not built
plugin target.

## Behaviour the owner asked for
- Wait for me advances only when all notes are held together, freshly pressed, with no
  wrong key held.
- Left/right arrows move one note or chord, not a bar or section.
- Picking a section then Play starts from that section. (App: if a section is looping, the loop
  moves to the one picked. The device turns looping off.)
- Hiding a hand should also silence it (device behaviour).
- The view stays the same: always the whole piano (size chosen in Settings, 88 by default), never zoomed to fit the song,
  and turning the hands off must not change the size of keys or notes (Source/PianoSize.h).
- Hands overlay must be possible to turn off.
- The hands' fingers have fixed lengths: only the spread and the angle of the hand change (Source/HandOverlay.h).
- Held keys keep sounding until released, even when Wait for me moves on.
- Never scan plugins by opening them: many are effects, and opening one can bring up its own windows.
  List file names and open only the one picked.

## Notes
- User data: %APPDATA%\Falling Notes (settings.xml, used-plugins.txt, pianos\*.state, progress\*.json) and
  Documents\Falling Notes Songs.
- For automated checks start the app with --test: it opens normally but does not reopen the last
  piano, so no plugin is loaded.
- The build cannot replace the .exe while the app is open. Ask before closing it.
- max-device/build.py regenerates the .amxd. The device has not had automated tests inside Live.
- Note names: the app uses C4 = middle C; the Ableton device uses C3.
