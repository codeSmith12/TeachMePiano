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
 int bad = 0; auto ok = [&] (const char* n, bool b) { bad += ! b; std::printf ("%s  %s\n", b ? "PASS" : "FAIL", n); std::fflush (stdout); };
 const File folder = m.settingsFile.getFile().getSiblingFile ("progress"); if (! folder.getFullPathName().contains ("Falling Notes Test")) return 9; folder.deleteRecursively(); m.settingsFile.removeValue ("scaleOctaves");
 ok ("48 scales", Scale::all().size() == 48);
 bool thumbs = true, repeats = true, kept = true, back = true, crossing = true, range = true, pattern = true; std::set<String> names;
 for (auto& sc : Scale::all()) { names.insert (sc.name()); for (int o : { 1, 2 }) { auto s = sc.song (o); range &= s.notes.size() == size_t (2 * (14 * o + 1)) && s.length == 16 && std::abs (s.notes.back().start + s.notes.back().length - 16) < 0.001 && s.sections.size() == 1 && ! s.guessedHands;
   for (int h = 0; h < 2; ++h) { std::vector<Note> v; for (auto& n : s.notes) if (n.hand == h) v.push_back (n);
     std::set<int> pcs; for (auto& n : v) { pcs.insert (n.pitch % 12); range &= n.pitch >= 36 && n.pitch <= 96; kept &= n.finger == n.printed; if (n.finger == 1 && isBlackKey (n.pitch)) { thumbs = false; std::printf ("thumb on black: %s hand %d\n", sc.name().toRawUTF8(), h); } } pattern &= pcs.size() == (sc.kind == Scale::melodicMinor ? 9u : 7u);
     // key signature: sharps/flats in the major or natural minor scale equals the black keys, allowing for Cb and E#-like white keys
     if (sc.kind != Scale::melodicMinor) for (size_t i = 0; i < v.size(); ++i) back &= v[i].pitch == v[v.size() - 1 - i].pitch && v[i].finger == v[v.size() - 1 - i].finger;
     for (size_t i = 1; i < v.size() / 2 + 1; ++i) { const int a = v[i-1].finger, b = v[i].finger; repeats &= a != b; const bool on = h == 0 ? b == a + 1 : b == a - 1; const bool cross = h == 0 ? b == 1 : a == 1; const bool turn = sc.kind == Scale::melodicMinor && i == v.size() / 2 && h == 0 && a == 1 && b == 3;      // ready for the way down
       if (! on && ! cross && ! turn) { crossing = false; std::printf ("odd move %d-%d: %s hand %d note %d\n", a, b, sc.name().toRawUTF8(), h, (int) i); } } } } }
 ok ("names differ", names.size() == 48); ok ("right number of notes, 4 bars, fits 61 keys", range); ok ("7 different notes", pattern); ok ("no thumb on a black key", thumbs); ok ("no finger twice in a row", repeats); ok ("only steps, or the thumb passing under", crossing); ok ("same way down as up", back); ok ("the app shows the given fingers", kept);
 // signature against the notes: a major scale of n sharps/flats must be the C major set moved n fifths
 { bool sig = true; for (auto& sc : Scale::all()) if (sc.kind < Scale::harmonicMinor) { std::set<int> a, b; for (auto& n : sc.song (1).notes) a.insert (n.pitch % 12); for (int d : { 0, 2, 4, 5, 7, 9, 11 }) b.insert (((d + 7 * sc.key.sharps) % 12 + 12) % 12); if (a != b) { sig = false; std::printf ("signature: %s\n", sc.name().toRawUTF8()); } } ok ("sharps and flats match the notes", sig); }
 auto fing = [&] (const char* name, int o, int h) { String r; for (auto& sc : Scale::all()) if (sc.name() == name) { auto s = sc.song (o); for (auto& n : s.notes) if (n.hand == h && n.start < 7.01) r << n.finger; } return r; };
 auto want = [&] (const char* n, int o, const char* r, const char* l) { const auto a = fing (n, o, 0), b = fing (n, o, 1); ok ((String (n) + " R " + a + " L " + b).toRawUTF8(), a == r && b == l); };
 want ("C major", 1, "12312345", "54321321"); want ("C major", 2, "123123412312345", "543213214321321"); want ("F major", 1, "12341234", "54321321"); want ("B major", 1, "12312345", "43214321"); want ("Bb major", 1, "21231234", "32143213"); want ("Eb major", 1, "31234123", "32143213"); want ("Db major", 1, "23123412", "32143213"); want ("Gb major", 1, "23412312", "43213214"); want ("A harmonic minor", 1, "12312345", "54321321"); want ("F# harmonic minor", 1, "34123123", "43213214"); want ("Bb harmonic minor", 1, "21231234", "21321432"); want ("Eb harmonic minor", 1, "31234123", "21432132");
 // melodic minor, up and down, with the notes. Written out by hand: only the right hand of F# and C# changes its fingers
 { auto full = [&] (const char* key, int h) { String r; for (auto& sc : Scale::all()) if (sc.name() == String (key) + " melodic minor") for (auto& n : sc.song (1).notes) if (n.hand == h) r << MidiMessage::getMidiNoteName (n.pitch, true, false, 4) << n.finger << " "; return r.trim(); };
   auto both = [&] (const char* key, const char* r, const char* l) { const auto a = full (key, 0), b = full (key, 1); ok ((String (key) + " melodic minor").toRawUTF8(), a == r && b == l); if (a != r || b != l) std::printf ("      %s\n      %s\n", a.toRawUTF8(), b.toRawUTF8()); };
   both ("A", "A1 B2 C3 D1 E2 F#3 G#4 A5 G4 F3 E2 D1 C3 B2 A1", "A5 B4 C3 D2 E1 F#3 G#2 A1 G2 F3 E1 D2 C3 B4 A5");
   both ("F#", "F#2 G#3 A1 B2 C#3 D#4 F1 F#3 E2 D1 C#3 B2 A1 G#4 F#3", "F#4 G#3 A2 B1 C#3 D#2 F1 F#4 E1 D2 C#3 B1 A2 G#3 F#4");
   both ("C#", "C#2 D#3 E1 F#2 G#3 A#4 C1 C#3 B2 A1 G#3 F#2 E1 D#4 C#3", "C#3 D#2 E1 F#4 G#3 A#2 C1 C#3 B1 A2 G#3 F#4 E1 D#2 C#3"); }
 { bool same = true; for (auto& sc : Scale::all()) if (sc.kind == Scale::melodicMinor && String (sc.key.name) != "F#" && String (sc.key.name) != "C#") for (auto& na : Scale::all()) if (na.kind == Scale::naturalMinor && String (na.key.name) == sc.key.name) for (int o : { 1, 2 }) { const auto a = sc.song (o), b = na.song (o); for (size_t i = 0; i < a.notes.size(); ++i) { same &= a.notes[i].finger == b.notes[i].finger; if (a.notes[i].start >= 7) same &= a.notes[i].pitch == b.notes[i].pitch; } } ok ("the other ten have the fingers of natural minor, and come down as it", same); }
 want ("C# melodic minor", 2, "231234123123413", "321432132143213");
 m.showScales(); loop (400); { auto& w = *m.scaleList; auto i = w.list.createComponentSnapshot (w.list.getLocalBounds()); File f = out.getChildFile ("sclist.png"); f.deleteFile(); FileOutputStream o (f); PNGImageFormat().writeImageToStream (i, o); }
 m.loadScale ("D major"); loop (150); ok ("opens", m.engine.song.name == "D major scale, 1 octave" && ! m.scaleList->isVisible()); shot ("sc1.png");
 { Performance p; p.total = p.correct = 5; m.progress.runs.push_back (p); m.progressChanged = true; m.saveProgress(); }
 m.showScales(); m.scaleOctaves->onClick(); m.loadScale ("D major"); ok ("two octaves, with progress of its own", m.engine.song.notes.size() == 58 && m.progress.runs.empty()); loop (100); shot ("sc2.png");
 m.showScales(); m.scaleOctaves->onClick(); m.loadScale ("D major"); ok ("progress comes back", m.progress.runs.size() == 1);
 folder.deleteRecursively(); std::printf ("%d failed\n", bad); std::fflush (stdout); TerminateProcess (GetCurrentProcess(), (UINT) bad); }
