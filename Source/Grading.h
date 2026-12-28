// Marks what you played in the memory and timed tests against what is written. No UI here.
#pragma once
#include <functional>
#include "Song.h"
#include <map>
#include <set>

// One hand's share of a result.
struct HandScore
{
    int total = 0, correct = 0, wrong = 0;

    double accuracy() const { return total + wrong > 0 ? (double) correct / (total + wrong) : 0; }
    int percent() const     { return correct == total && wrong == 0 ? 100 : juce::jmin (99, juce::roundToInt (100 * accuracy())); }
};

// Which hand most likely pressed a wrong key: that of the nearest note written around then,
// where a semitone counts as much as a quarter of a beat.
inline int handOfWrongKey (const std::vector<Note>& want, int pitch, double beat)
{
    int hand = pitch < 60 ? 1 : 0;
    double nearest = 1e9;
    for (auto& n : want)
    {
        const double away = std::abs (n.pitch - pitch) + 4 * std::abs (n.start - beat);
        if (away < nearest) { nearest = away; hand = n.hand; }
    }
    return hand;
}

struct MemoryResult
{
    HandScore hand[2];                                                  // right, left
    int total = 0, attempted = 0, correct = 0, missed = 0, extra = 0;   // attempted: notes up to where you stopped
    int reachedBar = 0, lastBar = 0;
    std::set<int> barsToPractice;
    std::vector<int> noteFor;                                           // for each key, the written note it matched, or -1

    int percent() const { return correct + extra > 0 ? juce::roundToInt (100.0 * correct / (attempted + extra)) : 0; }
};

// Matches your keys to the written notes in order. Timing is not marked, and the notes of a chord
// can come in any order. Notes after the last one you got right do not count as missed.
// want must be sorted by start. Same method as grade() in max-device/falling_notes.js.
inline MemoryResult gradeMemory (const std::vector<Note>& want, const std::vector<int>& got, double beatsPerBar)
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
    r.noteFor = noteFor;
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
            auto& h = r.hand[note (i).hand];
            ++h.total;
            if (keyFor[(size_t) i] >= 0) ++h.correct;
            if (keyFor[(size_t) i] < 0) { ++r.missed; r.barsToPractice.insert (barOf (note (i).start)); }
        }
    }
    // extra keys count against the bar you were in when you pressed them
    int bar = n > 0 ? barOf (note (0).start) : 1;
    double at = n > 0 ? note (0).start : 0;
    for (int j = 0; j < m; ++j)
    {
        if (noteFor[(size_t) j] >= 0)
        {
            at = note (noteFor[(size_t) j]).start;
            bar = barOf (at);
        }
        else { ++r.extra; ++r.hand[handOfWrongKey (want, got[(size_t) j], at)].wrong; r.barsToPractice.insert (bar); }
    }
    return r;
}

struct TimedKey { int pitch; double beat; };

// One section's share of a test. finished: you got to its end, so the score counts.
struct PartScore { HandScore score; bool finished = false; };

// partOf gives the section of a beat, or -1 for none.
inline std::map<int, PartScore> memoryParts (const std::vector<Note>& want, const MemoryResult& r, double beatsPerBar, const std::function<int (double)>& partOf)
{
    std::map<int, PartScore> out;
    std::vector<bool> got (want.size(), false);
    double last = -1e9;
    for (int i : r.noteFor) if (i >= 0) { got[(size_t) i] = true; last = std::max (last, want[(size_t) i].start); }
    if (r.correct == 0) return out;
    std::map<int, double> ends;                                         // the last note of each
    for (auto& n : want) ends[partOf (n.start)] = n.start;
    for (auto& [part, end] : ends)
        if (part >= 0) out[part].finished = (int) std::floor (end / beatsPerBar + 0.001) + 1 <= r.reachedBar;
    for (size_t i = 0; i < want.size(); ++i)
        if (const auto p = out.find (partOf (want[i].start)); p != out.end() && (p->second.finished || want[i].start <= last + 0.05))
        {
            ++p->second.score.total;
            p->second.score.correct += got[i];
        }
    double at = want.front().start;
    for (int i : r.noteFor)
        if (i >= 0) at = want[(size_t) i].start;
        else if (const auto p = out.find (partOf (at)); p != out.end()) ++p->second.score.wrong;
    for (auto p = out.begin(); p != out.end();) p = p->second.score.total == 0 ? out.erase (p) : std::next (p);
    return out;
}

// The written note a key was most likely meant for: the nearest of its pitch, at most gap beats away. -1 if there is none.
inline int nearestWritten (const std::vector<Note>& want, const TimedKey& key, double gap)
{
    int best = -1;
    for (size_t i = 0; i < want.size(); ++i)
    {
        const double d = std::abs (want[i].start - key.beat);
        if (want[i].pitch == key.pitch && d <= gap) { best = (int) i; gap = d; }
    }
    return best;
}

struct TimedResult
{
    HandScore hand[2];                                      // right, left
    int total = 0, correct = 0, missed = 0, wrong = 0;      // total: notes up to where you stopped
    int onTime = 0, early = 0, late = 0;
    int typicalMs = 0;                                      // the middle value; below 0 is early
    int streak = 0;                                         // most notes in a row without a missed or wrong one
    std::set<int> barsToPractice;

    int notesPercent() const  { return total + wrong > 0 ? juce::roundToInt (100.0 * correct / (total + wrong)) : 0; }
    int timingPercent() const { return correct > 0 ? juce::roundToInt (100.0 * onTime / correct) : 0; }
};

// msPerBeat gives the length of a beat at that point of the song.
// Matches each key to the nearest written note of that pitch within 0.4 s. Within 0.12 s is on time.
// Same method as gradeTimed() in max-device/falling_notes.js, except that notes you hit just before
// stopping always count in the total.
inline TimedResult gradeTimed (const std::vector<Note>& want, const std::vector<TimedKey>& got,
                               const std::function<double (double)>& msPerBeat, double stoppedAt, double beatsPerBar)
{
    auto barOf = [&] (double beat) { return (int) std::floor (std::max (0.0, beat) / beatsPerBar + 0.001) + 1; };
    TimedResult r;
    std::vector<bool> used (want.size(), false);
    std::vector<double> offsets;
    std::vector<std::pair<double, bool>> events;            // when, and whether it was right
    for (auto& k : got)
    {
        int best = -1;
        double gap = 400 / msPerBeat (k.beat);
        for (size_t i = 0; i < want.size(); ++i)
        {
            const double d = std::abs (want[i].start - k.beat);
            if (! used[i] && want[i].pitch == k.pitch && d <= gap) { best = (int) i; gap = d; }
        }
        if (best < 0) { ++r.wrong; ++r.hand[handOfWrongKey (want, k.pitch, k.beat)].wrong; r.barsToPractice.insert (barOf (k.beat)); events.push_back ({ k.beat, false }); continue; }
        used[(size_t) best] = true;
        ++r.correct;
        const double off = (k.beat - want[(size_t) best].start) * msPerBeat (k.beat);
        offsets.push_back (off);
        if (std::abs (off) <= 120) ++r.onTime;
        else
        {
            ++(off < 0 ? r.early : r.late);
            r.barsToPractice.insert (barOf (want[(size_t) best].start));
        }
    }
    for (size_t i = 0; i < want.size(); ++i)
    {
        if (want[i].start > stoppedAt && ! used[i]) continue;
        ++r.total;
        ++r.hand[want[i].hand].total;
        if (used[i]) ++r.hand[want[i].hand].correct;
        events.push_back ({ want[i].start, used[i] });
        if (! used[i]) { ++r.missed; r.barsToPractice.insert (barOf (want[i].start)); }
    }
    std::sort (events.begin(), events.end());
    int row = 0;
    for (auto& e : events) r.streak = std::max (r.streak, row = e.second ? row + 1 : 0);
    std::sort (offsets.begin(), offsets.end());
    if (! offsets.empty()) r.typicalMs = (int) std::floor (offsets[offsets.size() / 2] + 0.5);
    return r;
}
