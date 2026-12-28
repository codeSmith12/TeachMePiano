// Names the chords you play, for "Show chords" under View. No UI here.
// Kept apart from everything else, so that it is easy to take out again: Main.cpp has showChords, playedChords and drawPlayedChords.
#pragma once
#include "Chords.h"

struct ChordNamer
{
    // The name of the chord with these notes, such as C, Am7 or C/E, or nothing if they do not clearly make one.
    // key: the key of the song in sharps (above 0) or flats (below 0), 99 if it is not known; for F# or Gb
    static juce::String name (const std::set<int>& pitches, int key = 99)
    {
        if (pitches.empty()) return {};
        const int bass = *pitches.begin() % 12;
        std::set<int> all;
        for (int p : pitches) all.insert (p % 12);
        if (const auto found = find (all, bass, key, true); found.isNotEmpty()) return found;
        // a major or minor chord over another bass note, such as F/G
        if (all.size() == 4)
        {
            auto upper = all;
            upper.erase (bass);
            for (int root : upper)
                for (bool minor : { false, true })
                    if (upper == std::set<int> { root, (root + (minor ? 3 : 4)) % 12, (root + 7) % 12 })
                        return ChordExercise::noteName (place (root, minor, key)) + (minor ? "m" : "") + "/" + ChordExercise::noteName (place (bass, false, key));
        }
        return find (all, bass, key, false);
    }

    // The key signature that fits the notes around here best, as files often have none or a wrong one. 99 without notes.
    static int guessKey (const std::vector<Note>& notes, double beat)
    {
        int count[12] {}, best = 99, most = 0;
        for (auto& n : notes)
        {
            if (n.start > beat + 12) break;
            if (n.start >= beat - 12) ++count[n.pitch % 12];
        }
        for (int key : { 0, 1, -1, 2, -2, 3, -3, 4, -4, 5, -5, 6 })         // the simplest of those that fit as well
        {
            int fit = 0;
            for (int f = key - 1; f <= key + 5; ++f) fit += count[((f * 7) % 12 + 12) % 12];
            if (fit > most) { most = fit; best = key; }
        }
        return best;
    }

private:
    struct Shape { const char* suffix; std::set<int> steps; bool minor; };

    // the first that fits is used, after those with their root in the bass
    static const std::vector<Shape>& shapes()
    {
        static const std::vector<Shape> all {
            { "", { 0, 4, 7 }, false }, { "m", { 0, 3, 7 }, true }, { "dim", { 0, 3, 6 }, true }, { "aug", { 0, 4, 8 }, false },
            { "7", { 0, 4, 7, 10 }, false }, { "maj7", { 0, 4, 7, 11 }, false }, { "m7", { 0, 3, 7, 10 }, true },
            { "m7b5", { 0, 3, 6, 10 }, true }, { "dim7", { 0, 3, 6, 9 }, true }, { "m(maj7)", { 0, 3, 7, 11 }, true },
            { "7", { 0, 4, 10 }, false }, { "maj7", { 0, 4, 11 }, false }, { "m7", { 0, 3, 10 }, true },        // often played without the 5th
            { "6", { 0, 4, 7, 9 }, false }, { "m6", { 0, 3, 7, 9 }, true },
            { "9", { 0, 2, 4, 7, 10 }, false }, { "maj9", { 0, 2, 4, 7, 11 }, false }, { "m9", { 0, 2, 3, 7, 10 }, true },
            { "9", { 0, 2, 4, 10 }, false }, { "maj9", { 0, 2, 4, 11 }, false }, { "m9", { 0, 2, 3, 10 }, true },
            { "7b9", { 0, 1, 4, 7, 10 }, false }, { "aug7", { 0, 4, 8, 10 }, false }, { "6/9", { 0, 2, 4, 7, 9 }, false },
            { "add9", { 0, 2, 4, 7 }, false }, { "m(add9)", { 0, 2, 3, 7 }, true },
            { "sus4", { 0, 5, 7 }, false }, { "sus2", { 0, 2, 7 }, false }, { "7sus4", { 0, 5, 7, 10 }, false },
            { "5", { 0, 7 }, false } };
        return all;
    }

    // The place of a chord's root in the circle of fifths, the way it is usually written in this key.
    static int place (int root, bool minor, int key)
    {
        const int lowest = key == 99 || key == 0 ? (minor ? -3 : -5) : key < 0 ? -6 : key < 4 ? -3 : -1;
        int f = (root * 7) % 12;
        while (f - 12 >= lowest) f -= 12;
        while (f < lowest) f += 12;
        return f;
    }

    static juce::String find (const std::set<int>& all, int bass, int key, bool rootInBass)
    {
        for (auto& s : shapes())
            for (int root : all)
            {
                if ((root == bass) != rootInBass || s.steps.size() != all.size()) continue;
                if (! std::all_of (s.steps.begin(), s.steps.end(), [&] (int step) { return all.count ((root + step) % 12) > 0; })) continue;
                if (s.steps.size() == 2 && ! rootInBass) continue;          // a fourth is not a chord
                const int f = place (root, s.minor, key);
                const auto text = ChordExercise::noteName (f) + s.suffix;
                if (rootInBass) return text;
                // the bass note, written as it is in this chord: the 3rd of D is F#, not Gb
                static const int fifths[] { 0, -5, 2, -3, 4, -1, -6, 1, 8, 3, -2, 5 };
                return text + "/" + ChordExercise::noteName (f + fifths[(bass - root + 12) % 12]);
            }
        return {};
    }
};

// Follows your keys and keeps the name of the latest chord: of each hand, and of both together.
class PlayedChords
{
public:
    enum Which { right = 0, left = 1, together = 2 };

    void press (int pitch, int hand, double time, bool pedal, int key)
    {
        notes.push_back ({ pitch, hand, time, true });
        const double oldest = time - 4;
        notes.erase (std::remove_if (notes.begin(), notes.end(), [&] (auto& n) { return ! n.held && n.time < oldest; }), notes.end());
        update (hand, time, pedal, key);
        update (together, time, pedal, key);
    }

    void release (int pitch, double time)
    {
        for (auto& n : notes)
            if (n.pitch == pitch && n.held)
            {
                n.held = false;
                lastHeld[n.hand] = lastHeld[together] = time;
            }
    }

    void clear() { notes.clear(); for (auto& s : said) s = {}; }

    juce::String name (int which) const { return said[which].name; }

    // 1 while you play it, then it fades: 0 once it is gone
    float strength (int which, double time) const
    {
        if (said[which].name.isEmpty()) return 0;
        for (auto& n : notes) if (n.held && belongs (n, which) && said[which].pitches.count (n.pitch) > 0) return 1;
        return (float) juce::jlimit (0.0, 1.0, 1 - (time - juce::jmax (said[which].time, lastHeld[which]) - 0.8) / 0.8);
    }

private:
    struct Key { int pitch, hand; double time; bool held; };
    struct Said { juce::String name; std::set<int> pitches; double time = -100; };

    static bool belongs (const Key& n, int which) { return which == together || n.hand == which; }

    void update (int which, double time, bool pedal, int key)
    {
        std::set<int> down;
        double first = time;
        for (auto& n : notes) if (n.held && belongs (n, which)) { down.insert (n.pitch); first = juce::jmin (first, n.time); }
        const auto say = [&] (const std::set<int>& pitches)
        {
            const auto found = ChordNamer::name (pitches, key);
            if (found.isEmpty()) return false;
            // two notes are only a chord when they are pressed together, and not on the way to a bigger one
            if (count (pitches) < 3 && time - first > 0.1) return false;
            said[which] = { found, pitches, time };
            return true;
        };
        if (count (down) >= 2 && say (down)) return;
        // a broken chord: the notes of the last moments too, more of them while the pedal is down
        for (double seconds : { 2.0, 1.2, 0.7 })
        {
            if (seconds > 1.5 && ! pedal) continue;
            auto recent = down;
            for (auto& n : notes) if (belongs (n, which) && time - n.time < seconds) recent.insert (n.pitch);
            if (count (recent) >= 3 && say (recent)) return;
        }
        if (count (down) >= 3) said[which] = {};            // something else, without a name
    }

    static size_t count (const std::set<int>& pitches)
    {
        std::set<int> all;
        for (int p : pitches) all.insert (p % 12);
        return all.size();
    }

    std::vector<Key> notes;
    Said said[3];
    double lastHeld[3] { -100, -100, -100 };
};
