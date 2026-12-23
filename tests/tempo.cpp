#include "SongTest.h"
#include "Engine.h"
#include <cstdio>
using namespace juce; static int bad = 0; static void ok (const char* w, bool b) { bad += ! b; std::printf ("%s  %s\n", b ? "PASS" : "FAIL", w); }
static Song make (int num, int den, std::vector<std::pair<double,double>> tempos, int beats)
{ MidiFile f; f.setTicksPerQuarterNote (480); MidiMessageSequence h, a; h.addEvent (MidiMessage::timeSignatureMetaEvent (num, den), 0); for (auto& t : tempos) h.addEvent (MidiMessage::tempoMetaEvent (roundToInt (6e7 / t.second)), t.first * 480);
  for (int i = 0; i < beats; ++i) { a.addEvent (MidiMessage::noteOn (1, 60 + i % 12, (uint8) 80), i * 480); a.addEvent (MidiMessage::noteOff (1, 60 + i % 12), i * 480 + 400); } f.addTrack (h); f.addTrack (a);
  MemoryOutputStream o; f.writeTo (o); MemoryInputStream i (o.getData(), o.getDataSize(), false); Song s; ok ("loads", s.load (i, "x")); return s; }
struct Run { double seconds = 0; };
static Run run (Engine& e, double until) { Run r; AudioBuffer<float> b (2, 480); for (int k = 0; k < 40000 && e.playing && e.position < until; ++k) { b.clear(); e.getNextAudioBlock (AudioSourceChannelInfo (b)); r.seconds += 0.01; } return r; }
int main() { ScopedJuceInitialiser_GUI init;
 { Song s = make (4, 4, { { 0, 120 }, { 8, 60 }, { 12, 240 } }, 16); ok ("three tempos", s.bpm > 119.9 && s.bpm < 120.1 && s.tempos.size() == 2 && s.bpmAt (-2) == s.bpm && std::abs (s.bpmAt (8) - 60) < .1 && std::abs (s.bpmAt (11.9) - 60) < .1 && std::abs (s.bpmAt (12) - 240) < .1);
   Engine e; e.prepareToPlay (480, 48000); { const ScopedLock sl (e.lock); e.song = s; } e.speed = 1; e.playing = true; const double t = run (e, 16).seconds; std::printf ("16 beats took %.2f s, expected 9.00\n", t); ok ("plays for the right time", std::abs (t - 9) < 0.04);
   e.seek (0); e.speed = 0.5; e.playing = true; const double u = run (e, 16).seconds; ok ("half speed takes twice as long", std::abs (u - 18) < 0.06); }
 struct M { int n, d; double bar, pulse; }; for (auto m : { M { 4, 4, 4, 1 }, M { 3, 4, 3, 1 }, M { 6, 8, 3, 1 }, M { 3, 8, 1.5, .5 }, M { 9, 8, 4.5, 1.5 }, M { 2, 2, 4, 1 }, M { 5, 8, 2.5, .5 }, M { 12, 8, 6, 1 } }) { Song s = make (m.n, m.d, { { 0, 100 } }, 36); std::printf ("%d/%d: bar %.2f pulse %.2f, section 2 at %.2f\n", m.n, m.d, s.beatsPerBar, s.pulse(), s.sections.size() > 1 ? s.sections[1].start : 0); ok ("bar and pulse", s.beatsPerBar == m.bar && s.pulse() == m.pulse && std::fmod (m.bar, m.pulse) == 0); }
 { std::vector<Note> w { { 60, 0, 1, 0 }, { 62, 1.5, 1, 0 }, { 64, 3, 1, 0 } }; auto ms = [] (double b) { return b < 2 ? 500.0 : 1000.0; }; auto r = gradeTimed (w, { { 60, .2 }, { 62, 1.7 }, { 64, 3.2 } }, ms, 4, 1.5); ok ("late by the tempo at that place", r.correct == 3 && r.onTime == 2 && r.late == 1 && r.barsToPractice == std::set<int> { 3 }); }
 std::printf ("%d failed\n", bad); }
