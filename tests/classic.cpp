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
    m.showLibrary(); loop (400); { auto& l = m.songList->list; auto i = l.createComponentSnapshot (l.getLocalBounds()); File f = out.getChildFile ("lib.png"); f.deleteFile(); FileOutputStream o (f); PNGImageFormat().writeImageToStream (i, o); }
    int opened = 0; double slowest = 0; std::map<String,int> levels;
    for (auto& s : builtInSongs()) { const double t = Time::getMillisecondCounterHiRes(); m.loadFromLibrary (String (SongLibrary::builtIn) + s.name); slowest = jmax (slowest, Time::getMillisecondCounterHiRes() - t); const bool good = m.engine.song.name == s.name && ! m.engine.song.notes.empty(); opened += good; ++levels[s.level]; if (! good) std::printf ("not opened: %s\n", s.name); loop (30); }
    std::printf ("%d of %d opened, slowest %.0f ms; ", opened, (int) builtInSongs().size(), slowest); for (auto& l : levels) std::printf ("%s %d  ", l.first.toRawUTF8(), l.second); std::printf ("\n"); ok ("every built-in song opens", opened == 41);
    m.setTheme ("Aurora");
    auto play = [&] (const char* name, double from, const char* pic) { m.loadFromLibrary (String (SongLibrary::builtIn) + name); m.engine.speed = 1; m.engine.seek (from); m.refresh(); loop (200); m.engine.playing = true; m.frames = 0; m.spent = m.worst = 0; loop (4000); const int fr = m.frames; m.engine.playing = false; std::printf ("%-46s %.1f frames/s, paint %.1f ms avg, %.1f worst\n", name, fr / 4.0, m.spent / fr, m.worst); if (pic) shot (pic); };
    play ("Fur Elise (Beethoven)", 0, "c_1.png"); play ("Clair de Lune (Debussy)", 60, "c_2.png"); play ("Revolutionary Etude, Op. 10 No. 12 (Chopin)", 40, "c_3.png"); play ("Appassionata Sonata, 3rd movement (Beethoven)", 1080, nullptr); play ("Ballade No. 4 (Chopin)", 640, "c_4.png"); play ("Etude Op. 10 No. 1, Waterfall (Chopin)", 40, "c_5.png"); play ("Etude Op. 10 No. 2, Chromatic (Chopin)", 8, nullptr);
    // how many notes the drawn hands reach, over all the new songs
    for (auto& s : builtInSongs()) { if (String (s.level) == "Beginner") continue; MemoryInputStream i2 (s.data, (size_t) s.size, false); Song q; q.load (i2, s.name); int nofinger = 0; for (auto& n : q.notes) nofinger += n.finger < 1 || n.finger > 5; if (nofinger) std::printf ("   %s: %d of %d notes without a finger\n", s.name, nofinger, (int) q.notes.size()); }
    m.songList.reset(); m.settingsFile.setNeedsToBeSaved (false);
}
