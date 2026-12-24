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
// Ear training: the questions, what counts as right, and whole rounds in the real window.
int main()
{
    ScopedJuceInitialiser_GUI gui;
    const File out (File::getSpecialLocation (File::tempDirectory).getChildFile ("FallingNotesTestOut")); out.createDirectory();
    MainComponent m; m.devices.removeMidiInputDeviceCallback ({}, &m.engine); m.engine.volume = 0;
    m.addToDesktop (ComponentPeer::windowIsTemporary); m.setTopLeftPosition (40, 40); m.setVisible (true);
    auto loop = [] (int ms) { const auto end = GetTickCount64() + ms; MSG g; while (GetTickCount64() < end) { while (GetTickCount64() < end && PeekMessageW (&g, nullptr, 0, 0, PM_REMOVE)) { TranslateMessage (&g); DispatchMessageW (&g); } MsgWaitForMultipleObjects (0, nullptr, FALSE, 1, QS_ALLINPUT); } };
    auto shot = [&] (const String& n) { auto i = m.createComponentSnapshot (m.getLocalBounds()); File f = out.getChildFile (n); f.deleteFile(); FileOutputStream o (f); PNGImageFormat().writeImageToStream (i, o); };
    int bad = 0; auto ok = [&] (const char* n, bool b) { bad += ! b; std::printf ("%s  %s\n", b ? "PASS" : "FAIL", n); std::fflush (stdout); };
    const File folder = m.settingsFile.getFile().getSiblingFile ("progress"); if (! folder.getFullPathName().contains ("Falling Notes Test")) return 9; folder.deleteRecursively(); m.settingsFile.removeValue ("exercises"); m.setTheme ("Aurora");
    using E = EarTraining; using A = EarAnswer;

    // the questions
    std::vector<E::Tune> tunes; for (auto& s : builtInSongs()) if (String (s.level) == "Beginner") { MemoryInputStream in (s.data, (size_t) s.size, false); Song x; if (x.load (in, s.name)) for (auto& t : E::tunesFrom (x)) tunes.push_back (t); }
    { bool good = true, solvable = true, shifted = true, secret = true; for (int k = 0; k < E::kinds; ++k) for (int l = 1; l <= E::levels; ++l) { const auto all = E::all (k, l, tunes); std::set<String> keys; std::printf ("      %s %d: %d, %s\n", E::kindName (k).toRawUTF8(), l, (int) all.size(), E::describe (k, l).toRawUTF8());
        for (auto& q : all) { keys.insert (q.key); good &= ! q.sound.empty() && ! q.answer.empty() && q.name.isNotEmpty() && q.prompt.isNotEmpty(); for (auto& n : q.sound) good &= n.pitch >= 48 && n.pitch <= 84 && n.length > 0; for (int o : { 0, 12, -12 }) { A a; auto s = A::waiting; for (size_t i = 0; i < q.answer.size(); ++i) { if (s != A::waiting) good = false; s = a.press (q, q.answer[i] + o); } const bool start = q.answer.size() == 1 && q.given >= 0 && q.given != q.answer[0] && (q.answer[0] - q.given) % 12 == 0;      // an octave: the start in another octave may come first
            if (o != 0 && start) { shifted &= s == A::waiting && a.press (q, q.answer[0]) == A::right; continue; } (o == 0 ? solvable : shifted) &= s == A::right && a.octaves == o / 12; }
          if (k != E::notes && ! (k == E::inversions && l < 4)) secret &= ! q.prompt.contains (q.name); }
        good &= keys.size() == all.size() && all.size() >= 2 && (l == 1 || E::describe (k, l) != E::describe (k, l - 1)); } ok ("every level has questions, all on the keys shown", good); ok ("all can be answered", solvable); ok ("also in another octave", shifted); ok ("the question does not tell the answer", secret); }
    { auto find = [&] (int k, int l, const char* key) { for (auto& q : E::all (k, l, tunes)) if (q.key == key) return q; return EarQuestion(); }; auto play = [] (const EarQuestion& q, std::vector<int> p) { A a; auto s = A::waiting; for (int x : p) if (s == A::waiting) s = a.press (q, x); return s; };
      ok ("one note", play (find (0, 4, "61"), { 61 }) == A::right && play (find (0, 4, "61"), { 62 }) == A::wrong);
      const auto fifth = find (1, 1, "60>67"); ok ("interval: with or without its start", fifth.name == "perfect 5th up, C4 to G4" && play (fifth, { 60, 67 }) == A::right && play (fifth, { 67 }) == A::right && play (fifth, { 60, 60, 67 }) == A::right && play (fifth, { 48, 55 }) == A::right && play (fifth, { 79 }) == A::right); ok ("interval: wrong", play (fifth, { 60, 66 }) == A::wrong && play (fifth, { 65 }) == A::wrong && play (fifth, { 60 }) == A::waiting && play (fifth, { 72 }) == A::wrong);
      ok ("an octave is wrong for a 7th, up or down", play (find (1, 3, "60>71"), { 72 }) == A::wrong && play (find (1, 5, "60>49"), { 48 }) == A::wrong && play (find (0, 3, "71"), { 72 }) == A::wrong);
      const auto oct = find (1, 3, "60>72"); ok ("an octave", play (oct, { 60, 72 }) == A::right && play (oct, { 72 }) == A::right && play (oct, { 60 }) == A::waiting);
      const auto minor = find (2, 1, "60,63,67"); ok ("chord: any order", minor.name == "C minor" && play (minor, { 67, 60, 63 }) == A::right && play (minor, { 60, 64, 67 }) == A::wrong && play (minor, { 60, 60, 63 }) == A::waiting); const auto inv = find (3, 1, "64,67,72"); ok ("inversion: the same notes in another order are wrong", inv.name == "C major, first inversion" && play (inv, { 60, 64, 67 }) == A::wrong && play (inv, { 52, 55, 60 }) == A::right);
      EarQuestion tune; tune.answer = { 60, 62, 64 }; tune.given = 60; ok ("7th chords", play (find (4, 1, "60,64,67,70"), { 70, 60, 64, 67 }) == A::right && play (find (4, 1, "60,64,67,70"), { 60, 64, 67, 71 }) == A::wrong && find (4, 2, "60,63,67,70").name == "Cm7" && find (4, 5, "66,70,73,77").name == "F#maj7"); ok ("melody: in order, and wrong at the first mistake", play (tune, { 60, 62, 64 }) == A::right && play (tune, { 60, 64 }) == A::wrong && play (tune, { 61 }) == A::wrong); }
    { std::map<String, int> miss; Random r (2); const auto all = E::all (0, 3); E::remember (miss, "65", false); E::remember (miss, "65", false); int n = 0; bool twice = false; String last; for (int i = 0; i < 4000; ++i) { const auto q = E::pick (all, miss, last, r); twice |= q.key == last; last = q.key; n += q.key == "65"; } ok ("missed ones come more often, never twice in a row", ! twice && n > 1100 && n < 2000); for (int i = 0; i < 4; ++i) E::remember (miss, "65", true); ok ("until you know them", miss.empty()); }
    { bool moves = true, grows = true; size_t before = 0; for (int l = 1; l <= 5; ++l) { std::set<int> roots; std::set<String> steps; for (auto& q : E::all (1, l)) { roots.insert (q.given); steps.insert (q.topic); } moves &= roots.size() == (l < 4 ? 7u : 12u); grows &= steps.size() > before; before = steps.size(); } ok ("intervals: start on other keys at every level, with more distances each time", moves && grows && before == 24);
      std::map<String, int> miss; Random r (3); const auto all = E::all (1, 1); int n = 0; std::set<int> from; for (int i = 0; i < 2; ++i) E::remember (miss, all[1].learned(), false); for (int i = 0; i < 3000; ++i) { const auto q = E::pick (all, miss, {}, r); if (q.topic == all[1].topic) { ++n; from.insert (q.given); } } ok ("a distance you missed comes back from any key", all[1].topic == "up 7" && n > 2200 && from.size() == 7); }
    { const auto two = E::all (2, 1); Random r (4); String last; int same = 0; for (int i = 0; i < 1000; ++i) { const auto q = E::pick (two, {}, last, r); same += q.key == last; last = q.key; } ok ("major or minor does not simply take turns", same > 400 && same < 600); }
    ok ("levels", E::levelAfter (1, 8) == 2 && E::levelAfter (2, 7) == 2 && E::levelAfter (2, 6) == 2 && E::levelAfter (2, 5) == 1 && E::levelAfter (1, 0) == 1 && E::levelAfter (5, 10) == 5);

    // the sound: a key you hold is not cut off by the same note played for you, and letting go does not cut that one
    { AudioBuffer<float> b (2, 480); auto run = [&] (Engine& x, double sec) { float top = 0; for (int i = 0; i < (int) (sec * 100); ++i) { b.clear(); x.getNextAudioBlock (AudioSourceChannelInfo (b)); top = b.getMagnitude (0, 480); } return top; };
      auto start = [&] (Engine& x) { x.prepareToPlay (480, 48000); auto t = std::make_shared<Take>(); t->valid = true; t->events = { { TakeEvent::noteOn, 64, 0.65f, 0, 0 }, { TakeEvent::noteOff, 64, 0, 0, 1.0 } }; t->durationSeconds = 1; x.startReplay (t, false); };
      { Engine x; start (x); run (x, 0.5); x.keyboard.noteOn (1, 64, 0.8f); run (x, 0.4); const float was = run (x, 0.05), now = run (x, 0.25), late = run (x, 0.6); std::printf ("      held: %.4f, then %.4f, %.4f\n", was, now, late); ok ("a key you hold keeps sounding", now > was * 0.3f && late > was * 0.1f); x.keyboard.noteOff (1, 64, 0); ok ("until you let go", run (x, 1.5) < was * 0.02f); }
      { Engine x; start (x); run (x, 0.3); x.keyboard.noteOn (1, 64, 0.8f); run (x, 0.1); const float was = run (x, 0.05); x.keyboard.noteOff (1, 64, 0); const float now = run (x, 0.3); std::printf ("      let go: %.4f, then %.4f\n", was, now); ok ("letting go does not cut what you are listening to", now > was * 0.3f); ok ("which still ends", run (x, 2) < was * 0.02f); } }

    // the list, and a round
    m.openPiece ("built-in:Ode to Joy"); m.setWaiting (true); m.goTo (8); m.showScales(); for (auto* b : m.kindButtons) if (b->getButtonText() == "Ear training") b->onClick(); loop (60);
    { auto& l = m.scaleList->list; auto i = l.createComponentSnapshot (l.getLocalBounds()); File f = out.getChildFile ("ear_list.png"); f.deleteFile(); FileOutputStream o (f); PNGImageFormat().writeImageToStream (i, o); ok ("six kinds in the list, no octaves button", l.shown.size() == 6 && ! m.scaleOctaves->isVisible()); l.choose (0); } loop (60);
    ok ("opens, and the list closes", m.earPanel != nullptr && m.hasPanel() && ! m.scaleList->isVisible()); shot ("ear_0.png");
    auto press = [&] (std::vector<int> p) { for (int x : p) m.key (x, true, 0); for (int x : p) m.key (x, false, 0); };
    auto& e = *m.earPanel; const double before = m.engine.position;
    m.keyPressed (KeyPress (KeyPress::spaceKey)); loop (50); ok ("Space starts, with a sound", e.state == EarPanel::asking && m.engine.replayTake != nullptr && m.engine.replayTake->events.size() == 4); shot ("ear_ask.png");
    press ({ e.question.answer[0] }); ok ("nothing counts while it is playing", e.state == EarPanel::asking && e.answer.played.empty()); e.listenUntil = 0;
    { const auto was = e.question; e.show.onClick(); ok ("I don't know: shown as wrong", e.state == EarPanel::wrong && e.results.size() == 1 && ! e.results[0]); { int heard = 0; const auto play = e.onPlay; e.onPlay = [&] (auto& n) { ++heard; play (n); }; loop (300); const int soon = heard; loop (600); ok ("the answer is heard after a moment, once", soon == 0 && heard == 1); e.onPlay = play; } press ({ was.answer[0] == 62 ? 64 : 62 }); ok ("still wrong: stays", ! e.fixed); press (was.answer); ok ("played right: goes on", e.fixed && e.goOnAt > 0); m.key (was.answer[0], true, 0); loop (1250); const bool stayed = e.state == EarPanel::wrong; m.key (was.answer[0], false, 0); loop (300); ok ("not while you hold a key, or just after", stayed && e.state == EarPanel::wrong); loop (500); ok ("then by itself", e.state == EarPanel::asking && e.results.size() == 1 && ! e.fixed); }
    auto finish = [&] (int wrongs) { for (int i = 0; i < 30 && e.state != EarPanel::finished; ++i) { if (e.state != EarPanel::asking) { m.keyPressed (KeyPress (KeyPress::spaceKey)); continue; } e.listenUntil = 0; const auto a = e.question.answer; if (wrongs-- > 0) press ({ a[0] + 1, a[0] + 2, a[0] + 4 }); else press (a); if (i == 2) { loop (30); shot ("ear_" + String (e.kind) + (e.state == EarPanel::right ? "_right.png" : "_wrong.png")); } } loop (30); };
    finish (0); ok ("9 of 10: up a level", e.state == EarPanel::finished && e.results.size() == 10 && e.change == 1 && e.level() == 2); shot ("ear_done.png"); ok ("the song did not move", std::abs (m.engine.position - before) < 0.001 && m.held.empty() && m.wrong == 0);
    { const auto s = m.store.load ("ear:Single notes"); ok ("saved, with the one that was missed", s.runs.size() == 1 && s.runs[0].correct == 9 && s.runs[0].level == 1 && s.fading[3].level == 2 && s.seconds > 0 && s.misses.size() <= 1); }
    m.keyPressed (KeyPress (KeyPress::spaceKey)); finish (10); ok ("all wrong: back down", e.level() == 1 && e.change == -1); m.keyPressed (KeyPress (KeyPress::escapeKey)); ok ("Escape closes", m.earPanel == nullptr && ! m.engine.isReplaying()); m.key (64, true, 0); ok ("and keys play the song again", m.held.count (64) == 1); m.key (64, false, 0);

    for (int k = 1; k < E::kinds; ++k) { m.openEar (k); auto& p = *m.earPanel; p.levelButtons[2]->onClick(); p.pressMain(); for (int i = 0; i < 30 && p.state != EarPanel::finished; ++i) { if (p.state != EarPanel::asking) { p.pressMain(); continue; } p.listenUntil = 0; auto a = p.question.answer; if (i == 2) { a[0] += 1; press (a); loop (30); shot ("ear_" + String (k) + ".png"); } else press (a); } ok (E::kindName (k).toRawUTF8(), p.state == EarPanel::finished && p.level() == 4 && m.store.load (E::id (k)).runs.back().correct == 9); }
    m.setSize (820, 560); loop (30); m.earPanel->pressMain(); loop (30); shot ("ear_small.png"); m.setSize (1200, 720);
    m.openPiece ("built-in:Hot Cross Buns"); ok ("another song closes it", m.earPanel == nullptr);
    m.showProgress(); loop (30); ok ("not among the songs", ! m.panel->songs.empty() && std::none_of (m.panel->songs.begin(), m.panel->songs.end(), [] (const SongProgress& s) { return E::isId (s.id); })); m.closeProgress();
    { Random r; const auto p = Plan::make (m.store.loadAll(), m.catalogue(), 15, Time::getCurrentTime(), r); ok ("the practice plan is not confused by it", p.items.size() >= 2); }
    folder.deleteRecursively(); std::printf ("%d failed\n", bad); std::fflush (stdout); TerminateProcess (GetCurrentProcess(), (UINT) bad);
}
