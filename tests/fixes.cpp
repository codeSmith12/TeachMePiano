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
 const File folder = m.settingsFile.getFile().getSiblingFile ("progress"); std::printf ("%s\n", folder.getFullPathName().toRawUTF8()); if (! folder.getFullPathName().contains ("Falling Notes Test")) return 9; folder.deleteRecursively();
 // a one-track file made from a built-in song
 File mid = out.getChildFile ("one track test.mid"); { Song s; for (auto& b : builtInSongs()) if (String (b.name) == "Hot Cross Buns") { MemoryInputStream i (b.data, (size_t) b.size, false); s.load (i, b.name); } MidiMessageSequence q; for (auto& n : s.notes) { q.addEvent (MidiMessage::noteOn (1, n.pitch, 0.7f), n.start * 480); q.addEvent (MidiMessage::noteOff (1, n.pitch), (n.start + n.length) * 480 - 1); } q.sort(); MidiFile f; f.setTicksPerQuarterNote (480); f.addTrack (q); mid.deleteFile(); FileOutputStream o (mid); f.writeTo (o); }
 ok ("opens with guessed hands", m.loadSong (mid) && m.engine.song.guessedHands); loop (150);
 std::vector<int> guess; for (auto& n : m.engine.song.notes) guess.push_back (n.hand);
 auto click = [&] (size_t note) { for (auto& s : m.shown) if (s.second == note) { auto src = Desktop::getInstance().getMainMouseSource(); const auto p = s.first.getCentre(); const MouseEvent e (src, p, ModifierKeys::leftButtonModifier, 1, 0, 0, 0, 0, &m, &m, Time(), p, Time(), 1, false); m.mouseDown (e); m.mouseUp (e); m.mouseDown (e); m.mouseUp (e); m.mouseDoubleClick (MouseEvent (src, p, ModifierKeys::leftButtonModifier, 1, 0, 0, 0, 0, &m, &m, Time(), p, Time(), 2, false)); return true; } return false; };
 ok ("click two notes", click (0) && click (2)); loop (60); ok ("they switched", m.engine.song.notes[0].hand != guess[0] && m.engine.song.notes[2].hand != guess[2] && m.progress.handFixes.size() == 2); shot ("fx.png");
 auto same = [&] (std::set<size_t> other) { for (size_t i = 0; i < guess.size(); ++i) if ((m.engine.song.notes[i].hand != guess[i]) != (other.count (i) > 0)) return false; return true; };
 m.loadFromLibrary ("built-in:Ode to Joy"); ok ("another song has none", m.progress.handFixes.empty()); m.loadSong (mid); ok ("kept when reopened", same ({ 0, 2 })); bool f = true; for (auto& n : m.engine.song.notes) f &= n.finger > 0; ok ("every note still has a finger", f);
 loop (100); click (2); loop (30); m.loadSong (mid); ok ("clicking again undoes it", same ({ 0 }) && m.progress.handFixes.size() == 1);
 { Performance p; p.total = p.correct = 5; m.progress.runs.push_back (p); m.progressChanged = true; m.saveProgress(); m.loadSong (mid); ok ("scores and corrections live together", same ({ 0 }) && m.progress.runs.size() == 1); }
 m.progress.handFixes.push_back ({ 999, 60, 1 }); m.progressChanged = true; m.saveProgress(); m.loadSong (mid); ok ("one without a note does no harm", same ({ 0 }));
 { Song two; two.guessedHands = false; two.notes = m.engine.song.notes; ok ("also in files with two tracks", m.progress.applyHandFixes (two) > 0); }
 mid.deleteFile(); folder.deleteRecursively(); std::printf ("%d failed\n", bad); std::fflush (stdout); TerminateProcess (GetCurrentProcess(), (UINT) bad); }
