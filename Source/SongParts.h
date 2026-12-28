// Finds the parts of a song by itself, from repeats, changes and pauses, for songs whose file has no named sections.
// Only suggestions: tests/parts.cpp compares them with the sections made by hand for the built-in songs, and about half of the starts are right.
#pragma once
#include "Song.h"
#include <cmath>
#include <map>
#include <set>
#include <vector>

struct SongParts
{
    struct Weights { double parts = 10, start = 1, end = 0.5, change = 0.6, pause = 0.4, cost = 0.7, grid = 0.3, length = 0.4; };

    int bars = 0;
    double bpb = 4;
    std::vector<std::vector<float>> same;                   // how alike two bars are, 0 to 1
    std::vector<double> starts, ends, change, pause;        // for each bar line, 0 to 1

    // Empty if nothing useful was found. Then sections of 8 bars are better.
    static std::vector<Section> suggest (const Song& song)
    {
        if (song.notes.size() < 8 || song.beatsPerBar < 1 || song.lengthInBars() < 5 || song.lengthInBars() > 1200) return {};
        return SongParts (song).sections ({});
    }

    explicit SongParts (const Song& s) : bars (juce::jlimit (1, 2000, (int) s.lengthInBars())), bpb (s.beatsPerBar), song (s)
    {
        compareBars();
        findRepeats();
        findChanges();
        findPauses();
    }

    // The bars (from 0) at which parts start
    std::vector<int> find (const Weights& w) const
    {
        const int shortest = bars <= 12 ? 2 : bars <= 24 ? 3 : 4;
        std::vector<double> best ((size_t) bars + 1, -1e9);
        std::vector<int> from ((size_t) bars + 1, 0);
        best[0] = 0;
        const double usual = juce::jlimit (4.0, 24.0, bars / w.parts);       // long songs have longer parts, not only more of them
        for (int to = 1; to <= bars; ++to)
            for (int b = juce::jmax (0, to - 64); b < to; ++b)
            {
                const int len = to - b;
                if (len < shortest && ! (b == 0 && to == bars)) continue;
                double v = best[(size_t) b] - w.length * std::abs (std::log2 (len / usual));
                v += len % 8 == 0 ? w.grid : len % 4 == 0 ? w.grid / 2 : 0;
                if (to < bars) v += w.start * starts[(size_t) to] + w.end * ends[(size_t) to] + w.change * change[(size_t) to] + w.pause * pause[(size_t) to] - w.cost;
                if (v > best[(size_t) to]) { best[(size_t) to] = v; from[(size_t) to] = b; }
            }
        std::vector<int> found;
        for (int b = from[(size_t) bars]; ; b = from[(size_t) b]) { found.insert (found.begin(), b); if (b == 0) break; }
        return found;
    }

    // With names. They start at bar lines: guessing where an upbeat starts was wrong more often than right.
    std::vector<Section> sections (const Weights& w) const
    {
        const auto at = find (w);
        std::vector<Section> out;
        std::vector<int> part, count;                       // the letter of each section, how often each letter came
        std::vector<int> model;                             // the first section with each letter
        const auto len = [&] (int i) { return (i + 1 < (int) at.size() ? at[(size_t) i + 1] : bars) - at[(size_t) i]; };
        for (int i = 0; i < (int) at.size(); ++i)
        {
            int letter = -1; double most = 0.5;
            for (int m = 0; m < (int) model.size(); ++m)
            {
                const int n = juce::jmin (len (i), len (model[(size_t) m]));
                if (n * 2 < juce::jmax (len (i), len (model[(size_t) m]))) continue;
                double sum = 0;
                for (int k = 0; k < n; ++k) sum += same[(size_t) (at[(size_t) i] + k)][(size_t) (at[(size_t) model[(size_t) m]] + k)];
                if (sum / n > most) { most = sum / n; letter = m; }
            }
            if (letter < 0) { letter = (int) model.size(); model.push_back (i); }
            part.push_back (letter);
        }
        std::vector<int> total (model.size(), 0), seen (model.size(), 0);
        for (int p : part) ++total[(size_t) p];
        const int n = (int) at.size();
        if (n < 2 || bars > n * 24) return {};                                                      // no clear parts
        for (int i = 0; i < n; ++i) if (len (i) > 16 && len (i) * 2 > bars) return {};                // most of the song in one part
        if (n >= 5 && *std::max_element (total.begin(), total.end()) > 0.7 * n) return {};          // one pattern all the way through
        const bool intro = n > 2 && total[(size_t) part[0]] == 1 && len (0) <= 8 && len (0) * 2 <= len (1);
        const bool ending = n > 2 && total[(size_t) part.back()] == 1;
        std::vector<int> letters (model.size(), -1); int next = 0;
        for (int i = 0; i < n; ++i)
        {
            const auto p = (size_t) part[(size_t) i];
            juce::String name;
            if (i == 0 && intro) name = "Intro";
            else if (i == n - 1 && ending) name = "Ending";
            else
            {
                if (letters[p] < 0) letters[p] = next++;
                name = "Part " + (letters[p] < 26 ? juce::String::charToString ((juce::juce_wchar) ('A' + letters[p])) : juce::String (letters[p] + 1));
                const int time = ++seen[p];
                if (time == 2) name << " again";
                else if (time > 2) name << ", " << time << (time % 100 / 10 == 1 ? "th" : time % 10 == 1 ? "st" : time % 10 == 2 ? "nd" : time % 10 == 3 ? "rd" : "th") << " time";
            }
            out.push_back ({ at[(size_t) i] * bpb, name });
        }
        return out;
    }

private:
    const Song& song;
    struct Hit { double at; int pitch, hand; double weight = 1; };
    std::vector<std::vector<Hit>> hits;

    static double alike (const std::vector<Hit>& a, const std::vector<Hit>& b, bool rightOnly)
    {
        double na = 0, nb = 0, match = 0;
        std::vector<char> used (b.size(), 0);
        size_t from = 0;                                    // both are in order of pitch
        for (auto& y : b) if (! rightOnly || y.hand == 1) nb += y.weight;
        for (auto& x : a)
        {
            if (rightOnly && x.hand != 1) continue;
            na += x.weight;
            while (from < b.size() && b[from].pitch < x.pitch) ++from;
            for (size_t j = from; j < b.size() && b[j].pitch == x.pitch; ++j)
                if (! used[j] && std::abs (b[j].at - x.at) < 0.13) { used[j] = 1; match += (x.weight + b[j].weight) / 2; break; }
        }
        return na + nb > 0 ? 2 * match / (na + nb) : 1;
    }

    void compareBars()
    {
        hits.resize ((size_t) bars);
        for (auto& n : song.notes)
        {
            const int b = juce::jlimit (0, bars - 1, (int) std::floor ((n.start + 0.06) / bpb));
            hits[(size_t) b].push_back ({ n.start - b * bpb, n.pitch, n.hand });
        }
        for (auto& bar : hits) std::sort (bar.begin(), bar.end(), [] (auto& a, auto& b) { return a.pitch != b.pitch ? a.pitch < b.pitch : a.at < b.at; });
        // Notes that are in nearly every bar say less about which part this is
        std::map<std::pair<int, int>, std::set<int>> where;
        const auto key = [] (const Hit& h) { return std::make_pair (h.pitch, (int) std::lround (h.at * 4)); };
        for (int b = 0; b < bars; ++b) for (auto& h : hits[(size_t) b]) where[key (h)].insert (b);
        for (auto& bar : hits) for (auto& h : bar) h.weight = 0.55 + 0.5 * std::log ((bars + 1.0) / (double) where[key (h)].size()) / std::log (bars + 1.0);
        same.assign ((size_t) bars, std::vector<float> ((size_t) bars, 1.0f));
        for (size_t i = 0; i < hits.size(); ++i)
            for (size_t j = i + 1; j < hits.size(); ++j)
                same[i][j] = same[j][i] = (float) juce::jmax (alike (hits[i], hits[j], false), 0.9 * alike (hits[i], hits[j], true));
    }

    void findRepeats()
    {
        starts.assign ((size_t) bars + 1, 0); ends = starts;
        const int least = bars <= 24 ? 2 : 4;
        const auto vote = [] (double& x, double v) { x = 1 - (1 - x) * (1 - v); };
        for (int d = juce::jmax (2, least); d < bars; ++d)
            for (int i = 0; i + d < bars; )
            {
                const auto at = [&] (int k) { return k + d < bars ? (double) same[(size_t) k][(size_t) (k + d)] : 0.0; };
                if (at (i) < 0.6) { ++i; continue; }
                int e = i; double sum = 0;
                while (e + d < bars && (at (e) >= 0.6 || (at (e) >= 0.25 && at (e + 1) >= 0.6))) sum += at (e++);      // one bar may differ
                const int n = e - i;
                if (n >= least)
                {
                    const double v = 0.8 * juce::jmin (1.0, n / (least * 2.0)) * sum / n;
                    vote (starts[(size_t) i], v); vote (starts[(size_t) (i + d)], v);
                    if (e + d < bars) { vote (ends[(size_t) e], v); vote (ends[(size_t) (e + d)], v); }
                }
                i = e;
            }
    }

    void findChanges()
    {
        constexpr int size = 26;
        std::vector<std::array<double, size>> look ((size_t) bars);
        for (size_t b = 0; b < hits.size(); ++b)
        {
            auto& l = look[b]; l.fill (0);
            double n[2] {}, sum[2] {};
            for (auto& h : hits[b])
            {
                ++n[h.hand]; sum[h.hand] += h.pitch;
                l[(size_t) (4 + h.pitch % 12)] += 1.0 / (double) hits[b].size();
                l[(size_t) (16 + juce::jlimit (0, 9, (int) (10 * (h.at + 0.06) / bpb)))] += 1.0 / (double) hits[b].size();
            }
            for (size_t h = 0; h < 2; ++h) { l[h] = std::log2 (1 + n[h]) / 2; l[2 + h] = n[h] > 0 ? sum[h] / n[h] / 12 : b > 0 ? look[b - 1][2 + h] : 5; }
        }
        change.assign ((size_t) bars + 1, 0);
        const int span = bars <= 24 ? 2 : 4;
        double most = 1e-9;
        for (int b = span; b + span <= bars; ++b)
        {
            double d = 0;
            for (size_t k = 0; k < size; ++k)
            {
                double x = 0, y = 0;
                for (int i = 0; i < span; ++i) { x += look[(size_t) (b - 1 - i)][k]; y += look[(size_t) (b + i)][k]; }
                d += std::abs (x - y) / span;
            }
            change[(size_t) b] = d; most = juce::jmax (most, d);
        }
        const auto raw = change;
        for (int b = 1; b < bars; ++b)      // only where the change is greatest nearby
            change[(size_t) b] = raw[(size_t) b] / most * (raw[(size_t) b] >= raw[(size_t) b - 1] && raw[(size_t) b] >= raw[(size_t) b + 1] ? 1.0 : 0.4);
    }

    void findPauses()
    {
        pause.assign ((size_t) bars + 1, 0);
        std::vector<double> on;
        for (auto& n : song.notes) if (on.empty() || n.start > on.back() + 0.06) on.push_back (n.start);
        if (on.size() < 3) return;
        std::vector<double> gaps; for (size_t i = 1; i < on.size(); ++i) gaps.push_back (on[i] - on[i - 1]);
        auto sorted = gaps; std::sort (sorted.begin(), sorted.end()); const double usual = juce::jmax (0.05, sorted[sorted.size() / 2]);
        for (size_t i = 0; i < gaps.size(); ++i)        // the gap ends at the bar line, or at an upbeat less than half a bar before it
        {
            const int b = (int) std::ceil (on[i + 1] / bpb - 0.03);
            if (b > 0 && b < bars && b * bpb - on[i + 1] < bpb * 0.55) pause[(size_t) b] = juce::jmax (pause[(size_t) b], juce::jlimit (0.0, 1.0, std::log2 (gaps[i] / usual) / 3));
        }
    }
};
