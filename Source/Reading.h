// Reading exercises: which notes to ask, how hard, and what to say about them. No UI here.
#pragma once
#include "EarTraining.h"
#include "Sheet.h"

struct ReadQuestion : EarQuestion
{
    int hand = 0;                       // the staff: 0 upper, 1 lower

    // as a song, for the staff
    Song song() const
    {
        Song s;
        s.sharps = 0;
        s.beatsPerBar = juce::jmax (4, (int) answer.size());
        for (size_t i = 0; i < answer.size(); ++i) s.notes.push_back ({ answer[i], (double) i, answer.size() == 1 ? 4.0 : 1.0, hand });
        s.length = s.beatsPerBar;
        return s;
    }
};

// Reads are exact: the same letter in another octave is another place on the staff.
struct Reading
{
    enum Kind { landmarks, distances };
    static constexpr int kinds = 2, levels = 5, perRound = 10;

    static juce::String kindName (int kind) { return kind == landmarks ? "Landmark notes" : "Steps and skips"; }
    static juce::String about (int kind)
    {
        return kind == landmarks ? "Know a few notes by sight, and find the others from them. Play the note you see."
                                 : "Read how far the next note is, instead of naming each one. The first note is marked on the keys.";
    }
    static juce::String describe (int kind, int level)
    {
        static const char* text[kinds][levels] {
            { "middle C, treble G and bass F", "with every other C", "with the notes beside them", "every line and space", "above and below too, with sharps and flats" },
            { "steps and skips, upper staff", "on both staves", "with 4ths and 5ths", "four notes in a row", "five notes in a row, up to a 5th apart" } };
        return text[kind][level - 1];
    }
    static juce::String id (int kind) { return "read:" + kindName (kind); }
    static bool isId (const juce::String& id) { return id.startsWith ("read:"); }

    static juce::String noteName (int pitch) { return Sheet::text (Sheet::nameOf (pitch, 0)); }

    struct Landmark { int pitch, hand; const char* about; };
    static const std::vector<Landmark>& marks()
    {
        static const std::vector<Landmark> list {
            { 60, 0, "middle C, on its own line between the staves" }, { 60, 1, "middle C, on its own line between the staves" },
            { 67, 0, "treble G, on the line that the treble clef curls around" }, { 53, 1, "bass F, on the line between the two dots of the bass clef" },
            { 72, 0, "the C above middle C, in the third space of the upper staff" }, { 48, 1, "the C below middle C, in the second space of the lower staff" },
            { 84, 0, "high C, two lines above the upper staff" }, { 36, 1, "low C, two lines below the lower staff" } };
        return list;
    }

    // Everything that can be asked at this level. Notes in a row are made up each time, so that they cannot be learned by heart.
    static std::vector<ReadQuestion> all (int kind, int level, juce::Random& random)
    {
        std::vector<ReadQuestion> out;
        const auto white = [] (int p) { return ! juce::MidiMessage::isMidiNoteBlack (p); };
        if (kind == landmarks)
        {
            const auto add = [&] (int pitch, int hand)
            {
                ReadQuestion q;
                q.key = juce::String (pitch) + (hand == 0 ? " upper" : " lower");
                for (auto& x : out) if (x.key == q.key) return;
                q.answer = { pitch };
                q.hand = hand;
                q.name = noteName (pitch);
                q.prompt = "Find this note on your piano.";
                out.push_back (std::move (q));
            };
            for (size_t i = 0; i < marks().size(); ++i)
            {
                const auto& m = marks()[i];
                if (i < 4 || level > 1) add (m.pitch, m.hand);
                if (level == 3)
                    for (int by : { -1, 1 })
                    {
                        const int p = white (m.pitch + by) ? m.pitch + by : m.pitch + 2 * by;
                        if (p >= 36 && p <= 84) add (p, m.hand);
                    }
            }
            if (level >= 4)
                for (int p = level == 4 ? 43 : 36; p <= (level == 4 ? 77 : 84); ++p)
                    if (white (p) || level == 5) add (p, p >= 60 ? 0 : 1);
            return out;
        }

        // white keys, counted from C2, that stay close to the staff
        std::vector<int> keys[2];
        for (int p = 60; p <= 79; ++p) if (white (p)) keys[0].push_back (p);
        for (int p = 41; p <= 60; ++p) if (white (p)) keys[1].push_back (p);
        if (level <= 3)
        {
            const int most = level == 3 ? 4 : 2;
            for (int hand = 0; hand < (level == 1 ? 1 : 2); ++hand)
                for (int from = 0; from < (int) keys[hand].size(); ++from)
                    for (int by = -most; by <= most; ++by)
                        if (from + by >= 0 && from + by < (int) keys[hand].size())
                            out.push_back (inRow ({ keys[hand][(size_t) from], keys[hand][(size_t) (from + by)] }, hand));
            return out;
        }
        for (int i = 0; i < 40; ++i)
        {
            const int hand = i % 2, most = level == 4 ? 2 : 4, count = (int) keys[hand].size();
            std::vector<int> notes;
            int at = random.nextInt (count);
            while ((int) notes.size() < level)
            {
                notes.push_back (keys[hand][(size_t) at]);
                int next = at;
                while (next == at || next < 0 || next >= count) next = at + random.nextInt (2 * most + 1) - most;
                at = next;
            }
            out.push_back (inRow (notes, hand));
        }
        return out;
    }

    // Two notes: what their distance is called. "a step up", "a skip down (a 3rd)"
    static juce::String distance (int from, int to)
    {
        const int by = Sheet::nameOf (to, 0).step - Sheet::nameOf (from, 0).step, away = std::abs (by);
        if (away == 0) return "the same note again";
        const juce::String way = by > 0 ? " up" : " down";
        return away == 1 ? "a step" + way : away == 2 ? "a skip" + way + " (a 3rd)" : "a " + juce::String (away + 1) + "th" + way;
    }

    // How to see it, for after a mistake
    static juce::String explain (int kind, const ReadQuestion& q)
    {
        if (kind == distances)
        {
            if (q.answer.size() != 2) return {};
            const int away = std::abs (Sheet::nameOf (q.answer[1], 0).step - Sheet::nameOf (q.answer[0], 0).step);
            return away == 0 ? "The same place on the staff is the same key." : away == 1 ? "A step goes from a line to the space beside it, or from a space to a line. On the keys: the white key next to it."
                 : away == 2 ? "A skip goes from a line to the next line, or from a space to the next space. On the keys: leave out one white key."
                 : away == 3 ? "A 4th goes from a line to a space or a space to a line, with two places between. On the keys: leave out two white keys."
                            : "A 5th goes from line to line or space to space, with one line or space of its kind between. On the keys: leave out three white keys.";
        }
        const auto here = Sheet::nameOf (q.answer[0], 0);
        const Landmark* best = nullptr;
        int least = 99;
        for (auto& m : marks())
            if (const int away = std::abs (Sheet::nameOf (m.pitch, 0).step - here.step); m.hand == q.hand && away < least) { least = away; best = &m; }
        const juce::String mark (best->about);
        if (q.answer[0] == best->pitch) return "This is " + mark + ".";
        const int by = here.step - Sheet::nameOf (best->pitch, 0).step;
        const juce::String sign = here.alter > 0 ? ", then one key up for the sharp" : here.alter < 0 ? ", then one key down for the flat" : "";
        if (by == 0) return "Start at " + mark + sign + ".";
        return "It is " + juce::String (std::abs (by)) + (std::abs (by) == 1 ? " step " : " steps ") + (by > 0 ? "above " : "below ") + mark + sign + ".";
    }

private:
    static ReadQuestion inRow (const std::vector<int>& notes, int hand)
    {
        ReadQuestion q;
        q.hand = hand;
        q.answer = notes;
        q.given = notes[0];
        for (int n : notes) { q.key << (q.key.isEmpty() ? "" : ">") << n; q.name << (q.name.isEmpty() ? "" : ", ") << noteName (n); }
        q.prompt = notes.size() == 2 ? "Play both notes, starting on the marked key." : "Play all " + juce::String ((int) notes.size()) + " notes, starting on the marked key.";
        if (notes.size() == 2)
        {
            q.topic = distance (notes[0], notes[1]);        // so that a distance you missed comes back from other keys
            q.name << ": " << q.topic;
        }
        return q;
    }
};
