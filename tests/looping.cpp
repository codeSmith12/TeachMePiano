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
// A loop waits for your first keys each time around.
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
    m.settingsFile.clear(); m.settingsFile.setValue ("startMode", "keys"); m.setSize (1100, 700);
    m.openPiece ("built-in:Ode to Joy"); m.choose (1); m.setWaiting (false); m.goTo (0); m.setLoop (MainComponent::LoopMode::section);
    const double start = m.engine.getLoopStart(), end = m.engine.getLoopEnd();
    const auto want = m.wantedNotes (start, end); const int first = want.front().pitch, other = first == 72 ? 71 : 72;
    auto press = [&] (int p) { m.key (p, true, m.engine.heardBeat()); }; auto release = [&] (int p) { m.key (p, false, m.engine.heardBeat()); };
    auto tap = [&] (int p) { press (p); release (p); };
    auto toEnd = [&] (double before) { m.engine.position = end - before; };
    auto paused = [&] { return m.readyToPlay && ! m.engine.playing && std::abs (m.engine.position - want.front().start) < 0.001; };

    m.togglePlay(); ok ("Play waits for the first key", paused()); tap (first); loop (100); ok ("and starts", m.engine.playing);
    toEnd (0.3); loop (700); ok ("the end of the loop waits too", paused() && m.engine.isLooping() && ! m.waiting); shot ("loop_wait.png");
    loop (500); ok ("for as long as you like", paused());
    tap (other); loop (50); ok ("another key does not start it", paused());
    tap (first); loop (150); ok ("the first key does", m.engine.playing && m.engine.position < start + 2);
    toEnd (0.3); loop (700); ok ("and again the next time", paused()); m.startNow.onClick(); loop (50); ok ("Start now works", m.engine.playing);
    toEnd (0.3); loop (700); m.togglePlay(); ok ("Stop works", ! m.isGoing()); m.togglePlay(); tap (first);

    // the first key a little before the end; the last note of this loop is not the same key
    const bool same = want.back().pitch == first;
    toEnd (0.1); press (first); loop (300); ok ("a little early counts", same || (m.engine.playing && m.engine.position < start + 2)); release (first);
    if (! m.engine.playing) tap (first);
    press (first); loop (400); toEnd (0.1); loop (300); ok ("a key held since long before does not", paused()); release (first); tap (first);

    m.setLoop (MainComponent::LoopMode::twoBars); if (! m.engine.playing) { m.togglePlay(); tap (first); } m.engine.position = m.engine.getLoopEnd() - 0.2; loop (500); ok ("two bars wait too", m.readyToPlay && ! m.engine.playing);
    m.togglePlay(); m.setLoop (MainComponent::LoopMode::off); m.goTo (0); m.setLoop (MainComponent::LoopMode::section);
    m.listen.onClick(); loop (50); toEnd (0.2); loop (500); ok ("Listen goes round", m.listening && m.engine.playing && m.engine.position < end - 1); m.listen.onClick();
    m.settingsFile.setValue ("startMode", "now"); m.togglePlay(); loop (50); toEnd (0.2); loop (500); ok ("so does starting right away", m.engine.playing && m.engine.position < end - 1); m.togglePlay();
    m.settingsFile.setValue ("startMode", "keys");
    m.choose (0); m.togglePlay(); loop (50); toEnd (0.2); loop (500); ok ("and with no hand to play", m.engine.playing); m.togglePlay(); m.choose (1);

    // Back to the start, on the screen and with a button taught as on the owner's keyboard, where it has the number of the modulation wheel
    m.setLoop (MainComponent::LoopMode::off); m.buttons.fromString ("control:1:8:r|control:1:6:r|control:1:2:r|control:1:3:r|control:1:1||"); m.takeButtons();
    auto send = [&] (int v) { auto x = MidiMessage::controllerEvent (1, 1, v); x.setTimeStamp (MainComponent::clock()); m.engine.handleIncomingMidiMessage (nullptr, x); };
    for (int how = 0; how < 3; ++how)
    {
        auto back = [&] { if (how == 0) m.restart.onClick(); else { send (127); loop (how == 1 ? 60 : 400); send (0); } loop (80); };
        std::printf ("   %s\n", how == 0 ? "on the screen" : how == 1 ? "a quick press" : "a long press");
        m.goTo (20); back(); ok ("stopped", m.engine.position < 0.01 && ! m.isGoing());
        m.goTo (20); m.togglePlay(); back(); ok ("waiting for the first key", m.engine.position < 0.01 && m.readyToPlay);
        tap (first); m.engine.position = 20; back(); ok ("playing", m.engine.position < 0.01 && m.readyToPlay); m.togglePlay();
        m.setWaiting (true); m.goTo (20); back(); ok ("Wait for me", m.engine.position < 0.01 && m.waiting); m.setWaiting (false);
        m.goTo (20); m.listen.onClick(); loop (50); back(); ok ("Listen", m.listening && m.engine.playing && m.engine.position < 2); m.listen.onClick(); ok ("and stops there", m.engine.position < 0.01);
    }
    m.setLoop (MainComponent::LoopMode::section);

    // by heart: each time around is still marked, with the last key late
    m.setByHeart (true); m.setSectionLevel (0, 2); m.engine.speed = 3; m.goTo (start);
    for (int pass = 0; pass < 2; ++pass)
    {
        if (! m.isGoing()) m.togglePlay();
        tap (first);
        for (size_t i = 1; i < want.size(); ++i) { const auto t = GetTickCount64(); while (m.engine.playing && m.engine.position < want[i].start && GetTickCount64() - t < 8000) loop (2); tap (want[i].pitch); }
        const auto t = GetTickCount64(); while (m.engine.playing && GetTickCount64() - t < 8000) loop (2);
        loop (30); if (pass == 0) { ok ("by heart: waits between", paused()); loop (600); ok ("and says how it went", m.notice.contains ("100%") && paused()); shot ("loop_heart.png"); }
    }
    loop (600); ok ("two clean times around go up", m.progress.findSection (start, 1) != nullptr && m.sectionLevel (0) == 3); std::printf ("      %s\n", m.notice.toRawUTF8());
    if (m.isGoing()) m.togglePlay();
    folder.deleteRecursively(); std::printf ("%d failed\n", bad); std::fflush (stdout); TerminateProcess (GetCurrentProcess(), (UINT) bad);
}
