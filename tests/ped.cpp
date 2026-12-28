#include "Engine.h"
#include <cstdio>
using namespace juce;
int bad = 0; void ok (const char* w, bool v) { bad += ! v; std::printf ("%s  %s\n", v ? "PASS" : "FAIL", w); }
bool near_ (double a, double b) { return std::abs (a - b) < 0.01; }
struct Ev { int track, ch, kind, a; double at, len; };      // kind 0 note, 1 pedal value a
Song make (std::vector<Ev> evs) { MidiFile f; f.setTicksPerQuarterNote (480); int tracks = 0; for (auto& e : evs) tracks = jmax (tracks, e.track + 1);
  for (int t = 0; t < tracks; ++t) { MidiMessageSequence s; for (auto& e : evs) if (e.track == t) { if (e.kind == 0) { s.addEvent (MidiMessage::noteOn (e.ch, e.a, (uint8) 80), e.at * 480); s.addEvent (MidiMessage::noteOff (e.ch, e.a), (e.at + e.len) * 480); } else s.addEvent (MidiMessage::controllerEvent (e.ch, 64, e.a), e.at * 480); } f.addTrack (s); }
  MemoryOutputStream o; f.writeTo (o); MemoryInputStream i (o.getData(), o.getDataSize(), false); Song s; ok ("file loads", s.load (i, "x")); return s; }
double ringOf (const Song& s, int p, int k = 0) { for (auto& n : s.notes) if (n.pitch == p && k-- == 0) return n.ring; return -1; }
AudioBuffer<float> buf (2, 480);
double run (Engine& e, int n) { double r = 0; for (int i = 0; i < n; ++i) { AudioSourceChannelInfo c (&buf, 0, 480); e.getNextAudioBlock (c); r = buf.getRMSLevel (0, 0, 480); } return r; }
int main()
{
  { auto s = make ({ { 0,1,0,60, 0,1 }, { 0,1,1,127, 0.5,0 }, { 0,1,1,0, 4,0 }, { 0,1,0,64, 5,1 }, { 0,1,0,60, 6,2 } });
    ok ("held until the pedal lifts", near_ (ringOf (s, 60), 4)); ok ("no pedal, no change", ringOf (s, 64) == 0 && ringOf (s, 60, 1) == 0); ok ("shown from 0.5 to 4", s.pedals.size() == 1 && near_ (s.pedals[0].down, 0.5) && near_ (s.pedals[0].up, 4)); ok ("down at 1, up at 4", s.isPedalDown (1) && ! s.isPedalDown (4)); ok ("the song is not made longer", near_ (s.length, 8)); }
  { auto s = make ({ { 0,1,1,100, 0,0 }, { 0,1,0,60, 0,1 }, { 0,1,0,60, 2,1 }, { 0,1,1,20, 6,0 }, { 0,1,0,72, 7,1 } }); ok ("stops when the key is played again", near_ (ringOf (s, 60), 2) && near_ (ringOf (s, 60, 1), 4)); }
  { auto s = make ({ { 0,1,1,127, 0,0 }, { 0,1,0,60, 0,1 }, { 0,1,1,0, 2,0 }, { 0,1,1,127, 2,0 }, { 0,1,0,62, 2,1 }, { 0,1,0,70, 9,1 } }); ok ("lifted and pressed at once: old note stops", near_ (ringOf (s, 60), 2)); ok ("never lifted: ends just after the song", s.pedals.size() == 2 && near_ (s.pedals[1].up, 10.9) && near_ (ringOf (s, 62), 8.9)); }
  { auto s = make ({ { 0,1,0,72, 0,1 }, { 0,1,1,127, 0,0 }, { 0,1,1,0, 3,0 }, { 1,2,0,48, 0,1 }, { 1,2,0,50, 4,1 }, { 0,1,0,74, 4,1 } }); ok ("a hand on a channel without a pedal shares it", near_ (ringOf (s, 72), 3) && near_ (ringOf (s, 48), 3)); }
  { auto s = make ({ { 0,1,0,72, 0,1 }, { 0,1,1,127, 0,0 }, { 0,1,1,0, 3,0 }, { 1,2,0,48, 0,1 }, { 1,2,1,127, 0,0 }, { 1,2,1,0, 2,0 }, { 0,1,0,74, 8,1 } }); ok ("each channel uses its own, shown joined", near_ (ringOf (s, 72), 3) && near_ (ringOf (s, 48), 2) && s.pedals.size() == 1); }
  { auto s = make ({ { 0,1,0,60, 0,1 }, { 0,5,1,127, 0,0 } }); ok ("a pedal on an unused channel is ignored", s.pedals.empty() && ringOf (s, 60) == 0); }
  { auto s = make ({ { 0,1,0,60, 0,1 }, { 0,1,1,127, 1,0 }, { 0,1,1,0, 3,0 } }); ok ("pressed as the key is let go: too late", ringOf (s, 60) == 0); }
  // struck again just before it is let go
  { auto s = make ({ { 0,1,0,60, 0,1.02 }, { 0,1,0,60, 1,1.02 }, { 0,1,0,60, 2,3 }, { 0,1,0,64, 0,0.5 }, { 0,1,0,64, 0.5,0.5 } }); bool good = s.notes.size() == 5; for (auto& n : s.notes) good = good && near_ (n.length, n.pitch == 64 ? 0.5 : n.start < 1.5 ? 1 : 3); ok ("repeated notes that overlap keep their length", good); }
  { MidiFile f; f.setTicksPerQuarterNote (480); MidiMessageSequence q; for (int i : { 0, 1, 4 }) q.addEvent (MidiMessage::noteOn (1, 60, (uint8) 80), i * 480); q.addEvent (MidiMessage::noteOff (1, 60), 960); q.addEvent (MidiMessage::noteOff (1, 60), 2400); f.addTrack (q); MemoryOutputStream o; f.writeTo (o); MemoryInputStream i (o.getData(), o.getDataSize(), false); Song s; s.load (i, "x");
    ok ("one release for two notes", s.notes.size() == 3 && near_ (s.notes[0].length, 1) && near_ (s.notes[1].length, 1) && near_ (s.notes[2].length, 1)); }
  auto song = make ({ { 0,1,0,60, 0,1 }, { 0,1,1,127, 0.5,0 }, { 0,1,1,0, 4,0 }, { 0,1,0,90, 20,1 } }); song.bpm = 120;       // 50 blocks a beat, 25 a half
  { Engine e; e.prepareToPlay (480, 48000); e.song = song; e.playing = true; run (e, 100); const double at2 = run (e, 1), at39 = run (e, 90), at5 = run (e, 90); std::printf ("loudness at beat 2: %.4f, 3.8: %.4f, 5.6: %.4f\n", at2, at39, at5); ok ("sounds past the key, until the pedal lifts", at2 > 0.01 && at39 > 0.005 && at5 < 0.001); }
  { Engine e; e.prepareToPlay (480, 48000); e.song = song; e.playing = true; run (e, 100); e.playing = false; e.silence(); ok ("stopping the song stops it", run (e, 100) < 0.001); }
  { Engine e; e.prepareToPlay (480, 48000); e.song = song; e.playing = true; run (e, 100); e.mutedHands = 3; ok ("muting stops it", run (e, 100) < 0.001); }
  { Engine e; e.prepareToPlay (480, 48000); e.song = song; for (auto& n : e.song.notes) n.start += n.pitch == 60 ? 500 : 0; for (auto& p : e.song.pedals) { p.down = 0; p.up = 400; } e.song.length = 600; e.playing = true; run (e, 5);
    auto send = [&] (MidiMessage m) { m.setTimeStamp (Time::getMillisecondCounterHiRes() * 0.001); e.handleIncomingMidiMessage (nullptr, m); Thread::sleep (12); run (e, 3); };
    e.mutedHands = 3; send (MidiMessage::noteOn (1, 65, (uint8) 100)); const double on = run (e, 5); send (MidiMessage::noteOff (1, 65)); ok ("the song's pedal does not hold your keys", on > 0.01 && run (e, 100) < 0.001);
    send (MidiMessage::controllerEvent (1, 64, 127)); ok ("your pedal is noticed", e.pedalDown && e.pedalUsed); send (MidiMessage::noteOn (1, 65, (uint8) 100)); send (MidiMessage::noteOff (1, 65)); const double held = run (e, 40); send (MidiMessage::controllerEvent (1, 64, 0)); ok ("your own pedal holds your keys, and lets go", held > 0.01 && ! e.pedalDown && run (e, 100) < 0.001); }
  std::printf ("%d failed\n", bad); return bad;
}
