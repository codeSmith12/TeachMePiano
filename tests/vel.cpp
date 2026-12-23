#include "Engine.h"
#include <cstdio>
using namespace juce;
int bad = 0;
void ok (const char* w, bool v) { bad += ! v; std::printf ("%s  %s\n", v ? "PASS" : "FAIL", w); }
AudioBuffer<float> buf (2, 480);
void run (Engine& e, int n) { for (int i = 0; i < n; ++i) { AudioSourceChannelInfo c (&buf, 0, 480); e.getNextAudioBlock (c); } }
struct Ear : MidiKeyboardState::Listener { int on = -1, offs = 0; void handleNoteOn (MidiKeyboardState*, int, int, float v) override { on = roundToInt (v * 127); } void handleNoteOff (MidiKeyboardState*, int, int, float) override { ++offs; } };
void press (Engine& e, int pitch, int v) { auto m = v ? MidiMessage::noteOn (1, pitch, (uint8) v) : MidiMessage::noteOff (1, pitch); m.setTimeStamp (Time::getMillisecondCounterHiRes() * 0.001); e.handleIncomingMidiMessage (nullptr, m); Thread::sleep (12); run (e, 4); }
float peak (int lo, int hi, bool song) { Engine e; e.prepareToPlay (480, 48000); e.song.notes.clear(); e.song.bpm = 120; e.song.length = 50; e.softest = lo; e.hardest = hi; run (e, 2);
  if (song) { Note n {}; n.pitch = 60; n.start = 0; n.length = 20; e.song.notes.push_back (n); e.playing = true; run (e, 5); } else press (e, 60, 30); return buf.getMagnitude (0, 480); }
int main()
{
    Engine e; e.prepareToPlay (480, 48000); Ear ear; e.keyboard.addListener (&ear); run (e, 2);
    bool same = true; for (int v = 1; v < 128; ++v) same &= e.adjustVelocity (v) == v; ok ("1 to 127 changes nothing", same);
    bool fine = true; for (int lo = 1; lo < 128; ++lo) for (int hi = lo; hi < 128; ++hi) { e.softest = lo; e.hardest = hi; fine &= e.adjustVelocity (1) == lo && e.adjustVelocity (127) == hi; for (int v = 2; v < 128; ++v) fine &= e.adjustVelocity (v) >= e.adjustVelocity (v - 1); }
    ok ("every range: ends exact, harder is never quieter", fine);
    e.softest = 50; e.hardest = 110; bool sent = true; for (int v : { 1, 20, 64, 100, 127 }) { ear.on = -1; press (e, 60, v); sent &= ear.on == e.adjustVelocity (v) && e.lastPlayed == v && e.lastSent == ear.on; press (e, 60, 0); }
    ok ("the piano receives the adjusted velocity", sent); ok ("releases still arrive", ear.offs == 5 && ! e.keyboard.isNoteOn (1, 60));
    ok ("note-on with velocity 0 is still a release", [&] { press (e, 60, 90); auto m = MidiMessage (0x90, 60, 0); m.setTimeStamp (Time::getMillisecondCounterHiRes() * 0.001); e.handleIncomingMidiMessage (nullptr, m); Thread::sleep (12); run (e, 4); return ! e.keyboard.isNoteOn (1, 60); }());
    const float a = peak (1, 127, false), b = peak (80, 127, false); std::printf ("soft press: %.4f before, %.4f with softest at 80\n", a, b); ok ("a soft press gets louder", b > a * 2);
    ok ("the song's own loudness is unchanged", std::abs (peak (1, 127, true) - peak (80, 127, true)) < 1e-6f);
    std::printf ("%d failed\n", bad); return bad;
}
