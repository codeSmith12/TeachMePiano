#define NOGDI
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#undef small
#include <juce_audio_utils/juce_audio_utils.h>
#include <set>
#include <map>
#include <cstdio>
#define private public
#undef START_JUCE_APPLICATION
#define START_JUCE_APPLICATION(x)
#include "Main.cpp"
#undef private
// Scores for each section after a test, and recordings that are still there later.
int main()
{
    ScopedJuceInitialiser_GUI gui;
    const File out (File::getSpecialLocation (File::tempDirectory).getChildFile ("FallingNotesTestOut")); out.createDirectory();
    MainComponent m; m.devices.removeMidiInputDeviceCallback ({}, &m.engine); m.engine.volume = 0;
    m.addToDesktop (ComponentPeer::windowIsTemporary); m.setTopLeftPosition (40, 40); m.setVisible (true);
    auto loop = [] (int ms) { const auto end = GetTickCount64() + ms; MSG g; while (GetTickCount64() < end) { while (GetTickCount64() < end && PeekMessageW (&g, nullptr, 0, 0, PM_REMOVE)) { TranslateMessage (&g); DispatchMessageW (&g); } MsgWaitForMultipleObjects (0, nullptr, FALSE, 1, QS_ALLINPUT); } };
    auto shot = [&] (const String& n) { auto i = m.createComponentSnapshot (m.getLocalBounds()); File f = out.getChildFile (n); f.deleteFile(); FileOutputStream o (f); PNGImageFormat().writeImageToStream (i, o); };
    int bad = 0; auto ok = [&] (const char* n, bool b) { bad += ! b; std::printf ("%s  %s\n", b ? "PASS" : "FAIL", n); std::fflush (stdout); };
    const File folder = m.settingsFile.getFile().getSiblingFile ("progress"); if (! folder.getFullPathName().contains ("Falling Notes Test")) return 9; folder.deleteRecursively();
    m.settingsFile.clear(); m.settingsFile.setValue ("startMode", "now"); m.setSize (1100, 700);
    using Loop = MainComponent::LoopMode;
    auto midi = [&] (int p, bool on) { auto x = on ? MidiMessage::noteOn (1, p, 0.7f) : MidiMessage::noteOff (1, p); x.setTimeStamp (Time::getMillisecondCounterHiRes() * 0.001); m.engine.handleIncomingMidiMessage (nullptr, x); };
    // plays a memory test: leaves out these notes, and stops after this many
    auto play = [&] (std::set<size_t> skip, size_t stop = 9999, int wrongAt = -1) { m.startTest (false); const auto want = m.test->setup.want; for (size_t i = 0; i < want.size() && i < stop; ++i) { if ((int) i == wrongAt) { midi (30, true); loop (3); midi (30, false); } if (skip.count (i)) continue; midi (want[i].pitch, true); loop (3); midi (want[i].pitch, false); loop (2); } loop (40); m.test->finishIfStarted(); return want; };
    auto recordings = [&] { return folder.getChildFile ("recordings").findChildFiles (File::findFiles, false, "*.take").size(); };

    m.openPiece ("built-in:Ode to Joy"); m.choose (1); m.setWaiting (false); const auto s = m.engine.song.sections; const int n = (int) s.size();
    std::vector<size_t> first; { const auto all = m.wantedNotes (0, 1e9); size_t k = 0; for (int i = 0; i < n; ++i) { while (k < all.size() && all[k].start < s[(size_t) i].start - 0.02) ++k; first.push_back (k); } }

    // two sections on a loop
    m.goTo (s[1].start); m.loopSections (1, 2); play ({ 3 }); { const auto& l = m.test->sections; ok ("a line for each of the two sections", l.size() == 2 && l[0].name == s[1].name && l[1].name == s[2].name && l[0].percent < 100 && l[1].percent == 100 && l[0].best == -1 && l[0].finished && l[1].finished); }
    ok ("saved, but not as a playthrough", m.progress.sectionScores.size() == 2 && m.progress.runs.empty() && m.test->comparison.contains ("Saved for each section")); const int before = m.test->sections[0].percent; m.endTest();
    play ({}, 9999, 2); ok ("a wrong key goes to its section", m.test->sections[0].percent < 100 && m.test->sections[1].percent == 100 && m.test->sections[0].best == before); m.endTest();

    // the whole song, stopped early, then all of it
    m.setLoop (Loop::off); play ({}, first[1] + 5); { const auto& l = m.test->sections; ok ("stopped early: finished ones count, the other is shown as not finished", l.size() == 2 && l[0].finished && l[0].percent == 100 && ! l[1].finished && m.progress.sectionScores.size() == 5 && m.progress.runs.empty() && m.test->comparison.contains ("did not get to the end")); } m.endTest();
    play ({ first[2] + 1, first[2] + 2 }); loop (40); shot ("kept_result.png"); ok ("the whole song: all sections, and a playthrough", (int) m.test->sections.size() == n && m.progress.runs.size() == 1 && (int) m.progress.sectionScores.size() == 5 + n);
    { int right = 0, total = 0; const auto& r = m.test->result; const auto parts = memoryParts (m.test->setup.want, r, m.engine.song.beatsPerBar, [&] (double b) { return m.engine.song.sectionAt (b + 0.01); }); for (auto& [i, p] : parts) { right += p.score.correct; total += p.score.total; } ok ("which add up to the whole", right == r.correct && total == r.total); } m.endTest();
    m.setLoop (Loop::twoBars); play ({}); ok ("two bars of a section are no section", m.test->sections.empty() && m.test->comparison.contains ("Not saved")); m.endTest(); m.setLoop (Loop::off);
    m.startTest (false); midi (21, true); midi (21, false); loop (40); m.test->finish(); ok ("nothing right: no scores", m.test->sections.empty() && (int) m.progress.sectionScores.size() == 5 + n); m.endTest();

    // a timed test of one section
    m.goTo (0); m.setLoop (Loop::section); m.speed.setValue (200); m.startTest (true); { const auto want = m.test->setup.want; size_t i = 0; const auto t0 = GetTickCount64(); while (m.test->isRunning() && GetTickCount64() - t0 < 25000) { loop (2); if (i < want.size() && i != 4 && m.engine.position >= want[i].start) { midi (want[i].pitch, true); midi (want[i].pitch, false); ++i; } else if (i == 4) ++i; } }
    loop (40); ok ("timed test: its section is saved with the speed", m.progress.sectionScores.back().kind == Performance::timed && m.progress.sectionScores.back().speed > 1.4 && m.progress.sectionScores.back().percent >= 85 && m.progress.sectionScores.back().percent < 100 && ! m.test->sections.empty()); std::printf ("      %d%%\n", m.progress.sectionScores.back().percent); m.endTest(); m.setLoop (Loop::off); m.speed.setValue (100);

    // a run with Wait for me from partway, then away to another song
    m.setWaiting (true); m.goTo (s[(size_t) n - 1].start); for (int k = 0; k < 200 && m.card == nullptr; ++k) { std::set<int> want; for (auto c : m.chord()) want.insert (m.engine.song.notes[c].pitch); auto down = m.held; for (auto& [p, h] : down) midi (p, false); loop (4); for (int p : want) midi (p, true); loop (30); }
    while (! m.held.empty()) { midi (m.held.begin()->first, false); loop (10); }
    ok ("a run is recorded too", m.card != nullptr && m.progress.recordings.back().kind == Performance::wait && m.progress.recordings.back().part.startsWith ("From bar") && (int) m.progress.recordings.size() == recordings()); const auto kept = m.progress.recordings; const auto take = m.lastTake; m.closeCard(); m.setWaiting (false);
    m.openPiece ("built-in:Hot Cross Buns"); ok ("away: nothing at hand", m.lastTake == nullptr);
    { const auto p = m.store.load ("built-in:Ode to Joy"); ok ("on disk: the scores and the recordings", (int) p.sectionScores.size() == 6 + n && p.sectionScores[0].name == s[1].name && p.recordings.size() == kept.size() && p.recordings[0].part.contains (s[1].name) && p.recordings[0].percent == kept[0].percent); }
    { const auto r = m.recordings.load (kept.back().when); bool same = r != nullptr && r->notes.size() == take->notes.size() && r->events.size() == take->events.size() && r->missed.size() == take->missed.size() && r->fromWait; if (same) for (size_t i = 0; i < r->notes.size(); ++i) same &= r->notes[i].pitch == take->notes[i].pitch && r->notes[i].status == take->notes[i].status && std::abs (r->notes[i].startBeat - take->notes[i].startBeat) < 0.001; ok ("the same as what was played", same); std::printf ("      %d bytes for %d notes\n", (int) m.recordings.fileFor (kept.back().when).getSize(), (int) take->notes.size()); }

    // from the progress of another song: opens it, plays it, and Done goes back
    m.showProgress (ProgressPanel::recordings); m.panel->songChoice.setSelectedId (2, sendNotificationSync); loop (30); ok ("My progress lists them", m.panel->progress.id == "built-in:Ode to Joy" && m.panel->listens.size() == (int) kept.size() && m.panel->listens[0]->isVisible()); shot ("kept_list.png");
    m.panel->listens[m.panel->listens.size() - 1]->onClick(); loop (300); ok ("the first one plays again", m.progress.id == "built-in:Ode to Joy" && m.replayMode && m.panel == nullptr && m.lastTake->fromMemory && m.lastTake->missed.size() == 1 && m.hands == 1); m.engine.seekReplay (m.lastTake->notes[2].startSec); loop (60); shot ("kept_replay.png");
    m.replayClose.onClick(); loop (30); ok ("Done goes back to the list", ! m.replayMode && m.panel != nullptr && m.panel->view == ProgressPanel::recordings); m.recordings.fileFor (kept[1].when).deleteFile();
    m.panel->show (ProgressPanel::sections); loop (30); ok ("a row for each section", m.panel->rows.size() == 1 && m.panel->rows[0].last->kind == Performance::timed); m.panel->choice.setSelectedId ((int) Performance::memory * 4 + 1, sendNotificationSync); loop (30); ok ("for the memory test too", (int) m.panel->rows.size() == n && m.panel->rows[1].times == 3 && m.panel->rows[1].best == 100); shot ("kept_sections.png");
    m.setSize (860, 560); loop (30); shot ("kept_small.png"); m.panel->show (ProgressPanel::playthroughs); loop (30); shot ("kept_runs.png"); m.panel->show (ProgressPanel::recordings); MouseWheelDetails w {}; w.deltaY = -0.2f; for (int i = 0; i < 30; ++i) m.panel->mouseWheelMove (MouseEvent (Desktop::getInstance().getMainMouseSource(), {}, {}, 0, 0, 0, 0, 0, m.panel.get(), m.panel.get(), {}, {}, {}, 1, false), w); ok ("scrolls no further than the end", m.panel->firstRow == jmax (0, m.panel->listens.size() - m.panel->rowsThatFit())); m.closeProgress();

    // changed sections, and no more than 20 recordings
    m.changeSections ([] (Song& x) { x.setSection (x.sections[1].start, "New name"); }); m.showProgress (ProgressPanel::sections); { bool named = false; for (auto& x : m.panel->progress.sectionScores) named |= x.name == "New name"; ok ("a new name shows", named); } m.closeProgress();
    m.changeSections ([] (Song& x) { x.removeSection (1); }); m.showProgress (ProgressPanel::sections); { bool gone = true; for (auto& x : m.panel->progress.sectionScores) gone &= std::abs (x.start - s[1].start) > 0.02 && std::abs (x.start - s[0].start) > 0.02; ok ("sections with other bars do not", gone && ! m.progress.sectionScores.empty()); } m.closeProgress(); m.restoreSections();
    m.lastTake = take; for (int i = 0; i < 25; ++i) m.keepRecording (Performance::wait, i, "Whole song"); ok ("the oldest go first", m.progress.recordings.size() == 20 && recordings() == 20 && m.progress.recordings.back().percent == 24);
    { const auto when = m.progress.recordings.front().when; m.lastTakeWhen = when; m.startHearBack(); m.replaySave.onClick(); ok ("Save says when it was", m.replaySave.getToggleState() && m.replaySave.getButtonText().startsWith ("Saved ") && m.replaySave.getButtonText().contains (":")); loop (40); shot ("kept_saved.png"); m.stopHearBack();
      for (int i = 0; i < 25; ++i) m.keepRecording (Performance::wait, i, "Whole song");
      ok ("a saved one stays, besides the last 20", m.progress.recordings.size() == 21 && recordings() == 21 && m.progress.recordings[0].when == when && m.recordings.load (when) != nullptr && m.store.load (m.progress.id).recordings[0].saved);
      m.showProgress (ProgressPanel::recordings); loop (30); shot ("kept_saves.png"); auto* b = m.panel->saves.getLast(); ok ("the list shows it", b->getButtonText() == "Saved" && m.panel->saves[0]->getButtonText() == "Save"); b->onClick(); ok ("and can let it go again", ! m.progress.recordings[0].saved && m.recordings.load (when) != nullptr); m.closeProgress();
      m.keepRecording (Performance::wait, 1, "Whole song"); ok ("then it goes in its turn", m.progress.recordings.size() == 20 && m.recordings.load (when) == nullptr);
      const auto id = m.progress.id; const auto last = m.progress.recordings.back().when; m.openPiece ("built-in:Hot Cross Buns"); m.saveRecording (id, last, true); ok ("also for a song that is not open", m.store.load (id).recording (last)->saved); m.openPiece (id); m.lastTake = take; }
    { const auto f = m.recordings.fileFor (m.progress.recordings[0].when); f.replaceWithText ("damaged"); ok ("a damaged file is nothing", m.recordings.load (m.progress.recordings[0].when) == nullptr && m.recordings.load (5) == nullptr); }
    m.openPiece ("scale:C major scale, 1 octave"); loop (20); m.progressChanged = false;
    folder.deleteRecursively(); std::printf ("%d failed\n", bad); std::fflush (stdout); TerminateProcess (GetCurrentProcess(), (UINT) bad);
}
