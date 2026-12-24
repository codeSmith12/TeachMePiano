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
// Wait for me: letting go of a long note too soon and pressing it again must not block or count as wrong.
int main()
{
    ScopedJuceInitialiser_GUI gui;
    MainComponent m; m.devices.removeMidiInputDeviceCallback ({}, &m.engine); m.engine.volume = 0;
    int bad = 0; auto ok = [&] (const char* n, bool b) { bad += ! b; std::printf ("%s  %s\n", b ? "PASS" : "FAIL", n); std::fflush (stdout); };
    if (! m.settingsFile.getFile().getFullPathName().contains ("Falling Notes Test")) return 9;
    auto down = [&] (int p) { m.key (p, true, m.engine.position); };
    auto up = [&] (int p) { m.key (p, false, m.engine.position); };
    auto start = [&] (int hands)
    {
        m.setWaiting (false); m.held.clear(); m.hands = hands;
        Song s; s.name = "Wait test"; s.beatsPerBar = 4; s.length = 8;
        s.notes = { { 64, 0, 2, 0 }, { 48, 0, 4, 1 }, { 62, 2, 2, 0 }, { 43, 4, 4, 1 }, { 60, 4, 4, 0 } };
        s.prepareSections(); m.engine.song = s; m.engine.seek (0); m.setWaiting (true);
    };
    auto at = [&] (double b) { return std::abs (m.engine.position - b) < 0.01; };

    start (3); down (48); down (64); ok ("first chord moves on", at (2));
    up (64); up (48); down (48);
    ok ("bass pressed again is not red", m.held[48].good && m.wrong == 0 && m.run.wrong == 0);
    ok ("and does not count as the note wanted now", at (2));
    down (62); ok ("so the melody moves on", at (4));
    down (60); ok ("the next chord still needs its bass", at (4));
    up (48); ok ("an ended note may be let go", m.letGo().empty()); down (48); ok ("a note that has ended is wrong", ! m.held[48].good && m.run.wrong == 1);
    down (43); ok ("and a wrong key still blocks", at (4));

    start (3); down (48); down (64); down (50); down (62);
    ok ("another wrong key still blocks", at (2) && m.run.wrong == 1);
    up (50); up (62); down (62); ok ("until it is let go", at (4));

    start (3); down (48); down (64); up (64); up (48);
    ok ("letting go of the bass is noticed", m.letGo() == std::set<int> { 48 });
    m.setSize (1200, 720);
    { auto i = m.createComponentSnapshot (m.getLocalBounds()); File f = File::getSpecialLocation (File::tempDirectory).getChildFile ("FallingNotesTestOut"); f.createDirectory(); f = f.getChildFile ("wait_again.png"); f.deleteFile(); FileOutputStream o (f); PNGImageFormat().writeImageToStream (i, o); }
    down (62); ok ("and the melody alone does not move on", at (2));
    down (48); ok ("until the bass is pressed again", at (4) && m.run.wrong == 0);

    start (3); down (48); down (64); up (64); down (62); ok ("holding it all along moves on", at (4) && m.run.wrong == 0);

    start (3); down (48); down (64); up (48); m.stepNote (1); ok ("the arrow keys forget it", at (4) && m.letGo().empty());
    start (3); m.goTo (2); down (62); ok ("starting partway does not ask for it", at (4));

    // the left hand jumps two octaves while its long bass note is written on
    start (3); m.engine.song.notes = { { 36, 0, 4, 1 }, { 60, 1, 1, 1 }, { 38, 2, 1, 1 }, { 64, 3, 1, 0 } }; m.goTo (0);
    down (36); up (36); down (60); ok ("out of reach: may be let go", at (2));
    up (60); down (38); ok ("and is not asked for later", at (3));

    // A little early or uneven is fine. later() makes it seem that time has passed.
    auto later = [&] (double s) { for (auto& [p, k] : m.nextKeys) k.when -= s; for (auto& [p, t] : m.justLetGo) t -= s; m.followEarlyKeys(); };
    auto lines = [&] { start (3); m.engine.song.notes = { { 64, 0, 1, 0 }, { 48, 0, 1, 1 }, { 65, 1, 1, 0 }, { 50, 1, 1, 1 }, { 67, 2, 1, 0 }, { 52, 2, 1, 1 }, { 69, 3, 1, 0 } }; m.goTo (0); };
    lines(); down (64); up (64); down (65); later (0.1); ok ("one hand ahead: not wrong", at (0) && m.run.wrong == 0 && m.held[65].good); down (48); ok ("this step is done", at (1)); down (50); ok ("and the early note counts", at (2) && m.run.wrong == 0);
    lines(); down (64); down (65); up (65); later (0.1); down (48); down (50); ok ("also if it was let go again", at (2) && m.run.wrong == 0);
    lines(); down (64); down (65); down (50); down (48); ok ("a whole step early", at (2) && m.run.wrong == 0);
    lines(); down (64); down (65); later (0.3); ok ("too early is wrong", m.run.wrong == 1 && ! m.held[65].good); down (48); ok ("and blocks", at (0)); up (65); ok ("until it is let go", at (1)); down (50); ok ("and has to be played again", at (1)); down (65); ok ("which moves on", at (2));
    lines(); down (64); down (65); up (65); later (0.3); ok ("too early and let go is wrong too, once", m.run.wrong == 1); later (0.3); ok ("only once", m.run.wrong == 1);
    lines(); down (67); ok ("two steps ahead is wrong at once", m.run.wrong == 1 && ! m.held[67].good);
    lines(); down (64); up (64); later (0.1); down (48); ok ("an uneven chord counts", at (1)); up (48);
    down (65); up (65); later (0.2); down (50); ok ("but not a broken one", at (1)); down (65); ok ("until it is together", at (2));
    lines(); down (65); m.stepNote (1); down (50); ok ("the arrow keys forget early notes", at (1));
    start (3); m.engine.song.notes = { { 48, 0, 2, 1 }, { 64, 0, 1, 0 }, { 65, 1, 0.5, 0 }, { 67, 1.5, 0.5, 0 }, { 69, 2, 1, 0 } }; m.goTo (0);
    down (48); down (64); down (65); up (48); ok ("half a beat left: may be let go", at (1.5) && m.letGo().empty()); down (67); ok ("and moves on", at (2));
    start (3); m.engine.song.notes = { { 48, 0, 1, 1 }, { 64, 0, 0.5, 0 }, { 65, 0.5, 0.5, 0 }, { 48, 1, 1, 1 }, { 67, 1, 1, 0 }, { 60, 2, 1, 0 } }; m.goTo (0);
    down (48); down (64); up (48); down (48); down (65); down (67); ok ("the same note again, early", at (2) && m.run.wrong == 0);
    start (3); m.engine.song.notes = { { 64, 0, 1, 0 }, { 48, 0, 1, 1 }, { 65, 1, 1, 0 } }; m.goTo (0);
    m.pendingTake = { { TakeEvent::noteOn, 64, 0.7f, 0, 0 }, { TakeEvent::noteOn, 65, 0.7f, 0, 0.1 }, { TakeEvent::noteOn, 48, 0.7f, 0, 0.2 } }; down (64); down (65); down (48);
    ok ("early with the last note: the song is done, all right", ! m.run.active && m.card != nullptr && m.progress.runs.back().percent() == 100 && m.lastTake != nullptr && m.lastTake->missedIndices.empty() && m.lastTake->notes[1].status == TakeNote::onTime); m.closeCard();

    // a player who holds what is asked for gets through every built-in song
    for (auto& s : builtInSongs())
    {
        MemoryInputStream in (s.data, (size_t) s.size, false); Song x; if (! x.load (in, s.name)) { ok (s.name, false); continue; }
        m.setWaiting (false); m.held.clear(); m.hands = 3; m.engine.song = std::move (x); m.engine.seek (0); m.setWaiting (true);
        int steps = 0, holds = 0; bool stuck = false, wide = false;
        while (m.run.active && ! stuck)
        {
            std::set<int> keep, reach[2];
            for (auto i : m.longNotes) { keep.insert (m.engine.song.notes[i].pitch); reach[m.engine.song.notes[i].hand].insert (m.engine.song.notes[i].pitch); }
            holds += ! keep.empty(); ++steps;
            for (auto& r : reach) wide = wide || (! r.empty() && *r.rbegin() - *r.begin() > 24);
            auto now = m.held; for (auto& [p, h] : now) if (keep.count (p) == 0) up (p);
            const double was = m.engine.position; std::set<int> press; for (auto i : m.chord()) press.insert (m.engine.song.notes[i].pitch);
            for (int p : press) down (p);
            stuck = m.run.active && m.engine.position <= was;
        }
        std::printf ("      %d steps, %d with a note to hold\n", steps, holds); ok (s.name, ! stuck && ! wide && m.run.wrong == 0);
        m.closeCard();
    }

    start (1); down (64); ok ("right hand only", at (2));
    down (48); ok ("the other hand's long note is still wrong", ! m.held[48].good);

    std::vector<Note> want { { 64, 0, 2, 0 }, { 48, 0, 4, 1 }, { 62, 2, 2, 0 } };
    std::vector<TakeEvent> ev;
    auto on = [&] (int p, double b, double s) { ev.push_back ({ TakeEvent::noteOn, p, 0.7f, b, s }); };
    on (64, 0, 0); on (48, 0, 0.1); on (48, 2, 1); on (50, 2, 1.1); on (62, 2, 1.2);
    auto t = Take::build (ev, true, 3, 0, 4, want, [] (double) { return 500.0; });
    ok ("Hear it back agrees", t.notes.size() == 5 && t.notes[2].status == TakeNote::onTime && t.notes[3].status == TakeNote::wrong && t.missedIndices.empty());
    std::printf ("%d failed\n", bad); return bad;
}
