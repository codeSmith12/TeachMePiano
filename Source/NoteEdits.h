// Your own changes to the notes of a song: notes taken out and notes put in. Moving a note is both. They are kept with the song's
// progress and put into the song each time it is opened, so the MIDI file stays as it is. No UI here.
#pragma once
#include "Song.h"

struct NoteEdits
{
    struct Gone { double start; int pitch, hand; };     // a note of the file; hand as it was guessed or written there

    std::vector<Gone> removed;
    std::vector<Note> added;

    static constexpr double samePlace = 0.01;               // in beats: the same place
    static constexpr double shortest = 0.05;

    bool empty() const { return removed.empty() && added.empty(); }

    // The song's notes with the changes, in order. Each one's source says where it comes from. Changes to notes that
    // are not in the file are skipped, in case the file has changed.
    std::vector<Note> apply (const std::vector<Note>& file) const
    {
        std::vector<bool> gone (file.size(), false);
        for (auto& r : removed)
        {
            size_t found = file.size();
            for (size_t i = 0; i < file.size(); ++i)
            {
                if (gone[i] || file[i].pitch != r.pitch || std::abs (file[i].start - r.start) >= samePlace) continue;
                if (found == file.size()) found = i;
                if (file[i].hand == r.hand) { found = i; break; }       // both hands can have the same key
            }
            if (found < file.size()) gone[found] = true;
        }
        std::vector<Note> out;
        for (size_t i = 0; i < file.size(); ++i) if (! gone[i]) { out.push_back (file[i]); out.back().source = (int) i; }
        for (size_t i = 0; i < added.size(); ++i) { out.push_back (added[i]); out.back().source = -1 - (int) i; }
        std::stable_sort (out.begin(), out.end(), [] (const Note& a, const Note& b) { return a.start != b.start ? a.start < b.start : a.pitch < b.pitch; });

        // a key is let go before it is pressed again. What was like that in the file stays
        std::map<int, size_t> before;
        for (size_t i = 0; i < out.size(); ++i)
        {
            const auto b = before.find (out[i].pitch);
            if (b != before.end())
                if (auto& n = out[b->second]; (n.source < 0 || out[i].source < 0) && out[i].start > n.start + samePlace) n.length = juce::jmin (n.length, out[i].start - n.start);
            before[out[i].pitch] = i;
        }
        return out;
    }

    // These change what apply gives; the notes are ones that it gave, all from the same call.
    void replace (const std::vector<Note>& file, const std::vector<std::pair<Note, Note>>& changes)
    {
        for (auto& [from, to] : changes)
            if (from.source < 0) added[(size_t) (-1 - from.source)] = clean (to);
            else { take (file, from); added.push_back (clean (to)); }
    }

    void remove (const std::vector<Note>& file, const std::vector<Note>& notes)
    {
        std::set<int, std::greater<int>> mine;              // from the last, so that the others keep their places
        for (auto& n : notes) if (n.source < 0) mine.insert (-1 - n.source); else take (file, n);
        for (int i : mine) added.erase (added.begin() + i);
    }

    void add (const Note& n) { added.push_back (clean (n)); }

    juce::var toVar() const
    {
        juce::Array<juce::var> out, in;
        for (auto& r : removed) out.add (juce::Array<juce::var> { r.start, r.pitch, r.hand });
        for (auto& n : added) in.add (juce::Array<juce::var> { n.start, n.pitch, n.length, n.hand, (double) n.velocity });
        auto* o = new juce::DynamicObject();
        o->setProperty ("removed", out);
        o->setProperty ("added", in);
        return juce::var (o);
    }

    static NoteEdits from (const juce::var& data)
    {
        NoteEdits e;
        if (auto* list = data["removed"].getArray())
            for (auto& v : *list)
                if (auto* a = v.getArray(); a != nullptr && a->size() == 3) e.removed.push_back ({ (double) (*a)[0], (int) (*a)[1], (int) (*a)[2] });
        if (auto* list = data["added"].getArray())
            for (auto& v : *list)
                if (auto* a = v.getArray(); a != nullptr && a->size() == 5)
                {
                    Note n { (int) (*a)[1], (double) (*a)[0], (double) (*a)[2], juce::jlimit (0, 1, (int) (*a)[3]) };
                    n.velocity = (float) (double) (*a)[4];
                    e.add (n);
                }
        return e;
    }

private:
    void take (const std::vector<Note>& file, const Note& n) { const auto& f = file[(size_t) n.source]; removed.push_back ({ f.start, f.pitch, f.hand }); }

    static Note clean (const Note& n)
    {
        Note c { juce::jlimit (0, 127, n.pitch), juce::jmax (0.0, n.start), juce::jmax (shortest, n.length), n.hand };
        c.velocity = juce::jlimit (0.05f, 1.0f, n.velocity);
        return c;
    }
};
