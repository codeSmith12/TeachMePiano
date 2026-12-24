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
    folder.deleteRecursively(); for (auto* k : { "planMinutes", "planOff", "autoLevel", "exercises" }) m.settingsFile.removeValue (k); m.settingsFile.setValue ("startMode", "keys"); m.setTheme ("Aurora");

    { bool all = true; const auto c = MainComponent::catalogue(); std::set<String> ids; for (auto& e : c.exercises) { all &= m.openPiece (e.id) && m.progress.id == e.id && m.engine.song.name == e.title; ids.insert (e.id); } for (auto& s : c.songs) all &= m.openPiece (s.id) && m.progress.id == s.id; ok ("everything in the catalogue opens", all && c.exercises.size() == 408 && ids.size() == 408 && c.songs.size() == 41); std::set<String> used, known; for (auto& e : c.exercises) used.insert (e.topic); for (auto& t : Plan::topics()) if (t.group == Plan::exercises) known.insert (t.id); ok ("every exercise is under something you can turn off", used == known); }

    // your own song: found where it was opened from, and not once it is gone
    { const File mine = out.getChildFile ("Plan test tune.mid"); mine.replaceWithData (BinaryData::OdeToJoy_mid, (size_t) BinaryData::OdeToJoy_midSize); m.loadSong (mine); ok ("no file is made just by opening a song", ! m.store.fileFor ("Plan test tune").existsAsFile());
      m.progress.seconds = 20; m.progressChanged = true; m.openPiece ("scale:C major scale, 1 octave"); const auto s = m.store.load ("Plan test tune"); ok ("its place is saved", s.path == mine.getFullPathName() && MainComponent::filesOf (s.id, s.path).size() == 1); ok ("and it opens again", m.openPiece ("Plan test tune") && m.progress.id == "Plan test tune"); mine.deleteFile(); ok ("a deleted one is left out", MainComponent::filesOf (s.id, s.path).isEmpty()); m.openPiece ("scale:C major scale, 1 octave"); }
    folder.deleteRecursively();

    auto save = [&] (const char* id, int daysAgo, int percent, double seconds, std::set<int> bars = {}) { SongProgress s; s.id = id; s.seconds = seconds; Performance p; p.when = (Time::getCurrentTime() - RelativeTime::days (daysAgo)).toMilliseconds(); p.total = 100; p.correct = percent; p.bars = bars; s.runs = { p }; m.store.save (s); };
    save ("scale:C major scale, 1 octave", 9, 96, 100); save ("chord:C major chord, inversions", 3, 97, 100); save ("built-in:Ode to Joy", 2, 70, 300, { 3, 7 }); save ("built-in:Hot Cross Buns", 4, 98, 900);
    m.setWaiting (true); { m.showPlan(); loop (100); shot ("plan_panel.png"); m.setSize (820, 560); loop (60); shot ("plan_small.png");
    auto& pp = *m.planPanel; ok ("a plan of five parts", pp.getPlan().items.size() == 5 && m.hasPanel()); ok ("all fit in a small window", pp.start.getBottom() <= pp.getHeight());
    auto tick = [&] (const char* name, bool group = false) { for (auto* b : group ? pp.groupTicks : pp.ticks) if (b->getButtonText() == name) { b->setToggleState (! b->getToggleState(), dontSendNotification); b->onClick(); return; } ok (name, false); };
    pp.include.onClick(); loop (60); shot ("plan_choose_small.png"); ok ("the choices fit too", pp.choosing && pp.start.getBottom() <= pp.getHeight()); m.setSize (1200, 720); loop (60); shot ("plan_choose.png");
    tick ("Ear training", true); tick ("Chord inversions"); loop (60); shot ("plan_choose_off.png"); m.keyPressed (KeyPress (KeyPress::spaceKey)); loop (60); ok ("Space goes back to a new plan without them", ! pp.choosing && ! m.planRun.on && pp.getPlan().items.size() == 3 && pp.getPlan().items[0].now().id.startsWith ("scale:")); ok ("the choice is saved", m.planOff().size() == 7 && m.planOff().count ("Chord inversions") == 1);
    m.showPlan(); ok ("and still there next time", m.planPanel->off.size() == 7 && m.planPanel->getPlan().items.size() == 3); }
    { auto& pp = *m.planPanel; pp.include.onClick(); for (auto* b : pp.groupTicks) { b->setToggleState (false, dontSendNotification); b->onClick(); } pp.pressMain(); loop (60); shot ("plan_none.png"); ok ("all off: nothing to start", pp.getPlan().items.empty() && ! pp.start.isVisible()); pp.pressMain(); ok ("Space does nothing then", ! m.planRun.on);
      pp.include.onClick(); for (auto* b : pp.groupTicks) { b->setToggleState (true, dontSendNotification); b->onClick(); } pp.pressMain(); ok ("and all on again", m.planOff().empty() && pp.getPlan().items.size() == 5); }
    { m.planPanel->include.onClick(); auto* b = m.planPanel->ticks[0]; b->setToggleState (false, dontSendNotification); b->onClick(); m.keyPressed (KeyPress (KeyPress::escapeKey)); ok ("a choice is kept when you leave with Escape", m.planPanel == nullptr && m.planOff() == std::set<String> { "Major scales" }); m.settingsFile.removeValue ("planOff"); }
    m.showPlan(); loop (30);
    ok ("a plan again", m.planPanel != nullptr && m.planPanel->getPlan().items.size() == 5 && m.hasPanel()); m.planPanel->lengths[2]->onClick(); ok ("the length is remembered", m.settingsFile.getIntValue ("planMinutes") == 20 && m.planPanel->getPlan().minutes == 20);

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

    m.keyPressed (KeyPress (KeyPress::spaceKey)); loop (100); ok ("Space starts it with the warm-up", m.planRun.on && ! m.hasPanel() && m.progress.id == "scale:C major scale, 1 octave" && m.waiting); ok ("the Timer button shows the plan", m.session.getButtonText().startsWith ("Plan 1/5 ")); shot ("plan_1.png");
    playThrough(); loop (60); ok ("time left: play again comes first", button (0) == "Play again" && button (1) == "Next part"); m.card->pressMain(); loop (60); ok ("same part again", m.planRun.at == 0 && m.card == nullptr);
    { const double before = m.planRun.played; m.lastKeyTime = m.clock(); loop (300); ok ("playing time counts", m.planRun.played > before + 0.1); }
    m.planRun.played = 1e4; loop (300); ok ("never moves on in the middle", m.planRun.at == 0 && m.card == nullptr && m.session.getButtonText() == "Plan 1/5 done"); playThrough(); loop (60); ok ("time up: the next part comes first", button (0) == "Next part"); shot ("plan_card.png");
    m.card->pressMain(); loop (100); ok ("trouble spots start by themselves", m.planRun.at == 1 && m.progress.id == "built-in:Ode to Joy" && m.drill.active && ! m.waiting); shot ("plan_2.png");
    m.planRun.played = 1e4; m.lastKeyTime = -1e9; loop (100); ok ("time up between passes: ends the drill", ! m.drill.active && button (0) == "Next part" && m.progress.drills.size() == 1); shot ("plan_drill.png");
    m.card->pressMain(); loop (100); ok ("from memory: some notes hidden, waiting is back on", m.planRun.at == 2 && m.progress.id == "chord:C major chord, inversions" && m.level() == 2 && m.waiting);

    m.openPiece ("built-in:Amazing Grace"); { const double before = m.planRun.played; m.lastKeyTime = m.clock(); loop (200); ok ("another song in between does not count", m.planRun.played == before); m.lastKeyTime = -1e9; } playThrough(); loop (60); ok ("and its card is the usual one", button (1) != "Next part"); m.closeCard();
    // ear training, as the fourth part
    m.nextPlanPart(); loop (60); ok ("ear training opens", m.planRun.at == 3 && m.earPanel != nullptr && m.earProgress.id == "ear:Single notes" && m.earPanel->onward.isVisible() && m.earPanel->onward.getButtonText() == "Next part"); shot ("plan_ear.png");
    auto round = [&] { auto& e = *m.earPanel; e.startRound(); for (int i = 0; i < 40 && e.state != EarPanel::finished; ++i) { if (e.state == EarPanel::asking) { e.listenUntil = 0; const int p = e.question.answer[0]; m.key (p, true, 0); m.key (p, false, 0); } else e.next(); } };
    { const double before = m.planRun.played; m.lastKeyTime = m.clock(); loop (300); ok ("its time counts", m.planRun.played > before + 0.1); } round(); loop (40); { auto& e = *m.earPanel; ok ("time left: another round comes first", e.state == EarPanel::finished && e.main.getButtonText() == "Another round (Space)" && e.onward.getButtonText() == "Next part"); } shot ("plan_ear_left.png");
    m.keyPressed (KeyPress (KeyPress::spaceKey)); loop (40); ok ("Space plays another", m.earPanel->state == EarPanel::asking && ! m.earPanel->onward.isVisible()); m.planRun.played = 1e4; loop (200); ok ("never moves on during a round", m.planRun.at == 3 && m.earPanel->state == EarPanel::asking); round(); loop (40);
    ok ("time up: the next part comes first", m.earPanel->main.getButtonText() == "Next part (Space)" && m.earPanel->onward.getButtonText() == "Another round"); shot ("plan_ear_done.png"); m.keyPressed (KeyPress (KeyPress::spaceKey)); loop (100); ok ("the last part", m.earPanel == nullptr && ! m.hasPanel() && m.store.load ("ear:Single notes").runs.size() == 2 && m.planRun.at == 4 && m.progress.id == "built-in:Hot Cross Buns"); m.planRun.played = 1e4; playThrough(); loop (60); ok ("then it finishes", button (0) == "Finish plan"); m.card->pressMain(); loop (100); ok ("with a card of its own", ! m.planRun.on && m.card != nullptr && m.card->content.title == "Practice plan done!"); shot ("plan_done.png");
    m.closeCard(); loop (50); ok ("the Timer button is back", m.session.getButtonText() == "Timer");
    m.setWaiting (false); m.showPlan(); m.startPlan (m.planPanel->getPlan()); loop (60); ok ("without Wait for me: ready to play", ! m.waiting && m.readyToPlay); m.planRun.on = false; m.togglePlay();
    m.openEar (0); ok ("opened by yourself: nothing about a plan", ! m.earPanel->onward.isVisible()); m.closeProgress();
    folder.deleteRecursively(); std::printf ("%d failed\n", bad); std::fflush (stdout); TerminateProcess (GetCurrentProcess(), (UINT) bad);
}
