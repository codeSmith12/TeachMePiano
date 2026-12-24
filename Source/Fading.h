// Learning by heart: the notes disappear step by step as you get them right. No UI here.
#pragma once
#include <juce_core/juce_core.h>
#include <algorithm>
#include <cmath>
#include <set>
#include <vector>

struct Fading
{
    static constexpr int levels = 5;
    static constexpr int cleanRunsNeeded = 2;

    int level = 1;
    int clean = 0;                  // clean runs in a row at this level

    enum Change { same, up, down };

    bool known() const { return level == levels && clean >= cleanRunsNeeded; }      // by heart

    static bool isClean (int percent, int hints)             { return percent >= 95 && hints == 0; }
    // hidden: how many moments of the song had their notes hidden
    static bool isRough (int percent, int hints, int hidden) { return percent < 80 || (hints > 0 && hints * 2 >= hidden); }

    // After a whole run: two clean ones in a row go up a level, a rough one goes down.
    Change finished (int percent, int hints, int hidden)
    {
        if (isClean (percent, hints))
        {
            if (++clean < cleanRunsNeeded || level == levels) return same;
            clean = 0;
            ++level;
            return up;
        }
        clean = 0;
        if (! isRough (percent, hints, hidden) || level == 1) return same;
        --level;
        return down;
    }

    static juce::String describe (int level)
    {
        switch (level)
        {
            case 1:  return "all notes are shown";
            case 2:  return "about 1 in 4 notes is hidden";
            case 3:  return "about half the notes are hidden";
            case 4:  return "only the first note is shown";
            default: return "nothing is shown";
        }
    }

    // Picks which moments of the song to hide, different ones each time. starts: when notes begin, in order,
    // each once. Everything at one moment is hidden together, or one hand would give away the other.
    static std::set<double> pick (int level, const std::vector<double>& starts, juce::Random& random)
    {
        if (level <= 1 || starts.empty()) return {};
        if (level >= levels) return { starts.begin(), starts.end() };
        std::vector<double> rest (starts.begin() + 1, starts.end());        // the first note is always there to start from
        if (level == 2 || level == 3)
        {
            for (size_t i = rest.size(); i > 1; --i) std::swap (rest[i - 1], rest[(size_t) random.nextInt ((int) i)]);
            rest.resize ((size_t) juce::roundToInt ((double) starts.size() * (level == 2 ? 0.25 : 0.5)));
        }
        return { rest.begin(), rest.end() };
    }

    // The same for one section of a song. From level 3 on whole bars disappear, as music is remembered in phrases.
    static juce::String describeSong (int level)
    {
        return level == 3 ? "about half the bars are hidden" : level == 4 ? "only the start of bars is shown" : describe (level);
    }

    static std::set<double> pickSong (int level, const std::vector<double>& starts, double beatsPerBar, juce::Random& random)
    {
        if (level <= 2 || level >= levels || starts.empty()) return pick (level, starts, random);
        const auto barOf = [&] (double start, double size) { return (int) std::floor (start / size + 0.01); };
        std::set<double> out;
        if (level == 4)
        {
            // Where bars have only a note or two, the start of every second, fourth... bar, or it would hide less than level 3.
            const int first = barOf (starts.front(), beatsPerBar);
            for (int every = 1; every <= 1024 && out.size() * 3 < (starts.size() - 1) * 2; every *= 2)
            {
                out.clear();
                for (size_t i = 1; i < starts.size(); ++i)
                    if (const int bar = barOf (starts[i], beatsPerBar); bar == barOf (starts[i - 1], beatsPerBar) || (bar - first) % every != 0) out.insert (starts[i]);
            }
            return out;
        }
        // half of the bars; of a single bar, half of it
        const double size = barOf (starts.front(), beatsPerBar) == barOf (starts.back(), beatsPerBar) ? beatsPerBar / 2 : beatsPerBar;
        std::vector<int> bars;
        for (double s : starts) if (bars.empty() || barOf (s, size) != bars.back()) bars.push_back (barOf (s, size));
        for (size_t i = bars.size(); i > 1; --i) std::swap (bars[i - 1], bars[(size_t) random.nextInt ((int) i)]);
        bars.resize ((bars.size() + 1) / 2);
        for (size_t i = 1; i < starts.size(); ++i)          // the first note is always there to start from
            if (std::find (bars.begin(), bars.end(), barOf (starts[i], size)) != bars.end()) out.insert (starts[i]);
        return out;
    }
};
