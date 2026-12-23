// Marks what you played from memory against what is written. No UI here.
#pragma once
#include "Song.h"
#include <set>

struct MemoryResult
{
    int total = 0, attempted = 0, correct = 0, missed = 0, extra = 0;   // attempted: notes up to where you stopped
    int reachedBar = 0, lastBar = 0;
    std::set<int> barsToPractice;

    int percent() const { return correct + extra > 0 ? juce::roundToInt (100.0 * correct / (attempted + extra)) : 0; }
};

// Matches your keys to the written notes in order. Timing is not marked, and the notes of a chord
// can come in any order. Notes after the last one you got right do not count as missed.
// want must be sorted by start. Same method as grade() in max-device/falling_notes.js.
inline MemoryResult gradeMemory (const std::vector<Note>& want, const std::vector<int>& got, int beatsPerBar)
{
    const int n = (int) want.size(), m = (int) got.size();
    auto barOf = [&] (double beat) { return (int) std::floor (beat / beatsPerBar + 0.001) + 1; };
    auto note = [&] (int i) -> const Note& { return want[(size_t) i]; };

    // best[i][j]: the most notes that can match from note i and key j onwards
    std::vector<int> table ((size_t) (n + 1) * (size_t) (m + 1), 0);
    auto best = [&] (int i, int j) -> int& { return table[(size_t) i * (size_t) (m + 1) + (size_t) j]; };
    for (int i = n; --i >= 0;)
        for (int j = m; --j >= 0;)
            best (i, j) = note (i).pitch == got[(size_t) j] ? best (i + 1, j + 1) + 1 : std::max (best (i + 1, j), best (i, j + 1));

    std::vector<int> keyFor ((size_t) n, -1), noteFor ((size_t) m, -1);
    auto match = [&] (int i, int j) { keyFor[(size_t) i] = j; noteFor[(size_t) j] = i; };
    for (int i = 0, j = 0; i < n && j < m;)
    {
        if (note (i).pitch == got[(size_t) j] && best (i, j) == best (i + 1, j + 1) + 1) match (i++, j++);
        else if (best (i + 1, j) >= best (i, j + 1)) ++i;
        else ++j;
    }

    // notes struck together can arrive in any order, so look nearby for the rest
    for (int i = 0; i < n; ++i)
    {
        if (keyFor[(size_t) i] >= 0) continue;
        int from = 0, to = m - 1;
        for (int k = i; --k >= 0;)
            if (keyFor[(size_t) k] >= 0 && note (k).start < note (i).start - 0.05) { from = keyFor[(size_t) k] + 1; break; }
        for (int k = i + 1; k < n; ++k)
            if (keyFor[(size_t) k] >= 0 && note (k).start > note (i).start + 0.05) { to = keyFor[(size_t) k] - 1; break; }
        for (int j = from; j <= to; ++j)
            if (noteFor[(size_t) j] < 0 && got[(size_t) j] == note (i).pitch) { match (i, j); break; }
    }

    MemoryResult r;
    r.total = n;
    r.lastBar = n > 0 ? barOf (note (n - 1).start) : 0;
    int last = -1;
    for (int i = 0; i < n; ++i) if (keyFor[(size_t) i] >= 0) { last = i; ++r.correct; }
    if (last >= 0)
    {
        r.reachedBar = barOf (note (last).start);
        for (int i = 0; i < n; ++i)
        {
            if (note (i).start > note (last).start + 0.05) continue;
            ++r.attempted;
            if (keyFor[(size_t) i] < 0) { ++r.missed; r.barsToPractice.insert (barOf (note (i).start)); }
        }
    }
    // extra keys count against the bar you were in when you pressed them
    int bar = n > 0 ? barOf (note (0).start) : 1;
    for (int j = 0; j < m; ++j)
    {
        if (noteFor[(size_t) j] >= 0) bar = barOf (note (noteFor[(size_t) j]).start);
        else { ++r.extra; r.barsToPractice.insert (bar); }
    }
    return r;
}
