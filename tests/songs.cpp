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
  // sections with names, long enough to practice, each starting close to a note
  bool named = s.sections.size() >= 2 && s.sections[0].start < 0.01; std::set<String> names;
  for (int i = 0; i < (int) s.sections.size(); ++i) { const auto& x = s.sections[(size_t) i]; named = named && ! x.automatic && x.name.length() <= 24 && names.insert (x.name).second && s.sectionEnd (i) - x.start >= s.beatsPerBar * 2.9
      && std::any_of (s.notes.begin(), s.notes.end(), [&] (auto& n) { return n.start > x.start - 0.01 && n.start < x.start + s.beatsPerBar; }); }
  if (! named) { std::printf ("FAIL sections of %s\n", b.name); ++bad; }
  // no hand stuck much softer than the other: at most 20 on average (the beginner songs have a soft left hand on purpose)
  if (! beginner) { double v[2] {}; for (auto& n : s.notes) v[n.hand] += n.velocity * 127 / c[n.hand]; if (std::abs (v[0] - v[1]) > 20) { std::printf ("FAIL loudness of %s: %.0f and %.0f\n", b.name, v[1], v[0]); ++bad; } }
  std::printf ("%s %-42s %-8s %3.0f bpm %2.0f bars  right %4d left %4d  same %d crossed %d\n",
               ok ? "PASS" : "FAIL", b.name, b.level, s.bpm, s.lengthInBars(), c[0], c[1], clash, cross);
 }
 std::printf ("%d failed\n", bad); return bad; }
