// Suggests which finger plays each note. An estimate: there is often more than one good answer.
// Same method as fingerHand() in max-device/falling_notes.js. No UI here.
#pragma once
#include <algorithm>
#include <cmath>
#include <vector>

struct Note { int pitch; double start, length; int hand; int finger = 0; };   // times in beats; hand 0 = right; finger 1 = thumb, 0 = none

struct Chord { double start, end; std::vector<size_t> notes; };      // notes one hand plays together

inline bool isBlackKey (int pitch)
{
    const int c = pitch % 12;
    return c == 1 || c == 3 || c == 6 || c == 8 || c == 10;
}

// position of a pitch measured in white keys
inline double whitePosition (int pitch)
{
    static const double within[12] { 0, 0.5, 1, 1.5, 2, 3, 3.5, 4, 4.5, 5, 5.5, 6 };
    return pitch / 12 * 7 + within[pitch % 12];
}

// How awkward it is to have finger f at x and finger g at y, in white keys, seen as a right hand.
inline double fingerPairCost (int f, double x, int g, double y)
{
    struct Reach { double comfortable, most; };
    static const Reach reach[6][6] { {}, { {}, {}, { 2, 5 }, { 3.5, 6 }, { 5, 7 }, { 6.5, 8 } },
                                     { {}, {}, {}, { 1.2, 3 }, { 2.3, 4 }, { 3.8, 6 } },
                                     { {}, {}, {}, {}, { 1.1, 2.5 }, { 2.3, 4 } },
                                     { {}, {}, {}, {}, {}, { 1.1, 3 } }, {} };
    if (f == g) return x == y ? 0 : 2 + std::abs (y - x) * 0.8;
    if (f > g) return fingerPairCost (g, y, f, x);
    const double d = y - x;
    const auto r = reach[f][g];
    double c = (d - r.comfortable) * (d - r.comfortable) * 0.15;
    if (d > r.most) c += (d - r.most) * 3;
    if (d < 0) c += f == 1 && d > -3 ? 1 : 3 - d * 2;        // crossing over; thumb-under is cheap
    return c;
}

// Sets the finger of every note in one hand, choosing the easiest path through all its chords.
// notes must be sorted by start. Returns the chords, for drawing the hand.
inline std::vector<Chord> fingerHand (std::vector<Note>& notes, int hand)
{
    struct Option { std::vector<int> fingers; double cost; int back; };

    std::vector<Chord> chords;
    for (size_t i = 0; i < notes.size(); ++i)
    {
        auto& n = notes[i];
        if (n.hand != hand) continue;
        n.finger = 0;
        if (chords.empty() || n.start - chords.back().start > 0.05) chords.push_back ({ n.start, 0, {} });
        chords.back().notes.push_back (i);
        chords.back().end = std::max (chords.back().end, n.start + n.length);
    }

    const int dir = hand == 0 ? 1 : -1;                     // the left hand is a mirror image
    auto place = [&] (const Chord& c, size_t i) { return dir * whitePosition (notes[c.notes[i]].pitch); };
    std::vector<std::vector<Option>> history;
    for (size_t c = 0; c < chords.size(); ++c)
    {
        auto& chord = chords[c];
        std::stable_sort (chord.notes.begin(), chord.notes.end(),
                          [&] (size_t a, size_t b) { return dir * notes[a].pitch < dir * notes[b].pitch; });
        const int used = (int) std::min<size_t> (5, chord.notes.size());
        std::vector<Option> options;
        // every way to pick that many fingers, in order across the hand
        std::vector<int> set ((size_t) used);
        for (int i = 0; i < used; ++i) set[(size_t) i] = i + 1;
        for (bool more = true; more;)
        {
            double own = 0;
            for (int m = 0; m < used; ++m)
            {
                const int f = set[(size_t) m];
                if ((f == 1 || f == 5) && isBlackKey (notes[chord.notes[(size_t) m]].pitch)) own += 0.6;
                if (f == 4) own += 0.4;
                for (int q = m + 1; q < used; ++q) own += fingerPairCost (f, place (chord, (size_t) m), set[(size_t) q], place (chord, (size_t) q));
            }
            Option o { set, own, -1 };
            if (c > 0)
            {
                double best = 1e9;
                const auto& before = history.back();
                for (size_t b = 0; b < before.size(); ++b)
                {
                    const auto& p = before[b];
                    double travel = 0;
                    for (size_t x = 0; x < p.fingers.size(); ++x)
                        for (size_t y = 0; y < set.size(); ++y)
                            travel += fingerPairCost (p.fingers[x], place (chords[c - 1], x), set[y], place (chord, y));
                    const double total = p.cost + own + travel / (double) (p.fingers.size() * set.size());
                    if (total < best) { best = total; o.back = (int) b; }
                }
                o.cost = best;
            }
            options.push_back (o);

            int i = used - 1;
            while (i >= 0 && set[(size_t) i] == 5 - (used - 1 - i)) --i;
            more = i >= 0;
            if (more) for (++set[(size_t) i++]; i < used; ++i) set[(size_t) i] = set[(size_t) i - 1] + 1;
        }
        history.push_back (std::move (options));
    }
    if (history.empty()) return chords;

    auto& last = history.back();
    int at = (int) (std::min_element (last.begin(), last.end(), [] (auto& a, auto& b) { return a.cost < b.cost; }) - last.begin());
    for (int c = (int) chords.size(); --c >= 0;)
    {
        const auto& o = history[(size_t) c][(size_t) at];
        for (size_t i = 0; i < o.fingers.size(); ++i) notes[chords[(size_t) c].notes[i]].finger = o.fingers[i];
        at = o.back;
    }
    return chords;
}
