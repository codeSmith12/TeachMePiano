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
    ScopedJuceInitialiser_GUI gui; int bad = 0; auto ok = [&] (const char* n, bool b) { bad += ! b; std::printf ("%s  %s\n", b ? "PASS" : "FAIL", n); std::fflush (stdout); };
    const auto is = [&] (std::set<int> p, const char* want, int key = 99) { const auto got = ChordNamer::name (p, key); if (got != want) std::printf ("  got '%s', not '%s'\n", got.toRawUTF8(), want); return got == want; };
    ok ("triads", is ({ 60, 64, 67 }, "C") && is ({ 57, 60, 64 }, "Am") && is ({ 59, 62, 65 }, "Bdim") && is ({ 60, 64, 68 }, "Caug") && is ({ 48, 60, 64, 67, 72 }, "C"));
    ok ("inversions", is ({ 64, 67, 72 }, "C/E") && is ({ 67, 72, 76 }, "C/G") && is ({ 54, 57, 62 }, "D/F#") && is ({ 60, 65, 68 }, "Fm/C"));
    ok ("7ths and 9ths", is ({ 55, 59, 62, 65 }, "G7") && is ({ 60, 64, 67, 71 }, "Cmaj7") && is ({ 62, 65, 69, 72 }, "Dm7") && is ({ 59, 62, 65, 69 }, "Bm7b5") && is ({ 59, 62, 65, 68 }, "Bdim7") && is ({ 48, 64, 70 }, "C7") && is ({ 48, 64, 67, 70, 74 }, "C9") && is ({ 59, 62, 65, 67 }, "G7/B"));
    ok ("the lowest note decides", is ({ 60, 64, 67, 69 }, "C6") && is ({ 57, 60, 64, 67 }, "Am7") && is ({ 60, 65, 67 }, "Csus4") && is ({ 53, 55, 60 }, "Fsus2"));
    ok ("other bass, power chord", is ({ 43, 65, 69, 72 }, "F/G") && is ({ 48, 55 }, "C5") && is ({ 48, 53 }, ""));
    ok ("no chord, no name", is ({}, "") && is ({ 60 }, "") && is ({ 60, 64 }, "") && is ({ 60, 61, 62 }, "") && is ({ 60, 62, 64, 65, 67, 69 }, ""));
    ok ("sharps and flats go by the key", is ({ 54, 58, 61 }, "F#") && is ({ 54, 58, 61 }, "Gb", -5) && is ({ 61, 65, 68 }, "Db") && is ({ 61, 65, 68 }, "C#", 5) && is ({ 61, 64, 68 }, "C#m") && is ({ 56, 60, 63 }, "Ab", -3) && is ({ 56, 59, 63 }, "G#m", 4) && is ({ 58, 62, 65 }, "Bb", 2));

    PlayedChords c; double t = 100; auto press = [&] (int p, int h, bool pedal = false) { c.press (p, h, t, pedal, 0); };
    press (48, 1); press (64, 0); press (67, 0); ok ("one hand has no chord, both do", c.name (2) == "C" && c.name (0).isEmpty() && c.name (1).isEmpty());
    t += 5; ok ("stays while held", c.strength (2, t) == 1); for (int p : { 48, 64, 67 }) c.release (p, t); ok ("stays a little, then goes", c.strength (2, t + 0.5) == 1 && c.strength (2, t + 1.2) > 0 && c.strength (2, t + 1.2) < 1 && c.strength (2, t + 2) == 0);
    c.clear(); t += 10; for (int p : { 45, 52, 57, 60 }) { press (p, 1); t += 0.2; c.release (p, t); } ok ("a broken chord", c.name (1) == "Am");
    c.clear(); t += 10; for (int p : { 45, 52, 60 }) { press (p, 1); t += 0.8; c.release (p, t); } ok ("slow, no pedal: not a chord", c.name (1).isEmpty()); c.clear(); for (int p : { 45, 52, 60 }) { press (p, 1, true); t += 0.8; c.release (p, t); } ok ("with the pedal it is", c.name (1) == "Am");
    c.clear(); t += 10; for (int p : { 60, 64, 67 }) press (p, 0); t += 0.3; for (int p : { 60, 64, 67 }) c.release (p, t); for (int p : { 57, 60, 65 }) press (p, 0); ok ("the next chord replaces it", c.name (0) == "F/A");
    press (66, 0); ok ("a clash takes the name away", c.name (0).isEmpty());

    MainComponent m; m.devices.removeMidiInputDeviceCallback ({}, &m.engine); m.engine.volume = 0; m.settingsFile.removeValue ("chords"); m.refresh();
    m.addToDesktop (ComponentPeer::windowIsTemporary); m.setTopLeftPosition (40, 40); m.setVisible (true);
    const File out (File::getSpecialLocation (File::tempDirectory).getChildFile ("FallingNotesTestOut")); out.createDirectory();
    auto loop = [] (int ms) { const auto end = GetTickCount64() + ms; MSG g; while (GetTickCount64() < end) { while (GetTickCount64() < end && PeekMessageW (&g, nullptr, 0, 0, PM_REMOVE)) { TranslateMessage (&g); DispatchMessageW (&g); } MsgWaitForMultipleObjects (0, nullptr, FALSE, 1, QS_ALLINPUT); } };
    auto shot = [&] (const String& n) { auto i = m.createComponentSnapshot (m.getLocalBounds()); File f = out.getChildFile (n); f.deleteFile(); FileOutputStream o (f); PNGImageFormat().writeImageToStream (i, o); };
    const auto keyOf = [] (const char* part) { for (auto& s : builtInSongs()) if (String (s.name).contains (part)) { MemoryInputStream in (s.data, (size_t) s.size, false); Song x; x.load (in, s.name, true); return ChordNamer::guessKey (x.notes, 4); } return 99; };
    std::printf ("keys: Prelude in A %d, Impromptu %d, Clair de Lune %d, Arabesque No. 1 %d, Aeolian Harp %d, Black Key %d\n", keyOf ("Prelude in A"), keyOf ("Impromptu in E flat"), keyOf ("Clair de Lune"), keyOf ("Arabesque No. 1"), keyOf ("Aeolian"), keyOf ("Black Key"));
    ok ("finds the key", keyOf ("Prelude in A") == 3 && keyOf ("Impromptu in E flat") == -3 && keyOf ("Clair de Lune") == -5 && keyOf ("Aeolian") == -4);
    m.openPiece (String (SongLibrary::builtIn) + "Clair de Lune (Debussy)"); m.goTo (60); m.setWaiting (false); loop (200);
    for (int p : { 49, 56, 65, 68, 73 }) m.key (p, true, 60); loop (60); ok ("off at first: nothing", ! m.showChords.getToggleState() && m.playedChords.name (2).isEmpty()); shot ("chord_off.png");
    for (int p : { 49, 56, 65, 68, 73 }) m.key (p, false, 60);
    m.showChords.onClick(); ok ("the switch is kept", m.showChords.getToggleState() && m.settingsFile.getBoolValue ("chords"));
    for (int p : { 49, 53, 56, 65, 68, 73 }) m.key (p, true, 60); loop (60); shot ("chord_on.png"); std::printf ("both %s, left %s, right %s\n", m.playedChords.name (2).toRawUTF8(), m.playedChords.name (1).toRawUTF8(), m.playedChords.name (0).toRawUTF8()); ok ("names what is played", m.playedChords.name (2) == "Db");
    m.viewMenu.onClick(); loop (60); shot ("chord_menu.png"); m.closePopovers();
    m.startTest (false); loop (60); ok ("gone in a test", m.playedChords.name (2).isEmpty()); m.endTest();
    m.showChords.onClick(); ok ("off again", ! m.showChords.getToggleState()); m.settingsFile.removeValue ("chords");
    std::printf ("%d failed\n", bad); std::fflush (stdout); TerminateProcess (GetCurrentProcess(), (UINT) bad);
}
