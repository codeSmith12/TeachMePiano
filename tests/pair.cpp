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
 const File folder = m.settingsFile.getFile().getSiblingFile ("progress"); if (! folder.getFullPathName().contains ("Falling Notes Test")) return 9; folder.deleteRecursively();
 auto nm = [&] (const char* a, const char* b, int left, const char* song) { auto n = HandNames::find (a, b); const bool good = n.left == left && (left < 0 || n.song == song); ok ((String (a) + " | " + b + " -> " + String (n.left) + " '" + n.song + "'").toRawUTF8(), good); };
 nm ("Easy left", "Easy right", 0, "Easy"); nm ("Easy (Right Hand)", "Easy (Left Hand)", 1, "Easy"); nm ("Song_LH", "Song_RH", 0, "Song"); nm ("Song - R", "Song - L", 1, "Song");
 nm ("Left hand - Clair", "Right hand - Clair", 0, "Clair"); nm ("left", "right", 0, ""); nm ("SongLeft v2", "SongRight v2", 0, "Song v2"); nm ("Bright Lights", "Bright Lights 2", -1, ""); nm ("lamp", "ramp", -1, ""); nm ("Song left", "Other right", -1, ""); nm ("Left Alone left", "Left Alone right", 0, "Left Alone"); nm ("Handel left", "Handel right", 0, "Handel");
 // a two-handed song, split into files with different timing resolutions
 Song s; for (auto& b : builtInSongs()) if (String (b.name).startsWith ("Fur Elise")) { MemoryInputStream i (b.data, (size_t) b.size, false); s.load (i, b.name); }
 const File dir = out.getChildFile ("pair files"); dir.deleteRecursively(); dir.createDirectory();
 auto write = [&] (const char* name, int hand, int tpq, bool pedal, bool swapped) { MidiMessageSequence q; q.addEvent (MidiMessage::tempoMetaEvent ((int) (60000000 / 72.0))); q.addEvent (MidiMessage::timeSignatureMetaEvent (3, 8));
   for (auto& n : s.notes) if (n.hand == hand) { q.addEvent (MidiMessage::noteOn (1, n.pitch, 0.7f), std::round (n.start * tpq)); q.addEvent (MidiMessage::noteOff (1, n.pitch), std::round ((n.start + n.length) * tpq)); }
   if (pedal) { q.addEvent (MidiMessage::controllerEvent (1, 64, 127), 0); q.addEvent (MidiMessage::controllerEvent (1, 64, 0), 3 * tpq); }
   q.sort(); MidiFile f; f.setTicksPerQuarterNote (tpq); f.addTrack (q); File x = dir.getChildFile (name); x.deleteFile(); FileOutputStream o (x); f.writeTo (o); (void) swapped; return x; };
 File L = write ("Elise left.mid", 1, 480, true, false), R = write ("Elise right.mid", 0, 960, false, false);
 auto matches = [&] (const Song& t, int flip) { if (t.notes.size() != s.notes.size()) return false; std::multiset<std::tuple<int,int,int>> a, b; for (auto& n : s.notes) a.insert ({ (int) std::lround (n.start * 100), n.pitch, n.hand ^ flip }); for (auto& n : t.notes) b.insert ({ (int) std::lround (n.start * 100), n.pitch, n.hand }); return a == b; };
 m.openFiles ({ L, R }); auto& e = m.engine.song;
 ok ("both files open as one song, every note in its hand", matches (e, 0)); ok ("hands are not guessed", ! e.guessedHands); ok ("named after the song", e.name == "Elise");
 ok ("tempo and bar once", std::abs (e.bpm - 72) < 0.1 && e.tempos.empty() && std::abs (e.beatsPerBar - 1.5) < 0.01); ok ("pedal kept, shared by both hands", e.pedals.size() == 1 && std::abs (e.pedals[0].up - 3) < 0.01);
 loop (150); shot ("pair.png");
 { Performance p; p.total = p.correct = 5; m.progress.runs.push_back (p); m.progressChanged = true; m.saveProgress(); } m.openFiles ({ R, L }); ok ("picked in the other order: same song and progress", matches (e, 0) && m.progress.runs.size() == 1);
 { File two[2]; for (int h = 0; h < 2; ++h) { MidiMessageSequence q; for (int i = 0; i < 3; ++i) { q.addEvent (MidiMessage::noteOn (1, 48 + 24 * h, (uint8) 80), i * 480); q.addEvent (MidiMessage::noteOff (1, 48 + 24 * h), i * 480 + 490); } q.sort(); MidiFile f; f.setTicksPerQuarterNote (480); f.addTrack (q); two[h] = dir.getChildFile (h == 0 ? "Over left.mid" : "Over right.mid"); FileOutputStream o (two[h]); f.writeTo (o); }
   MemoryOutputStream o; HandFiles (two[0], two[1]).join (o); MemoryInputStream i (o.getData(), o.getDataSize(), false); Song t; bool good = t.load (i, "x") && t.notes.size() == 6; for (auto& n : t.notes) good = good && n.length > 0.99; ok ("repeated notes that overlap keep their length", good); }
 File A = write ("alpha.mid", 1, 480, false, false), B = write ("beta.mid", 0, 480, false, false); m.openFiles ({ A, B }); ok ("names do not tell: higher is right", matches (e, 0) && e.name == "alpha + beta");
 File WL = write ("Cross left.mid", 0, 480, false, false), WR = write ("Cross right.mid", 1, 480, false, false); m.openFiles ({ WL, WR }); ok ("names win over pitch", matches (e, 1));
 m.openFiles ({ L }); ok ("one file still opens alone", e.guessedHands && e.name == "Elise left");
 { MemoryOutputStream o; File none = dir.getChildFile ("Elise lost.mid"); none.replaceWithText ("not midi"); ok ("a bad file is refused", ! HandFiles (none, R).join (o)); MidiFile f; f.setTicksPerQuarterNote (480); f.addTrack ({}); File empty = dir.getChildFile ("empty.mid"); { FileOutputStream x (empty); f.writeTo (x); } ok ("a file without notes is refused", ! HandFiles (empty, R).join (o)); }
 File lib = dir.getChildFile ("lib"); ok ("library: adds pair and single", SongLibrary::add ({ L, A, R }, lib).isEmpty()); auto it = SongLibrary::items (lib, {}); ok ("library: two songs", it.size() == 2 && it[0].name == "alpha" && it[1].name == "Elise");
 SongLibrary::add ({ R, L }, lib); { Song t; FileInputStream i (lib.getChildFile ("Elise.mid")); ok ("library: joined file has the right hands", t.load (i, "x") && matches (t, 0) && ! t.guessedHands); }
 std::printf ("adding again gives %d songs\n", (int) SongLibrary::items (lib, {}).size()); ok ("library: adding again makes no copy", SongLibrary::items (lib, {}).size() == 2); ok ("originals untouched", L.existsAsFile() && R.existsAsFile());
 dir.deleteRecursively(); folder.deleteRecursively(); std::printf ("%d failed\n", bad); std::fflush (stdout); TerminateProcess (GetCurrentProcess(), (UINT) bad); }
