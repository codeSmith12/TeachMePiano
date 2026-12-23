#include "HandOverlay.h"
#include <cstdio>
#include <set>
using namespace juce; static int bad = 0; static void ok (const char* w, bool b) { bad += ! b; std::printf ("%s  %s\n", b ? "PASS" : "FAIL", w); }
int main() {
 auto bpm = [] (double) { return 120.0; };
 auto seq = [&] (std::vector<int> p, int hand) { std::vector<Note> n; double b = 0; for (int q : p) n.push_back ({ q, b++, 1, hand }); fingerHand (n, hand, bpm); String s; for (auto& x : n) s << x.finger; return s; };
 std::printf ("five notes C-G right %s left %s   C scale right %s\n", seq ({ 60, 62, 64, 65, 67 }, 0).toRawUTF8(), seq ({ 48, 50, 52, 53, 55 }, 1).toRawUTF8(), seq ({ 60, 62, 64, 65, 67, 69, 71, 72 }, 0).toRawUTF8());
 ok ("C to G is 12345, mirrored on the left", seq ({ 60, 62, 64, 65, 67 }, 0) == "12345" && seq ({ 48, 50, 52, 53, 55 }, 1) == "54321");
 ok ("Ode to Joy opening is 33455432", seq ({ 64, 64, 65, 67, 67, 65, 64, 62 }, 0) == "33455432"); ok ("F major keeps the thumb off B flat", seq ({ 65, 67, 69, 70, 72, 74, 76, 77 }, 0) == "12341234");
 { std::vector<Note> n; for (int p : { 60, 62, 64, 65, 67, 69 }) n.push_back ({ p, 0, 1, 0 }); fingerHand (n, 0, bpm); ok ("six-note chord: five fingers, one left blank", n[5].finger == 0 && n[4].finger == 5); }
 { std::vector<Note> n; for (int i = 0; i < 8000; ++i) n.push_back ({ 50 + (i * 7) % 30, (i / 2) * 0.25, 0.2, 0 }); auto t = Time::getMillisecondCounterHiRes(); fingerHand (n, 0, bpm); std::printf ("8000 notes in %d ms\n", (int) (Time::getMillisecondCounterHiRes() - t)); }
 { Song s; s.notes = { { 60, 0, 1, 0 }, { 64, 2, 1, 0 } }; s.updateFingering(); auto at = [&] (double b) { double tr = 0; HandOverlay::View v {}; v.now = b; v.beatsPerSecond = 2; v.playing = true; int idx = HandOverlay::chordFor (s.chords[0], v, tr); return idx >= 0 ? s.chords[0][(size_t) idx].start : -1.0; }; double tr = 0; HandOverlay::View v {}; ok ("hand moves to the next chord once a note ends", at (0.5) == 0 && at (1.5) == 2 && at (9) == 2 && HandOverlay::chordFor (s.chords[1], v, tr) == -1); }
 std::printf ("%d failed\n", bad); return bad; }
