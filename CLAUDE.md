# Falling Notes: handoff from a Claude chat (Dec 22, 2026)

## Goal
A piano learning app: standalone desktop app (JUCE, C++), with a built-in song library
from beginner to expert. Intended to help people learn; no plan to sell was stated as final.

## Decisions so far
- Library: users bring their own MIDI, plus public domain pieces (own or properly licensed
  arrangements). Do not ship modern copyrighted songs.
- Must work when a MIDI file does not separate left and right hands.
- Users should be able to load a piano VST.
- The Max for Live device in max-device/ is the testbed for new ideas. A JUCE plugin
  version may replace it later.
- Owner is on Windows. Ableton Live Suite user.

## State of the app (version 0.1)
Built and screenshot-tested on Linux only. Sound, MIDI keyboard, VST loading, ASIO and the
Windows build are untested. Hand splitting matches the JavaScript version (92.6% on one song).
Done: MIDI open, falling notes, hand auto-split and click-to-switch, play/speed, hand select,
mute my part, arrow-key note stepping, Wait for me, built-in placeholder tone, VST3/AU load.

## Still to port from max-device/falling_notes.js
Section buttons and section/2-bar looping; memory test; timed test (metronome, early/late);
estimated fingering and hand overlay. Suggested order: looping, then the two tests.

## Also not built
Song library, saving settings and hand corrections, real piano samples, plugin target.

## Behaviour the owner asked for
- Wait for me advances only when all notes are held together, freshly pressed, with no
  wrong key held.
- Left/right arrows move one note or chord, not a bar or section.
- Picking a section then Play starts from that section.
- Hiding a hand should also silence it (device behaviour).
- Hands overlay must be possible to turn off.

## Notes
- max-device/build.py regenerates the .amxd. The device has not had automated tests inside Live.
- Note names: the app uses C4 = middle C; the Ableton device uses C3.
