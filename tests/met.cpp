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
 if (! m.settingsFile.getFile().getFullPathName().contains ("Falling Notes Test")) return 9; const File folder = m.settingsFile.getFile().getSiblingFile ("progress"); folder.deleteRecursively(); m.settingsFile.removeValue ("metronome"); m.settingsFile.setValue ("startMode", "countdown"); m.refresh();
 // on an engine of its own, without the audio device: find the clicks in the sound. No notes, only a length.
 struct Hit { double at; bool high; };
 auto song = [] (double bpm, double bar, double length) { Song s; s.bpm = bpm; s.beatsPerBar = bar; s.length = length; return s; };
 auto listen = [&] (Engine& e, double seconds, int block, double rate) { std::vector<float> all; for (int left = (int) (seconds * rate); left > 0; left -= block) { AudioBuffer<float> b (2, block); b.clear(); e.getNextAudioBlock (AudioSourceChannelInfo (b)); all.insert (all.end(), b.getReadPointer (0), b.getReadPointer (0) + block); }
   std::vector<Hit> h; for (size_t i = 0; i + 2000 < all.size(); ++i) if (std::abs (all[i]) > 0.003f) { int cross = 0; const size_t n = (size_t) (0.01 * rate); for (size_t k = i + 1; k < i + n; ++k) cross += (all[k] > 0) != (all[k - 1] > 0); h.push_back ({ i / rate, cross > 26 }); i += (size_t) (0.09 * rate); } return h; };
 auto show = [] (const std::vector<Hit>& h) { String s; for (auto& x : h) s << String (x.at, 3) << (x.high ? "! " : " "); return s; };
 auto even = [] (const std::vector<Hit>& h, double gap, size_t count, size_t bar, size_t firstHigh) { if (h.size() != count) return false; for (size_t i = 0; i < h.size(); ++i) { if (std::abs (h[i].at - h[0].at - gap * i) > 0.0006) return false; if (h[i].high != ((i + bar - firstHigh) % bar == 0)) return false; } return true; };
 for (int block : { 64, 480, 1111 }) { Engine e; e.song = song (120, 4, 100); e.prepareToPlay (block, 48000); e.click = true; e.playing = true; auto h = listen (e, 4.2, block, 48000); if (block == 64) std::printf ("%s\n", show (h).toRawUTF8()); ok (("playing 4/4 at 120, block " + String (block)).toRawUTF8(), even (h, 0.5, 9, 4, 0)); }
 { Engine e; e.song = song (90, 3, 100); e.prepareToPlay (512, 44100); e.click = true; e.speed = 0.5; e.playing = true; auto h = listen (e, 9, 512, 44100); ok ("3/4 at half speed", even (h, 60 / 45.0, 7, 3, 0)); }
 { Engine e; e.song = song (120, 4, 100); e.prepareToPlay (512, 48000); e.playing = true; ok ("silent when off", listen (e, 2, 512, 48000).empty()); }
 for (int block : { 64, 700 }) { Engine e; e.song = song (100, 4, 100); e.song.notes.push_back ({ 84, 8.0, 1.0, 0 }); e.seek (8); e.prepareToPlay (block, 48000); e.click = true; e.volume = 1; e.startAfter (4); ok ("waits", ! e.playing); const double before = e.position; auto h = listen (e, 2.3, block, 48000); ok ("counting in does not move the song", ! e.playing && e.position == before); auto h2 = listen (e, 3.0, block, 48000); std::printf ("%s| %s position %.3f\n", show (h).toRawUTF8(), show (h2).toRawUTF8(), e.position.load());
   ok ("then plays", e.playing && e.getCountIn() == 0); const double total = std::ceil (2.3 * 48000 / block) * block + std::ceil (3.0 * 48000 / block) * block; ok ("and starts exactly in time", std::abs (e.position - (8 + (total / 48000 - 2.4) * 100 / 60)) < 0.001); }
 { Engine e; e.song = song (100, 4, 100); e.prepareToPlay (512, 48000); e.click = true; e.startAfter (4); auto h = listen (e, 5.5, 512, 48000); std::printf ("%s\n", show (h).toRawUTF8()); ok ("count-in and song share one steady beat", even (h, 0.6, 10, 4, 0)); }
 { Engine e; e.song = song (100, 4, 100); e.prepareToPlay (512, 48000); e.click = true; e.startAfter (4); listen (e, 1, 512, 48000); e.cancelCountIn(); auto h = listen (e, 4, 512, 48000); ok ("cancelled: no clicks, no song", h.empty() && ! e.playing); }
 { Engine e; e.song = song (120, 4, 8); e.prepareToPlay (512, 48000); e.click = true; e.setLoop (0, 4); e.playing = true; auto h = listen (e, 5.2, 512, 48000); ok ("steady around a loop", even (h, 0.5, 11, 4, 0)); }
 { Engine e; e.song = song (120, 4, 8); e.prepareToPlay (512, 48000); e.click = true; e.playing = true; auto h = listen (e, 6, 512, 48000); ok ("stops with the song", h.size() == 8 && ! e.playing); }
 { Engine e; e.song = song (120, 4, 100); e.prepareToPlay (512, 48000); e.clickAlone = true; auto h = listen (e, 3.2, 512, 48000); std::printf ("%s\n", show (h).toRawUTF8()); bool plain = true; for (auto& x : h) plain &= ! x.high; bool steady = h.size() == 7; for (size_t i = 1; i < h.size(); ++i) steady &= std::abs (h[i].at - h[i-1].at - 0.5) < 0.0006; ok ("alone: steady and plain, song stands still", steady && plain && e.position == 0); }
 // in the app
 ok ("off at first", ! m.engine.click && ! m.metronome.getToggleState()); m.metronome.onClick(); ok ("switches on and is saved", m.engine.click && m.metronome.getToggleState() && m.settingsFile.getBoolValue ("metronome"));
 auto openIt = [&] (const char* n) { m.loadFromLibrary (String (SongLibrary::builtIn) + n); };
 openIt ("Hot Cross Buns"); const double beat = 60 / m.engine.song.bpm; m.togglePlay(); std::printf ("%s: %.0f bpm, %d beats\n", "Hot Cross Buns", m.engine.song.bpm, m.countInBeats); const int beats = m.countInBeats; const auto t = GetTickCount64(); loop (300); shot ("met1.png"); ok ("counting", m.isGoing() && ! m.engine.playing && m.play.getButtonText() == "Stop" && beats % 4 == 0); while (! (m.run.active && m.engine.playing) && GetTickCount64() - t < 9000) loop (2); const double took = (GetTickCount64() - t) / 1000.0; std::printf ("took %.2f s\n", took); ok ("the count-in is whole bars at the tempo", std::abs (took - beats * beat) < 0.12); loop (200); ok ("a playthrough has begun", m.run.active && m.run.whole); m.togglePlay(); ok ("stops", ! m.isGoing());
 m.togglePlay(); loop (300); m.togglePlay(); loop (3500); ok ("Play again cancels the count-in", ! m.engine.playing && ! m.isGoing()); m.togglePlay(); loop (200); m.setWaiting (true); loop (3500); ok ("Wait for me cancels it too", ! m.engine.playing); 
 m.lastKeyTime = m.clock(); loop (60); ok ("clicks in Wait for me", m.engine.clickAlone); m.lastKeyTime = m.waitingSince = m.clock() - 16; loop (60); ok ("rests when you stop playing", ! m.engine.clickAlone); m.setWaiting (false); loop (60); ok ("not after Wait for me", ! m.engine.clickAlone);
 m.metronome.onClick(); m.togglePlay(); ok ("without it: the 3 second countdown", m.countInBeats == 0 && m.countdownLeft() > 2.9 && m.countdownLeft() < 3.01); m.togglePlay();
 folder.deleteRecursively(); std::printf ("%d failed\n", bad); std::fflush (stdout); TerminateProcess (GetCurrentProcess(), (UINT) bad); }
