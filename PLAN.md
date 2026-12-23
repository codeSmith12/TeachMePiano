# Falling Notes: plan for the next features

Written 2026-12-23 for a coding agent with no other context. Read `CLAUDE.md` first: it holds the owner's decisions
and the behaviour they asked for, and it wins over this file. The order below is the suggested order. Do one feature
at a time, show it to the owner, and ask before committing or pushing. The repo is public.

Defaults marked **(proposed)** were chosen by the previous agent, not the owner. Use them, but mention them.

## Before anything else

1. **Uncommitted work.** Run `git status`. When this was written, the built-in pianos (`Piano/`, `Source/Pianos.h`,
   `Source/PianoPanel.h`), the limiter (`Source/Limiter.h`) and the metronome (`Source/Engine.h`, `Source/Main.cpp`)
   were finished and tested but not committed. The owner had been asked and had not answered yet. Do not lose them.
2. **Ask how the pianos sound.** They were voiced by measuring, not by ear. The limiter cured the crackling. The owner
   found Soft felt slightly dull, so it was made clearer: ask if it is right now. Adjust `PianoStyle::all()`.
3. **Save the tests.** They are only in a temporary folder that Windows can clear:
   `C:\Users\bsmit\AppData\Local\Temp\claude\s\938139352257\scratchpad\hold` (`*.cpp`, and one folder for each with
   `a.rsp` and `go.bat`), started by `*.sh` one level up. Propose moving them to `tests/` as CMake targets, without the
   hard-coded paths. They build `Main.cpp` with `private` made public and drive the real window.

## How the project works

- C++17, JUCE 9.0.7, CMake, Visual Studio 2026, Windows. Build: `cmake --build build --config Release`.
- The .exe cannot be replaced while the app is open. Never close the owner's app: ask, or rename the running .exe and
  build beside it.
- No Python on this PC. Perl, Git Bash and PowerShell work.
- `Source/Main.cpp` holds the window and most behaviour (`MainComponent`). Logic without UI goes in its own header so
  that it can be tested alone: `Song.h`, `Grading.h`, `Progress.h`, `Fading.h`, `Scales.h`, `Pianos.h`, `Limiter.h`.
- Times are in beats. Hand 0 is right, 1 is left. `hands` is a bit mask: 1 right, 2 left, 3 both. C4 is middle C.
- The audio thread runs `Engine::getNextAudioBlock`. `Engine::lock` guards the song and the sound source.

What the features below can build on:

| Need | Already there |
|---|---|
| Open a song | `useSong (Song, id)`; the id is what progress is stored under (`built-in:Name`, `scale:Name`, or a file name) |
| Scores | `SongProgress::runs` (`Performance`: when, kind, hands, speed, level, right and wrong counts, `bars` that went wrong) |
| Weak bars | `SongProgress::weakBars (runs)`, worst first |
| Marking a run | `beginRun`, `countKey`, `countChord`, `followRun`, `finishRun`, `record`; runs while looping are **not** marked |
| Marking played keys | `gradeTimed (want, got, msPerBeat, stoppedAt, beatsPerBar)` in `Grading.h` |
| Looping | `Engine::setLoop (start, end)`, `setLoop (LoopMode)` |
| Hiding notes | `Fading` (levels) and `pickGaps`, `isHidden`, `giveHint` in `Main.cpp`; only for scales (`canFade`) |
| Result card | `showCard (ResultCard::Content)`, `celebrate (percent)` |
| Session timer | `startSession`, `followSession`, `endSession` |
| Metronome and count-in | `Engine::click`, `Engine::startAfter (beats)` |

## Rules for every feature

- Test the logic alone and in the real window. Take a screenshot at 1200 x 720 and look at it.
- Tests must not touch `%APPDATA%\Falling Notes` or listen to the owner's MIDI keyboard. The existing ones replace the
  settings folder name with "Falling Notes Test N" and remove the MIDI callback.
- Old progress files must still open. Read new fields defensively: a missing one once crashed the app in testing.
- Measure sound at full velocity too. The owner's keys send 62 to 127.
- Keep 60 frames a second in the expert songs.
- The first toolbar row is full at 1200 pixels. Do not let a new button push the notes down: use a menu, a panel, or
  the line with Timer and My progress (little room is left there too).
- Never change the size of keys and notes, and never interrupt someone who is playing.
- Update `README.md` and `CLAUDE.md`. Write user-facing text in plain, friendly words.

---

## 1. Practice my trouble spots

**Goal:** one press loops the bars that go wrong, starts slow, and speeds up as they get better.

**How it works**
- Find spots with `weakBars` for the hands being practiced. Join neighbouring bars, add one bar before as a lead-in,
  and limit a spot to about 4 bars **(proposed)**.
- For each spot: loop it at 60% speed. Two clean passes in a row (95% or better) add 10%; a rough pass (under 80%)
  takes off 10%, never below 40% **(proposed)**. The spot is done after two clean passes at 100%, or at the speed the
  owner had set. Then go to the next spot.
- Show "Bars 9-11, spot 1 of 3, 70% speed". Allow Skip and Stop. Put the old speed and loop back at the end.
- Finish with a card that says how each spot went, and offer to play the whole song.
- No scores yet: explain that one full playthrough is needed first. No weak bars: say so kindly.

**Where:** new `Source/Drill.h` (no UI) for choosing spots and for the speed rule. In `Main.cpp`, mark each pass around
the loop. The engine wraps the position, so notice the wrap, collect that pass's keys and call `gradeTimed` on the
loop's notes. Keys near the wrap can belong to either pass: a first note played slightly early arrives at the end of the
previous pass.

**Watch out for:** drill passes are not whole playthroughs, so keep them out of `runs`. Store when a spot was last
drilled and the speed reached in a new field.

**Entry points:** a button on the result card and in My progress, and the daily plan.

**Done when:** spots are right for made-up scores, including the first and last bar; speed goes up and down by the
rule; an early first note counts; stopping partway restores speed and loop.

## 2. Daily practice plan

**Goal:** press one button and get about 15 minutes of practice, chosen from what the owner has played.

**How it works**
- Length: 10, 15, 20 or 30 minutes; 15 is the default **(proposed)**.
- A plan has a warm-up scale (about 3 minutes), trouble spots in a current song (about 6), something from memory
  (about 3), and a song they enjoy (the rest). Leave out parts that do not apply, and give that time to the others.
- Choosing a scale: spaced repetition. After a good day, wait 1, 2, 4, 8, then 16 days; after a rough one, go back to 1.
  Add a new scale only when few are due, in the order of `Scale::all()`.
- Choosing a song: played in the last two weeks and not yet at 95%. For the enjoyable one: high scores and most time.
- Show the plan first, with a reason for each item ("last played 9 days ago"). Each item can be skipped or swapped.
- Move on only between playthroughs, never in the middle of one.
- A beginner with no history gets C major with the right hand, then an easy built-in song.

**Where:** new `Source/Plan.h` (no UI): takes all progress and today's date, returns items. `ProgressStore` needs a way
to list every saved song. The file's `song` field holds the id, but an id from the owner's own file has no path, so save
the path as well, and skip songs that no longer exist. Give the planner a clock and a random seed so it can be tested.

**Depends on:** feature 1. It can use the session timer for the clock.

**Done when:** tests with made-up histories cover no history, everything due, nothing due, missing files, and two plans
on the same day; the times add up to about the length chosen.

## 3. Download and installer

**Goal:** someone who has never built software can install and run the app.

- Windows first: Inno Setup, installed for the current user so that no administrator is needed **(proposed)**. Start menu
  entry, uninstaller, and an app icon (there is none yet: show the owner a few).
- Uninstalling must keep scores and songs unless the person chooses to delete them.
- Check on a clean PC without Visual Studio. Either link the C++ runtime statically or include it.
- GitHub Actions: build on every push; on a version tag, build the installer and make a **draft** release that the owner
  publishes. Start with version 0.2.0 **(proposed)**. The version is in `CMakeLists.txt` and in `App` in `Main.cpp`:
  keep it in one place.
- Include `LICENSE`, and credits from `Songs/CREDITS.md` and `Piano/CREDITS.md`. AGPLv3 also requires offering the exact
  source, so link the release tag. Add an About window with the version, licenses and credits. ASIO is used under GPLv3:
  check its current terms and trademark rules before the first release.
- Without a signing certificate, Windows SmartScreen warns people. Certificates cost money: ask the owner. Until then,
  explain the warning in the README.
- macOS is untested and needs a Mac, signing and notarization. Leave it for later.

**Done when:** the installer works on a clean Windows PC or virtual machine, updates over an older version, keeps user
data, and uninstalls cleanly.

## 4. Fading notes for songs

**Goal:** learn a song by heart, one section at a time, as with scales.

**Ask first** whether the owner likes the levels on scales, above all the step from half hidden to only the first note.

- `canFade()` now allows only `scale:` songs. Songs need a level for each section and hand choice, so extend the saved
  `fading` field without breaking files that have the current form.
- Practice one section as a loop. Mark each pass as in feature 1, and share that code.
- For songs, hide moments by musical groups **(proposed)**: level 2 single moments, level 3 half-bars or whole bars,
  level 4 all but the first beat of each bar, level 5 everything.
- When neighbouring sections reach level 5, offer to join them. End with the whole song from memory.
- Hidden notes must not be given away by lit keys, sparks, finger numbers, the hands overlay or the other hand. The
  scales test compares two scales at level 5 pixel by pixel: do the same here.
- Hints only when asked for (owner's choice).

## 5. Chords, arpeggios and melodic minor

- Follow `Source/Scales.h`: made as songs, fingers set as `printed`, progress under their own id prefix (`arpeggio:`,
  `chord:`). Allow those prefixes in `canFade()`.
- **Melodic minor:** raised 6th and 7th going up, natural minor coming down. Fingers can differ each way, so `Fingers`
  needs a separate set for going down.
- **Arpeggios:** major and minor in 12 keys, root position first, one and two octaves. Then dominant and diminished 7ths.
- **Chords:** triads with inversions, then common progressions (I-IV-V-I, I-V-vi-IV) in each key.
- Fingers must come from standard textbook patterns. Check them against at least two sources, and leave out any that
  cannot be confirmed. Reuse the scale tests where they apply; a thumb on a black key can be right in some arpeggios.
- Rename the **Scales** button to **Exercises** and group the list by kind **(proposed)**.

## 6. Hear it back

**Goal:** hear and see your own last playthrough. Players miss a lot while they are busy playing, such as a rushed bar or
a left hand that drowns out the melody. This is for learning, not for making recordings: the owner has Ableton for that.

**Agreed with the owner**
- **No record button.** People forget to press it, or tense up once they do. The app always keeps the last playthrough.
- The result card gets a **Hear it back** button.
- It plays through whichever piano is loaded, with your notes drawn over the written ones.
- A **Save** button keeps a good take as a MIDI file that can be dragged into Ableton.

**How it works**
- Keep the keys, velocities and pedal, not audio. A take starts and ends with a run (`beginRun`, `finishRun`). Replace the
  last take only when a new one finishes, so that a false start does not lose a good one **(proposed)**.
- Works for Play and Wait for me. In Wait for me the song stands still between notes, so store real seconds as well as
  beats, and play back in seconds. Decide how the falling notes move then: following the beats is simplest.
- `Run::keys` has only pitch and beat for key presses. A take also needs releases, velocity, the pedal and seconds.
  `Engine::handleIncomingMidiMessage` sees all of it, but it runs on the MIDI thread: use a fixed-size queue there, and
  never allocate or lock for long. Keep the velocity after the player's velocity sliders, as that is what they heard.
- Playback goes through the engine's sound source. Offer "Only me" and "With the song" **(proposed)**: hearing yourself
  alone is the point, so that is the default. If one hand was practiced, the song can play the other.
- Draw the take as outlines over the written notes, with early, late, missed and wrong notes easy to tell apart, and not
  by colour alone. Use the same matching as the score (`gradeTimed`), so that the picture and the score agree.
- Allow stopping, starting again and jumping to a bar, with the same controls as for a song.
- Save as MIDI with the song's tempo and time signature, so that bars line up in Ableton. Name it after the song, date and
  time, in `Falling Notes Songs/Recordings`. That folder is inside the song library, so leave it out of the library list or
  show it under its own label.

**Watch out for:** playback must not count as practice time, scores, wrong keys or held keys. If the player presses a key
while listening, it should sound, but not be recorded or marked. Release every note when playback stops.

**Later:** compare today's take with one from a month ago, which may motivate more than a score. This needs takes to be
kept: about one a week for each song, plus the best one **(proposed)**. Audio export (WAV) can wait too.

**Done when:** a take played back gives the same keys, times and velocities as were played, in both modes; the pedal
works; the saved file opens again with the bars in the right place; a false start keeps the old take; and listening
changes nothing in the progress file.

## 7. Play without a MIDI keyboard

**Goal:** anyone can try the app with the computer's keyboard.

- Usual layout: A S D F G H J K for white keys, W E T Y U for black keys, Z and X to change octave. **H is already the
  hint key, and space and the arrows are used.** Use a "Computer keys" switch that is off by default, and move the hint to
  another key while it is on **(proposed)**.
- Use physical key positions so that other keyboard layouts work. Ignore key repeat, and release all notes when the
  window loses focus.
- Send notes through the same path as MIDI so that scores, lights and sounds work. There is no velocity: use 0.7.
- Many computer keyboards cannot register certain groups of 3 or more keys, so suggest one hand and easy songs. Letting
  mouse clicks play the drawn piano is a simple extra.
- Offer it when no MIDI device is found, without a pop-up that gets in the way.

## 8. Sheet music view

**Goal:** show the notes on a staff so that players learn to read. This is the largest feature: make a prototype and
show it to the owner before going further.

- MIDI has no spelling, voices, ties or rests, so these have to be worked out: rounding to note values (triplets too),
  splitting long notes with ties, key signature, sharps or flats, beams, rests, stems, and two staves by hand.
- **Decide first, with the owner:** draw it in the app with a music font such as Bravura (SIL Open Font License), or use
  a library such as Verovio (LGPL; check its current license and size). Verovio looks better, but needs the song as MEI
  or MusicXML. Its output is SVG, so test that JUCE can draw it.
- Stages: (1) scales and beginner songs, a few bars at a time with a moving cursor; (2) two hands with chords; (3) songs
  with difficult rhythms; (4) MusicXML import, which brings exact notation and printed fingers.
- Show it above the falling notes, with a switch. Falling notes must keep their size (owner's rule), so agree on where the
  room comes from.
- It must follow the fading levels, or it would give hidden notes away.
- For the built-in classical songs, better notation exists in the Mutopia source files than can be worked out from MIDI.

**Done when (stage 1):** all scales and beginner songs match a checked, hand-written reference for spelling and rhythm.

## 9. Ear training

**Goal:** hear something and find it on the piano.

- Order: one note from a few keys, intervals, major or minor chords, chord inversions, short melodies from the
  beginner songs.
- Play middle C or a cadence first, so that the player has a reference. Replay as often as wanted. Answers are played on
  the piano, not chosen from buttons.
- Go up after 8 of 10 right, and down after 5 or fewer **(proposed)**. Bring back missed items more often.
- Show nothing on the keys until the answer. Then show both the right answer and what was played.
- New `Source/EarTraining.h` for questions and levels (no UI), with a panel in the style of `SongTest.h`. Save progress
  under `ear:` ids so that the daily plan can include it.

---

## Not now

The owner agreed to leave these out: more themes and effects, online accounts, and leaderboards. Choosing which tracks
are the hands in files with more than two tracks was also turned down.
