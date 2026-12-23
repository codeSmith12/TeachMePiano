#include "Engine.h"
#include <cstdio>
using namespace juce;
static Engine* e; static AudioBuffer<float> buf (2, 480);
static double run (int blocks) { double s = 0; for (int b = 0; b < blocks; ++b) { AudioSourceChannelInfo i (&buf, 0, 480); e->getNextAudioBlock (i); s = buf.getRMSLevel (0, 0, 480); } return s; }
static void send (bool on, int p, int ch = 1) { auto m = on ? MidiMessage::noteOn (ch, p, 0.8f) : MidiMessage::noteOff (ch, p); m.setTimeStamp (Time::getMillisecondCounterHiRes() * 0.001); e->handleIncomingMidiMessage (nullptr, m); Thread::sleep (15); }
static int bad = 0;
static void expect (const char* what, double v, bool sound) { bool ok = sound ? v > 0.01 : v < 0.001; bad += ! ok; std::printf ("%s  %-52s rms %.5f\n", ok ? "PASS" : "FAIL", what, v); }
static void fresh (Engine& x) { e = &x; x.prepareToPlay (480, 48000); x.song.notes.clear(); x.song.bpm = 120; x.song.length = 100; run (2); }
static void addNote (int p, double st, double len) { Note n {}; n.pitch = p; n.start = st; n.length = len; n.hand = 0; e->song.notes.push_back (n); }
int main() {
  { Engine x; fresh (x); send (true, 64); run (5); x.seek (1); expect ("held key keeps sounding after song jumps", run (50), true);
    send (false, 64); expect ("key stops when released", run (150), false); }
  { Engine x; fresh (x); addNote (60, 0, 50); x.playing = true; expect ("song note plays", run (20), true);
    x.playing = false; x.silence(); expect ("song note stops when playback stops", run (150), false); }
  { Engine x; fresh (x); addNote (60, 0, 1); x.playing = true; run (20); expect ("song note ends by itself", run (200), false); }
  { Engine x; fresh (x); addNote (60, 0, 1); x.playing = true; run (10); send (true, 60); expect ("held key outlasts same song note ending", run (60), true);
    send (false, 60); expect ("and stops when released", run (150), false); }
  { Engine x; fresh (x); send (true, 64); double a = run (5); x.volume = 4.0f; double b = run (3); expect ("400% volume is about 4x louder", b / a > 3.5 && b / a < 4.1 ? 1 : 0, true); x.volume = 0; run (1);  { const double tail = run (1); std::printf ("just after: %.5f\n", tail); } expect ("0% volume is silent", run (1), false); }
  { Engine x; fresh (x); addNote (60, 0, 50); x.playing = true; run (10); x.mutedHands = 2; expect ("muting the other hand leaves it playing", run (5), true);
    x.mutedHands = 1; expect ("muting its hand stops a sounding note", run (150), false); }
  { Engine x; fresh (x); addNote (60, 0, 50); x.playing = true; run (10); send (true, 60); x.mutedHands = 1; expect ("a key you hold survives muting", run (30), true); }
  { Engine x; fresh (x); addNote (60, 0, 1); addNote (67, 3, 5); x.setLoop (0, 4); x.playing = true; run (210); expect ("loop wraps at the exact beat", std::abs (x.position - 0.2) < 0.001 ? 1 : 0, true);
    run (65); expect ("long note was stopped at the loop end", run (1), false); run (209); expect ("still in the loop on pass 3", std::abs (x.position - 1.7) < 0.001 ? 1 : 0, true); expect ("still playing", x.playing ? 1 : 0, true);
    x.setLoop (0, 0); run (200); expect ("loop off: plays on past it", x.position > 5 ? 1 : 0, true); }
  { Engine x; fresh (x); x.song.length = 5; addNote (60, 0, 5); x.setLoop (4, 8); x.position = 4; x.playing = true; run (180); expect ("last bar loops through its rest", x.playing && std::abs (x.position - 7.6) < 0.001 ? 1 : 0, true); run (40); expect ("and wraps", std::abs (x.position - 4.4) < 0.001 ? 1 : 0, true); }
  { Song g; g.beatsPerBar = 4; g.length = 78; g.notes.push_back ({ 60, 0, 78, 0 }); g.prepareSections(); expect ("20 bars: 1-8, 9-16, 17-20", g.sections.size() == 3 && g.sections[2].name == "Bars 17-20" && g.sectionEnd (2) == 80 && g.sectionEnd (0) == 32 ? 1 : 0, true);
    expect ("finds section by beat", g.sectionAt (31.9) == 0 && g.sectionAt (32) == 1 ? 1 : 0, true);
    g.sections = { { 16, "Chorus" }, { 8, "Verse" }, { 8, "Dup" }, { 30, " " } }; g.prepareSections(); expect ("markers: sorted, tidied, Start added", g.sections.size() == 3 && g.sections[0].name == "Start" && g.sections[1].name == "Verse" && g.sectionEnd (2) == 80 ? 1 : 0, true);
    g.sections = { { 0, "Title" } }; g.prepareSections(); expect ("a lone marker is ignored", g.sections.size() == 3 ? 1 : 0, true);
    g.sections.clear(); g.length = 4 * 300; g.prepareSections(); expect ("300 bars: at most 24 sections", g.sections.size() <= 24 && g.sections.size() > 10 ? 1 : 0, true); }
  { Engine x; fresh (x); addNote (60, 0, 0.5); addNote (62, 8, 0.5); addNote (64, 12, 0.5); x.mutedHands = 1; x.startTimed (8, 12, 4); expect ("count-in starts 4 beats early", std::abs (x.position - 4) < 0.001 ? 1 : 0, true);
    int beeps = 0; double prev = 0; for (int i = 0; i < 400; ++i) { double v = run (1); if (v > 0.02 && prev < 0.005) ++beeps; prev = v; } expect ("one beep per beat: 4 count-in + 4", beeps == 8 ? 1 : 0, true);
    x.stopTimed(); run (5); x.mutedHands = 0; x.seek (8); x.playing = true; expect ("after the test: song plays, no metronome", run (10), true); }
  { Engine x; fresh (x); addNote (60, 6, 0.5); addNote (62, 8, 3); x.startTimed (8, 12, 4); run (100); double q = 0; for (int i = 0; i < 90; ++i) if (i % 50 > 15 && i % 50 < 45) q = std::max (q, run (1)); else run (1); expect ("earlier notes are silent in the count-in", q, false); }
  std::printf ("%d failed\n", bad); return bad; }

