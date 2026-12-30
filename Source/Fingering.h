// Suggests which finger plays each note. An estimate: there is often more than one good answer.
// Hand-written costs, plus weights learned from fingers printed in public domain scores (see fingering/). No UI here.
#pragma once
#include <algorithm>
#include <cmath>
#include <vector>
#include "FingerWeights.h"

struct Note         // times in beats
{
    int pitch;
    double start, length;       // length: how long the key is held
    int hand;                   // 0 = right, 1 = left
    int finger = 0;             // 1 = thumb, 0 = none
    int channel = 0;            // in the MIDI file
    double ring = 0;            // how long it sounds if the pedal holds it longer than the key, otherwise 0
    int printed = 0;            // the finger given in the score, or 0 if there is none
    float velocity = 0.7f;      // 0..1 loudness from the MIDI file
    bool skip = false;          // left out by you: silent, and never asked for
    int source = 0;             // see NoteEdits::apply: its place in the file, or below 0 for one that you put in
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
// How far apart two fingers can be, in white keys: first finger < second finger.
struct FingerReach { double comfortable, most; };
inline constexpr FingerReach fingerReach[6][6] { {}, { {}, {}, { 2, 5 }, { 3.5, 6 }, { 5, 7 }, { 6.5, 8 } },
                                                 { {}, {}, {}, { 1.2, 3 }, { 2.3, 4 }, { 3.8, 6 } },
                                                 { {}, {}, {}, {}, { 1.1, 2.5 }, { 2.3, 4 } },
                                                 { {}, {}, {}, {}, {}, { 1.1, 3 } }, {} };

// How awkward it is to have finger f at x and finger g at y, in white keys, seen as a right hand.
inline double fingerPairCost (int f, double x, int g, double y, const FingerCosts& costs)
{
    if (f == g) return x == y ? 0 : costs.hop + std::abs (y - x) * costs.hopFar;
    if (f > g) return fingerPairCost (g, y, f, x, costs);
    const double d = y - x;
    const auto r = fingerReach[f][g];
    double c = (d - r.comfortable) * (d - r.comfortable) * 0.15;
    if (d >= g - f && d <= r.comfortable) c *= costs.closed;
    if (d > r.most) c += (d - r.most) * 3;
    if (f == 1 && g < 5 && d < 0 && d > -3) return costs.cross;
    if (d < 0) c += f == 1 && d > -3 ? costs.cross : costs.over - d * 2;        // crossing over; thumb-under is cheap
    return c;
}

// What the learned weights are looked up by. Distances are in semitones or white keys, seen as a right hand.
namespace FingerContext
{
    inline int within (int distance, int most) { return std::max (-most, std::min (most, distance)) + most; }
    inline int direction (int distance) { return distance < 0 ? 0 : distance == 0 ? 1 : 2; }
    inline int speed (double seconds) { return seconds < 0.17 ? 0 : seconds < 0.33 ? 1 : seconds < 0.8 ? 2 : 3; }
    inline int coarse (int distance)
    {
        const int d = std::abs (distance);
        const int size = d == 0 ? 0 : d <= 2 ? 1 : d <= 4 ? 2 : d <= 7 ? 3 : d <= 12 ? 4 : 5;
        return 5 + (distance < 0 ? -size : size);
    }
}

// Sets the finger of every note in one hand, choosing the best path through all its chords.
// Fingers printed in the score are kept. notes must be sorted by start. secondsPerBeat gives the tempo at a beat.
// Returns the chords, for drawing the hand.
template <typename Tempo>
std::vector<Chord> fingerHand (std::vector<Note>& notes, int hand, Tempo&& secondsPerBeat)
{
    namespace W = FingerWeights;
    using namespace FingerContext;
    using Fingers = std::vector<int>;

    std::vector<Chord> chords;
    for (size_t i = 0; i < notes.size(); ++i)
    {
        auto& n = notes[i];
        if (n.hand != hand || n.skip) continue;
        n.finger = 0;
        if (chords.empty() || n.start - chords.back().start > 0.05) chords.push_back ({ n.start, 0, {} });
        chords.back().notes.push_back (i);
        chords.back().end = std::max (chords.back().end, n.start + n.length);
    }
    if (chords.empty()) return chords;

    const int dir = hand == 0 ? 1 : -1;                     // the left hand is a mirror image
    for (auto& c : chords)
        std::stable_sort (c.notes.begin(), c.notes.end(), [&] (size_t a, size_t b) { return dir * notes[a].pitch < dir * notes[b].pitch; });

    auto used = [&] (size_t c) { return (int) std::min<size_t> (5, chords[c].notes.size()); };
    auto note = [&] (size_t c, int i) -> const Note& { return notes[chords[c].notes[(size_t) i]]; };
    auto place = [&] (size_t c, int i) { return dir * whitePosition (note (c, i).pitch); };
    auto black = [&] (size_t c, int i) { return isBlackKey (note (c, i).pitch) ? 1 : 0; };
    auto seconds = [&] (size_t from, size_t to) { return (chords[to].start - chords[from].start) * secondsPerBeat (chords[to].start); };

    // every way to pick 1 to 5 fingers, in order across the hand
    std::vector<Fingers> ways[6];
    for (int bits = 1; bits < 32; ++bits)
    {
        Fingers f;
        for (int i = 0; i < 5; ++i) if (bits >> i & 1) f.push_back (i + 1);
        ways[f.size()].push_back (f);
    }
    auto options = [&] (size_t c) -> const std::vector<Fingers>& { return ways[used (c)]; };
    auto pairOf = [] (int f, int g) { return (f - 1) * 5 + g - 1; };

    // how well fingers suit one chord by itself
    auto ownScores = [&] (size_t c)
    {
        const int count = used (c), quick = speed (c == 0 ? 9 : seconds (c - 1, c));
        // where each note lies among its neighbours: white keys above the lowest and below the highest
        int nearby[5], around[5];
        for (int reach : { 4, 8 })
        {
            double low = 1e9, high = -1e9;
            for (size_t x = c - std::min (c, (size_t) reach); x < std::min (chords.size(), c + (size_t) reach + 1); ++x)
            {
                low = std::min (low, place (x, 0));
                high = std::max (high, place (x, used (x) - 1));
            }
            for (int i = 0; i < count; ++i)
                (reach == 4 ? nearby : around)[i] = std::min (7, (int) std::floor (place (c, i) - low + 0.5)) * 8
                                              + std::min (7, (int) std::floor (high - place (c, i) + 0.5));
        }
        const FingerCosts costs;
        std::vector<double> scores;
        for (auto& fingers : options (c))
        {
            double cost = 0, learned = 0, tooFar = 0;
            for (int i = 0; i < count; ++i)
            {
                const int f = fingers[(size_t) i], printed = note (c, i).printed;
                if ((f == 1 || f == 5) && black (c, i)) cost += costs.thumbOnBlack;
                if (f == 4) cost += costs.fourth;
                learned += W::key[black (c, i)][f - 1] + W::speed[quick][f - 1] + W::place[(count - 1) * 5 + i][f - 1]
                         + W::nearby[nearby[i]][f - 1] + W::around[around[i]][f - 1];
                if (printed != 0 && printed != f) learned -= 100000;            // the score knows better
                for (int j = i + 1; j < count; ++j)
                {
                    const int g = fingers[(size_t) j];
                    cost += fingerPairCost (f, place (c, i), g, place (c, j), costs);
                    // no preference outweighs what a hand can stretch to
                    tooFar += std::max (0.0, place (c, j) - place (c, i) - fingerReach[f][g].most);
                    learned += W::chord[std::min (17, std::abs (note (c, j).pitch - note (c, i).pitch))][pairOf (f, g)]
                             + W::chordKeys[black (c, i) * 2 + black (c, j)][pairOf (f, g)];
                }
            }
            scores.push_back (learned / 100 - W::rules * cost - 5 * tooFar);
        }
        return scores;
    };

    // how well fingers follow those of the chord before (back = 1) or the one before that (back = 2)
    auto followScores = [&] (size_t c, size_t back)
    {
        const size_t p = c - back;
        const int before = used (p), after = used (c);
        const double gap = seconds (p, c), share = 1.0 / std::max (before, after);
        double table[5][5][25];                 // for each pair of notes, the score of each pair of fingers
        const auto costs = gap < 0.33 ? FingerCosts::fast() : FingerCosts();
        for (int i = 0; i < before; ++i)
            for (int j = 0; j < after; ++j)
            {
                const auto &a = note (p, i), &b = note (c, j);
                const int d = dir * (b.pitch - a.pitch);
                const bool held = a.start + a.length > chords[c].start + 0.1;
                for (int k = 0; k < 25; ++k)
                {
                    double s = back == 1 ? W::move[within (d, 14)][k] + W::moveSpeed[speed (gap) * 11 + coarse (d)][k]
                                             + W::moveKeys[direction (d) * 4 + black (p, i) * 2 + black (c, j)][k]
                                         : W::skip[within (d, 14)][k] + W::skipSpeed[(gap < 0.66 ? 11 : 0) + coarse (d)][k];
                    s *= share;
                    if (held) s += W::held[within (d, 17)][k] + W::heldKey[d == 0 ? 1 : 0][k];
                    s /= 100;
                    if (back == 1) s -= W::rules * fingerPairCost (k / 5 + 1, place (p, i), k % 5 + 1, place (c, j), costs) / (before * after);
                    table[i][j][k] = s;
                }
            }
        auto thumb = [&] (size_t chord, const Fingers& fingers)         // where the thumb would rest
        {
            double at = 0;
            for (size_t i = 0; i < fingers.size(); ++i) at += (place (chord, (int) i) - (fingers[i] - 1)) / (double) fingers.size();
            return at;
        };
        std::vector<double> scores;
        for (auto& from : options (p))
            for (auto& to : options (c))
            {
                double s = 0;
                for (int i = 0; i < before; ++i)
                    for (int j = 0; j < after; ++j) s += table[i][j][pairOf (from[(size_t) i], to[(size_t) j])];
                if (back == 1)
                    s -= W::rules * costs.shift * std::min (costs.mostShift, std::max (0.0, std::abs (thumb (c, to) - thumb (p, from)) - 0.5));
                scores.push_back (s);
            }
        return scores;
    };

    // best[a * B + b]: the best score so far that ends with option a, then option b
    std::vector<int> chosen (chords.size());
    std::vector<double> best = ownScores (0);
    std::vector<std::vector<int>> came (chords.size());
    size_t A = 1, B = options (0).size();
    for (size_t c = 1; c < chords.size(); ++c)
    {
        const size_t C = options (c).size();
        const auto own = ownScores (c), follow = followScores (c, 1);
        const auto skip = c > 1 ? followScores (c, 2) : std::vector<double> (C, 0.0);
        const short (*shape)[125] = nullptr;            // which way the last three notes went
        if (c > 1)
        {
            const int x = note (c - 2, used (c - 2) - 1).pitch, y = note (c - 1, used (c - 1) - 1).pitch, z = note (c, used (c) - 1).pitch;
            shape = &W::shape[direction (dir * (y - x)) * 6 + direction (dir * (z - y)) * 2 + (isBlackKey (y) ? 1 : 0)];
        }
        std::vector<double> now (B * C, -1e18);
        came[c].assign (B * C, 0);
        for (size_t a = 0; a < A; ++a)
            for (size_t b = 0; b < B; ++b)
                for (size_t k = 0; k < C; ++k)
                {
                    double s = best[a * B + b] + own[k] + follow[b * C + k] + skip[a * C + k];
                    if (shape != nullptr)
                        s += (*shape)[(options (c - 2)[a].back() - 1) * 25 + pairOf (options (c - 1)[b].back(), options (c)[k].back())] / 100.0;
                    if (s > now[b * C + k]) { now[b * C + k] = s; came[c][b * C + k] = (int) a; }
                }
        best = std::move (now);
        A = B;
        B = C;
    }

    size_t at = (size_t) (std::max_element (best.begin(), best.end()) - best.begin());
    for (size_t c = chords.size(); c-- > 0;)
    {
        const size_t option = at % options (c).size();
        const auto& fingers = options (c)[option];
        for (size_t i = 0; i < fingers.size(); ++i) notes[chords[c].notes[i]].finger = fingers[i];
        if (c > 0) at = (size_t) came[c][at] * options (c - 1).size() + at / options (c).size();
    }
    return chords;
}
