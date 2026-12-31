// Ear training: what to ask, how hard, and whether what you played is right. No UI here.
#pragma once
#include "Progress.h"
#include <array>

struct EarNote { int pitch; double at, length; };       // in seconds

struct EarQuestion
{
    juce::String key;                   // the same for the same question, to bring back the ones you missed
    juce::String prompt, name;          // what you are told before, and what it turns out to be
    std::vector<EarNote> sound;         // with anything played first for reference
    std::vector<int> answer;            // from low to high for a chord, in order for the rest
    int given = -1;                     // a key you are told, or -1
    bool together = false;              // a chord: in any order
    juce::String topic = {};            // what it is about, if that is more than this one question: a distance, from any key

    juce::String learned() const { return topic.isEmpty() ? key : topic; }      // what is remembered when you miss it

    double listenUntil() const { return sound.empty() ? 0 : sound.back().at; }      // when its last note begins
};

// Collects what you play until it is right or wrong. Playing all of it in another octave is fine.
struct EarAnswer
{
    enum State { waiting, right, wrong };

    std::vector<int> played;
    int octaves = 0;                    // how far off, if it was right in another octave

    State press (const EarQuestion& q, int pitch)
    {
        const auto octave = [] (int distance) { return distance % 12 == 0; };
        if (q.together)
        {
            if (std::find (played.begin(), played.end(), pitch) != played.end()) return waiting;
            played.push_back (pitch);
            if (played.size() < q.answer.size()) return waiting;
            auto sorted = played;
            std::sort (sorted.begin(), sorted.end());
            const int shift = sorted[0] - q.answer[0];
            for (size_t i = 0; i < sorted.size(); ++i) if (sorted[i] - q.answer[i] != shift) return wrong;
            return done (shift, octave (shift));
        }
        // The start of an interval may be played first, or left out. The octave above it (or below, for one going down) is an answer.
        if (q.answer.size() == 1 && q.given >= 0 && q.given != q.answer[0] && pitch != q.answer[0] && played.empty() && octave (pitch - q.given)
            && pitch != q.given + (q.answer[0] > q.given ? 12 : -12))
        {
            played.push_back (pitch);
            return waiting;
        }
        if (q.answer.size() == 1 && played.size() == 1 && pitch == played[0]) return waiting;      // still at the start
        played.push_back (pitch);
        if (q.answer.size() == 1)
        {
            if (played.size() == 2 && pitch != q.answer[0]) return done (played[0] - q.given, pitch - q.answer[0] == played[0] - q.given);
            return done (pitch - q.answer[0], octave (pitch - q.answer[0]));
        }
        const int shift = played[0] - q.answer[0];
        if (! octave (shift) || pitch - q.answer[played.size() - 1] != shift) return wrong;
        return played.size() < q.answer.size() ? waiting : done (shift, true);
    }

private:
    State done (int shift, bool good)
    {
        octaves = good ? shift / 12 : 0;
        return good ? right : wrong;
    }
};

struct EarTraining
{
    enum Kind { notes, intervals, chords, inversions, sevenths, melodies };
    static constexpr int kinds = 6, levels = 5, perRound = 10;

    static juce::String kindName (int kind)
    {
        return std::array<const char*, kinds> { "Single notes", "Intervals", "Major or minor", "Inversions", "7th chords", "Melodies" }[(size_t) kind];
    }
    static juce::String about (int kind)
    {
        return std::array<const char*, kinds> { "You hear middle C, then a note. Find that note.",
                                                "You hear two notes, one after the other, and are told the first. Find the second.",
                                                "You hear a chord of three notes. Play it.",
                                                "You hear a chord with its notes in a different order. Play it the same way.",
                                                "You hear a chord of four notes. Play it.",
                                                "You hear a few notes of a tune. Play it back." }[(size_t) kind];
    }
    static juce::String describe (int kind, int level)
    {
        static const char* text[kinds][levels] {
            { "C, D and E", "white keys from C to G", "white keys, one octave", "all keys, one octave", "all keys, two octaves" },
            { "up: 3rd, 5th and octave", "with 2nds and 4ths", "with 6ths and 7ths", "all up to an octave, from any key", "all, up or down" },
            { "C major or C minor", "on C, F and G", "on any white key", "on any key", "on any key, without being told which" },
            { "C major", "C major and C minor", "C, F and G major", "on any white key, told only the lowest note", "on any key, told nothing" },
            { "C7 or Cmaj7", "C7, Cmaj7 or Cm7", "on C, F and G", "on any white key", "on any key, without being told which" },
            { "3 notes", "4 notes", "5 notes", "6 notes", "8 notes" } };
        return text[kind][level - 1];
    }
    static juce::String id (int kind) { return "ear:" + kindName (kind); }
    static bool isId (const juce::String& id) { return id.startsWith ("ear:"); }

    static juce::String noteName (int pitch) { return juce::MidiMessage::getMidiNoteName (pitch, true, true, 4); }

    //==============================================================================
    // Beginnings of bars in the right hand, to be used as melodies.
    struct Tune { juce::String name; std::vector<EarNote> notes; };

    static std::vector<Tune> tunesFrom (const Song& song)
    {
        std::vector<Note> line;                         // the highest note at each moment
        for (auto& n : song.notes)
        {
            if (n.hand != 0) continue;
            if (! line.empty() && n.start < line.back().start + 0.05) { if (n.pitch > line.back().pitch) line.back() = n; }
            else line.push_back (n);
        }
        std::vector<Tune> out;
        for (size_t i = 0; i < line.size(); ++i)
        {
            const double bar = line[i].start / song.beatsPerBar;
            if (std::abs (bar - std::round (bar)) > 0.01) continue;
            Tune t { song.name + ", bar " + juce::String ((int) std::round (bar) + 1), {} };
            for (size_t k = i; k < line.size() && k < i + 8; ++k)
            {
                const double beat = 60 / juce::jlimit (70.0, 120.0, song.bpmAt (line[k].start));
                t.notes.push_back ({ line[k].pitch, (line[k].start - line[i].start) * beat, juce::jmin (2.0, line[k].length * beat) });
            }
            out.push_back (std::move (t));
        }
        return out;
    }

    //==============================================================================
    // Everything that can be asked at this level.
    static std::vector<EarQuestion> all (int kind, int level, const std::vector<Tune>& tunes = {})
    {
        std::vector<EarQuestion> out;
        const auto white = [] (int p) { return ! juce::MidiMessage::isMidiNoteBlack (p); };
        if (kind == notes)
        {
            const int low = level == 5 ? 48 : 60, high = level == 1 ? 64 : level == 2 ? 67 : 72;
            for (int p = low; p <= high; ++p)
                if (level >= 4 || white (p))
                    out.push_back ({ juce::String (p), "First middle C, then the note to find.", noteName (p), { { 60, 0, 0.8 }, { p, 1.3, 1.5 } }, { p }, 60 });
        }
        else if (kind == intervals)
        {
            // It starts somewhere else each time, so that you learn the distance and not the note. More distances at each level.
            const auto asked = [level] (int step) { return level >= 4 || step == 4 || step == 7 || step == 12 || (level >= 2 && (step == 2 || step == 5)) || (level == 3 && (step == 9 || step == 11)); };
            for (int root = 60; root <= 71; ++root)
            {
                if (level < 4 && ! white (root)) continue;
                for (int step = level == 5 ? -12 : 1; step <= 12; ++step)
                {
                    if (step == 0 || ! asked (step)) continue;
                    const int to = root + step;
                    out.push_back ({ juce::String (root) + ">" + juce::String (to), "It starts on " + noteName (root) + ". Find the second note.",
                                     intervalName (std::abs (step)) + (step > 0 ? " up" : " down") + ", " + noteName (root) + " to " + noteName (to),
                                     { { root, 0, 0.9 }, { to, 1.0, 1.5 } }, { to }, root, false, (step > 0 ? "up " : "down ") + juce::String (std::abs (step)) });
                }
            }
        }
        else if (kind == chords || kind == inversions)
        {
            const bool turned = kind == inversions;
            for (int root = 55; root <= 66; ++root)
            {
                const int r = root % 12;
                if (((turned && level <= 2) || level == 1) && r != 0) continue;
                if ((turned ? level == 3 : level == 2) && r != 0 && r != 5 && r != 7) continue;
                if ((turned ? level == 4 : level == 3) && ! white (root)) continue;
                for (int minor = 0; minor < 2; ++minor)
                {
                    if (turned && minor == 1 && (level == 1 || level == 3)) continue;
                    for (int turn = 0; turn < (turned ? 3 : 1); ++turn)
                    {
                        std::vector<int> p { root, root + 4 - minor, root + 7 };
                        for (int t = 0; t < turn; ++t) { p.push_back (p.front() + 12); p.erase (p.begin()); }
                        const auto chord = rootName (r) + (minor ? " minor" : " major");
                        EarQuestion q { juce::String (p[0]) + "," + juce::String (p[1]) + "," + juce::String (p[2]) };
                        q.name = chord + (! turned ? juce::String() : turn == 0 ? ", root position" : turn == 1 ? ", first inversion" : ", second inversion");
                        const bool tellLowest = level < 5 && (! turned || level == 4);
                        q.prompt = tellLowest ? "The lowest note is " + noteName (p[0]) + ". Play the chord."
                                 : turned && level < 4 ? "It is " + (level == 2 ? rootName (r) + " major or minor" : chord) + ". Which note is the lowest?" : juce::String ("Play the chord.");
                        if (tellLowest) q.given = p[0];
                        q.together = true;
                        q.answer = p;
                        for (int n : p) q.sound.push_back ({ n, 0, 2.0 });
                        out.push_back (std::move (q));
                    }
                }
            }
        }
        else if (kind == sevenths)
        {
            for (int root = 55; root <= 66; ++root)
            {
                const int r = root % 12;
                if ((level <= 2 && r != 0) || (level == 3 && r != 0 && r != 5 && r != 7) || (level == 4 && ! white (root))) continue;
                for (int type = 0; type < (level == 1 ? 2 : 3); ++type)         // C7, Cmaj7, Cm7
                {
                    const std::vector<int> p { root, root + (type == 2 ? 3 : 4), root + 7, root + (type == 1 ? 11 : 10) };
                    EarQuestion q;
                    for (int n : p) { q.key << (q.key.isEmpty() ? "" : ",") << n; q.sound.push_back ({ n, 0, 2.0 }); }
                    q.name = rootName (r) + (type == 0 ? "7" : type == 1 ? "maj7" : "m7");
                    q.prompt = level < 5 ? "The lowest note is " + noteName (root) + ". Play all four notes." : juce::String ("Play all four notes.");
                    if (level < 5) q.given = root;
                    q.together = true;
                    q.answer = p;
                    out.push_back (std::move (q));
                }
            }
        }
        else
        {
            const size_t size = (size_t) std::array<int, levels> { 3, 4, 5, 6, 8 }[(size_t) level - 1];
            for (auto& t : tunes)
            {
                if (t.notes.size() < size) continue;
                EarQuestion q { t.name };
                q.sound.assign (t.notes.begin(), t.notes.begin() + (std::ptrdiff_t) size);
                int low = 127, high = 0;
                for (auto& n : q.sound) { q.answer.push_back (n.pitch); low = juce::jmin (low, n.pitch); high = juce::jmax (high, n.pitch); }
                if (low == high || high - low > 12 || low < 48 || high > 84) continue;
                q.given = q.answer[0];
                q.prompt = "It starts on " + noteName (q.given) + ". Play all " + juce::String ((int) size) + " notes.";
                q.name = t.name;
                out.push_back (std::move (q));
            }
        }
        return out;
    }

    // Ones you missed come more often. Never the same one twice in a row, unless there are so few that this gives the next one away.
    template <class Question>
    static Question pick (const std::vector<Question>& from, const std::map<juce::String, int>& misses, const juce::String& last, juce::Random& random)
    {
        const auto weight = [&] (const EarQuestion& q)
        {
            if (q.key == last && from.size() > 3) return 0;
            const auto m = misses.find (q.learned());
            return m == misses.end() ? 1 : 1 + 2 * m->second;
        };
        int sum = 0;
        for (auto& q : from) sum += weight (q);
        if (sum <= 0) return {};
        int at = random.nextInt (sum);
        for (auto& q : from) if ((at -= weight (q)) < 0) return q;
        return from.back();
    }

    static void remember (std::map<juce::String, int>& misses, const juce::String& key, bool right)
    {
        const auto m = misses.find (key);
        if (! right) misses[key] = juce::jmin (6, (m == misses.end() ? 0 : m->second) + 2);
        else if (m != misses.end() && --m->second <= 0) misses.erase (m);
    }

    // After ten questions: 8 or more right go up a level, 5 or fewer go down.
    static int levelAfter (int level, int right) { return juce::jlimit (1, levels, right >= 8 ? level + 1 : right <= 5 ? level - 1 : level); }

    static juce::String intervalName (int steps)
    {
        static const char* names[] { "unison", "minor 2nd", "major 2nd", "minor 3rd", "major 3rd", "perfect 4th", "tritone", "perfect 5th",
                                     "minor 6th", "major 6th", "minor 7th", "major 7th", "octave" };
        return names[juce::jlimit (0, 12, steps)];
    }
    static juce::String rootName (int pitchClass)
    {
        static const char* names[] { "C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B" };
        return names[pitchClass];
    }
};
