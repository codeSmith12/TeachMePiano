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
// The memory and timed tests in the real window: starting, finishing, and hearing them back.
int main()
{
    ScopedJuceInitialiser_GUI gui;
    const File out (File::getSpecialLocation (File::tempDirectory).getChildFile ("FallingNotesTestOut")); out.createDirectory();
    MainComponent m; m.devices.removeMidiInputDeviceCallback ({}, &m.engine); m.engine.volume = 0;
    m.addToDesktop (ComponentPeer::windowIsTemporary); m.setTopLeftPosition (40, 40); m.setVisible (true);
    auto loop = [] (int ms) { const auto end = GetTickCount64() + ms; MSG g; while (GetTickCount64() < end) { while (GetTickCount64() < end && PeekMessageW (&g, nullptr, 0, 0, PM_REMOVE)) { TranslateMessage (&g); DispatchMessageW (&g); } MsgWaitForMultipleObjects (0, nullptr, FALSE, 1, QS_ALLINPUT); } };
    auto shot = [&] (const String& n) { auto i = m.createComponentSnapshot (m.getLocalBounds()); File f = out.getChildFile (n); f.deleteFile(); FileOutputStream o (f); PNGImageFormat().writeImageToStream (i, o); };
    int bad = 0; auto ok = [&] (const char* n, bool b) { bad += ! b; std::printf ("%s  %s\n", b ? "PASS" : "FAIL", n); std::fflush (stdout); };
    const File folder = m.settingsFile.getFile().getSiblingFile ("progress"); if (! folder.getFullPathName().contains ("Falling Notes Test")) return 9;
    folder.deleteRecursively(); m.settingsFile.removeValue ("autoLevel"); m.settingsFile.setValue ("startMode", "now"); m.settingsFile.setValue ("hands", true); m.setTheme ("Aurora");

    auto open = [&] (const char* id) { m.openPiece (id); };

    // a memory test that is not saved says why
    { open ("built-in:Ode to Joy"); m.choose (1); const auto before = m.progress.runs.size(); auto test = [&] (bool looped, size_t leave) { m.setLoop (looped ? MainComponent::LoopMode::section : MainComponent::LoopMode::off); m.startTest (false); const auto want = m.test->setup.want; for (size_t i = 0; i + leave < want.size(); ++i) m.key (want[i].pitch, true, 0); m.test->finish(); const auto says = m.test->comparison; m.endTest(); return says; };
      ok ("memory test on a loop: not saved, and says so", test (true, 0).contains ("part on the loop") && m.progress.runs.size() == before); ok ("not played to the end: the same", test (false, 20).contains ("did not get to the end") && m.progress.runs.size() == before); ok ("whole song: saved", ! test (false, 0).contains ("Not saved") && m.progress.runs.size() == before + 1); m.held.clear(); folder.deleteRecursively(); }

    // starting a memory test with Space or its button must not end it
    { open ("built-in:Ode to Joy"); m.choose (1); m.startTest (false); loop (40); shot ("mem_ready.png"); m.keyPressed (KeyPress (KeyPress::spaceKey)); m.test->main.onClick(); ok ("nothing played yet: it goes on", m.test->isRunning() && ! m.test->main.isEnabled());
      const auto want = m.test->setup.want; for (auto& n : want) m.key (n.pitch, true, 0); ok ("then it can be finished", m.test->main.isEnabled()); m.keyPressed (KeyPress (KeyPress::spaceKey)); ok ("with every key counted", ! m.test->isRunning() && m.test->result.percent() == 100 && m.test->octaves == 0);
      for (int o : { -1, 1 }) { m.test->main.onClick(); for (auto& n : want) m.key (n.pitch + 12 * o, true, 0); m.test->finish(); ok ("another octave is noticed", m.test->octaves == o); } loop (40); shot ("mem_octave.png");
      m.test->main.onClick(); for (int i = 0; i < 40; ++i) m.key (40 + i * 7 % 24, true, 0); m.test->finish(); ok ("wrong notes are just wrong", m.test->octaves == 0); m.endTest(); m.startTest (true); ok ("a timed test can be stopped at any time", m.test->main.isEnabled()); m.endTest(); m.held.clear(); folder.deleteRecursively(); }

    // Hear it back after a memory test: at your own pace, with a pause, a wrong key and a missed note
    { open ("built-in:Ode to Joy"); m.choose (3); m.setSectionLevel (-1, 5); m.startTest (false); loop (40); const auto want = m.test->setup.want;
      auto midi = [&] (int p, bool on) { auto x = on ? MidiMessage::noteOn (1, p, 0.7f) : MidiMessage::noteOff (1, p); x.setTimeStamp (Time::getMillisecondCounterHiRes() * 0.001); m.engine.handleIncomingMidiMessage (nullptr, x); };
      for (size_t i = 0; i < want.size(); ++i) { if (i == 20) continue; if (i == 10) { midi (30, true); loop (30); midi (30, false); } midi (want[i].pitch, true); loop (i == 30 ? 700 : 25); midi (want[i].pitch, false); loop (10); }
      loop (40); m.keyPressed (KeyPress (KeyPress::spaceKey)); loop (40); shot ("mem_result.png"); ok ("a replay is offered", m.test->offerReplay && m.test->replay.isVisible() && m.test->result.correct == (int) want.size() - 1);
      const auto t = m.lastTake; int wrong = 0, right = 0; bool placed = true; size_t k = 0; const size_t gone = t->missedIndices.empty() ? 999 : *t->missedIndices.begin(); for (auto& n : t->notes) { if (n.status == TakeNote::wrong) { ++wrong; placed &= n.pitch == 30 && n.startBeat >= want[9].start && n.startBeat <= want[10].start + 0.01; continue; } if (k == gone) ++k; placed &= n.pitch == want[k].pitch && std::abs (n.startBeat - want[k].start) < 0.01; ++k; ++right; }
      ok ("each key is on its own note, the wrong one in between", placed && wrong == 1 && right == (int) want.size() - 1); ok ("and the missed one is marked", t->missedIndices.size() == 1 && gone < want.size() && want[gone].pitch == want[20].pitch && std::abs (want[gone].start - want[20].start) <= 2);
      m.keyPressed (KeyPress (KeyPress::spaceKey)); loop (900); ok ("Space takes you through it", m.test == nullptr && m.replayMode); { bool all = m.shown.size() > 0; for (auto& n : m.engine.song.notes) all &= ! m.isHidden (n); ok ("with the written notes, though they are hidden in practice", all); }
      if (m.engine.isReplaying()) { const double was = m.engine.position; loop (300); ok ("the song moves along", m.engine.position > was); } else std::printf ("      no sound device: not played\n"); m.engine.seekReplay (t->notes[10].startSec); loop (60); shot ("mem_replay.png"); m.stopHearBack(); ok ("hidden again afterwards", ! m.hidden.empty() && m.isHidden (m.engine.song.notes[0]));
      m.startTest (false); m.key (21, true, 0); m.test->finish(); ok ("nothing right: no replay", ! m.test->offerReplay && ! m.test->replay.isVisible()); m.endTest(); m.held.clear();
      m.speed.setValue (150); m.startTest (true); loop (100); midi (30, true); midi (30, false); { size_t i = 0; const auto t0 = GetTickCount64(); while (i < 25 && GetTickCount64() - t0 < 15000) { loop (4); if (m.engine.position >= want[i].start) { midi (want[i].pitch, true); midi (want[i].pitch, false); ++i; } } } loop (60); m.test->finish(); ok ("a timed test too, without the count-in", m.test->offerReplay && m.lastTake->notes.size() == 25 && ! m.lastTake->fromMemory); m.endTest(); m.held.clear(); m.speed.setValue (100); open ("built-in:Hot Cross Buns"); m.progressChanged = false; folder.deleteRecursively(); }

    std::printf ("%d failed\n", bad); std::fflush (stdout); TerminateProcess (GetCurrentProcess(), (UINT) bad);
}
