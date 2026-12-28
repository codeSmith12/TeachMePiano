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
// Learning songs by heart: a level for each section, marked on a loop and in whole playthroughs.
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

    // what is hidden
    {
        Random r (3); std::vector<double> s; for (int i = 0; i < 32; ++i) s.push_back (i); auto pick = [&] (int l) { return Fading::pickSong (l, s, 4, r); };
        ok ("levels 1, 2 and 5", pick (1).empty() && pick (2).size() == 8 && pick (5).size() == 32);
        std::set<double> starts { 0, 4, 8, 12, 16, 20, 24, 28 }; bool good = pick (4).size() == 24; for (double d : pick (4)) good &= starts.count (d) == 0; ok ("level 4: the start of each bar is left", good);
        good = true; std::set<std::set<double>> kinds; for (int i = 0; i < 100; ++i) { const auto p = pick (3); kinds.insert (p); std::map<int, int> per; for (double d : p) ++per[(int) d / 4]; good &= per.size() == 4 && p.count (0) == 0; for (auto [b, n] : per) good &= n == (b == 0 ? 3 : 4); } ok ("level 3: four whole bars of eight, not the first note", good && kinds.size() > 30);
        std::vector<double> one { 4, 5, 6, 7 }; for (int i = 0; i < 20; ++i) { const auto p = Fading::pickSong (3, one, 4, r); good &= p == std::set<double> { 5 } || p == std::set<double> { 6, 7 }; } ok ("a single bar: half of it", good);
        ok ("nothing to hide", Fading::pickSong (3, {}, 4, r).empty() && Fading::pickSong (4, { 2 }, 4, r).empty());
    }

    { Random r (4); std::vector<double> s; for (int i = 0; i < 8; ++i) s.push_back (i * 4); ok ("level 4 with one note in each bar", Fading::pickSong (4, s, 4, r) == std::set<double> { 4, 8, 12, 20, 24, 28 }); }

    auto open = [&] (const char* id) { m.openPiece (id); };
    auto playWait = [&] (int steps, int wrongAt = -1)     // plays that many steps in Wait for me
    {
        for (int i = 0; i < steps && m.card == nullptr; ++i)
        {
            if (i == wrongAt) for (int k = 0; k < 8; ++k) { m.key (21, true, 0); m.key (21, false, 0); }
            std::set<int> want, keep; for (auto n : m.chord()) want.insert (m.engine.song.notes[n].pitch); for (auto n : m.longNotes) keep.insert (m.engine.song.notes[n].pitch);
            auto down = m.held; for (auto& [p, h] : down) if (keep.count (p) == 0 || want.count (p) > 0) m.key (p, false, 0);
            for (int p : m.letGo()) m.key (p, true, 0);
            for (int p : want) m.key (p, true, 0);
        }
        while (! m.held.empty()) m.key (m.held.begin()->first, false, 0);
    };
    auto stepsIn = [&] (int i) { std::set<double> s; for (auto& n : m.sectionNotes (i)) s.insert (n.start); return (int) s.size(); };
    auto lvl = [&] (int i) { return m.sectionLevel (i); };

    open ("built-in:Ode to Joy"); m.changeSections ([] (Song& s) { s.sections.clear(); s.prepareSections(); }); m.choose (3); m.setWaiting (true);     // two sections, named after their bars
    ok ("off to begin with", ! m.fades() && m.hidden.empty() && m.levelButton.isVisible() && m.levelButton.getButtonText() == "Off" && m.engine.song.sections.size() == 2);
    playWait (999); m.playAgain(); playWait (999); m.playAgain(); ok ("two clean runs hide nothing while off", m.hidden.empty() && m.progress.sections.empty() && m.progress.runs.size() == 2 && m.progress.runs[1].level == 1);

    m.setSectionLevel (0, 2); loop (50);
    { bool only = ! m.hidden.empty(); for (double d : m.hidden) only &= d < m.engine.song.sections[1].start; ok ("only the section chosen", only && lvl (0) == 2 && lvl (1) == 1 && m.level() == 1 && m.levelButton.getButtonText() == "Level 2 of 5"); }
    { bool leak = false; for (auto& s : m.shown) leak |= m.isHidden (m.engine.song.notes[s.second]); ok ("hidden notes are not drawn", ! leak); } shot ("heart_1.png");
    m.goTo (m.engine.song.sections[1].start); loop (40); ok ("the button follows where you are", m.levelButton.getButtonText() == "Level 1 of 5"); ok ("each choice of hands has its own", (m.choose (1), lvl (0)) == 1 && (m.choose (3), lvl (0)) == 2); m.goTo (0);

    // on a loop, in Wait for me
    m.setLoop (MainComponent::LoopMode::section); const int n0 = stepsIn (0); ok ("a pass begins", m.pass.active);
    playWait (n0); loop (40); ok ("back at the start, marked", m.engine.position < 0.02 && m.progress.findSection (0, 3)->fading.clean == 1 && m.notice.contains ("Clean! One more")); shot ("heart_2.png");
    { const auto g = m.hidden; playWait (n0); ok ("two clean ones go up", lvl (0) == 3 && m.notice.contains ("goes up to level 3") && m.hidden != g && m.progress.runs.size() == 2); }
    playWait (n0, 2); { const int p = lvl (0); ok ("with some wrong keys it stays or goes down", p == 2 || p == 3); } m.setSectionLevel (0, 3); playWait (3); m.stepNote (1); playWait (n0 - 4); ok ("skipping with the arrow keys is not marked", m.progress.findSection (0, 3)->fading.clean == 0 && lvl (0) == 3);
    m.giveHint(); ok ("a hint", m.hinted.size() == 1); playWait (n0); ok ("then it is not clean", lvl (0) == 3 && m.progress.findSection (0, 3)->fading.clean == 0 && m.notice.contains ("1 hint") && m.hinted.empty());
    m.setSectionLevel (0, 5); loop (40); ok ("no hands over notes that are not on the screen", ! m.showsHand (0, 0) && ! m.showsHand (1, 0)); shot ("heart_5.png"); playWait (n0); ok ("all from memory", m.notice.contains ("Do it once more")); playWait (n0); ok ("known, and what is next", m.knowsSection (0) && m.notice.contains ("You know Bars 1-8 by heart! Next: Bars 9-16."));
    { ProgressStore st (folder); const auto s = st.load ("built-in:Ode to Joy"); ok ("saved", s.byHeart && s.findSection (0, 3) != nullptr && s.findSection (0, 3)->fading.known() && s.findSection (0, 3)->name == "Bars 1-8" && s.findSection (0, 3)->when > 0); }

    // the whole song
    m.setLoop (MainComponent::LoopMode::off); m.setSectionLevel (1, 5); m.playAgain(); playWait (999); loop (40); ok ("a whole run marks each section", m.card != nullptr && m.progress.findSection (m.engine.song.sections[1].start, 3)->fading.clean == 1 && m.progress.runs.back().level == 5); m.playAgain(); playWait (999); loop (40);
    { bool said = false; for (auto& l : m.card->content.lines) said |= l == "You know the whole song by heart!"; ok ("then you know it all", said && m.card->content.subtitle.endsWith ("from memory")); } shot ("heart_card.png");
    m.setByHeart (false); m.playAgain(); ok ("off again: all shown", m.hidden.empty() && m.level() == 1); m.setByHeart (true); ok ("and on: as it was", m.knowsSection (0) && lvl (1) == 5);
    m.setSectionLevel (0, 2); m.setSectionLevel (1, 3); m.goTo (m.engine.song.sections[1].start); playWait (999); ok ("started partway: only what was played", m.progress.findSection (0, 3)->fading.clean == 0 && m.progress.findSection (m.engine.song.sections[1].start, 3)->fading.clean == 1); m.closeCard();

    // playing along on a loop, a little unevenly. miss: leaves out every third note
    m.setWaiting (false); m.setSectionLevel (0, 2); m.engine.speed = 3; m.goTo (0); m.setLoop (MainComponent::LoopMode::section);
    auto playAlong = [&] (int passes, bool miss)
    {
        const auto want = m.wantedNotes (m.engine.getLoopStart(), m.engine.getLoopEnd()); const double len = m.engine.getLoopEnd() - m.engine.getLoopStart(); size_t next = 0; double base = 0, last = m.engine.position; if (! m.engine.playing) m.togglePlay();
        const auto t = GetTickCount64();
        while (GetTickCount64() - t < 40000)
        {
            loop (4); const double now = m.engine.position; if (now < last - len / 2) base += len; last = now;
            if (next / want.size() >= (size_t) passes) { if (base + now >= passes * len + 2.5) break; continue; }
            const auto& n = want[next % want.size()]; const double at = (double) (next / want.size()) * len + n.start + ((next % 2) ? 0.08 : -0.08);      // the first note of the next time around comes before the loop ends
            if (base + now >= at) { if (! miss || next % 3 != 0) { m.key (n.pitch, true, m.engine.position); m.key (n.pitch, false, m.engine.position); } ++next; }
        }
    };
    playAlong (2, false); ok ("playing along: two clean times around go up", lvl (0) == 3 && m.engine.playing); shot ("heart_3.png");
    m.togglePlay(); m.setSectionLevel (0, 3); m.goTo (0); playAlong (1, true); ok ("missed notes go down", lvl (0) == 2);
    m.togglePlay(); m.setSectionLevel (0, 3); m.goTo (0); m.togglePlay(); { const auto t = GetTickCount64(); double last = 0; int wraps = 0; while (GetTickCount64() - t < 25000 && wraps < 1) { loop (10); wraps += m.engine.position < last - 5; last = m.engine.position; } loop (600); } ok ("just listening is not marked", lvl (0) == 3 && m.progress.findSection (0, 3)->fading.clean == 0); m.togglePlay(); m.setLoop (MainComponent::LoopMode::off); m.speed.setValue (100);

    // nothing gives hidden notes away: another key has to look exactly the same
    for (int h : { 1, 3 })
    {
        std::vector<Image> im;
        for (int up : { 0, 5 })
        {
            open ("built-in:Ode to Joy"); m.choose (h); for (auto& n : m.engine.song.notes) n.pitch += up; m.engine.song.updateFingering(); m.setSectionLevel (-1, 5);
            for (double at : { 0.0, 13.3, 40.0 }) { m.engine.seek (at); m.burstsLeft = 0; loop (400); m.fireworks.clear(); m.sparks.clear(); m.smoke.clear(); im.push_back (m.createComponentSnapshot (m.getLocalBounds().withTrimmedTop (m.stripBottom))); }
        }
        bool same = true; for (size_t i = 0; i < 3; ++i) for (int y = 0; y < im[i].getHeight(); ++y) for (int x = 0; x < im[i].getWidth(); ++x) same &= im[i].getPixelAt (x, y) == im[i + 3].getPixelAt (x, y);
        ok (h == 1 ? "level 5 looks the same in any key, right hand" : "level 5 looks the same in any key, both hands", same);
    }

    // every built-in song, every level: no visible note at a hidden moment, whichever hand
    { bool good = true; for (auto& b : builtInSongs()) { open (("built-in:" + String (b.name)).toRawUTF8()); for (int h : { 1, 2, 3 }) { m.choose (h); for (int l = 1; l <= 5; ++l) { m.setSectionLevel (-1, l); size_t shown = 0; for (auto& n : m.engine.song.notes) { const bool hid = m.isHidden (n); shown += ! hid; if (! hid) for (double d : m.hidden) good &= std::abs (d - n.start) > 1e-9; } good &= l == 1 ? shown == m.engine.song.notes.size() : l == 5 ? shown == 0 : shown > 0 && shown < m.engine.song.notes.size(); if (! good) { std::printf ("      %s, hands %d, level %d: %d shown\n", b.name, h, l, (int) shown); good = true; ++bad; } } } } ok ("all songs, hands and levels", good); }
    folder.deleteRecursively();

    // the song bar
    { open ("built-in:Fur Elise (Beethoven)"); const auto bar = m.songBar(); const auto strip = m.stripBottom; ok ("above the notes, below the buttons", bar.getBottom() <= strip && bar.getY() >= m.play.getBottom());
      const double bpb = m.engine.song.beatsPerBar, bars = m.engine.song.lengthInBars(); m.jumpInSongBar (bar.getCentreX()); ok ("click the middle: the start of a bar there", std::abs (m.engine.position / bpb - bars / 2) <= 1.01 && std::abs (std::remainder (m.engine.position, bpb)) < 0.01); loop (50); shot ("bar_1.png");
      m.jumpInSongBar (-50); ok ("the left end", m.engine.position < 0.01); m.jumpInSongBar (5000); ok ("the right end: the last bar", m.engine.position >= (bars - 1) * bpb - bpb && m.engine.position < bars * bpb);
      m.jumpInSongBar (bar.getCentreX()); m.setLoop (MainComponent::LoopMode::section); m.goTo (m.engine.getLoopStart() + bpb); loop (50); shot ("bar_2.png"); m.jumpInSongBar (bar.getX() + bar.getWidth() * (float) ((m.engine.getLoopStart() + 1.5 * bpb) / (bars * bpb))); ok ("inside the loop: it stays", m.engine.isLooping()); m.jumpInSongBar (0); ok ("outside: it ends", ! m.engine.isLooping() && m.engine.position < 0.01);
      open ("scale:C major scale, 1 octave"); ok ("same height for every song", m.songBar().getBottom() <= m.stripBottom && m.stripBottom - m.songBar().getY() == strip - bar.getY()); m.progressChanged = false; open ("built-in:Hot Cross Buns"); m.progressChanged = false; folder.deleteRecursively(); }

    // the practice plan
    { SongProgress s; s.id = "built-in:Ode to Joy"; s.byHeart = true; auto& a = s.section (0, 3); a.fading.level = 5; a.fading.clean = 2; a.when = 5; a.name = "Bars 1-8"; auto& b = s.section (32, 3); b.fading.level = 3; b.when = 9; b.name = "Bars 9-16"; s.ownSections = { { 0, "", true }, { 32, "", true } }; m.store.save (s); }
    open ("built-in:Hot Cross Buns"); m.setWaiting (true); m.showPlan(); { auto plan = m.planPanel->getPlan(); size_t at = 99; for (size_t i = 0; i < plan.items.size(); ++i) if (plan.items[i].kind == Plan::memory) at = i; ok ("the plan offers the section you are learning", at < 99 && plan.items[at].now().section == 32 && plan.items[at].now().reason.startsWith ("Bars 9-16, level 3 of 5")); loop (40); shot ("heart_plan.png"); m.startPlan (plan); m.startPlanPart (at); }
    loop (40); ok ("and opens it on a loop", m.progress.id == "built-in:Ode to Joy" && m.engine.isLooping() && std::abs (m.engine.getLoopStart() - 32) < 0.01 && m.pass.active && m.waiting); playWait (stepsIn (1)); ok ("time left: it goes on", m.card == nullptr); m.planRun.played = 1e4; playWait (3); ok ("time up: not in the middle", m.card == nullptr); playWait (stepsIn (1) - 3); loop (40); ok ("but at the end of a time around", m.card != nullptr && m.card->content.title == "Time for the next part" && (m.card->content.buttons[0].first == "Next part" || m.card->content.buttons[0].first == "Finish plan")); shot ("heart_next.png"); m.closeCard(); m.planRun.on = false;

    // old and odd files
    { ProgressStore st (folder); folder.createDirectory(); for (auto* x : { "\"sections\":7", "\"sections\":[[1,2]]", "\"sections\":[[0,9,9,-4,0,\"x\"],[],3],\"byHeart\":true", "\"seconds\":4" }) { st.fileFor ("built-in:Ode to Joy").replaceWithText (String ("{\"song\":\"x\",") + x + "}"); m.progressChanged = false; open ("built-in:Ode to Joy"); for (int i = 0; i < 2; ++i) if (lvl (i) < 1 || lvl (i) > 5) ok ("odd file", false); } ok ("old and odd files open, off", ! m.progress.byHeart && m.hidden.empty()); }
    folder.deleteRecursively(); std::printf ("%d failed\n", bad); std::fflush (stdout); TerminateProcess (GetCurrentProcess(), (UINT) bad);
}
