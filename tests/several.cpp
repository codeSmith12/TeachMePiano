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
// Several sections on one loop: dragging across their names, Shift, the Loop panel, and a memory test of just that part.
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
    using Loop = MainComponent::LoopMode; using Two = std::pair<int, int>;
    m.openPiece ("built-in:Clair de Lune (Debussy)"); m.choose (1); m.setWaiting (false); m.goTo (0);
    const auto& s = m.engine.song.sections; const int n = (int) s.size(); std::printf ("   %d sections\n", n);
    auto covers = [&] (int a, int b) { return m.loopedSections() == Two (a, b) && std::abs (m.engine.getLoopStart() - s[(size_t) a].start) < 0.001 && std::abs (m.engine.getLoopEnd() - m.engine.song.sectionEnd (b)) < 0.001; };

    // the mouse: pressed on one name, moved, let go over another
    auto event = [&] (int on, int at, ModifierKeys k, bool moved)
    {
        auto* b = m.sectionButtons[on]; const auto down = b->getLocalBounds().getCentre().toFloat(); const auto to = b->getLocalPoint (m.sectionButtons[at], m.sectionButtons[at]->getLocalBounds().getCentre().toFloat());
        return MouseEvent (Desktop::getInstance().getMainMouseSource(), to, k, 0, 0, 0, 0, 0, b, b, Time::getCurrentTime(), down, Time::getCurrentTime(), 1, moved);
    };
    const auto leftKey = ModifierKeys (ModifierKeys::leftButtonModifier);
    auto drag = [&] (int a, int b, bool drop = true) { auto* x = m.sectionButtons[a]; x->mouseDown (event (a, a, leftKey, false)); x->mouseDrag (event (a, b, leftKey, true)); if (drop) x->mouseUp (event (a, b, leftKey, true)); };
    auto shift = [&] (int a) { const ModifierKeys k (ModifierKeys::leftButtonModifier | ModifierKeys::shiftModifier); m.sectionButtons[a]->mouseDown (event (a, a, k, false)); m.sectionButtons[a]->mouseUp (event (a, a, k, false)); };
    auto lit = [&] (int a, int b) { bool all = true; for (int i = 0; i < n; ++i) all &= (bool) m.sectionButtons[i]->getProperties()["looped"] == (i >= a && i <= b); return all; };

    drag (1, 3, false); ok ("while dragging, only shown", ! m.engine.isLooping() && lit (1, 3) && m.engine.position < 0.01); m.sectionButtons[1]->mouseUp (event (1, 3, leftKey, true));
    ok ("let go: three sections on the loop", covers (1, 3) && lit (1, 3) && std::abs (m.engine.position - s[1].start) < 0.001 && m.loopSection.getToggleState()); loop (60); shot ("several.png");
    drag (3, 2); ok ("backwards too", covers (2, 3)); drag (2, 2); ok ("a drag on one name loops nothing new", covers (2, 3));
    shift (0); ok ("Shift: from where it began", covers (0, 3)); shift (4); ok ("the other way", covers (3, 4)); shift (3); ok ("and shorter", covers (3, 3));
    m.addAfter.onClick(); m.addBefore.onClick(); ok ("the Loop panel adds on both sides", covers (2, 4));
    m.chooseSection (3); ok ("a name on the loop: goes there, keeps the loop", covers (2, 4) && std::abs (m.engine.position - s[3].start) < 0.001);
    m.chooseSection (0); ok ("another name: the loop moves there", covers (0, 0)); ok ("nothing before the first", ! m.addBefore.isEnabled() && m.addAfter.isEnabled());
    m.loopSection.onClick(); ok ("off again", ! m.engine.isLooping() && lit (-1, -1)); m.goTo (s[1].start + 1); m.addAfter.onClick(); ok ("with no loop, from where you are", covers (1, 2));
    m.setLoop (Loop::twoBars); ok ("two bars are not sections", lit (-1, -1) && m.loopedSections().first < 0); m.setLoop (Loop::off);
    m.goTo (0); m.setLoop (Loop::section); for (int i = 0; i < n + 2; ++i) m.addAfter.onClick(); ok ("no further than the end", covers (0, n - 1) && ! m.addAfter.isEnabled());

    // playing across the seam, and making the loop longer while playing
    m.setLoop (Loop::off); m.goTo (s[1].start); m.setLoop (Loop::section); m.togglePlay(); m.engine.position = s[2].start - 1; loop (50); const double was = m.engine.position;
    m.addAfter.onClick(); ok ("longer while playing: goes on playing", covers (1, 2) && m.engine.playing && m.engine.position >= was - 0.01);
    { const auto t = GetTickCount64(); while (m.engine.position < s[2].start + 0.2 && m.engine.position >= was - 0.1 && GetTickCount64() - t < 6000) loop (5); } ok ("no stop between the two", m.engine.playing && m.engine.position >= s[2].start);
    m.engine.position = m.engine.getLoopEnd() - 0.2; { const auto t = GetTickCount64(); while (m.engine.position > s[2].start && GetTickCount64() - t < 4000) loop (5); } ok ("at the end back to the first one", m.engine.playing && m.engine.position < s[1].start + 3); m.togglePlay();

    // remembered
    m.keepsPlace = true; m.rememberPlace(); m.keepsPlace = false; m.setLoop (Loop::off); m.openPiece ("built-in:Ode to Joy"); m.reopenPlace(); ok ("back after closing the app", m.progress.id.contains ("Clair") && covers (1, 2));
    m.rememberPlace(); m.settingsFile.setValue ("lastPlace", m.settingsFile.getValue ("lastPlace").upToLastOccurrenceOf ("|", false, false)); m.reopenPlace(); ok ("as saved by 0.1.3: one section", covers (1, 1)); m.keepsPlace = false;

    // a memory test of two sections, with a missed note, and watching it back
    m.openPiece ("built-in:Ode to Joy"); m.choose (1); m.goTo (0); const int last = jmin (2, (int) m.engine.song.sections.size() - 1); m.setLoop (Loop::off); m.goTo (m.engine.song.sections[1].start); m.loopSections (1, last); const double from = m.engine.getLoopStart(), to = m.engine.getLoopEnd();
    const auto runs = m.progress.runs.size(); m.loopMenu.onClick(); loop (60); shot ("several_panel.png"); m.testLoop.onClick();
    ok ("the test has just that part", m.test != nullptr && ! m.loopPopover.isVisible() && m.test->setup.want.front().start >= from - 0.02 && m.test->setup.want.back().start < to && m.test->setup.want.size() == m.wantedNotes (from, to).size()); std::printf ("      %s\n", m.test->setup.heading.toRawUTF8());
    auto midi = [&] (int p, bool on) { auto x = on ? MidiMessage::noteOn (1, p, 0.7f) : MidiMessage::noteOff (1, p); x.setTimeStamp (Time::getMillisecondCounterHiRes() * 0.001); m.engine.handleIncomingMidiMessage (nullptr, x); };
    { const auto want = m.test->setup.want; for (size_t i = 0; i < want.size(); ++i) { if (i == 5) continue; midi (want[i].pitch, true); loop (15); midi (want[i].pitch, false); loop (5); } loop (40);
      m.test->finishIfStarted(); loop (40); shot ("several_result.png"); ok ("one note missed", m.test->result.correct == (int) want.size() - 1 && m.test->offerReplay && m.progress.runs.size() == runs); }
    m.test->replayIfOffered(); loop (400); ok ("and you can watch it back", m.replayMode && m.engine.position >= from - 0.05 && m.engine.position < to && m.lastTake->missedIndices.size() == 1); m.engine.seekReplay (m.lastTake->notes[4].startSec); loop (60); shot ("several_replay.png");
    m.dragSections (0, 1000); m.dropSections(); ok ("dragging does nothing meanwhile", m.engine.getLoopStart() == from && m.engine.getLoopEnd() == to);
    m.stopHearBack(); loop (40); ok ("the loop is still there", m.engine.isLooping() && m.loopedSections() == Two (1, last));
    m.setLoop (Loop::off); m.testLoop.onClick(); ok ("without a loop: the section you are in", m.test != nullptr && m.engine.isLooping() && m.loopedSections().first == m.loopedSections().second); m.endTest();

    // by heart: each section on the loop is marked for itself. Clean in the first, wrong keys in the second.
    m.setByHeart (true); m.setSectionLevel (0, 2); m.setSectionLevel (1, 3); m.loopSections (0, 1); const double seam = m.engine.song.sections[1].start;
    auto level = [&] (int i) { return m.progress.findSection (m.engine.song.sections[(size_t) i].start, 1); };
    auto step = [&] { std::set<int> want, keep; for (auto k : m.chord()) want.insert (m.engine.song.notes[k].pitch); for (auto k : m.longNotes) keep.insert (m.engine.song.notes[k].pitch); auto down = m.held; for (auto& [p, h] : down) if (keep.count (p) == 0 || want.count (p) > 0) m.key (p, false, 0); for (int p : m.letGo()) m.key (p, true, 0); for (int p : want) m.key (p, true, 0); };
    m.setWaiting (true); m.goTo (0); ok ("a pass over both", m.pass.active);
    auto around = [&] (bool wrong) { int steps = 0; for (double before = -1; m.engine.position > before && steps < 500; ++steps) { before = m.engine.position; if (wrong && before > seam) { m.key (100, true, before); m.key (100, false, before); } step(); } loop (20); };
    around (true); ok ("Wait for me: marked one by one", level (0)->fading.clean == 1 && level (1)->fading.clean == 0); std::printf ("      %s\n", m.notice.toRawUTF8());
    around (true); ok ("the clean one goes up, the other does not", m.sectionLevel (0) == 3 && m.sectionLevel (1) <= 3 && m.notice.contains (m.engine.song.sections[0].name + " up to level 3")); std::printf ("      %s\n", m.notice.toRawUTF8()); shot ("several_heart.png");

    // the same with Play, in time
    m.setWaiting (false); m.setSectionLevel (0, 2); m.setSectionLevel (1, 3); m.engine.speed = 3; m.goTo (0); const auto want = m.wantedNotes (0, m.engine.getLoopEnd()); m.togglePlay();
    for (auto& x : want) { const auto t = GetTickCount64(); while (m.engine.playing && m.engine.heardBeat() < x.start && GetTickCount64() - t < 8000) loop (2); if (x.start < seam) { m.key (x.pitch, true, m.engine.heardBeat()); m.key (x.pitch, false, m.engine.heardBeat()); } else if (x.start > seam + 8) { m.key (x.pitch, true, m.engine.heardBeat()); m.key (x.pitch, false, m.engine.heardBeat()); } }
    loop (900); ok ("Play: one by one too", level (0)->fading.clean == 1 && level (1)->fading.clean == 0); std::printf ("      %s\n", m.notice.toRawUTF8()); if (m.isGoing()) m.togglePlay();
    m.openPiece ("scale:C major scale, 1 octave"); loop (20); m.progressChanged = false;
    folder.deleteRecursively(); std::printf ("%d failed\n", bad); std::fflush (stdout); TerminateProcess (GetCurrentProcess(), (UINT) bad);
}
