#include "Song.h"
#include "BuiltInSongs.h"
#include <cstdio>
using namespace juce; static int bad = 0;
int main() {
 for (auto& b : builtInSongs()) {
  MemoryInputStream in (b.data, (size_t) b.size, false); Song s;
  if (! s.load (in, b.name)) { std::printf ("FAIL cannot load %s\n", b.name); ++bad; continue; }
  int c[2] {}, clash = 0, cross = 0, wide = 0;
  for (auto& n : s.notes) { ++c[n.hand]; for (auto& m : s.notes) if (n.hand == 0 && m.hand == 1 && n.start < m.start + m.length - 0.01 && m.start < n.start + n.length - 0.01) { clash += n.pitch == m.pitch; cross += n.pitch < m.pitch; } }
  for (auto& ch : s.chords[1]) { int lo = 127, hi = 0; for (auto i : ch.notes) { lo = jmin (lo, s.notes[i].pitch); hi = jmax (hi, s.notes[i].pitch); } wide += hi - lo > 8; }
  const bool beginner = String (b.level) == "Beginner";
  const bool ok = c[0] > 0 && c[1] > 0 && ! s.guessedHands && (! beginner || (clash == 0 && cross == 0 && wide == 0));
  bad += ! ok;
  std::printf ("%s %-42s %-8s %3.0f bpm %2.0f bars  right %4d left %4d  same %d crossed %d\n",
               ok ? "PASS" : "FAIL", b.name, b.level, s.bpm, s.lengthInBars(), c[0], c[1], clash, cross);
 }
 std::printf ("%d failed\n", bad); return bad; }
