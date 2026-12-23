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
struct Probe : MainComponent { int frames = 0; double spent = 0, worst = 0;
  void paint (Graphics& g) override { auto t = Time::getMillisecondCounterHiRes(); MainComponent::paint (g); t = Time::getMillisecondCounterHiRes() - t; ++frames; spent += t; worst = jmax (worst, t); } };
int main()
{
    ScopedJuceInitialiser_GUI gui;
    const File out (File::getSpecialLocation (File::tempDirectory).getChildFile ("FallingNotesTestOut")); out.createDirectory();
    Probe m; m.devices.removeMidiInputDeviceCallback ({}, &m.engine); m.settingsFile.setValue ("volume", 100); m.engine.volume = 0;
    MemoryInputStream in (BinaryData::AmazingGrace_mid, BinaryData::AmazingGrace_midSize, false); m.engine.song.load (in, "Amazing Grace"); m.makeSectionButtons();
    m.showHands.setToggleState (false, dontSendNotification);
    m.addToDesktop (ComponentPeer::windowIsTemporary); m.setTopLeftPosition (40, 40); m.setVisible (true);
    auto loop = [] (int ms) { const auto end = GetTickCount64() + ms; MSG g; while (GetTickCount64() < end) { while (GetTickCount64() < end && PeekMessageW (&g, nullptr, 0, 0, PM_REMOVE)) { TranslateMessage (&g); DispatchMessageW (&g); } MsgWaitForMultipleObjects (0, nullptr, FALSE, 1, QS_ALLINPUT); } };
    auto shot = [&] (const String& n) { auto i = m.createComponentSnapshot (m.getLocalBounds()); File f = out.getChildFile (n); f.deleteFile(); FileOutputStream o (f); PNGImageFormat().writeImageToStream (i, o); };
    loop (500);
    for (auto& t : Theme::all())
    {
        m.setTheme (t.name); m.engine.seek (3); m.engine.playing = true; loop (400);
        m.frames = 0; m.spent = m.worst = 0; const double t0 = Time::getMillisecondCounterHiRes(); loop (1500); const double s = (Time::getMillisecondCounterHiRes() - t0) / 1000;
        std::printf ("%-8s %.1f frames/s, paint %.2f ms avg, %.2f ms worst, %d sparks %d puffs, beat %.2f\n", t.name, m.frames / s, m.spent / jmax (1, m.frames), m.worst, (int) m.sparks.size(), (int) m.smoke.size(), (double) m.engine.position);
        shot ("theme_" + String (t.name) + ".png"); m.engine.playing = false; m.sparks.clear();
    }
    auto ok = [] (const char* w, bool v) { std::printf ("%s  %s\n", v ? "PASS" : "FAIL", w); };
    auto count = [&] (int ms) { m.frames = 0; m.spent = m.worst = 0; loop (ms); };
    m.setTheme ("Aurora"); count (1); for (int i = 0; i < 60; ++i) m.sparks.emit (100 + 15.0f * i, 30, 550, Colours::cyan, 25);
    count (1000); std::printf ("stress: %d frames in 1 s, paint %.2f ms avg, %.2f worst, %d sparks left\n", m.frames, m.spent / jmax (1, m.frames), m.worst, (int) m.sparks.size());
    m.sparks.clear(); m.smoke.clear(); m.engine.seek (3); m.refresh(); m.showHands.setToggleState (false, dontSendNotification);
    m.setWaiting (true); loop (300); ok ("Wait for me: nothing flies until you play", m.smoke.size() == 0 && m.sparks.size() == 0 && m.sounding.empty());
    const int want = m.engine.song.notes[m.chord()[0]].pitch;
    m.key (want + 1, true, 0); loop (100); ok ("a wrong key makes no sparks", m.sparks.size() == 0 && m.smoke.size() == 0); m.key (want + 1, false, 0);
    m.setTheme ("Sakura"); m.key (want, true, 0); loop (120); ok ("the right key does", m.sparks.size() > 20);
    { bool same = true; const int hand = m.engine.song.notes[m.chord()[0]].hand; for (auto& s : m.sparks.sparks) same &= s.colour == m.theme->hand[hand][1]; for (auto& p : m.smoke.puffs) same &= p.colour == m.theme->hand[hand][1]; ok ("sparks and smoke have the note's colour", same && m.smoke.size() > 0); }
    { bool every = true; for (auto& t : Theme::all()) { m.setTheme (t.name); for (int h = 0; h < 2; ++h) every &= m.heldColour ({ true, h }).getPerceivedBrightness() > t.hand[h][0].interpolatedWith (t.hand[h][1], 0.4f).getPerceivedBrightness() + 0.03f && m.heldColour ({ false, h }) == Colour (0xffee3333); } ok ("held keys are lighter than waiting ones, wrong is red", every); m.setTheme ("Sunset"); }
    m.sparks.clear(); m.smoke.clear(); m.sounding.clear(); loop (3100); const auto before = m.sparks.size(); loop (5000); std::printf ("held 3 s: %d sparks; held 8 s: %d sparks, %d puffs\n", (int) before, (int) m.sparks.size(), (int) m.smoke.size()); ok ("holding the key: it all dies away", m.sparks.size() == 0 && m.smoke.size() == 0 && ! m.held.empty());
    m.held.clear(); loop (50); m.key (want, true, 0); loop (150);
    ok ("pressing again brings it back", m.sparks.size() > 20);
 m.held[want + 2] = { false, 0 }; loop (60); shot ("look_wait.png"); m.held.clear(); m.setWaiting (false);
    m.settingsFile.setValue ("particles", false); m.engine.playing = true; loop (300); ok ("particles off: none, smoke stays", m.sparks.size() == 0 && m.smoke.size() > 0); m.settingsFile.setValue ("smoke", false); loop (100); ok ("smoke off: none", m.smoke.size() == 0);
    m.settingsFile.setValue ("glow", false); loop (300); shot ("look_plain.png"); m.settingsFile.setValue ("glow", true); m.settingsFile.setValue ("particles", true); m.settingsFile.setValue ("smoke", true); loop (300); ok ("particles back on", m.sparks.size() > 0);
    m.engine.playing = false; loop (5000); ok ("sparks and smoke fade away after stopping", m.sparks.size() == 0 && m.smoke.size() == 0);
    ok ("unknown theme name gives the first one", &Theme::find ("x") == &Theme::all()[0] && &Theme::find ("Neon") == &Theme::all()[1]);
    m.setTheme ("Neon"); m.startTest (false); loop (200); shot ("look_test.png"); ok ("a test shows no sparks", m.smoke.size() == 0 && m.sparks.size() == 0 && m.test != nullptr); m.endTest();
    // sparks from chords of 1 to 16 song notes, and from one key of yours pressed with them
    m.setTheme ("Classic"); m.engine.playing = false; double perNote[17] {}, own[17] {};
    for (int c : { 1, 2, 8, 16 })
        for (int go = 0; go < 20; ++go)
        {
            { const ScopedLock sl (m.engine.lock); auto& s = m.engine.song; s.notes.clear(); s.length = 60; for (int i = 0; i < c; ++i) { Note n {}; n.pitch = 48 + i; n.start = 0; n.length = 50; n.hand = 1; s.notes.push_back (n); } }
            m.repaint(); if (go == 0) loop (60);
            m.sparks.clear(); m.smoke.clear(); m.sounding.clear(); m.recentNotes.clear(); m.held.clear(); m.held[48] = { true, 0 };
            m.engine.position = 1; m.engine.playing = true; m.updateEffects(); m.engine.playing = false;
            for (auto& s : m.sparks.sparks) (s.colour == m.theme->hand[0][1] ? own[c] : perNote[c]) += 1.0 / 20;
            perNote[c] += 0;
        }
    m.held.clear(); for (int c : { 1, 2, 8, 16 }) { std::printf ("%2d notes at once: %.1f sparks each, %.0f in all; your key %.1f\n", c, perNote[c] / c, perNote[c], own[c]); }
    ok ("each note gives less, the total still grows", std::abs (perNote[1] - 45) < 1 && std::abs (perNote[8] / 8 - 22.5) < 1 && std::abs (perNote[16] / 16 - 15.9) < 1 && perNote[16] > perNote[8] && perNote[8] > perNote[2]);
    ok ("your own key stays at full strength", own[1] == own[16] && std::abs (own[16] - 45) < 0.01);
    loop (1200); m.sparks.clear(); m.smoke.clear();
    // a busy four-octave song with black keys, twelve notes a beat
    { const ScopedLock sl (m.engine.lock); auto& s = m.engine.song; s.notes.clear(); s.guessedHands = false; s.length = 60; for (int i = 0; i < 700; ++i) { Note n {}; n.pitch = 36 + (i * 7) % 60; n.start = i / 12.0; n.length = 0.6; n.hand = n.pitch < 62; s.notes.push_back (n); } s.sections.clear(); s.prepareSections(); }
    m.setTheme ("Aurora"); m.makeSectionButtons(); m.engine.seek (0); m.engine.playing = true; loop (1500); count (3000);
    std::printf ("busy song: %.1f frames/s, paint %.2f ms avg, %.2f worst, %d sparks\n", m.frames / 3.0, m.spent / jmax (1, m.frames), m.worst, (int) m.sparks.size()); std::printf ("busy song puffs: %d\n", (int) m.smoke.size()); if (false) std::printf ("%.1f %.2f %.2f %d", m.frames / 3.0, m.spent / jmax (1, m.frames), m.worst, (int) m.sparks.size()); shot ("look_busy.png"); loop (300); std::printf ("key 100 on screen: %d, key 60 on screen: %d\n", (int) ! m.keyArea[100].isEmpty(), (int) ! m.keyArea[60].isEmpty());
    { double least = 1e9, most = 0; int peak = 0; for (int i = 0; i < 20; ++i) { loop (120); m.updateEffects(); const int a = (int) m.sparks.size(); peak = jmax (peak, a);
        m.engine.playing = false; m.sounding.clear(); m.key (60, true, 0); m.updateEffects(); const double added = (int) m.sparks.size() - a; m.key (60, false, 0); m.engine.playing = true; least = jmin (least, added); most = jmax (most, added); }
      std::printf ("busy song: your key adds %.0f to %.0f sparks (up to %d on screen)\n", least, most, peak); ok ("your key gets its full burst in a busy song", least >= 35); }
 { auto i = m.createComponentSnapshot (m.getLocalBounds(), true, 1.5f); File f = out.getChildFile ("look_15.png"); f.deleteFile(); FileOutputStream o (f); PNGImageFormat().writeImageToStream (i, o); } m.engine.playing = false;
    m.settingsFile.setNeedsToBeSaved (false);
}
