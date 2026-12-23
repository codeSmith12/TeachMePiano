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
    auto ok = [] (const char* w, bool v) { std::printf ("%s  %s\n", v ? "PASS" : "FAIL", w); };
    m.showHands.setToggleState (true, dontSendNotification); loop (300);
    auto view = [&] { auto kb = m.handView[0].lastKeyboard; const float w = m.handView[0].lastWhite; return HandOverlay::View { kb, m.keyArea, w, m.getHeight() - kb.getBottom(), 0, 1, true, true }; };
    auto stretch = [&] (const char* data, int size, const char* name, double speed)
    {
        MemoryInputStream s (data, (size_t) size, false); { const ScopedLock sl (m.engine.lock); m.engine.song.load (s, name); } m.makeSectionButtons(); m.engine.speed = speed; m.engine.seek (0); m.refresh(); loop (200);
        m.engine.playing = true; m.frames = 0; m.spent = m.worst = 0; float shortest = 9, longest = 0; double miss = 0; int hits = 0, late = 0; float step = 0; Point<float> was[2][6]; bool have = false; const double t0 = Time::getMillisecondCounterHiRes(); double lastBeat = 0;
        while (Time::getMillisecondCounterHiRes() - t0 < 6000)
        {
            loop (15); const double beat = m.engine.position;
            for (int h = 0; h < 2; ++h) {
                for (auto& c : m.engine.song.chords[h]) if (c.start > lastBeat && c.start <= beat) for (auto i : c.notes) { auto& n = m.engine.song.notes[i]; if (n.finger < 1) continue; const double d = std::abs (m.handView[h].getTip (n.finger).x - m.keyArea[n.pitch].getCentreX()) / m.keyArea[48].getWidth(); miss = jmax (miss, d); ++hits; late += d > 0.35; }
                for (int f = 1; f < 6; ++f) { auto p = m.handView[h].getTip (f); if (have) step = jmax (step, p.getDistanceFrom (was[h][f])); was[h][f] = p; } }
            for (int h = 0; h < 2; ++h) for (int f = 1; f < 6; ++f) { const auto r = m.handView[h].getReach (f, h, view()); shortest = jmin (shortest, r.first); longest = jmax (longest, r.first); }
            have = true; lastBeat = beat;
        }
        m.engine.playing = false;
        std::printf ("%-14s x%.1f: %d notes, worst miss %.2f of a key, %d late; biggest step %.0f px; %.1f frames/s, paint %.2f ms avg, %.2f worst\n", name, speed, hits, miss, late, step, m.frames / 6.0, m.spent / m.frames, m.worst);
        std::printf ("   fingers were %.0f%% to %.0f%% of their proper length\n", shortest * 100, longest * 100);
        return late;
    };
    m.setTheme ("Sunset"); int late = stretch (BinaryData::AmazingGrace_mid, BinaryData::AmazingGrace_midSize, "Amazing Grace", 1.0); shot ("hand_a.png");
    m.setTheme ("Aurora"); late += stretch (BinaryData::JingleBells_mid, BinaryData::JingleBells_midSize, "Jingle Bells", 1.5); shot ("hand_b.png"); ok ("fingers are there when their note starts", late == 0);
    for (int round = 0; round < 4; ++round) {
    // one note for each finger in turn, in Wait for me
    { const ScopedLock sl (m.engine.lock); auto& s = m.engine.song; s.notes.clear(); s.length = 30; s.guessedHands = false; const int c[5] { 60, 62, 64, 65, 67 }; for (int i = 0; i < 5; ++i) { Note n {}; n.pitch = c[i]; n.start = i * 4; n.length = 3.9; n.hand = 0; s.notes.push_back (n); n.pitch = 48 + (i == 4 ? 7 : i == 3 ? 5 : i * 2); n.hand = 1; s.notes.push_back (n); }
      s.updateFingering(); for (auto& n : s.notes) n.finger = n.hand == 0 ? (int) (n.start / 4) + 1 : 5 - (int) (n.start / 4); s.sections.clear(); s.prepareSections(); }
    m.setTheme ("Sunset"); m.engine.seek (0); m.setWaiting (true); loop (600); shot ("five_1.png");
    bool moved = true; for (int i = 1; i < 5; ++i) { const auto was = m.engine.position.load(); std::vector<int> ps; for (auto k : m.chord()) ps.push_back (m.engine.song.notes[k].pitch); for (int p : ps) m.key (p, true, 0); for (int p : ps) m.key (p, false, 0); loop (600); moved = moved && m.engine.position > was; for (auto k : m.chord()) { auto& n = m.engine.song.notes[k]; moved = moved && std::abs (m.handView[n.hand].getTip (n.finger).x - m.keyArea[n.pitch].getCentreX()) < 2; } shot ("five_" + String (i + 1) + ".png"); }
    ok ("Wait for me: the hands move to the next notes", moved); m.setWaiting (false); }
    // a wide song: chords, black keys and stretches over four octaves
    { const ScopedLock sl (m.engine.lock); auto& s = m.engine.song; s.notes.clear(); s.length = 64; s.guessedHands = false; const int r[4][4] { { 60, 64, 67, 72 }, { 61, 65, 68, 73 }, { 74, 77, 81, 86 }, { 66, 70, 73, 78 } }, l[4][3] { { 36, 43, 48 }, { 37, 44, 49 }, { 38, 45, 50 }, { 42, 49, 54 } };
      for (int b = 0; b < 64; ++b) { for (int k = 0; k < 4; ++k) if (b % 8 < 4 || k == b % 4) { Note n {}; n.pitch = r[b / 2 % 4][k]; n.start = b; n.length = 0.9; n.hand = 0; s.notes.push_back (n); } for (int k = 0; k < 3; ++k) { Note n {}; n.pitch = l[b / 2 % 4][k]; n.start = b; n.length = 0.9; n.hand = 1; s.notes.push_back (n); } }
      s.updateFingering(); s.sections.clear(); s.prepareSections(); }
    m.setTheme ("Neon"); m.engine.speed = 1; m.engine.seek (0); m.refresh(); m.engine.playing = true; loop (700); m.frames = 0; m.spent = m.worst = 0; loop (3000);
    std::printf ("wide song: %.1f frames/s, paint %.2f ms avg, %.2f worst\n", m.frames / 3.0, m.spent / m.frames, m.worst); m.engine.playing = false; m.engine.seek (0); loop (500); shot ("hand_c.png"); m.engine.seek (7); loop (500); shot ("hand_d.png");
    // expert: octave leaps, big chords, fast runs, and a few chords no hand can reach
    { const ScopedLock sl (m.engine.lock); auto& s = m.engine.song; s.notes.clear(); Random r (5); s.bpm = 150; auto add = [&] (int p, double at, double len, int h) { Note n {}; n.pitch = jlimit (21, 108, p); n.start = at; n.length = len; n.hand = h; s.notes.push_back (n); };
      for (int b = 0; b < 64; ++b) { const int kind = b / 4 % 4, base = 60 + r.nextInt (20), low = 28 + r.nextInt (12); 
        if (kind == 0) { add (base, b, .9, 0); add (base + 12, b, .9, 0); add (base, b + .5, .4, 0); add (base + 12, b + .5, .4, 0); } else if (kind == 1) for (int k = 0; k < 4; ++k) add (72 + (b * 4 + k) % 17, b + k * .25, .24, 0); else if (kind == 2) { add (base, b, .9, 0); add (base + 4, b, .9, 0); add (base + 7, b, .9, 0); add (base + 12, b, .9, 0); } else { add (base, b, .9, 0); add (base + 7, b, .9, 0); add (base + 16, b, .9, 0); }
        add (low, b, .45, 1); add (low + 12, b, .45, 1); add (low + 19, b + .5, .45, 1); add (low + 24, b + .5, .45, 1); add (low + 28, b + .5, .45, 1); }
      std::stable_sort (s.notes.begin(), s.notes.end(), [] (auto& a, auto& b) { return a.start != b.start ? a.start < b.start : a.pitch < b.pitch; }); s.length = 64; s.updateFingering(); s.sections.clear(); s.prepareSections(); }
    m.setTheme ("Sunset"); m.engine.seek (0); m.refresh(); m.engine.playing = false; loop (200); int all = 0, got = 0, inOctave = 0, gotOctave = 0; float longest = 0, worst = 0;
    { HandOverlay hv; const auto t = Time::getMillisecondCounterHiRes(); int n = 0; for (int h = 0; h < 2; ++h) for (auto& c : m.engine.song.chords[h]) { HandOverlay::Pose p; auto v = view(); v.now = c.start; n += hv.findPose (p, m.engine.song, c, h, v, true); } std::printf ("finding a hand position takes %.3f ms\n", (Time::getMillisecondCounterHiRes() - t) / n); }
    for (int h = 0; h < 2; ++h) for (auto& c : m.engine.song.chords[h]) { HandOverlay hv; auto v = view(); v.now = c.start; hv.lastWhite = v.white; hv.lastKeyboard = v.keyboard; HandOverlay::Pose p; if (! hv.findPose (p, m.engine.song, c, h, v, true)) continue; hv.pose = p; int lo = 200, hi = 0; for (auto i : c.notes) { lo = jmin (lo, m.engine.song.notes[i].pitch); hi = jmax (hi, m.engine.song.notes[i].pitch); }
      for (int f = 1; f < 6; ++f) { const auto rr = hv.getReach (f, h, v); longest = jmax (longest, rr.first); if (! p.tip[f].used) continue; const bool ok1 = rr.second < v.white * 0.35f; ++all; got += ok1; if (hi - lo <= 12) { ++inOctave; gotOctave += ok1; if (! ok1) { std::printf ("   short: hand %d finger %d, chord", h, f); for (auto i : c.notes) std::printf (" %d(%d)", m.engine.song.notes[i].pitch, m.engine.song.notes[i].finger); std::printf ("\n"); } if (! ok1) worst = jmax (worst, rr.second / v.white); } } }
    std::printf ("expert song: %d of %d notes reached; within an octave %d of %d (worst %.2f keys short); longest finger %.0f%%\n", got, all, gotOctave, inOctave, worst, longest * 100); ok ("no finger is ever longer than it should be", longest <= 1.0001f); ok ("everything within an octave is reached", gotOctave == inOctave);
    m.engine.playing = true; m.frames = 0; m.spent = m.worst = 0; { float most = 0; const double t0 = Time::getMillisecondCounterHiRes(); while (Time::getMillisecondCounterHiRes() - t0 < 5000) { loop (15); for (int h = 0; h < 2; ++h) for (int f = 1; f < 6; ++f) most = jmax (most, m.handView[h].getReach (f, h, view()).first); } std::printf ("expert song playing: longest finger %.0f%%, %.1f frames/s, paint %.2f ms avg, %.2f worst\n", most * 100, m.frames / 5.0, m.spent / m.frames, m.worst); }
    m.engine.playing = false; m.engine.seek (2); loop (400); shot ("exp_1.png"); m.engine.seek (9); loop (400); shot ("exp_2.png"); m.engine.seek (13); loop (400); shot ("exp_3.png");
    m.engine.volume = 0; m.settingsFile.setNeedsToBeSaved (false);
}
