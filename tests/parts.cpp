// The parts that the app finds in a song by itself (SongParts.h), compared with the sections made by hand for the
// built-in songs, and with a cut every 8 bars.   test_parts file.mid ...  also shows what it finds in other files.
#include <juce_audio_basics/juce_audio_basics.h>
#include "SongParts.h"
#include "BuiltInSongs.h"
#include <cstdio>
using namespace juce;

struct Score { int hit = 0, found = 0, want = 0; double f() const { return found + want ? 200.0 * hit / (found + want) : 100; } };
static std::vector<double> starts (const std::vector<Section>& s) { std::vector<double> v; for (auto& x : s) v.push_back (x.start); return v; }
static std::vector<Section> eight (const Song& of) { Song s; s.beatsPerBar = of.beatsPerBar; s.length = of.length; s.prepareSections(); return s.sections; }
static std::vector<Section> shown (const Song& s) { auto p = SongParts::suggest (s); return p.empty() ? eight (s) : p; }        // as the app does

// Right: in the same bar. The start of the song counts for nothing, as it is always right.
static Score compare (const std::vector<double>& a, const std::vector<double>& want, double near)
{
    Score s; s.want = (int) want.size() - 1; s.found = (int) a.size() - 1; std::vector<char> used (a.size(), 0);
    for (size_t i = 1; i < want.size(); ++i) for (size_t j = 1; j < a.size(); ++j) if (! used[j] && std::abs (a[j] - want[i]) <= near) { used[j] = 1; ++s.hit; break; }
    return s;
}

int main (int argc, char** argv)
{
    int bad = 0; auto ok = [&] (const char* n, bool b) { bad += ! b; std::printf ("%s  %s\n", b ? "PASS" : "FAIL", n); };
    auto print = [] (const std::vector<Section>& v, double bpb) { for (auto& x : v) std::printf ("%s %d | ", x.name.toRawUTF8(), (int) std::floor (x.start / bpb + 0.001) + 1); std::printf ("\n"); };

    Random r (7); double cut = 0, mine = 0, bumpy = 0; int better = 0, worse = 0, n = 0, hit = 0, found = 0, want = 0; bool tidy = true, same = true; double slowest = 0;
    for (auto& b : builtInSongs())
    {
        MemoryInputStream in (b.data, (size_t) b.size, false); Song s; s.load (in, b.name); const auto hand = starts (s.sections); const double near = 0.55 * s.beatsPerBar;
        const double t = Time::getMillisecondCounterHiRes(); const auto p = SongParts::suggest (s); slowest = jmax (slowest, Time::getMillisecondCounterHiRes() - t);
        const auto e = compare (starts (eight (s)), hand, near), f = compare (starts (shown (s)), hand, near);
        cut += e.f(); mine += f.f(); better += f.f() > e.f() + 1; worse += f.f() < e.f() - 1; ++n; hit += f.hit; found += f.found; want += f.want;
        std::printf ("%-46s 8 bars %3.0f  found %3.0f%s\n   ", b.name, e.f(), f.f(), p.empty() ? "  (keeps 8 bars)" : ""); print (shown (s), s.beatsPerBar);
        std::set<String> names; for (size_t i = 0; i < p.size(); ++i) tidy = tidy && ! p[i].automatic && names.insert (p[i].name).second && (i == 0 ? p[i].start == 0 : p[i].start >= p[i - 1].start + 2 * s.beatsPerBar - 0.01) && std::abs (std::remainder (p[i].start, s.beatsPerBar)) < 0.01 && p[i].start < s.length;
        same = same && starts (SongParts::suggest (s)) == starts (p);
        Song u = s; for (auto& x : u.notes) x.start = jmax (0.0, x.start + (r.nextDouble() * 2 - 1) * 0.05); std::stable_sort (u.notes.begin(), u.notes.end(), [] (auto& x, auto& y) { return x.start < y.start; }); bumpy += compare (starts (shown (u)), hand, near).f();
    }
    cut /= n; mine /= n; bumpy /= n;
    std::printf ("every 8 bars %.1f, found %.1f, with uneven timing %.1f; %d%% of the sections by hand found, %d%% of those found right; better in %d, worse in %d; slowest %.0f ms\n", cut, mine, bumpy, 100 * hit / want, 100 * hit / found, better, worse, slowest);
    ok ("much better than a cut every 8 bars", mine > cut + 25 && better > 4 * worse); ok ("also when played unevenly", bumpy > cut + 25);
    ok ("bar lines, in order, each name once", tidy); ok ("the same every time", same);

    { Song s; ok ("an empty song", SongParts::suggest (s).empty()); s.notes.push_back ({ 60, 0, 4, 1 }); s.length = 4; ok ("one note", SongParts::suggest (s).empty()); }
    { Song s; for (int i = 0; i < 40 * 8; ++i) s.notes.push_back ({ 48 + (i % 8) * 2, i * 0.5, 0.5, i % 2 }); s.length = 160; ok ("the same bar all the way through: 8 bars", SongParts::suggest (s).empty()); }
    { Song s; s.beatsPerBar = 0.25; s.length = 5000; for (int i = 0; i < 100; ++i) s.notes.push_back ({ 60, i * 50.0, 1, 1 }); ok ("odd bars", SongParts::suggest (s).empty()); }
    { Song s; Random q (3); for (int i = 0; i < 1190 * 40; ++i) s.notes.push_back ({ 36 + q.nextInt (60), i * 0.1, 0.1, i % 2 }); s.length = 1190 * 4; const double t = Time::getMillisecondCounterHiRes(); SongParts::suggest (s); const double ms = Time::getMillisecondCounterHiRes() - t; std::printf ("1190 bars, %d notes: %.0f ms\n", (int) s.notes.size(), ms); ok ("a huge song does not hang the app", ms < 3000); }

    for (int i = 1; i < argc; ++i) { const File file (File::getCurrentWorkingDirectory().getChildFile (String (CharPointer_UTF8 (argv[i])))); FileInputStream in (file); Song s; if (! in.openedOk() || ! s.load (in, file.getFileNameWithoutExtension())) { std::printf ("could not open %s\n", argv[i]); continue; } std::printf ("%s\n   file:  ", s.name.toRawUTF8()); print (s.sections, s.beatsPerBar); std::printf ("   found: "); print (shown (s), s.beatsPerBar); }
    std::printf ("%d failed\n", bad); return bad;
}
