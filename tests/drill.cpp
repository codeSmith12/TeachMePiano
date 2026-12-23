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

int main()
{
    ScopedJuceInitialiser_GUI gui;
    const File out (File::getSpecialLocation (File::tempDirectory).getChildFile ("FallingNotesTestOut"));
    out.createDirectory();

    int bad = 0;
    auto ok = [&] (const char* name, bool pass)
    {
        bad += ! pass;
        std::printf ("%s  %s\n", pass ? "PASS" : "FAIL", name);
        std::fflush (stdout);
    };

    // 1. Pure logic: Drill::chooseSpots
    {
        auto s = Drill::chooseSpots ({ 9, 10, 11 }, 16);
        ok ("merges neighbouring bars with 1-bar lead-in (4 bars max)", s.size() == 1 && s[0].firstBar == 8 && s[0].lastBar == 11 && s[0].label() == "Bars 8-11");

        s = Drill::chooseSpots ({ 1 }, 16);
        ok ("first bar clamps lead-in to bar 1", s.size() == 1 && s[0].firstBar == 1 && s[0].lastBar == 1 && s[0].label() == "Bar 1");

        s = Drill::chooseSpots ({ 1, 2 }, 16);
        ok ("first two bars stay within 1..2", s.size() == 1 && s[0].firstBar == 1 && s[0].lastBar == 2);

        s = Drill::chooseSpots ({ 16 }, 16);
        ok ("last bar gets lead-in and stays within song", s.size() == 1 && s[0].firstBar == 15 && s[0].lastBar == 16);

        s = Drill::chooseSpots ({ 4, 5, 6, 7, 8 }, 16);
        ok ("long weak run splits at 4-bar cap", s.size() == 2 && s[0].firstBar == 3 && s[0].lastBar == 6 && s[1].firstBar == 6 && s[1].lastBar == 8);

        s = Drill::chooseSpots ({ 12, 3 }, 16);
        ok ("worst weak bar comes first", s.size() == 2 && s[0].firstBar == 11 && s[0].lastBar == 12 && s[1].firstBar == 2 && s[1].lastBar == 3);

        ok ("empty weak bars returns empty", Drill::chooseSpots ({}, 16).empty());
        ok ("out-of-range bars ignored", Drill::chooseSpots ({ 0, 99 }, 16).empty());
    }

    // 2. Pure logic: speed progression rule
    {
        Drill::SpotState st;
        st.reset (1.0);
        ok ("starts at 60%", std::abs (st.speed - 0.60) < 0.001);
        ok ("one clean pass stays at 60%", st.finishedPass (96) == Drill::stay && std::abs (st.speed - 0.60) < 0.001 && st.clean == 1);
        ok ("two clean passes speed up to 70%", st.finishedPass (95) == Drill::faster && std::abs (st.speed - 0.70) < 0.001 && st.clean == 0);
        ok ("middling pass resets streak without slowing", st.finishedPass (85) == Drill::stay && std::abs (st.speed - 0.70) < 0.001 && st.clean == 0);
        ok ("rough pass slows to 60%", st.finishedPass (70) == Drill::slower && std::abs (st.speed - 0.60) < 0.001);
        ok ("slows down to 40% floor", st.finishedPass (50) == Drill::slower && st.finishedPass (50) == Drill::slower && std::abs (st.speed - 0.40) < 0.001);
        ok ("never drops below 40%", st.finishedPass (20) == Drill::stay && std::abs (st.speed - 0.40) < 0.001);

        st.reset (0.70);
        ok ("custom target 70%: 2 clean passes at 60% -> 70%", st.finishedPass (100) == Drill::stay && st.finishedPass (98) == Drill::faster && std::abs (st.speed - 0.70) < 0.001);
        ok ("2 clean passes at target finishes spot", st.finishedPass (95) == Drill::stay && st.finishedPass (100) == Drill::spotDone && st.done);
    }

    // 3. Pure logic: early first note across loop wrap
    {
        std::vector<Note> want {
            { 60, 4.0, 1.0, 0 },
            { 64, 5.0, 1.0, 0 },
            { 67, 6.0, 1.0, 0 },
            { 72, 7.0, 1.0, 0 }
        };
        auto msPerBeat = [] (double) { return 500.0; };     // 400ms = 0.8 beats
        std::vector<TimedKey> keys {
            { 60, 4.0 }, { 64, 5.0 }, { 67, 6.0 }, { 72, 7.0 },
            { 60, 7.85 }                                    // 75ms early for next pass's beat 4.0
        };
        auto split = Drill::splitWrapKeys (want, keys, 4.0, 8.0, msPerBeat);
        ok ("early first note is carried to next pass", split.current.size() == 4 && split.carry.size() == 1 && split.carry[0].pitch == 60 && std::abs (split.carry[0].beat - 3.85) < 0.001);
        auto r1 = gradeTimed (want, split.current, msPerBeat, 8.0, 4.0);
        ok ("current pass is 100% without false wrong key", Drill::passPercent (r1) == 100);

        std::vector<TimedKey> nextPass = split.carry;
        nextPass.push_back ({ 64, 5.0 });
        nextPass.push_back ({ 67, 6.0 });
        nextPass.push_back ({ 72, 7.0 });
        auto r2 = gradeTimed (want, nextPass, msPerBeat, 8.0, 4.0);
        ok ("carried early first note counts as right in next pass", Drill::passPercent (r2) == 100 && r2.correct == 4);
    }

    // 4. Persistence & backwards compatibility
    MainComponent m;
    m.devices.removeMidiInputDeviceCallback ({}, &m.engine);
    m.engine.volume = 0;
    const File folder = m.settingsFile.getFile().getSiblingFile ("progress");
    if (! folder.getFullPathName().contains ("Falling Notes Test")) return 9;
    folder.deleteRecursively();
    m.settingsFile.removeValue ("startMode");
    m.setSize (1200, 720);
    m.addToDesktop (ComponentPeer::windowIsTemporary);
    m.setTopLeftPosition (40, 40);
    m.setVisible (true);

    auto loop = [] (int ms)
    {
        const auto end = GetTickCount64() + ms;
        MSG g;
        while (GetTickCount64() < end)
        {
            while (GetTickCount64() < end && PeekMessageW (&g, nullptr, 0, 0, PM_REMOVE)) { TranslateMessage (&g); DispatchMessageW (&g); }
            MsgWaitForMultipleObjects (0, nullptr, FALSE, 1, QS_ALLINPUT);
        }
    };
    auto shot = [&] (const String& name)
    {
        auto img = m.createComponentSnapshot (m.getLocalBounds());
        File f = out.getChildFile (name);
        f.deleteFile();
        FileOutputStream o (f);
        PNGImageFormat().writeImageToStream (img, o);
    };

    {
        ProgressStore st (folder);
        st.fileFor ("old-song").getParentDirectory().createDirectory();
        st.fileFor ("old-song").replaceWithText ("{\"song\":\"old-song\",\"seconds\":12,\"runs\":[]}");
        auto old = st.load ("old-song");
        ok ("old progress file without drills opens cleanly", old.seconds == 12 && old.drills.empty());

        old.recordDrill (8, 11, 3, 1234567, 0.80);
        ok ("saves drill record", st.save (old));
        auto back = st.load ("old-song");
        ok ("reloads drill record accurately", back.drills.size() == 1 && back.drills[0].firstBar == 8 && back.drills[0].lastBar == 11 && back.drills[0].hands == 3 && back.drills[0].when == 1234567 && std::abs (back.drills[0].speed - 0.80) < 0.001);
        ok ("drills stay out of runs", back.runs.empty());
    }

    // 5. Real-window GUI checks
    for (auto& b : builtInSongs())
        if (String (b.name) == "Ode to Joy")
        {
            MemoryInputStream in (b.data, (size_t) b.size, false);
            Song s;
            s.load (in, b.name);
            m.useSong (std::move (s), String (SongLibrary::builtIn) + b.name);
        }
    loop (100);
    const int stripBefore = m.stripBottom;

    // Default Play mode: waits for first keys, then starts when pressed
    {
        m.togglePlay();
        loop (80);
        ok ("Play defaults to waiting for first keys", m.isGoing() && m.readyToPlay && ! m.engine.playing && m.startNow.isVisible());
        for (int p : m.readyChord) m.key (p, true, m.readyBeat);
        for (int p : m.readyChord) m.key (p, false, m.readyBeat + 0.5);
        ok ("pressing first keys starts Play and counts them", ! m.readyToPlay && m.engine.playing && ! m.startNow.isVisible() && m.run.keys.size() == m.readyChord.size());
        m.togglePlay();
        m.goTo (0);
    }

    // No runs yet -> friendly message
    m.startDrill();
    loop (60);
    ok ("no scores yet shows card instead of drilling", ! m.drill.active && m.card != nullptr);
    m.closeCard();

    // Clean run -> no weak bars message
    {
        Performance p;
        p.hands = 3;
        p.total = 20;
        p.correct = 20;
        m.progress.runs.push_back (p);
        m.startDrill();
        loop (60);
        ok ("no weak bars shows friendly card", ! m.drill.active && m.card != nullptr);
        m.closeCard();
        m.progress.runs.clear();
    }

    // Runs with weak bars 3 and 4 -> drill starts at 60% looping bars 2-4
    {
        for (int i = 0; i < 2; ++i)
        {
            Performance p;
            p.hands = 3;
            p.total = 20;
            p.correct = 15;
            p.bars = { 3, 4 };
            m.progress.runs.push_back (p);
        }
        m.speed.setValue (90, dontSendNotification);
        m.engine.speed = 0.90;
        m.setLoop (MainComponent::LoopMode::section);
        const double origLoopStart = m.engine.getLoopStart(), origLoopEnd = m.engine.getLoopEnd();

        m.startDrill();
        loop (150);
        ok ("drill starts active at 60% and waits for first keys", m.drill.active && m.drill.waitingToStart && ! m.engine.playing && std::abs (m.engine.speed.load() - 0.60) < 0.001 && roundToInt (m.speed.getValue()) == 60);
        ok ("loops lead-in + weak bars 2-4", m.drill.spots.size() == 1 && m.drill.spots[0].firstBar == 2 && m.drill.spots[0].lastBar == 4);
        ok ("banner text matches format", m.drillBannerText() == "Bars 2-4, spot 1 of 1, 60% speed");
        ok ("Skip and Stop buttons visible without moving stripBottom", m.drillSkip.isVisible() && m.drillStop.isVisible() && m.stripBottom == stripBefore);
        shot ("drill_active.png");

        // Pressing the first chord starts pass 1 automatically
        const auto want = m.wantedNotes (m.drill.spotStart, m.drill.spotEnd);
        const size_t runsBefore = m.progress.runs.size();
        for (int p : m.drill.firstChord) m.key (p, true, m.drill.readyBeat);
        for (int p : m.drill.firstChord) m.key (p, false, m.drill.readyBeat + 0.5);
        ok ("pressing first keys launches pass 1", m.drill.active && ! m.drill.waitingToStart && m.engine.playing && m.drill.keys.size() == m.drill.firstChord.size());

        // Feed remaining notes of pass 1 and reach spotEnd -> pauses and waits for pass 2
        for (auto& n : want)
            if (n.start > m.drill.readyBeat + 0.05) m.drill.keys.push_back ({ n.pitch, n.start });
        m.engine.position = m.drill.spotEnd;
        m.followDrill();
        ok ("end of pass 1 pauses cleanly and waits for next pass", m.drill.active && m.drill.waitingToStart && ! m.engine.playing && m.drill.state.clean == 1 && std::abs (m.engine.speed.load() - 0.60) < 0.001);

        // Pass 2: press first keys to launch, play remaining notes, reach spotEnd -> speeds up to 70% and waits
        for (int p : m.drill.firstChord) m.key (p, true, m.drill.readyBeat);
        for (int p : m.drill.firstChord) m.key (p, false, m.drill.readyBeat + 0.5);
        for (auto& n : want)
            if (n.start > m.drill.readyBeat + 0.05) m.drill.keys.push_back ({ n.pitch, n.start });
        m.engine.position = m.drill.spotEnd;
        m.followDrill();
        ok ("pass 2 clean: speeds up to 70% and waits for pass 3", m.drill.active && m.drill.waitingToStart && ! m.engine.playing && std::abs (m.engine.speed.load() - 0.70) < 0.001 && roundToInt (m.speed.getValue()) == 70);
        ok ("drill did not pollute runs and saved drill record", m.progress.runs.size() == runsBefore && ! m.progress.drills.empty());

        // Move near the end of the spot to capture the "End of spot" boundary line screenshot
        m.engine.position = m.drill.spotEnd - 3.0;
        loop (50);
        shot ("drill_end_line.png");

        // Stop partway: restores speed and loop
        m.stopDrill (false, true);
        loop (80);
        ok ("stop restores previous speed and loop", ! m.drill.active && ! m.drillSkip.isVisible() && roundToInt (m.speed.getValue()) == 90
            && std::abs (m.engine.speed.load() - 0.90) < 0.001 && m.loopMode == MainComponent::LoopMode::section
            && std::abs (m.engine.getLoopStart() - origLoopStart) < 0.001 && std::abs (m.engine.getLoopEnd() - origLoopEnd) < 0.001);

        // Progress panel song switcher: view another song's progress without changing the open song
        {
            SongProgress other;
            other.id = "built-in:Amazing Grace";
            other.seconds = 320;
            Performance r;
            r.when = Time::currentTimeMillis();
            r.kind = Performance::along;
            r.hands = 3;
            r.total = 30;
            r.correct = 28;
            other.runs.push_back (r);
            m.store.save (other);

            const String openBefore = m.engine.song.name;
            m.showProgress();
            loop (60);
            ok ("progress panel shows song switcher when other songs have progress", m.panel != nullptr && m.panel->songChoice.isVisible() && m.panel->songChoice.getNumItems() >= 2);
            m.panel->songChoice.setSelectedId (2, sendNotificationSync);
            loop (60);
            shot ("progress_switch.png");
            ok ("switching song in progress panel updates view without changing open song",
                m.panel->progress.id == "built-in:Amazing Grace" && ! m.panel->drill.isEnabled() && m.engine.song.name == openBefore);
            m.closeProgress();
        }
    }

    m.settingsFile.setNeedsToBeSaved (false);
    std::printf ("%d failed\n", bad);
    return bad;
}
