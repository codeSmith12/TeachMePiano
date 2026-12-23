// Suggests which finger plays each note. An estimate: there is often more than one good answer.
// Based on fingerHand() in max-device/falling_notes.js, but prefers to keep the hand still. No UI here.
#pragma once
#include <algorithm>
#include <cmath>
#include <vector>

struct Note         // times in beats
{
    int pitch;
    double start, length;       // length: how long the key is held
    int hand;                   // 0 = right, 1 = left
    int finger = 0;             // 1 = thumb, 0 = none
    int channel = 0;            // in the MIDI file
    double ring = 0;            // how long it sounds if the pedal holds it longer than the key, otherwise 0
    int printed = 0;            // the finger given in the score, or 0 if there is none
};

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

// What makes a fingering awkward. The slow costs were chosen by comparing 41 scales, chords and tunes with
// their usual fingerings, the fast ones with 4,672 fingerings printed in 13 classical pieces.
struct FingerCosts
{
    double shift = 2;           // moving the hand by one white key...
    double mostShift = 1.5;     // ...up to this many keys; big leaps cost the same however they are fingered
    double fourth = 0.4;        // using the fourth finger
    double cross = 3;           // passing the thumb under, or a finger over it
    double thumbOnBlack = 2;    // thumb or little finger on a black key
    double closed = 0.1;        // share of the usual cost when fingers are closer than a stretch, but not cramped
    double hop = 2, hopFar = 0.8;       // the same finger on another key, and for each white key it moves
    double over = 3;            // crossing without the thumb

    // for notes that follow each other in less than a third of a second
    static FingerCosts fast()
    {
        FingerCosts c;
        c.shift = 1;
        c.hop = 8;
        c.hopFar = 2.5;
        c.over = 1;
        return c;
    }
};
// How awkward it is to have finger f at x and finger g at y, in white keys, seen as a right hand.
inline double fingerPairCost (int f, double x, int g, double y, const FingerCosts& costs)
{
    struct Reach { double comfortable, most; };
    static const Reach reach[6][6] { {}, { {}, {}, { 2, 5 }, { 3.5, 6 }, { 5, 7 }, { 6.5, 8 } },
                                     { {}, {}, {}, { 1.2, 3 }, { 2.3, 4 }, { 3.8, 6 } },
                                     { {}, {}, {}, {}, { 1.1, 2.5 }, { 2.3, 4 } },
                                     { {}, {}, {}, {}, {}, { 1.1, 3 } }, {} };
    if (f == g) return x == y ? 0 : costs.hop + std::abs (y - x) * costs.hopFar;
    if (f > g) return fingerPairCost (g, y, f, x, costs);
    const double d = y - x;
    const auto r = reach[f][g];
    double c = (d - r.comfortable) * (d - r.comfortable) * 0.15;
    if (d >= g - f && d <= r.comfortable) c *= costs.closed;
    if (d > r.most) c += (d - r.most) * 3;
    if (f == 1 && g < 5 && d < 0 && d > -3) return costs.cross;
    if (d < 0) c += f == 1 && d > -3 ? costs.cross : costs.over - d * 2;        // crossing over; thumb-under is cheap
    return c;
}

// Sets the finger of every note in one hand, choosing the easiest path through all its chords.
// Fingers printed in the score are kept. notes must be sorted by start. secondsPerBeat gives the tempo at a beat.
// Returns the chords, for drawing the hand.
template <typename Tempo>
std::vector<Chord> fingerHand (std::vector<Note>& notes, int hand, Tempo&& secondsPerBeat,
                               const FingerCosts& costs = {}, const FingerCosts& fastCosts = FingerCosts::fast())
{
    struct Option { std::vector<int> fingers; double cost; int back; double thumb; };       // thumb: where the thumb would rest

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
        const bool fast = c > 0 && (chord.start - chords[c - 1].start) * secondsPerBeat (chord.start) < 0.33;
        const auto& moving = fast ? fastCosts : costs;
        std::vector<Option> options;
        // every way to pick that many fingers, in order across the hand
        std::vector<int> set ((size_t) used);
        for (int i = 0; i < used; ++i) set[(size_t) i] = i + 1;
        for (bool more = true; more;)
        {
            double own = 0, thumb = 0;
            for (int m = 0; m < used; ++m)
            {
                const int f = set[(size_t) m];
                if ((f == 1 || f == 5) && isBlackKey (notes[chord.notes[(size_t) m]].pitch)) own += costs.thumbOnBlack;
                if (f == 4) own += costs.fourth;
                const int printed = notes[chord.notes[(size_t) m]].printed;
                if (printed != 0 && printed != f) own += 1000;         // the score knows better
                for (int q = m + 1; q < used; ++q) own += fingerPairCost (f, place (chord, (size_t) m), set[(size_t) q], place (chord, (size_t) q), costs);
                thumb += (place (chord, (size_t) m) - (f - 1)) / used;
            }
            Option o { set, own, -1, thumb };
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
                            travel += fingerPairCost (p.fingers[x], place (chords[c - 1], x), set[y], place (chord, y), moving);
                    const double total = p.cost + own + travel / (double) (p.fingers.size() * set.size())
                                         + moving.shift * std::min (moving.mostShift, std::max (0.0, std::abs (thumb - p.thumb) - 0.5));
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
