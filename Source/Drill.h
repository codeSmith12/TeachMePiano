// Trouble-spot drilling: picks which bars to loop and how speed changes across passes. No UI here.
#pragma once
#include "Grading.h"
#include <algorithm>
#include <cmath>
#include <vector>

struct DrillSpot
{
    int firstBar = 1, lastBar = 1;      // 1-based, inclusive (includes lead-in bar)

    double startBeat (double beatsPerBar) const { return (firstBar - 1) * beatsPerBar; }
    double endBeat (double beatsPerBar) const   { return lastBar * beatsPerBar; }

    juce::String label() const
    {
        return firstBar == lastBar ? "Bar " + juce::String (firstBar)
                                   : "Bars " + juce::String (firstBar) + "-" + juce::String (lastBar);
    }

    bool operator== (const DrillSpot& o) const { return firstBar == o.firstBar && lastBar == o.lastBar; }
};

struct Drill
{
    static constexpr double defaultStartSpeed = 0.60;
    static constexpr double defaultMinSpeed = 0.40;
    static constexpr double speedStep = 0.10;
    static constexpr int cleanPercent = 95;
    static constexpr int roughPercent = 80;
    static constexpr int cleanPassesNeeded = 2;
    static constexpr int defaultMaxBars = 4;

    enum Outcome { stay, faster, slower, spotDone };

    // Turns weak bars (1-based, worst first) into loopable spots: joins neighbouring bars,
    // adds one bar before as a lead-in, and limits each spot to maxBars.
    // Returns spots ordered by the worst weak bar they cover.
    static std::vector<DrillSpot> chooseSpots (const std::vector<int>& weakBars, int totalBars, int maxBars = defaultMaxBars)
    {
        if (totalBars < 1 || maxBars < 1) return {};

        std::map<int, int> rank;        // bar -> earliest index in weakBars (lower is worse)
        for (size_t i = 0; i < weakBars.size(); ++i)
        {
            const int b = weakBars[i];
            if (b >= 1 && b <= totalBars && ! rank.count (b)) rank[b] = (int) i;
        }
        if (rank.empty()) return {};

        std::vector<int> sorted;
        for (auto& [b, r] : rank) sorted.push_back (b);

        struct Ranked { int bestRank; DrillSpot spot; };
        std::vector<Ranked> built;

        size_t i = 0;
        while (i < sorted.size())
        {
            const int cStart = sorted[i];
            const int lead = std::max (1, cStart - 1);
            int cEnd = cStart;
            int best = rank[cStart];
            ++i;
            while (i < sorted.size() && sorted[i] <= cEnd + 1 && sorted[i] - lead + 1 <= maxBars)
            {
                cEnd = sorted[i];
                best = std::min (best, rank[cEnd]);
                ++i;
            }
            built.push_back ({ best, { lead, std::min (totalBars, cEnd) } });
        }

        std::sort (built.begin(), built.end(), [] (const Ranked& a, const Ranked& b)
        {
            if (a.bestRank != b.bestRank) return a.bestRank < b.bestRank;
            return a.spot.firstBar < b.spot.firstBar;
        });

        std::vector<DrillSpot> out;
        for (auto& r : built) out.push_back (r.spot);
        return out;
    }

    // Speed progression for one spot.
    struct SpotState
    {
        double targetSpeed = 1.0;
        double minSpeed = defaultMinSpeed;
        double speed = defaultStartSpeed;
        double bestSpeed = 0.0;
        int clean = 0;
        int passes = 0;
        bool done = false;

        void reset (double target)
        {
            targetSpeed = std::max (0.25, std::round (target * 100.0) / 100.0);
            minSpeed = std::min (defaultMinSpeed, targetSpeed);
            speed = std::min (defaultStartSpeed, targetSpeed);
            bestSpeed = 0.0;
            clean = 0;
            passes = 0;
            done = false;
        }

        Outcome finishedPass (int percent)
        {
            ++passes;
            if (percent >= cleanPercent)
            {
                ++clean;
                bestSpeed = std::max (bestSpeed, speed);
                if (clean >= cleanPassesNeeded)
                {
                    clean = 0;
                    if (speed >= targetSpeed - 0.001)
                    {
                        done = true;
                        return spotDone;
                    }
                    speed = std::min (targetSpeed, std::round ((speed + speedStep) * 100.0) / 100.0);
                    return faster;
                }
                return stay;
            }
            clean = 0;
            if (percent < roughPercent)
            {
                const double next = std::max (minSpeed, std::round ((speed - speedStep) * 100.0) / 100.0);
                const bool dropped = next < speed - 0.001;
                speed = next;
                return dropped ? slower : stay;
            }
            return stay;
        }
    };

    struct WrapSplit
    {
        std::vector<TimedKey> current;
        std::vector<TimedKey> carry;
    };

    // Separates keys played during a loop pass from early hits of the next pass's first notes
    // that arrived just before loopEnd. Carried keys are shifted to lie just before loopStart.
    static WrapSplit splitWrapKeys (const std::vector<Note>& want, const std::vector<TimedKey>& keys,
                                    double loopStart, double loopEnd, const std::function<double (double)>& msPerBeat)
    {
        WrapSplit out;
        const double loopLen = loopEnd - loopStart;
        if (loopLen <= 0) { out.current = keys; return out; }

        const double earlyBeats = 400.0 / std::max (1.0, msPerBeat (loopStart));
        for (auto& k : keys)
        {
            if (k.beat >= loopEnd - earlyBeats && k.beat <= loopEnd + 0.05)
            {
                const double shifted = k.beat - loopLen;        // slightly <= loopStart
                double distStart = 1e9, distEnd = 1e9;
                for (auto& n : want)
                {
                    if (n.pitch != k.pitch) continue;
                    distStart = std::min (distStart, std::abs (n.start - shifted));
                    distEnd = std::min (distEnd, std::abs (n.start - k.beat));
                }
                const double endWindow = 400.0 / std::max (1.0, msPerBeat (k.beat));
                if (distStart <= earlyBeats && (distEnd > endWindow || distStart < distEnd))
                {
                    out.carry.push_back ({ k.pitch, shifted });
                    continue;
                }
            }
            out.current.push_back (k);
        }
        return out;
    }

    // Accuracy percent for a TimedResult (100 only for a perfect pass, matching Performance::percent).
    static int passPercent (const TimedResult& r)
    {
        if (r.total + r.wrong == 0) return 0;
        if (r.correct == r.total && r.wrong == 0) return 100;
        return juce::jmin (99, juce::roundToInt (100.0 * r.correct / (r.total + r.wrong)));
    }
};
