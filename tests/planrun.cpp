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
// Going through a daily practice plan in the real window.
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
    folder.deleteRecursively(); for (auto* k : { "planMinutes", "autoLevel", "exercises" }) m.settingsFile.removeValue (k); m.settingsFile.setValue ("startMode", "keys"); m.setTheme ("Aurora");

    { bool all = true; const auto c = MainComponent::catalogue(); std::set<String> ids; for (auto& e : c.exercises) { all &= m.openPiece (e.id) && m.progress.id == e.id && m.engine.song.name == e.title; ids.insert (e.id); } for (auto& s : c.songs) all &= m.openPiece (s.id) && m.progress.id == s.id; ok ("everything in the catalogue opens", all && c.exercises.size() == 300 && ids.size() == 300 && c.songs.size() == 41); }

    // your own song: found where it was opened from, and not once it is gone
    { const File mine = out.getChildFile ("Plan test tune.mid"); mine.replaceWithData (BinaryData::OdeToJoy_mid, (size_t) BinaryData::OdeToJoy_midSize); m.loadSong (mine); ok ("no file is made just by opening a song", ! m.store.fileFor ("Plan test tune").existsAsFile());
      m.progress.seconds = 20; m.progressChanged = true; m.openPiece ("scale:C major scale, 1 octave"); const auto s = m.store.load ("Plan test tune"); ok ("its place is saved", s.path == mine.getFullPathName() && MainComponent::filesOf (s.id, s.path).size() == 1); ok ("and it opens again", m.openPiece ("Plan test tune") && m.progress.id == "Plan test tune"); mine.deleteFile(); ok ("a deleted one is left out", MainComponent::filesOf (s.id, s.path).isEmpty()); m.openPiece ("scale:C major scale, 1 octave"); }
    folder.deleteRecursively();

    auto save = [&] (const char* id, int daysAgo, int percent, double seconds, std::set<int> bars = {}) { SongProgress s; s.id = id; s.seconds = seconds; Performance p; p.when = (Time::getCurrentTime() - RelativeTime::days (daysAgo)).toMilliseconds(); p.total = 100; p.correct = percent; p.bars = bars; s.runs = { p }; m.store.save (s); };
    save ("scale:C major scale, 1 octave", 9, 96, 100); save ("chord:C major chord, inversions", 3, 97, 100); save ("built-in:Ode to Joy", 2, 70, 300, { 3, 7 }); save ("built-in:Hot Cross Buns", 4, 98, 900);
    m.setWaiting (true); m.showPlan(); loop (100); shot ("plan_panel.png"); m.setSize (820, 560); loop (60); shot ("plan_small.png"); m.setSize (1200, 720);
    ok ("a plan of four parts", m.planPanel != nullptr && m.planPanel->getPlan().items.size() == 4 && m.hasPanel()); m.planPanel->lengths[2]->onClick(); ok ("the length is remembered", m.settingsFile.getIntValue ("planMinutes") == 20 && m.planPanel->getPlan().minutes == 20);

    auto playThrough = [&]
    {
        for (int i = 0; i < 300 && m.card == nullptr; ++i)
        {
            std::set<int> want, keep; for (auto n : m.chord()) want.insert (m.engine.song.notes[n].pitch); for (auto n : m.longNotes) keep.insert (m.engine.song.notes[n].pitch);
            auto down = m.held; for (auto& [p, h] : down) if (keep.count (p) == 0 || want.count (p) > 0) m.key (p, false, 0);
            for (int p : want) m.key (p, true, 0);
        }
        while (! m.held.empty()) m.key (m.held.begin()->first, false, 0);
    };
    auto button = [&] (size_t i) { return m.card != nullptr && i < m.card->content.buttons.size() ? m.card->content.buttons[i].first : String(); };

    m.keyPressed (KeyPress (KeyPress::spaceKey)); loop (100); ok ("Space starts it with the warm-up", m.planRun.on && ! m.hasPanel() && m.progress.id == "scale:C major scale, 1 octave" && m.waiting); ok ("the Timer button shows the plan", m.session.getButtonText().startsWith ("Plan 1/4 ")); shot ("plan_1.png");
    playThrough(); loop (60); ok ("time left: play again comes first", button (0) == "Play again" && button (1) == "Next part"); m.card->pressMain(); loop (60); ok ("same part again", m.planRun.at == 0 && m.card == nullptr);
    { const double before = m.planRun.played; m.lastKeyTime = m.clock(); loop (300); ok ("playing time counts", m.planRun.played > before + 0.1); }
    m.planRun.played = 1e4; loop (300); ok ("never moves on in the middle", m.planRun.at == 0 && m.card == nullptr && m.session.getButtonText() == "Plan 1/4 done"); playThrough(); loop (60); ok ("time up: the next part comes first", button (0) == "Next part"); shot ("plan_card.png");
    m.card->pressMain(); loop (100); ok ("trouble spots start by themselves", m.planRun.at == 1 && m.progress.id == "built-in:Ode to Joy" && m.drill.active && ! m.waiting); shot ("plan_2.png");
    m.planRun.played = 1e4; m.lastKeyTime = -1e9; loop (100); ok ("time up between passes: ends the drill", ! m.drill.active && button (0) == "Next part" && m.progress.drills.size() == 1); shot ("plan_drill.png");
    m.card->pressMain(); loop (100); ok ("from memory: some notes hidden, waiting is back on", m.planRun.at == 2 && m.progress.id == "chord:C major chord, inversions" && m.level() == 2 && m.waiting);

    m.openPiece ("built-in:Amazing Grace"); { const double before = m.planRun.played; m.lastKeyTime = m.clock(); loop (200); ok ("another song in between does not count", m.planRun.played == before); m.lastKeyTime = -1e9; } playThrough(); loop (60); ok ("and its card is the usual one", button (1) != "Next part"); m.closeCard();
    m.nextPlanPart(); loop (100); ok ("the last part", m.planRun.at == 3 && m.progress.id == "built-in:Hot Cross Buns"); m.planRun.played = 1e4; playThrough(); loop (60); ok ("then it finishes", button (0) == "Finish plan"); m.card->pressMain(); loop (100); ok ("with a card of its own", ! m.planRun.on && m.card != nullptr && m.card->content.title == "Practice plan done!"); shot ("plan_done.png");
    m.closeCard(); loop (50); ok ("the Timer button is back", m.session.getButtonText() == "Timer");
    m.setWaiting (false); m.showPlan(); m.startPlan (m.planPanel->getPlan()); loop (60); ok ("without Wait for me: ready to play", ! m.waiting && m.readyToPlay); m.planRun.on = false; m.togglePlay();
    folder.deleteRecursively(); std::printf ("%d failed\n", bad); std::fflush (stdout); TerminateProcess (GetCurrentProcess(), (UINT) bad);
}
