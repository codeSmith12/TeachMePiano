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

    // 1. Pure logic: Take::build (Play along)
    {
        std::vector<Note> want {
            { 60, 0.0, 1.0, 0 },
            { 64, 1.0, 1.0, 0 },
            { 67, 2.0, 1.0, 0 },
            { 72, 3.0, 1.0, 0 }
        };
        auto msPerBeat = [] (double) { return 500.0; };
        std::vector<TakeEvent> raw {
            { TakeEvent::noteOn,  60, 0.8f, 0.0,  10.0 },   // on time
            { TakeEvent::noteOff, 60, 0.0f, 0.9,  10.45 },
            { TakeEvent::noteOn,  64, 0.5f, 0.65, 10.33 },  // 175ms early
            { TakeEvent::noteOff, 64, 0.0f, 1.5,  10.75 },
            { TakeEvent::noteOn,  67, 0.9f, 2.35, 11.18 },  // 175ms late
            { TakeEvent::noteOff, 67, 0.0f, 3.0,  11.5 },
            { TakeEvent::noteOn,  61, 0.6f, 2.6,  11.3 },   // wrong key (72 missed)
            { TakeEvent::noteOff, 61, 0.0f, 2.9,  11.45 }
        };
        auto t = Take::build (raw, false, 1, 0.0, 4.0, want, msPerBeat);
        ok ("take builds and trims leading offset", t.valid && t.events.front().seconds == 0.0 && t.notes.size() == 4);
        ok ("classifies onTime, early, late, wrong",
            t.notes[0].status == TakeNote::onTime && t.notes[1].status == TakeNote::early
            && t.notes[2].status == TakeNote::late && t.notes[3].status == TakeNote::wrong);
        ok ("tracks missed written notes", t.missedIndices == std::set<size_t> { 3 });
        ok ("preserves post-slider velocities", std::abs (t.notes[0].velocity - 0.8f) < 0.01f && std::abs (t.notes[1].velocity - 0.5f) < 0.01f);
    }

    // 2. Pure logic: Wait for me real-seconds timeline
    {
        std::vector<Note> want { { 60, 0.0, 1.0, 0 }, { 64, 2.0, 1.0, 0 } };
        auto msPerBeat = [] (double) { return 500.0; };
        std::vector<TakeEvent> raw {
            { TakeEvent::noteOn,  60, 0.7f, 0.0, 5.0 },
            { TakeEvent::noteOff, 60, 0.0f, 0.0, 5.5 },
            { TakeEvent::noteOn,  64, 0.7f, 2.0, 8.0 },
            { TakeEvent::noteOff, 64, 0.0f, 2.0, 8.5 }
        };
        auto t = Take::build (raw, true, 1, 0.0, 3.0, want, msPerBeat);
        ok ("Wait for me take maps seconds to beats smoothly", t.valid && std::abs (t.beatAtSeconds (1.5) - 1.0) < 0.05 && std::abs (t.secondsAtBeat (2.0) - 3.0) < 0.05);
    }

    // 3. Engine MIDI capture + audio replay + clean stop
    {
        Engine e;
        e.prepareToPlay (480, 48000);
        e.softest = 40;
        e.hardest = 100;
        auto on = MidiMessage::noteOn (1, 60, (uint8) 127); on.setTimeStamp (1.0);
        auto ped = MidiMessage::controllerEvent (1, 64, 127); ped.setTimeStamp (1.05);
        auto off = MidiMessage::noteOff (1, 60); off.setTimeStamp (1.4);
        e.handleIncomingMidiMessage (nullptr, on);
        e.handleIncomingMidiMessage (nullptr, ped);
        e.handleIncomingMidiMessage (nullptr, off);
        std::vector<TakeEvent> got;
        e.drainTakeEvents (got);
        ok ("captures noteOn (post-slider velocity), pedal, and noteOff",
            got.size() == 3 && got[0].kind == TakeEvent::noteOn && std::abs (got[0].velocity - 100.0f / 127.0f) < 0.02f
            && got[1].kind == TakeEvent::pedal && got[1].velocity >= 0.5f && got[2].kind == TakeEvent::noteOff);

        auto tk = std::make_shared<Take> (Take::build (got, false, 1, 0.0, 2.0, { { 60, 0.0, 1.0, 0 } }, [] (double) { return 500.0; }));
        e.startReplay (tk, false, 0.0);
        AudioBuffer<float> buf (2, 480);
        double peak = 0;
        for (int b = 0; b < 10; ++b)
        {
            AudioSourceChannelInfo info (&buf, 0, 480);
            e.getNextAudioBlock (info);
            peak = jmax (peak, (double) buf.getRMSLevel (0, 0, 480));
        }
        ok ("replay produces audio through sound source", peak > 0.01);
        e.stopReplay();
        for (int b = 0; b < 60; ++b)
        {
            AudioSourceChannelInfo info (&buf, 0, 480);
            e.getNextAudioBlock (info);
        }
        ok ("stopReplay releases all notes and pedal cleanly", ! e.isReplaying() && ! e.replayPedalDown && buf.getRMSLevel (0, 0, 480) < 0.005f);
    }

    // 4. Classical tempo checks (Clair de Lune & Prelude in A)
    {
        for (auto& b : builtInSongs())
        {
            if (String (b.name) == "Clair de Lune (Debussy)")
            {
                MemoryInputStream in (b.data, (size_t) b.size, false);
                Song s;
                ok ("Clair de Lune loads with updated tempos (78 -> 92 -> 78 BPM)",
                    s.load (in, b.name) && std::abs (s.bpmAt (0) - 78) < 1 && std::abs (s.bpmAt (120) - 92) < 1 && std::abs (s.bpmAt (230) - 78) < 1);
            }
            if (String (b.name) == "Prelude in A, Op. 28 No. 7 (Chopin)")
            {
                MemoryInputStream in (b.data, (size_t) b.size, false);
                Song s;
                ok ("Prelude in A loads at 80 BPM", s.load (in, b.name) && std::abs (s.bpmAt (0) - 80) < 1);
            }
        }
    }

    // 5. Real-window GUI checks: capture, false start preservation, Hear it back overlay, no side effects
    MainComponent m;
    m.devices.removeMidiInputDeviceCallback ({}, &m.engine);
    m.engine.volume = 0;
    const File folder = m.settingsFile.getFile().getSiblingFile ("progress");
    if (! folder.getFullPathName().contains ("Falling Notes Test")) return 9;
    folder.deleteRecursively();
    m.settingsFile.setValue ("startMode", "now");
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

    for (auto& b : builtInSongs())
        if (String (b.name) == "Ode to Joy")
        {
            MemoryInputStream in (b.data, (size_t) b.size, false);
            Song s;
            s.load (in, b.name);
            m.useSong (std::move (s), String (SongLibrary::builtIn) + b.name);
        }
    loop (80);

    // Build a finished run with on-time, early, late, wrong, and missed notes
    m.beginRun();
    const auto want = m.wantedNotes (0, 1e9);
    double sec = 1.0;
    for (size_t i = 0; i < jmin ((size_t) 16, want.size()); ++i)
    {
        if (i == 5) continue;                           // missed note
        double offset = (i == 2) ? -0.35 : (i == 3) ? 0.35 : 0.0;
        const int pitch = (i == 4) ? want[i].pitch + 1 : want[i].pitch;
        const double b = jmax (0.0, want[i].start + offset);
        m.pendingTake.push_back ({ TakeEvent::noteOn,  pitch, 0.8f, b, sec });
        m.pendingTake.push_back ({ TakeEvent::noteOff, pitch, 0.0f, b + 0.6, sec + 0.3 });
        sec += 0.35;
    }
    Performance p;
    p.kind = Performance::along;
    p.total = (int) want.size();
    p.correct = 12;
    p.wrong = 1;
    m.finishRun (p);
    loop (60);
    ok ("finished run builds lastTake and shows card", m.lastTake != nullptr && m.lastTake->valid && m.card != nullptr);
    const auto savedTake = m.lastTake;

    // False start must NOT lose lastTake
    m.closeCard();
    m.beginRun();
    m.pendingTake.push_back ({ TakeEvent::noteOn, 60, 0.5f, 0.0, 20.0 });
    m.run.active = false;
    ok ("false start keeps previous good take", m.lastTake == savedTake);

    // Start Hear it back and verify overlay + zero side effects
    const double secsBefore = m.progress.seconds;
    const size_t runsBefore = m.progress.runs.size();
    m.startHearBack();
    m.engine.seekReplay (0.2);
    loop (80);
    shot ("hear_back.png");
    ok ("replay mode active with banner buttons visible", m.replayMode && m.replayToggle.isVisible() && m.replayClose.isVisible());

    // Pressing a live key during replay must not record, mark, light held, or add practice time
    m.key (60, true, 0.5);
    m.lastKeyTime = MainComponent::clock();
    m.followSession();
    ok ("listening changes nothing in progress or held keys",
        m.held.empty() && m.progress.seconds == secsBefore && m.progress.runs.size() == runsBefore);

    m.replayToggle.onClick();
    ok ("toggles between Only me and With the song", m.replayWithSong && m.replayToggle.getButtonText() == "With the song");

    m.engine.stopReplay(); m.engine.seek (0); loop (60);
    ok ("starts with both", m.seen == MainComponent::Seen::both && m.seeBoth.getToggleState()); m.repaint(); loop (40); shot ("see_both.png");
    m.seeMine.onClick(); loop (60); shot ("see_mine.png");
    ok ("only what I played: no written notes, the sound as before", m.seesOnlyMine() && m.shown.empty() && m.replayWithSong && m.playedHands.size() == m.lastTake->notes.size());
    m.seeSong.onClick(); loop (60); shot ("see_song.png"); ok ("only the song", ! m.seesOnlyMine() && ! m.shown.empty() && m.seeSong.getToggleState());
    m.setSize (860, 560); loop (40); shot ("see_small.png");
    { bool inside = true; for (auto* b : { &m.replayToggle, &m.replayClose, &m.replaySave, &m.seeBoth, &m.seeMine, &m.seeSong }) inside &= b->isVisible() && m.replayBannerBounds().contains (b->getBounds()); ok ("all buttons in the banner, also in a small window", inside); }

    m.stopHearBack();
    ok ("Done exits replay cleanly", ! m.replayMode && ! m.engine.isReplaying() && ! m.replayToggle.isVisible());

    m.settingsFile.setNeedsToBeSaved (false);
    std::printf ("%d failed\n", bad);
    return bad;
}
