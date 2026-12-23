// Learning by heart: the notes disappear step by step as you get them right. No UI here.
#pragma once
#include <juce_core/juce_core.h>
#include <set>
#include <vector>

struct Fading
{
    static constexpr int levels = 5;
    static constexpr int cleanRunsNeeded = 2;

    int level = 1;
    int clean = 0;                  // clean runs in a row at this level

    enum Change { same, up, down };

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
};
