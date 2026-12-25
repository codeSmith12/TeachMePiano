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
// How evenly the notes move, and how often they are drawn.
int main()
{
    ScopedJuceInitialiser_GUI gui;
    MainComponent m; m.devices.removeMidiInputDeviceCallback ({}, &m.engine); m.engine.volume = 0;
    const File folder = m.settingsFile.getFile().getSiblingFile ("progress"); if (! folder.getFullPathName().contains ("Falling Notes Test")) return 9; folder.deleteRecursively();
    m.settingsFile.clear(); m.settingsFile.setValue ("startMode", "now");
    int bad = 0; auto ok = [&] (const char* n, bool b) { bad += ! b; std::printf ("%s  %s\n", b ? "PASS" : "FAIL", n); std::fflush (stdout); };

    // Made-up blocks of sound and frames of a screen, both a little uneven, so that it is the same on every computer
    for (double block : { 0.0029, 0.0107, 0.0213, 0.0929 }) for (double hz : { 60.0, 144.0, 165.0 })
    {
        Random r (3); double now = MainComponent::clock(), nextBlock = now, beat = 10, last = -1; const double rate = 1.7, frame = 1 / hz; double worst = 0, off = 0; int back = 0;
        m.engine.playing = true; m.gliding = false; m.devices.removeAudioCallback (&m.player);
        for (int i = 0; i < 900; ++i)
        {
            now += frame;
            while (nextBlock <= now) { m.engine.moved = { nextBlock + (r.nextDouble() - 0.5) * 0.004, beat, rate, block }; beat += rate * block; m.engine.position = beat; nextBlock += block; }
            m.followSong (now); m.lastFrame = now; const double shown = m.shownBeat();
            if (i > 60) { worst = jmax (worst, std::abs ((shown - last) / (rate * frame) - 1)); back += shown < last; off = jmax (off, std::abs (shown - (beat - (nextBlock - now) * rate)) / rate); }
            last = shown;
        }
        std::printf ("      blocks of %.1f ms, %.0f Hz: steps differ up to %.1f%%, up to %.1f ms from the sound\n", block * 1000, hz, worst * 100, off * 1000);
        ok ("even steps, never back, and with the sound", worst < 0.06 && back == 0 && off < 0.012);
    }
    m.engine.position = 40; ok ("moved elsewhere: there at once", m.shownBeat() == 40); m.engine.playing = false; ok ("stopped: exactly its place", m.shownBeat() == m.engine.position);
    m.devices.addAudioCallback (&m.player);

    // the real thing, for a few seconds
    const auto area = Desktop::getInstance().getDisplays().getPrimaryDisplay()->userArea;
    m.addToDesktop (ComponentPeer::windowIsTemporary); m.setBounds (area); m.setVisible (true); m.openPiece ("built-in:Clair de Lune (Debussy)"); m.setWaiting (false); m.goTo (60); m.togglePlay();
    std::vector<double> frames, shown, raw; double seen = 0;
    const auto run = [&] (int ms) { const auto end = GetTickCount64() + ms; MSG g; while (GetTickCount64() < end) { while (GetTickCount64() < end && PeekMessageW (&g, nullptr, 0, 0, PM_REMOVE)) { TranslateMessage (&g); DispatchMessageW (&g); if (m.lastFrame != seen) { seen = m.lastFrame; frames.push_back (seen); shown.push_back (m.shownBeat()); raw.push_back (m.engine.position); } } MsgWaitForMultipleObjects (0, nullptr, FALSE, 1, QS_ALLINPUT); } };
    run (1500); frames.clear(); shown.clear(); raw.clear(); run (4000);
    const auto uneven = [&] (const std::vector<double>& at) { double sum = 0, n = 0; const double mean = (at.back() - at.front()) / (frames.back() - frames.front()); for (size_t i = 1; i < at.size(); ++i) { const double e = (at[i] - at[i - 1]) / ((frames[i] - frames[i - 1]) * mean) - 1; sum += e * e; ++n; } return 100 * std::sqrt (sum / n); };
    ok ("frames were drawn", frames.size() > 100);
    if (frames.size() > 100) std::printf ("      %dx%d: %.0f frames a second, drawing %.2f ms, every %d of %.0f Hz. Uneven steps: %.0f%% by block, %.1f%% now\n", m.getWidth(), m.getHeight(), (double) (frames.size() - 1) / (frames.back() - frames.front()), m.paintTime * 1000, m.everyRefresh, 1 / m.refreshTime, uneven (raw), uneven (shown));
    // the hands: always there, and never left behind while they take turns
    {
        int drawnFrames = 0, missing = 0, waits[2] {}, most = 0; double at = 0; const auto end = GetTickCount64() + 3000; MSG g;
        while (GetTickCount64() < end)
        {
            while (PeekMessageW (&g, nullptr, 0, 0, PM_REMOVE)) { TranslateMessage (&g); DispatchMessageW (&g); }
            if (m.lastFrame == at) { MsgWaitForMultipleObjects (0, nullptr, FALSE, 1, QS_ALLINPUT); continue; }
            at = m.lastFrame; ++drawnFrames; const double now = MainComponent::clock();
            for (int h = 0; h < 2; ++h) { auto& v = m.handView[h]; missing += v.image.isNull() || now - v.lastDrawn > 0.15; waits[h] = std::abs (v.pose.palm.x - v.drawn.palm.x) > 0.06f ? waits[h] + 1 : 0; most = jmax (most, waits[h]); }
        }
        std::printf ("      %d frames, a hand missing in %d, behind for at most %d in a row\n", drawnFrames, missing, most);
        ok ("both hands are always drawn", drawnFrames > 50 && missing == 0); ok ("and never stay behind", most <= 6);
        const auto shot = createSnapshotOfNativeWindow (m.getWindowHandle()); const File to = File::getSpecialLocation (File::tempDirectory).getChildFile ("FallingNotesTestOut/smooth.png"); to.deleteFile(); FileOutputStream s (to); PNGImageFormat().writeImageToStream (shot, s);
    }
    const auto profile = SystemStats::getEnvironmentVariable ("PROFILE", {});      // 1: more timings, small: only those of a small window
    if (profile == "1")
        for (int k = 0; k < 8; ++k) { m.goTo (60 + (k % 2) * 6); if (! m.engine.playing) m.togglePlay(); frames.clear(); shown.clear(); raw.clear(); double sum = 0; int n = 0; for (; n < 20; ++n) { run (50); sum += m.paintTime; }
            double longest = 0; for (size_t i = 1; i < frames.size(); ++i) if (frames[i] > frames[0] + 0.15) longest = jmax (longest, frames[i] - frames[i - 1]);
            std::printf ("      from beat %d: %.2f ms, %d frames, longest gap %.1f ms, every %d, %d sparks, %d puffs\n", 60 + (k % 2) * 6, sum / n * 1000, (int) frames.size(), longest * 1000, m.everyRefresh, (int) m.sparks.size(), (int) m.smoke.size()); }
    if (profile == "1")
        for (auto* what : { "everything", "glow", "particles", "smoke", "hands", "fingers" })
        {
            m.settingsFile.setValue (what, false); if (String (what) == "hands") m.showHands.setToggleState (false, dontSendNotification); if (String (what) == "fingers") m.fingers.setToggleState (false, dontSendNotification);
            m.goTo (60); if (! m.engine.playing) m.togglePlay(); run (400); double sum = 0; int n = 0; frames.clear(); shown.clear(); raw.clear();
            const auto end = GetTickCount64() + 2000; while (GetTickCount64() < end) { run (50); sum += m.paintTime; ++n; }
            std::printf ("      without %-10s %.2f ms, %.0f frames a second\n", what, sum / n * 1000, (double) frames.size() / 2.0);
            m.settingsFile.setValue (what, true); m.showHands.setToggleState (true, dontSendNotification); m.fingers.setToggleState (true, dontSendNotification);
        }
    if (profile.isNotEmpty())
    {
        m.setSize (1200, 720); m.goTo (60); if (! m.engine.playing) m.togglePlay();
        for (int k = 0; k < 6; ++k) { run (2000); frames.clear(); run (1000); std::printf ("      1200x720: %d frames a second, drawing %.2f ms, every %d of %.0f Hz, playing %d\n", (int) frames.size(), m.paintTime * 1000, m.everyRefresh, 1 / m.refreshTime, (int) m.engine.playing); }
    }
    folder.deleteRecursively(); std::printf ("%d failed\n", bad); std::fflush (stdout); TerminateProcess (GetCurrentProcess(), (UINT) bad);
}
