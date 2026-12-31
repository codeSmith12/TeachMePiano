# TeachMePiano (standalone app, version 0.1)

## Build

You need CMake 3.22+ and a C++17 compiler. The first run downloads JUCE.

Mac (install Xcode, then CMake):

    cmake -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build --config Release -j8
    open "build/TeachMePiano_artefacts/Release/TeachMePiano.app"

Windows (install Visual Studio with "Desktop development with C++", then CMake):

    cmake -B build
    cmake --build build --config Release
    "build\TeachMePiano_artefacts\Release\TeachMePiano.exe"

GitHub also builds a Mac version after each push: Actions, Mac build, then Artifacts (you need to be signed in). Apple has not checked it, so
the first time your Mac will refuse to open it. Go to System Settings, Privacy & Security, and click Open Anyway.

If you already have JUCE, add -DJUCE_DIR=/path/to/JUCE to the first command.

## Using it

- The first time, the app asks what kind of pianist you are: new, beginner, intermediate or advanced. That sets up the daily plan, how many
  octaves scales have, ear training, Wait for me, finger numbers and the drawn hands. Change it any time with Your level in Settings.
- The screen: where to go is at the top (Songs, Exercises, Daily plan, My progress), what you use while practicing is below it, and under that is
  the song as a map. Memory, Piano, View and Loop open a small panel, and you can keep playing while it is open. Click elsewhere or press Escape
  to close it. A coloured button means something in its panel is on.

- Your notes: the small page beside the song's name opens a place to write down anything about that song or exercise. Each one has its own, saved by itself.
  It can stay open while you play. Drag it by its top, or make it larger at its corner. The page is coloured when a song has notes.
- No MIDI keyboard? In Settings, turn on Play with the computer keyboard. A S D F G H J K L ; ' are the white keys from middle C and W E T Y U O P
  the black ones; the piano on the screen shows the letters. Z and X change the octave. The hint key is N instead of H then. Most computer
  keyboards cannot send every group of three or more keys, so easy songs and one hand work best, and there is no soft or loud.
- Buttons on your MIDI keyboard: Settings, then MIDI keyboard buttons. Click Teach next to play, stop, back, forward, from the start, Wait for me or
  loop, and press the button you want for it. Buttons that send standard transport messages (MMC) work without teaching. If a
  button does nothing here, your keyboard may have it set up for a music program. On a Nektar Impact GX, this makes them send standard
  messages: press Setup, the key A2, the number key 3, and Enter (C5).
- Space: play or stop. By default, Play waits at the first note(s) and starts rolling as soon as you press them (or click Start now); you can switch to a 3 second countdown or Start right away in the Timer menu. Left and right arrows: one note or chord back or forward.
- Left / Right / Both: the hand you are practicing.
- Listen: plays the song from where you are with both hands (or one, see Hear both hands), for when you do not know it yet. Nothing waits for you and nothing is marked. When it
  ends or you stop it, you are back where you started. Click the song map to hear another part, or turn on a loop to hear it over and over.
- Song map: the bar above the notes shows how far into the song you are, with a gap between sections. Click it to jump there, or drag along it to move smoothly.
  The mouse wheel over the notes also moves through the song, about a beat at a time (faster with Shift). Wait for me stays where you leave it until you press a key.
- Hands that were guessed wrong: double-click a note to switch its hand. For more at once, drag a box around notes (Shift adds more), or right-click one. A small panel
  then finds where they come back in the song and outlines them before anything changes: the same notes in a row, or for one note the same place in every bar,
  or that key everywhere. Pick Left hand or Right hand. Undo, or Ctrl+Z, takes it back.
- The app opens where you left off: the same song or exercise, place, hands, speed and loop. If you had finished it, it is back at the start.
- Skip notes, when the file is wrong or your hand cannot reach them: right-click a note (or drag a box around several) and click Skip. They make no sound and
  you do not have to play them. A faint outline stays: click it to bring the note back. Works in every song and is saved with your progress.
- Edit notes (under View): for songs with mistakes in them. It is a mode of its own, with a warning the first time for each song. Double-click an empty place to add a note, or a note to switch its hand.
  Drag a note to move it, or its top edge to change its length. Shift-click or drag a box to pick several, and use the arrow keys to move them, Delete to remove them, or Left hand and Right hand. Space plays the song from there.
  - Record: counts in, plays the song and writes down what you play on your piano. Your notes are put in when you press Stop. Use the speed slider to record slowly.
  - Add by key: each key or chord you press is put at the line, which then moves one step on. The grid sets the size of a step.
  Undo and redo with Ctrl+Z and Ctrl+Y. Your MIDI file is not changed: the edits are saved with your progress, and Put back original takes them all back.
- Rename your own songs: in Songs, select one and click Rename (or right-click it, or press F2). Your stars and progress move along. The file in your songs folder is renamed too.
- Every built-in song is divided into named sections, such as Main theme or Ending, to jump to or loop.
- Your own songs without named sections get suggested ones, such as Part A, Part B and Part A again. They are a guess: rename or move them, or right-click to use a section every 8 bars.
- Name the sections yourself: right-click a section's name under the map to rename or remove it, or the map to start a new one at that bar. To start one at any note, also in the middle of a bar, right-click the note and
  choose Start section here. Saved with your
  progress; the MIDI file is not changed, and you can put the original sections back.
- Section names under the map: click to jump to that part of the song; Play starts from there. Songs without markers
  or clear parts are divided every 8 bars, or more for long songs.
- Loop section / Loop 2 bars (under Loop): repeat the current section, or two bars from where you are.
  Works with Play, Wait for me and the arrow keys. Click again to stop looping.
- Loop several sections together, to practice the transitions too: drag across their names under the map, or Shift-click the last one. Section before and
  Section after (under Loop) add one at a time, also while you play. Clicking a name on the loop goes there; clicking another one moves the loop.
- Memory test of a part: Memory test under Loop, or right-click a section's name. It tests just what is on the loop (or the section you are in), and Hear it back shows
  where it went wrong.
  With Play, each time around waits for you to press the first keys. To go round without a break, pick another way to start under Timer.
- Wait for me: holds until you press the right keys. It is on when the app starts, unless you said you are advanced; Play turns it off. Keep long notes down: if you let one go too soon, press it again to go on. Being slightly early or uneven is fine.
- Memory test (under Memory): hides everything while you play the chosen hand from memory, then grades the notes
  and lists bars to practice. Timing is not graded. Tests the loop if one is on, otherwise the whole
  song. Space finishes, Escape leaves.
- Timed test (under Memory): counts in, then plays the song with your part silent and a metronome. Grades the notes
  and how early or late they were (within 0.12 s is on time). Uses the current speed.
- Results: when you reach the end of a song with Play or Wait for me, a card shows your accuracy, missed notes, wrong keys,
  timing, longest streak and bars to practice, a score for each hand, and how that compares with before. Only runs from start to end are saved.
  Loops are not marked, and neither is just listening.
- My progress: practice time, best and recent scores, a chart and the bars that keep going wrong, with a song switcher to check other songs without changing what is open.
- Section scores: after a memory or timed test, each section you played gets its own score, also when only a few sections were on the loop. They are kept under Sections in My progress,
  with your best, how often you tested each one, and which needs the most practice. A section you did not finish is shown, but not kept.
- Hear it back also works after the memory and timed tests: the notes appear, with what you played over them.
- Recordings: each time you finish a song or a test, what you played is kept (the last 20 of each song, only on your computer). Find them under Recordings in My progress, also after closing the app.
  Save beside one, or while you hear it back, keeps it for as long as you like, with its date and time, to compare with later.
- While hearing it back, See switches between Both (yours over the song), What I played and The song. This changes only the picture; the button at Hear does the sound.
- Hear it back: automatically keeps your last finished playthrough (Play or Wait for me). Click Hear it back on the result card to listen through your loaded piano (Only me or With the song) and see your played notes outlined over the written ones (on time, early/late chevrons, wrong-key dashes/X, missed-note circles).
- Practice trouble spots: practices the bars that have been going wrong (with one bar before as a lead-in), starting at 60% speed. Each pass waits for you to press the first key(s) (or Space) before rolling, marks the end of the spot on screen, and pauses between passes so you can see your score and get ready. Two clean passes in a row (95% or better) add 10% speed; a rough pass (under 80%) slows down by 10% (never below 40%). Reach your target speed cleanly twice to move on to the next spot, or use Skip and Stop. Available from the result card and My progress.
- Timer: a practice session of 10 to 60 minutes. When it runs out it waits until you stop playing, then shows how it went.
- Finger numbers (under View): a suggested finger on each note, 1 is the thumb. An estimate, not a rule.
- Show hands (under View): draws see-through hands over the keyboard that glide to the next notes just before you need them. The fingers keep their natural length, so when a chord is too wide for one hand the number stays on the key and the finger falls short. Both switches are remembered.
- Show chords (under View, off at first): names the chords you play, for each hand and both together, small at the lower left. It only looks at the keys you press.
- Settings: sound, MIDI, and how many keys your piano has (25 to 88). The screen always shows that many keys, at the same
  size for every song and with the hands on or off. If a song goes past them, extra keys are added and a note says so.
- Theme (under View): five colour themes, plus switches for the glow, particles and smoke.
- Lines on the screen: the upright ones mark each C, and the ones across mark each bar. C4 is middle C.
- Pedal: if a MIDI file includes the sustain pedal, the song uses it and a strip at the right shows when
  it is held. The Pedal label lights up with the song's pedal and gets a bright edge with yours. You never have to use one.
- Metronome: clicks on every beat, higher on the first beat of a bar, and follows the speed slider. The countdown becomes a
  count-in at the song's tempo. In Wait for me it clicks steadily while you play, as the song has no tempo there.
- Hear both hands, beside Left / Both / Right: click it to choose what the song sounds. Only the hand you practice, to learn how it goes by itself; only the other hand,
  so that you play yours along with it; or nothing but what you play. It changes over when you change hands. In a smaller window it is a loudspeaker, coloured while something is left out.
  Listen plays both hands, or only the one you practice if you chose that.
- Loud moments are turned down smoothly instead of crackling, at any volume.
- Volume (beside the speed): turns everything up or down. Go above 100% for a quiet piano plugin; double-click for 100%.
- Key velocity (under Piano): if your keyboard plays too softly, raise the left handle; lower the right one if it is
  too loud. Your presses are spread between the two. Affects your keys, not the song, and is remembered.
- Song library: 41 built-in songs, easiest first (11 beginner, 10 medium, 10 hard, 10 expert), plus your own MIDI files. Add songs copies files into
  Documents/TeachMePiano Songs (Falling Notes Songs, if you have that from before the app was renamed). Subfolders there show up as labels, for example Beginner.
- Built-in pianos: Bright grand, Dark grand and Soft felt, so you can start without any plugins. They are first in the
  Load piano list. Piano panel switches between them and sets the reverb, which each one remembers.
- Load piano (under Piano): pick a built-in piano, or one of the plugins installed on your computer. Type to filter, double-click
  to load. Only the one you pick is opened, and ones you have used before come first.
- Your piano's own settings are saved when you close its panel, switch pianos or quit,
  and come back when you load it again. The app reopens your last piano and volume.
- Song library: by difficulty and then by name, with your own songs last. Each song has three stars, for whole playthroughs with
  both hands: 75%, 90%, and 95% with Play at full speed or in a test.
- Sheet music: under View, choose Both for a line of sheet music above the falling notes, or Sheet music for that alone, where the keys no longer show what to press. The hands keep their colors, the notes to play are lit,
  and Wait for me, Play and loops work as always. Click a note on the sheet to go there. It is worked out from the MIDI file, so a printed score can look different, most of all in harder pieces.
- Reading (Exercises, then Reading): Landmark notes teaches a few notes by sight and how to find the others from them. Steps and skips teaches you to read how far the next note is. Five levels each, ten questions a round.
- Favorites: click the heart beside a song in the library (or right-click the song) to keep it at the top of the list. Click it again to put it back.
- Practice time: My progress and the Timer menu show how long you have practiced in all, in the last 7 days and today.
- Daily plan (at the top): 10 to 30 minutes chosen from what you have played: a warm-up, your
  trouble spots, something from memory, ear training and a song you enjoy or a new one. Click Choose what's in it to pick what the plan may ask for. Each part says why it was picked, and can be swapped or skipped.
  It moves on only between playthroughs.
- Exercises: scales, arpeggios and chords. They work like songs: slow them down, loop them, practice one hand, use Wait for me and
  the tests, and see your progress.
- Scales: all 12 major, natural minor, harmonic minor and melodic minor scales (melodic minor comes down as natural minor), one or two octaves, with the usual textbook fingers.
- Arpeggios: all 12 major and 12 minor, one or two octaves, with the usual fingers. A badge says whether the key you press is
  the root, 3rd or 5th.
- Chords: every major and minor chord with its inversions, and the progressions I-IV-V-I (i-iv-V-i in minor) and I-V-vi-IV in
  each key, with the usual fingers and the name and number (I, IV, V, vi) of each chord beside it. A badge at the right shows
  the number of the chord you press.
- Ear training (Exercises, then Ear training): hear something and find it on your piano. Intervals (distances, such as a 5th) start on a different key each time. Single notes, intervals, major or minor chords, 7th chords,
  inversions and short melodies, each with five levels. A round is ten questions: 8 or more right go up a level, 5 or fewer go
  down. Hear each one as often as you like. The ones you miss come back more often.
- 7th chords: C7, Cmaj7, Cm7 and Cdim7 on every key, with their inversions and as arpeggios, and the progression ii7-V7-Imaj7 in each
  major key. Type 7 in the list to find them. Ear training has the first three too.
- 9th chords: C9, Cmaj9 and Cm9 on every key, and ii9-V9-Imaj9 in each major key. The left hand plays the root and the right hand the
  other four notes. Type 9 in the list to find them.
- Learning scales, arpeggios and chords by heart: the notes disappear in five levels, from all shown to nothing shown. Two clean runs in a row
  (95% or better, no hints) take you up a level and a rough one takes you down. The gaps differ each time. Press H for a
  hint. Under Memory you can pick a level yourself or stop it changing. Each hand has its own level.
- Learning songs by heart: open Memory, click the button that says Off and pick a level for the section you are in. Each section has a level of
  its own, for each choice of hands. Practice one on a loop, where each time around is marked, or play the whole song, which marks them all.
  Two clean times go up a level, a rough one goes down. At the last level nothing is shown.
  Notes gone when you pick a hand? That hand has a level of its own: click Show the notes, at the top right. Your levels are kept, and Memory turns them on again.
- Two files, one for each hand: click Songs, then Open a file, select both and they play as one song. In the song library,
  Add songs joins them if their names differ only in the hand, such as "Song left" and "Song right" (or LH and RH).
- One-track MIDI files are split into hands by estimate. Double-click a note to switch it. This works in all of your own songs, also when the file has a track for each hand.
  Your corrections are saved with the song's progress. Double-click a note again to undo one.

## Layout

- Source/Song.h    MIDI loading, sections, hand splitting (no UI, reusable)
- Source/Fingering.h which finger plays each note (no UI, reusable)
- Source/FingerWeights.h what was learned about fingering from printed scores (made by fingering/learn.cpp)
- Source/Fading.h  the levels for learning by heart (no UI, reusable)
- Source/HandFiles.h joins a left hand file and a right hand file (no UI, reusable)
- Source/HandOverlay.h draws the hands
- Source/AboutPanel.h the About window, in Settings
- package/         makes the zip for Windows, and the notes that go into both zips
- itch/            the icon, and the text and pictures for itch.io (tests/itch_pictures.cpp draws them)
- Source/Look.h    how buttons, sliders and icons are drawn, and the small panels under the buttons
- Source/Skill.h   what each kind of pianist starts with (no UI, reusable), and Source/WelcomePanel.h the question
- Source/Theme.h   the colour themes; add your own to the list
- Source/SectionNames.h the box for naming a section
- Source/PianoSize.h the keys shown, and the Settings window
- Source/Effects.h glow, sparks and smoke
- Source/Engine.h  timing, playback, plugin audio
- Source/Limiter.h stops loud moments from clipping (no UI, reusable)
- Source/Pianos.h  the built-in pianos (no UI, reusable), and Source/PianoPanel.h their window
- Piano/           the piano recordings, where they come from (CREDITS.md) and the program that made them
- Source/Plugins.h finding plugins, and saving their settings
- Source/Library.h song library folder, and Source/Folders.h where the app keeps things
- Source/BuiltInSongs.h the songs that come with the app
- Source/Scales.h  the scales and their fingers (no UI, reusable), and Source/Chords.h and Source/Arpeggios.h the chords and arpeggios
- Songs/make_songs.ps1 the beginner arrangements as text; run it to write the MIDI files
- Songs/convert_classics.pl makes the other built-in songs from Mutopia Project files
- Songs/fingerings.txt fingers printed in the scores of some built-in songs; the app estimates the others
- fingering/ learns the finger choices from printed scores
- Songs/CREDITS.md where each built-in song comes from
- Source/Grading.h marks the memory and timed tests (no UI, reusable)
- Source/SongTest.h the screen for both tests
- Source/Buttons.h the buttons of a MIDI controller (no UI, reusable), Source/ButtonsPanel.h its screen, and Source/ComputerKeys.h playing with the computer's keyboard
- Source/Plan.h    chooses the daily practice plan (no UI, reusable), and Source/PlanPanel.h its screen
- Source/EarTraining.h the ear training questions and levels (no UI, reusable), and Source/EarPanel.h its screen
- Source/Progress.h scores and practice time for each song, and saving them (no UI, reusable)
- Source/ProgressView.h the result card and the progress screen
- Source/Drill.h trouble-spot selection, speed progression and loop-wrap key handling (no UI, reusable)
- Source/Recordings.h keeps recordings on disk (no UI, reusable)
- Source/Take.h last-playthrough capture and grading overlay for Hear it back (no UI, reusable)
- Source/Tour.h the tour shown at the first start
- Source/PickList.h the filterable list both windows use
- Source/Main.cpp  window, falling notes, practice logic

## Not done yet

plugin (VST3/AU) version.

## Licensing

TeachMePiano is free software under the GNU Affero General Public License, version 3.
See [LICENSE](LICENSE). If you share a changed version, or let people use one over a network,
you must offer them its source under the same license.

It is built with these, which have their own terms:

- [JUCE](https://juce.com), used under AGPLv3. JUCE includes other third-party code, listed in
  its JUCE.spdx.json file.
- Steinberg's ASIO SDK (Windows builds), used under GPLv3.
- Steinberg's VST3 SDK, under the MIT license.
- Sheet music symbols: the Bravura font by Steinberg, under the [SIL Open Font License 1.1](Fonts/Bravura-OFL.txt).
- Recordings from the Salamander Grand Piano V3 by Alexander Holm, adapted, under
  [CC BY 3.0](https://creativecommons.org/licenses/by/3.0/). See [Piano/CREDITS.md](Piano/CREDITS.md).

ASIO and VST are trademarks of Steinberg Media Technologies GmbH.
