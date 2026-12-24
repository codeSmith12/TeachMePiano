# TeachMePiano: plan for the next features

Written 2026-12-23 for a coding agent with no other context. Read `CLAUDE.md` first: it holds the owner's decisions
and the behaviour they asked for, and it wins over this file. The order below is the suggested order. Do one feature
at a time, show it to the owner, and ask before committing or pushing. The repo is public.

Defaults marked **(proposed)** were chosen by the previous agent, not the owner. Use them, but mention them.

## Before anything else (Done)

1. ~~**Uncommitted work.**~~ Committed and pushed.
2. ~~**Ask how the pianos sound.**~~ Owner confirmed the built-in pianos and limiter sound good.
3. ~~**Save the tests.**~~ Done: all 25 original tests plus `drill` and `take` (27 total) are now in `tests/` as CMake/CTest targets (`cmake --build build --config Release --target tests -j` and `ctest --test-dir build -C Release --output-on-failure`), using a shared static JUCE runtime (`FallingNotesTestRuntime`) and isolated temp settings folders with no hard-coded paths.

## Also done (quality-of-life improvements)

- **Start on first keys (default for Play):** Hitting Play (or Space) now parks at the first note(s) and rolls as soon as you press them (with a "Start now" button to listen). Configurable in the Timer menu (*Start when I press the first keys* / *3 second countdown* / *Start right away*).
- **Live BPM & song MIDI velocities:** Speed caption shows live effective BPM (and original BPM when scaled). `Note::velocity` now plays song notes with their real MIDI velocities instead of a flat `0.7f`.
- **Progress panel song switcher:** Added `ProgressStore::loadAll()` and a song dropdown in `ProgressPanel` to inspect other songs' progress without changing the currently open song.
- **Classical tempo fixes:** Adjusted `Songs/ClairDeLune.mid` (78 → 92 → 78 BPM) and `Songs/PreludeInA.mid` (80 BPM) + `Songs/convert_classics.pl`.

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
| Scores | `SongProgress::runs` (`Performance`: when, kind, hands, speed, level, right and wrong counts, `bars` that went wrong) and `ProgressStore::loadAll()` |
| Weak bars & drills | `SongProgress::weakBars (runs)` (worst first), `Source/Drill.h` (`chooseSpots`, `SpotState`), `SongProgress::drills` |
| Last playthrough capture | `Source/Take.h`, `Engine::drainTakeEvents`, `Engine::startReplay` / `stopReplay` |
| Marking a run | `beginRun`, `countKey`, `countChord`, `followRun`, `finishRun`, `record`; runs while looping are **not** marked |
| Marking played keys | `gradeTimed (want, got, msPerBeat, stoppedAt, beatsPerBar)` in `Grading.h` |
| Looping | `Engine::setLoop (start, end)`, `setLoop (LoopMode)` |
| Hiding notes | `Fading` (levels) and `pickGaps`, `isHidden`, `giveHint` in `Main.cpp`; exercises (`isExercise`) always, songs once turned on (`fades`) |
| Result card | `showCard (ResultCard::Content)`, `celebrate (percent)` |
| Session timer | `startSession`, `followSession`, `endSession` |
| Metronome and count-in | `Engine::click`, `Engine::startAfter (beats)` |

## Rules for every feature

- Test the logic alone and in the real window. Take a screenshot at 1200 x 720 and look at it.
- Tests must not touch `%APPDATA%\Falling Notes` or `%APPDATA%\TeachMePiano`, or listen to the owner's MIDI keyboard. The existing ones replace the
  settings folder name with "Falling Notes Test N" and remove the MIDI callback.
- Old progress files must still open. Read new fields defensively: a missing one once crashed the app in testing.
- Measure sound at full velocity too. The owner's keys send 62 to 127.
- Keep 60 frames a second in the expert songs.
- The top has three rows of a fixed height, checked at 860 pixels wide by `tests/layout.cpp`, and they are full. Put a new switch in the
  popover it belongs to (Memory, Sound, View, Loop), not in a row.
- Never change the size of keys and notes, and never interrupt someone who is playing.
- Update `README.md` and `CLAUDE.md`. Write user-facing text in plain, friendly words.

---

## 1. Practice my trouble spots — DONE

Implemented in `Source/Drill.h`, `Source/Progress.h` (`DrillRecord` / `SongProgress::drills`), `Source/ProgressView.h`, `Source/Main.cpp`, and `tests/drill.cpp`.
- Picks spots from `weakBars` (merges neighbouring bars, adds 1 lead-in bar, capped at 4 bars, ordered worst-first).
- Starts each pass paused at the first note(s) and launches when pressed (or Space), draws an **"End of spot"** boundary line with dimmed notes past the end, and pauses between passes to show the score and reset.
- Starts at 60% speed (+10% after 2 clean passes ≥ 95%, −10% after < 80% down to 40%, done after 2 clean passes at target speed), with Skip/Stop, summary card, and previous speed/loop restored.
- Entry points: ResultCard ("Trouble spots") and ProgressPanel ("Practice trouble spots"); ready for Feature 2 (Daily practice plan).

## 2. Daily practice plan (DONE)

Built in `Source/Plan.h`, `Source/PlanPanel.h`, `tests/plan.cpp` and `tests/planrun.cpp`. "From memory" also picks songs that hiding is turned on for. Ear training is a part too, and "Choose what's in it" turns topics on and off.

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
- macOS: `.github/workflows/mac.yml` builds an unsigned app after each push. The owner has a Mac to test it on. Signing and notarization are for later.
- The owner plans to share the Windows and Mac versions on itch.io as zips, so an installer may not be needed.
- A new version: raise VERSION in `CMakeLists.txt`, push, take the Mac zip from the GitHub run, run `package/make-windows-zip.ps1` for the Windows one.

**Done when:** the installer works on a clean Windows PC or virtual machine, updates over an older version, keeps user
data, and uninstalls cleanly.

## 4. Fading notes for songs (DONE)

Built: `Fading::pickSong`, `SectionLevel` in `Source/Progress.h`, `Pass`, `markSections` and `showSongLevelMenu` in `Main.cpp`, `tests/heart.cpp`, `tests/memtest.cpp`.
Sections are not joined: a whole playthrough hides each at its own level, so it ends with the whole song from memory.

**Goal:** learn a song by heart, one section at a time, as with scales.

**Ask first** whether the owner likes the levels on scales, above all the step from half hidden to only the first note.

- Songs need a level for each section and hand choice, so extend the saved
  `fading` field without breaking files that have the current form.
- Practice one section as a loop. Mark each pass as in feature 1, and share that code.
- For songs, hide moments by musical groups **(proposed)**: level 2 single moments, level 3 half-bars or whole bars,
  level 4 all but the first beat of each bar, level 5 everything.
- When neighbouring sections reach level 5, offer to join them. End with the whole song from memory.
- Hidden notes must not be given away by lit keys, sparks, finger numbers, the hands overlay or the other hand. The
  scales test compares two scales at level 5 pixel by pixel: do the same here.
- Hints only when asked for (owner's choice).

## 5. Chords and arpeggios and 7th chords (DONE), melodic minor

Chords are done: `Source/Chords.h`, `tests/chords.cpp`, 60 exercises, and the **Scales** button is now **Exercises**, with a Scales/Chords switch
in its list. Major and minor arpeggios are done too: `Source/Arpeggios.h`, `tests/arps.cpp`.
7th chords (7, maj7, m7) are done, as inversions, arpeggios, ii7-V7-Imaj7 and in ear training. Diminished 7ths, 9th chords and melodic minor scales are done too.

- Follow `Source/Scales.h`: made as songs, fingers set as `printed`, progress under their own id prefix (`arpeggio:`,
  `chord:`). Allow those prefixes in `isExercise()`.
- **Melodic minor:** raised 6th and 7th going up, natural minor coming down. Fingers can differ each way, so `Fingers`
  needs a separate set for going down.
- **Arpeggios:** dominant and diminished 7ths.
- Fingers must come from standard textbook patterns. Check them against at least two sources, and leave out any that
  cannot be confirmed. Reuse the scale tests where they apply; a thumb on a black key can be right in some arpeggios.

## 6. Hear it back — DONE

Implemented in `Source/Take.h`, `Source/Engine.h`, `Source/Main.cpp`, and `tests/take.cpp`.
- Always captures the last finished Play or Wait for me playthrough via a lock-free MIDI ring buffer (post-slider velocities, releases, pedal, beats and real seconds); false starts keep the previous take.
- Result card offers **Hear it back** with **Only me** (default) / **With the song** playback through the loaded piano, Space/Restart/section-jump controls, and visual outlines over written notes (white = on time, amber `^`/`v` = early/late, red dashed `×` = wrong, gold `○` = missed), with zero side effects on progress or held keys.
- **Note:** Save-to-Ableton MIDI export was intentionally omitted per owner preference.

**Later:** compare today's take with one from a month ago (weekly + best takes kept per song) and WAV export.

## 7. Play without a MIDI keyboard, and buttons on a MIDI controller (DONE)

Built in `Source/ComputerKeys.h`, `Source/Buttons.h`, `Source/ButtonsPanel.h` and `tests/input.cpp`. The hint key is N while computer keys are on. Not done: clicking the
drawn piano with the mouse, and buttons that send notes.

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

### With it: buttons on a MIDI controller (asked for by the owner on Dec 24, 2026)

**Goal:** play, stop, back and next from the buttons on the controller, so that the computer keyboard is not needed while practicing.

- Controllers send these in different ways: MIDI Machine Control messages, MIDI start and stop, or plain control changes that differ from
  one model to another. So know the standard ones, and let the player teach the rest: pick an action, then press the button.
- Some controllers send their buttons as notes, on a second MIDI port. Those must not sound or count as wrong keys once taught.
- Play does what Space does, so it also starts a plan, goes on from a result card and hears an ear training question again. Back and
  next do what the arrow keys do. Never react to the sustain pedal, wheels or volume knobs.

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

## 9. Ear training (DONE)

Built in `Source/EarTraining.h`, `Source/EarPanel.h` and `tests/ears.cpp`, opened from the Exercises list and part of the daily plan.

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
