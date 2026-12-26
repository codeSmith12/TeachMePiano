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
// The tour at the first start.
int main()
{
    ScopedJuceInitialiser_GUI gui; int bad = 0; auto ok = [&] (const String& n, bool b) { bad += ! b; std::printf ("%s  %s\n", b ? "PASS" : "FAIL", n.toRawUTF8()); std::fflush (stdout); };
    MainComponent m; m.devices.removeMidiInputDeviceCallback ({}, &m.engine); m.engine.volume = 0;
    const File folder = m.settingsFile.getFile().getSiblingFile ("progress"); if (! folder.getFullPathName().contains ("Falling Notes Test")) TerminateProcess (GetCurrentProcess(), 9); folder.deleteRecursively(); m.settingsFile.clear();
    m.addToDesktop (ComponentPeer::windowIsTemporary); m.setSize (1200, 720); m.setVisible (true); m.openPiece ("built-in:Clair de Lune (Debussy)"); m.waitAtStart();
    const auto loop = [&] (int ms) { const auto end = GetTickCount64() + ms; MSG g; while (GetTickCount64() < end) { while (GetTickCount64() < end && PeekMessageW (&g, nullptr, 0, 0, PM_REMOVE)) { TranslateMessage (&g); DispatchMessageW (&g); } MsgWaitForMultipleObjects (0, nullptr, FALSE, 1, QS_ALLINPUT); } };
    const File out = File::getSpecialLocation (File::tempDirectory).getChildFile ("FallingNotesTestOut"); out.createDirectory();
    const auto shot = [&] (Component& c, const String& n) { auto i = c.createComponentSnapshot (c.getLocalBounds()); File f = out.getChildFile (n); f.deleteFile(); FileOutputStream o (f); PNGImageFormat().writeImageToStream (i, o); };
    auto& t = m.tour; const auto next = [&] { t.next.onClick(); loop (60); };

    ok ("not by itself in tests", ! t.isOn());
    m.welcomeAtStart(); m.welcome->choices[0]->onClick(); loop (80); ok ("after the first answer", t.isOn() && t.isVisible() && ! m.tourRing.isVisible() && m.welcome == nullptr); shot (m, "tour_1.png");
    m.keyPressed (KeyPress (KeyPress::escapeKey)); loop (40); ok ("Escape ends it", ! t.isOn() && ! t.isVisible() && ! m.tourRing.isVisible());
    m.welcomeAtStart(); ok ("and it does not come back by itself", m.welcome == nullptr && ! t.isOn());
    m.showWelcome(); m.welcome->choices[1]->onClick(); loop (60); ok ("nor when you change your answer later", ! t.isOn());
    m.settingsFile.removeValue ("skill"); m.welcomeAtStart(); m.skipWelcome(); loop (60); ok ("also without an answer", t.isOn());

    // every step fits, at every size
    for (auto [w, h] : { std::pair<int, int> { 860, 560 }, { 1200, 720 }, { 2560, 1392 } })
    {
        m.setSize (w, h); m.startTour(); bool fits = true, rings = true; int n = 1;
        for (;; ++n)
        {
            loop (40); fits &= m.getLocalBounds().contains (t.getBounds()) && t.getY() >= m.stripBottom && t.getHeight() < 260; for (auto* b : { &t.skip, &t.back, &t.next }) if (b->isVisible()) fits &= t.getLocalBounds().contains (b->getBounds()) && b->getY() >= 42 + t.written().getHeight();
            if (n > 1) rings &= m.tourRing.isVisible() && t.step().target->isVisible() && m.tourRing.getBounds().contains (t.step().target->getBounds()) && ! t.getBounds().intersects (t.step().target->getBounds());
            if (w == 860) shot (m, "tour_small_" + String (n) + ".png");
            if (t.number() + 1 == (int) t.steps.size()) break; t.next.onClick();
        }
        ok (String (w) + " wide: every step fits and points at its button", fits && rings && n == 10); next(); ok ("  Finish ends it", ! t.isOn());
    }
    m.setSize (1200, 720);

    // trying the buttons
    const int hands = m.hands; const bool waiting = m.waiting; m.startTour(); while (t.number() + 1 < (int) t.steps.size()) next(); ok ("it changes nothing by itself", m.hands == hands && m.waiting == waiting && ! m.isGoing()); m.endTour();
    m.choose (3); m.startTour(); next(); loop (40); ok ("a song: not tried yet", t.number() == 1 && ! t.done); m.openPiece ("built-in:Ode to Joy"); loop (60); ok ("picked one: a tick, and still here", t.done && t.number() == 1); shot (m, "tour_done.png");
    next(); m.listen.onClick(); loop (150); ok ("listening: one line, out of the way", t.done && t.small && t.getHeight() < 45 && t.isVisible()); shot (m, "tour_listen.png"); m.listen.onClick(); loop (60); ok ("and back", ! t.small && ! m.isGoing());
    next(); m.right.onClick(); loop (60); ok ("right hand", t.done && m.hands == 1); m.key (60, true, 0); m.key (60, false, 0); loop (60); ok ("one line while keys are played", t.small); m.lastKeyTime -= 10; loop (60); ok ("the card again after a pause", ! t.small);
    next(); ok ("a new step starts without a tick", ! t.done); m.left.onClick(); loop (60); ok ("left hand", t.done); next(); m.both.onClick(); loop (60); ok ("both", t.done);
    next(); m.wait.onClick(); loop (60); ok ("Wait for me", t.done);
    next(); m.memoryMenu.onClick(); loop (60); ok ("Memory: the card moves below what opens", t.done && m.memoryPopover.isVisible() && t.isVisible() && ! t.getBounds().intersects (m.memoryPopover.getBounds())); shot (m, "tour_memory.png");
    m.memory.onClick(); loop (60); ok ("away during a test", ! t.isVisible() && ! m.tourRing.isVisible()); m.endTest(); loop (60); ok ("back after it", t.isVisible());
    next(); t.back.onClick(); loop (40); ok ("Back", t.step().title == "Play it from memory"); next(); next();
    m.planButton.onClick(); loop (60); ok ("away while the plan is open", m.planPanel != nullptr && ! t.isVisible()); m.closeProgress(); loop (60); ok ("back, with a tick", t.isVisible() && t.done); shot (m, "tour_last.png"); next(); ok ("finished", ! t.isOn());
    m.setWaiting (false); m.startTour(); m.togglePlay(); loop (60); ok ("Play works during the tour, and its card is clear of the message", m.isGoing() && t.small && ! (m.readyToPlay && t.getBounds().intersects (m.startBannerBounds()))); shot (m, "tour_play.png"); m.togglePlay();
    t.skip.onClick(); loop (60); ok ("Skip tour ends it", ! t.isOn());
    { AudioDeviceManager none; SettingsPanel s (none, 88, [] (int) {}); bool shown = false; s.addInput (false, [] (bool) {}, [] {}, [] {}, [] {}, [&] { shown = true; }); s.setVisible (true); s.tour.onClick(); ok ("Settings shows it again", shown && s.tour.isVisible() && ! s.tour.getBounds().intersects (s.keys.getBounds()) && ! s.tour.getBounds().intersects (s.about.getBounds()) && ! s.tour.getBounds().intersects (s.level.getBounds())); shot (s, "tour_settings.png"); }
    m.progressChanged = false; folder.deleteRecursively(); m.settingsFile.clear();
    std::printf ("%d failed\n", bad); std::fflush (stdout); TerminateProcess (GetCurrentProcess(), (UINT) (bad != 0));
}
