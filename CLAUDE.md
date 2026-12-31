# TeachMePiano: handoff from a Claude chat (Dec 22, 2026)

Called Falling Notes until Dec 24, 2026. The Ableton device and names inside the code and tests still say so.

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
Stars (Stars in Source/Progress.h) are worked out from the saved runs, not stored: 75%, 90%, then 95% without Wait for me at full speed. Songs only.
Practice time per day is in practice-days.json (PracticeLog, from Dec 23, 2026); the total is the sum over all songs' files.
Switched hands are saved there too, by start and pitch (HandFix), and put back when the song is opened.
Metronome while practicing (Engine::click), with a count-in that the audio side ends exactly in time.
3 second countdown before Play, result card with fireworks at the end, practice session timer that never interrupts playing.
Finger numbers and hands overlay, each with a switch. The device still has its own, older fingering method.

Velocity range slider for the player's own keys (softest and hardest, spread evenly between).
The song's sustain pedal (controller 64) lengthens the song's own notes (Note::ring), so that it does not
affect the player's keys. It is shown at the right, and is never required.
Five colour themes (Source/Theme.h, which also colours the settings and list windows), glow, sparks and smoke (Source/Effects.h), each effect with a switch.
Drawing follows the screen (screenRefreshed in Main.cpp), every second refresh or fewer if drawing costs too much, never below 58 a second. The sound moves the song once per block, so
paint uses shownBeat(), which goes on evenly in between; everything that judges playing uses engine.position. Pictures drawn often must go through forScreen (Source/Effects.h), as software images are
sent to the graphics card at every draw. On screens over 110 Hz the two hands take turns getting a new picture (View::mayWait). Measured on the owner's PC (165 Hz) with about 1,000 sparks: 84 to 110 a second
at 2560x1392, 136 to 165 at 1200x720. PROFILE=1 with test_smooth prints more timings (it turns the hands off for part of that).

41 built-in songs. The 30 medium, hard and expert ones are public domain Mutopia Project files, adapted by
Songs/convert_classics.pl (credits in Songs/CREDITS.md). Check the license in each source file before adding more.
MIDI files are read with readFrom (in, false) and notes are ended by Song::endsOf: JUCE's own pairing cuts a note short when its key is struck again just before it is let go
(the owner heard notes in Song of Storms that could not be seen).
Songs can change tempo (Song::bpmAt) and have bars that are not whole beats (3/8, 9/8). A change of time signature
partway through is not supported: the last one is used for the whole song.

Scales (Source/Scales.h): made as songs, progress kept under "scale:" names. Fingers are the usual textbook ones, set as printed.
Chords (Source/Chords.h) work the same way under "chord:" names: inversions and progressions, both hands an octave apart, chord names beside
the notes (Song::chordNames, hidden with them). The badge (drawChordBadge) shows the number of the chord pressed last, never the next one. Fingers checked against two teachers' pages. Both are opened with the Exercises button.
Arpeggios (Source/Arpeggios.h, "arpeggio:" names): root position, major and minor. Fingers from two full charts that agree, robertkelleyphd.com/home/arpfing.htm and
www.cs.miami.edu/~burt/music/finger-charts.html, except the left hand in Gb (3 as in Kelley, 4 in Miami) and which finger starts the right hand on Ab, Db, Eb, F#m,
C#m and G#m (2 as in Kelley, 3 in Miami). Song::noteRoles gives the badge its root, 3rd and 5th.
7th chords (7, maj7, m7): inversions and ii7-V7-Imaj7 in Chords.h, arpeggios in Arpeggios.h, a kind in ear training. Arpeggio fingers: Fergus Black's guide to
dominant sevenths (ABRSM grade 8) and piano-play-it.com/support-files/arpeggios-dominant-7-chords.pdf agree except the left hand in Db7 (4321 as in Black). No full chart was found for
maj7 and m7, so those follow Black's rule: thumb on the first white key (setFingersWithSeventh). Chord fingers: masterpiano.com for the inversions, where sites differ; root position is agreed.
Melodic minor comes down as natural minor. Only the right hand of F# and C# has other fingers going up, as the thumb would be on a black key (chart: composition.gregspero.com/lessons/a3;
it starts C# with 34, here 23, so that two octaves fit). In both the top note has 3, for the way down.
Diminished 7ths: arpeggios from Fergus Black's guide to diminished sevenths, all twelve, by the same rule. Chords 1235 and 5321 in every position (pianochord.org for root position; the inversions have the same steps).
9th chords (9, maj9, m9, ii9-V9-Imaj9): the left hand has the root, the right hand the 3rd, 5th, 7th and 9th. No printed fingers were found, so they are those of the 7th chord with the same shape. No 9th arpeggios, and neither kind is in ear training.

Built-in pianos (Source/Pianos.h; new players start with Dark grand, PianoStyle::standard, asked for by the owner): Bright grand, Dark grand and Soft felt are one set of recordings (Salamander Grand Piano V3, CC BY 3.0:
keep the credit in Piano/CREDITS.md, README and the piano panel) with different filters, velocity layers and reverb. 8 MB in the app, 146 MB
of memory while used, freed when a plugin loads. Always measure at full velocity too: the owner plays loud (62 to 127) and heard crackling
when only 0.7 was measured. Source/Limiter.h is last in the chain, after the volume, for plugins too. Voiced by measuring only: adjust PianoStyle::all() to the owner's ears.

Learning by heart (Source/Fading.h): scales, arpeggios, chords and songs. Notes fade in five levels, changed automatically with
a manual override. Hints only when asked for, never by themselves (owner's choice). A hidden note must not be given away by
the other hand, a lit key, sparks or the hands overlay. Ideas for later: hide often missed notes more, a daily mix, speed steps.

In songs it is off until turned on (SongProgress::byHeart), with a level for each section and choice of hands (SectionLevel, Fading::pickSong). Marked per section, on a section loop
(Pass, says how it went in a short notice and never stops) and in runs to the end (markSections). moments maps each note to what the player plays then, so the other hand hides with it.
While notes are hidden a banner says so, with Show the notes beside it (showAllNotes): the owner picked a hand with an old level 5 and could not find the way back.
Practice trouble spots (Source/Drill.h): picks spots from weakBars (joins neighbouring bars, adds 1 lead-in bar, capped at 4 bars),
starts each pass paused at the first note(s) and launches when the player presses them (or Space), shows an "End of spot" boundary line
with dimmed notes past the end, and pauses between passes to show the score and reset. Starts at 60% speed (+10% after 2 clean passes >= 95%,
-10% after < 80% down to 40%, done after 2 clean passes at target speed). Drill passes stay out of runs and save last-drilled time/speed
in SongProgress::drills. Entry points: ResultCard ("Trouble spots") and ProgressPanel ("Practice trouble spots").
Play also defaults to waiting for the first key(s) before rolling (configurable in the Timer menu: first keys / 3s countdown / right away),
displays live BPM beside the Speed slider, and plays song MIDI notes using their actual velocities. ProgressPanel includes a song switcher
(via ProgressStore::loadAll) that inspects other songs without changing the open song.
Daily practice plan (Source/Plan.h chooses, Source/PlanPanel.h shows it, PlanRun in Main.cpp runs it): warm-up, trouble spots, from memory (exercises, and songs with hiding turned on),
ear training, new song or favourite. What it may include is chosen in the plan (Plan::topics, kept as the ones turned off in the "planOff" setting, so new ones start on). Exercises come back after 1, 2, 4, 8, then 16 days. Only playing time on the part's own piece counts, and it moves on only from a result card or
between drill passes, never while playing. Never opens by itself. The owner's own songs need SongProgress::path (saved from Dec 23, 2026) or a file in the songs folder.
Ear training (Source/EarTraining.h makes the questions, Source/EarPanel.h is the screen, "ear:" names): six kinds, five levels, ten questions a round.
Nothing about the answer may show on the keys before it is given. A whole answer in another octave is right. Sounds are a made-up Take played with startReplay, so the
song does not move. The level is in SongProgress::fading[3], missed questions in SongProgress::misses (for intervals the distance, EarQuestion::topic, as each starts on another key). In the daily plan as a part of its own (EarPanel::InPlan gives it the Next part button).
Layout (Dec 24, 2026): three rows of fixed height (headerHeight, controlHeight, mapHeight), 860x560 at the smallest. Used often: in the rows. Used now and then: in a Popover
(Source/Look.h, which also has the LookAndFeel and icons), whose button lights up when something in it is on. A popover never stops playing. Section names sit under their part of the song map.
Buttons get their kind from properties ("quiet", "tab", "icon", "opens"). The owner asked for a professional look: one main colour, no outlines, plain words.
Listen (startListening): both hands from here (only yours if you chose to hear only that one), whatever is waiting or set in startMode; never a run or a pass, and hidden notes stay hidden. Back to the start place and Wait for me afterwards.
The button beside the hands ("Hear both hands", showHearMenu, asked for by the owner to solo a hand) says which hands sound, as the owner did not understand "Mute my part" in the Sound panel. Kept as muteMine and muteOther, so it follows the hand you practice. That panel is now called Piano, and
the volume is beside the speed (Dec 25, 2026, asked for by the owner).
Your level (Source/Skill.h, Source/WelcomePanel.h, "skill" setting): asked once at the first start, not with --test, and again from Settings. It sets planOff, planMinutes, scaleOctaves, fingers, hands
and waitAtStart, and where new songs and ear training start. Without an answer ("none") all is as before. What you play well counts for more than the answer. It never opens the plan.
Tour (Source/Tour.h, steps in startTour, asked for by the owner): after the first question about your level, and from Settings. It points at the real buttons, changes nothing and never moves on by itself;
one line while you play, and away while anything covers the screen.
Computer keys (Source/ComputerKeys.h, off by default, "computerKeys" setting): by the place of the key, sent through Engine::handleIncomingMidiMessage like MIDI. Not while a name is
typed or another window has the keyboard. MIDI keyboard buttons (Source/Buttons.h, "midiButtons" setting): MMC and MIDI start/stop work by themselves, control and program messages are taught, notes
cannot be. Any controller but the pedals can be a button, told from wheels and sliders by how it moves: the owner's GX61 sends 8 for play and 3 for forward, and its stop and back were
ignored while 1, 2, 4, 6, 7, 10 and 11 were not allowed. Taught messages do not reach the piano. The owner has a Nektar Impact GX61; its guide gives no factory numbers for its buttons, and Setup, A2, 3, C5 switches them to MMC. Not tried on it yet.
Scrubbing (scrubTo in Main.cpp): dragging the song map or the mouse wheel. Wait for me then stays off the note (scrubbed) until a key, arrow or Play (settleScrub), so that notes
do not move away while their hands are corrected. Hands of many notes (Source/HandPicker.h, asked for by the owner): a dragged box or a right click picks notes, Repeats::find finds where they come back
(0.12 beats loose, each note measured from the one before), all outlined before anything changes. Only for guessed hands, saved as ordinary HandFixes. A double click switches one note (asked for by the owner, as safer than one click), in edit mode too.
The song library says beside a song when it does not fit your piano ("needs 76 keys", or "use octave down" when shifting is enough; PianoSize::remark, asked for by the owner), with the piano size to choose
beside the filter, as many never open Settings. Skipped notes do not count. Files are read only for rows on the screen (sizeTextFor).
Favorites (the heart in the song library, asked for by the owner): "favorites" setting, by the name progress is kept under (SongLibrary::keyOf). They move to a group of their own at the top (favoritesFirst). The daily plan does not use them.
Sheet music (asked for by the owner, who wants to learn to read it): Source/Sheet.h turns a Song into notation (one voice for each hand, key guessed unless the file's fits, places rounded per beat), Source/SheetView.h draws it with
the Bravura font (Fonts/, SIL OFL 1.1) and SongSheet shows it, "sheet" setting: 0 off, 1 above the falling notes, 2 alone. Alone, the keys and hands do not show what to play, except in Listen. A line or page starts with the last of the one before, so that
the next bar is always in sight. Off while editing. Below a fit of 0.7 it says that the song was played too freely. Hidden notes are dashes there too, without beams. Not done: two voices in one hand, changes of key, 8va, finger numbers.
The real scores of the classics (Mutopia has the LilyPond files) could replace the worked-out ones; for the owner's own songs MusicXML could be opened.
Reading exercises (Source/Reading.h, Source/ReadPanel.h, "read:" names, kept like ear training, in earProgress while open): landmarks, steps and skips. Another octave is wrong here. Not in the daily plan yet. Ideas agreed on for later, in this order:
short new tunes, rhythm only, reading ahead (notes vanish just before you play them), then the plan.
Show chords (Source/PlayedChords.h, "chords" setting, off by default, asked for by the owner, who fears it makes the screen busy): names the keys pressed, never what the song wants. One small box at the lower left:
both hands together, L and R below. To take it out: that file, tests/named.cpp, and showChords, playedChords, followPlayedChords and drawPlayedChords in Main.cpp. The code from before it: git refs/backup/before-show-chords.
Skipped notes (Note::skip, SongProgress::skipped, asked for by the owner): in the same panel, for every song but not exercises. Silent everywhere, Listen too, and left out of mine(), so
of waiting, tests and marks. Playing one anyway is no mistake in Wait for me. Back to the start keeps Listen going, and in trouble spots goes to the start of the spot.
The app opens where it was closed (rememberPlace and reopenPlace in Main.cpp, asked for by the owner): piece, place, hands, speed and loop. Not with --test or --shot, which start with Ode to Joy. Clair de Lune the first time, or if a file is gone (asked for by the owner).
Editing notes (Source/NoteEdits.h, Source/EditPanel.h, "Editing notes" in Main.cpp, SongProgress::edits, asked for by the owner): a mode of its own under View, with a warning until the song has edits, so that nothing changes by accident. The MIDI file is never written:
removed and added notes are kept with the progress and applied to fileNotes at every change (applyEdits), before HandFixes and skips. A moved note is one removed and one added, and carries its hand and whether it is skipped. Every change goes through changeNotes (undo, saved at once).
Note::source must be set for every loaded song (useSong), or the first edit takes out the wrong note. Outside the mode hands can be switched in all of the owner's own songs (canSwitch), not in the built-in ones.
Note indexes change with each edit. Wait for me, loops, tests and hiding are off meanwhile, and anything that covers the notes ends the mode (placeEditPanel). The panel is where the hands are otherwise.
Record (startRecording): count-in, the song plays on past its end (Engine::openEnd), keys go to the grid when it stops. Add by key (stepKey): keys pressed together go to the line (stepPlace), the song stands still. Not for exercises. Edits cannot be saved as a MIDI file yet.
Renaming a song (renameSong) renames its file in the library and moves its progress, as progress goes by the file name; names in use are refused.
Own sections: SongProgress::ownSections holds all of a song's sections once you change any (changeSections in Main.cpp); without them those of the file are used.
The built-in songs' sections (all 41 have named ones, asked for by the owner): the beginner songs' are in Songs/make_songs.ps1, the rest in Songs/sections.txt, put into the MIDI files as markers by
Songs/add_sections.pl. Run it after make_songs.ps1 or convert_classics.pl, which leave them out. A section starts with its upbeat, so that a loop does not cut off the first notes.
convert_classics.pl evens out hands that are far apart in loudness (balance), as some files leave one hand soft to the end. Clair de Lune has tempo changes that the script does
not make (92 at beat 117, 78 at 225), so keep Songs/ClairDeLune.mid when running it again.
Your own songs whose file has no named sections get suggested ones (Source/SongParts.h, suggestSections in Main.cpp, asked for by the owner): Part A, Part B, Part A again, found from repeats, changes and pauses.
They start at bar lines, as guessing upbeats was wrong more often than right. Songs without clear parts, with one pattern all the way through, or with most of the song in one part, keep 8 bars. In the menu: a section every 8 bars instead. Not for built-in
songs, whose own sections are what tests/parts.cpp measures it against: 59 against 26 for every 8 bars, about half of the starts right. It was adjusted on those same songs, so new songs may do worse.
A section can start at any note, not only at a bar line (sectionAtNoteMenu, from the panel of a right-clicked note or a section's menu; asked for by the owner). momentOf takes the first note of a chord.
Section levels go by the section's start, so sectionsChanged forgets the ones that are gone.
Hear it back (Source/Take.h): always captures the last finished Play or Wait for me run via a lock-free MIDI ring buffer in Engine
(post-slider velocity, releases, pedal, beats and real seconds; false starts keep the previous take). ResultCard offers "Hear it back"
with Only me / With the song playback and visual outlines over written notes (on-time, early/late chevrons, wrong dashes/X, missed circles),
with zero side effects on progress or held keys. After the tests too (testTake); a memory test has no beat, so Take::fromMemoryTest puts each key where the note it matched is.
Automated tests are in tests/ (CTest targets, built via `cmake --build build --config Release --target tests -j` and run via `ctest --test-dir build -C Release --output-on-failure`).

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
- Wait for me is on when the app starts, except for someone who said they are advanced (waitAtStart, called by the app and not by the tests' window).
- Wait for me advances only when all notes are held together, freshly pressed, with no
  wrong key held. Timing need not be exact (earlyGrace, chordGrace, endGrace in Main.cpp): a note of the next step may come 0.25 s early, a chord note
  still counts 0.15 s after it is let go, and a long note may be let go with half a beat left. Notes further ahead are wrong at once.
  Long notes must stay down: if one is let go too soon, the song waits until it is pressed again, which does not count as
  a wrong key. Notes the hand cannot reach along with what it plays next (over an octave) may be let go (notesToHold).
- Left/right arrows move one note or chord, not a bar or section.
- Picking a section then Play starts from that section. (App: if a section is looping, the loop
  moves to the one picked. The device turns looping off.)
- On a loop with Play, each time around waits for the first keys (followLoop, Engine::pauseAtLoop), when Play itself starts that way. Not for Listen.
- Several sections can be on one loop (loopSections in Main.cpp, asked for by the owner, for the transitions): dragged across, Shift-click, or Section before/after in the Loop panel. It is LoopMode::section with
  a longer range (loopedSections); a name on the loop goes there and keeps it. Making it longer while playing goes on playing. By heart, each section is marked for itself (SectionMark).
  Memory test in the Loop panel and in a section's menu tests what is on the loop.
- Each section gets its own score after a memory or timed test, on a loop too (scoreSections in Main.cpp, SongProgress::sectionScores, asked for by the owner). Only sections that were wholly in the test and played to the
  end are kept; a test on a loop is still no playthrough. A score belongs to its bars (sameBars): after changing sections, scores for other bars are not shown but stay in the file.
- What you played can be found again (asked for by the owner): Source/Recordings.h, in progress/recordings, listed in SongProgress::recordings, the last 20 for each song and all that the owner saved (Recording::saved, dropRecordings).
  While hearing one back, see() shows yours over the song, only yours (hands overlay off, colours from the nearest written note) or only the song; the sound does not change. My progress has three pages
  (ProgressPanel::View): Playthroughs, Sections, Recordings. Missed notes are kept with their pitch and place (Take::missed), as hands and skipped notes can change later.
- Notes for each song (Source/NotesPanel.h, SongProgress::notes, asked for by the owner): the page beside the song's name, coloured when there are any. Stays open while playing and when another song opens. While typing,
  computer keys and shortcuts are off (NotesPanel::isTyping, keyPressed). Saved when you leave the text, close it, or every 30 seconds.
- Hiding a hand should also silence it (device behaviour).
- The view stays the same: always the whole piano (size chosen in Settings, 88 by default), never zoomed to fit the song,
  and turning the hands off must not change the size of keys or notes (Source/PianoSize.h).
- Hands overlay must be possible to turn off.
- The hands' fingers have fixed lengths: only the spread and the angle of the hand change (Source/HandOverlay.h).
- Held keys keep sounding until released, even when Wait for me moves on.
- Never scan plugins by opening them: many are effects, and opening one can bring up its own windows.
  List file names and open only the one picked.

## Notes
- User data (Source/Folders.h): the owner has the folders from before the rename, and the app keeps using those when they exist. Never move or copy them.
  New users get %APPDATA%\TeachMePiano and Documents\TeachMePiano Songs. The owner's: %APPDATA%\Falling Notes (settings.xml, used-plugins.txt, pianos\*.state, progress\*.json, practice-days.json) and
  Documents\Falling Notes Songs.
- For automated checks start the app with --test: it opens normally but does not reopen the last
  piano, so no plugin is loaded.
- Mac: .github/workflows/mac.yml builds a zip for Apple and Intel after each push to main, not signed by Apple, and checks that the app starts. The owner tests on their own Mac.
- The app must never go online by itself (owner's decision, Dec 25, 2026: people do not like it). Check for new version in About only opens the itch.io page in the browser; it is there
  only in builds from publish.yml, which know their page and version.
- itch.io: itch/page.md has the text for the page. .github/workflows/publish.yml uploads both versions with butler, only by hand or for a v* tag: publishing is the owner's decision, ask first. The .exe has Microsoft's runtime built in, as many PCs lack it; keep that. dist/ is not committed.
- The build cannot replace the .exe while the app is open. Ask before closing it.
- max-device/build.py regenerates the .amxd. The device has not had automated tests inside Live.
- Note names: the app uses C4 = middle C; the Ableton device uses C3.
