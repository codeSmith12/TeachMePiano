// What kind of pianist you are: what the app starts with, before it knows how you play. No UI here.
#pragma once
#include "Plan.h"

struct Skill
{
    const char *id, *name, *about, *gives;
    const char* songs;                  // the level of the first new songs in the daily plan
    int minutes, octaves, earLevel;
    bool rightHandFirst, fingers, hands, wait, richFirst;       // richFirst: 7ths, 9ths and melodic minor before the plain exercises
    std::vector<juce::String> off;      // what the plan leaves out, see Plan::topics

    static const std::vector<Skill>& all()
    {
        static const std::vector<Skill> list = []
        {
            const auto ear = [] (int kind) { return EarTraining::id (kind); };
            using E = EarTraining;
            return std::vector<Skill> {
                { "new", "New to the piano", "I have never played, or only a little.",
                  "Easy tunes, one hand at a time. The song waits for you and shows which fingers to use.",
                  "Beginner", 10, 1, 1, true, true, true, true, false,
                  { "Minor scales", "Melodic minor scales", "Arpeggios", "Chord inversions", "Chord progressions", "7th chords", "9th chords", ear (E::chords), ear (E::inversions), ear (E::sevenths) } },
                { "beginner", "Beginner", "I can play simple songs with both hands.",
                  "Simple songs with both hands, scales, arpeggios and first chords. The song waits for you.",
                  "Beginner", 15, 1, 1, false, true, true, true, false,
                  { "Melodic minor scales", "7th chords", "9th chords", ear (E::sevenths) } },
                { "intermediate", "Intermediate", "I play easier classical or pop pieces.",
                  "Medium pieces, exercises over two octaves and 7th chords. The drawn hands are off.",
                  "Medium", 20, 2, 2, false, true, false, true, false, { "9th chords" } },
                { "advanced", "Advanced", "I play difficult pieces.",
                  "Hard pieces, and 7ths, 9ths and melodic minor first. Songs play in time instead of waiting.",
                  "Hard", 30, 2, 3, false, false, false, false, true, {} } };
        }();
        return list;
    }

    static const Skill* find (const juce::String& id)
    {
        for (auto& s : all()) if (id == s.id) return &s;
        return nullptr;
    }

    // Fits what the plan suggests before you have played it. What you play well or badly counts for more, as always.
    void fit (Plan::Catalogue& c) const
    {
        c.startLevel = songs;
        c.rightHandFirst = rightHandFirst;
        if (! richFirst) return;
        // one of each in turn, then everything else
        std::vector<Plan::Piece> rich[3], out, rest;
        for (auto& p : c.exercises) (p.topic == "Melodic minor scales" ? rich[0] : p.topic == "7th chords" ? rich[1] : p.topic == "9th chords" ? rich[2] : rest).push_back (p);
        for (size_t i = 0; i < juce::jmax (rich[0].size(), rich[1].size(), rich[2].size()); ++i)
            for (auto& r : rich) if (i < r.size()) out.push_back (r[i]);
        out.insert (out.end(), rest.begin(), rest.end());
        c.exercises = std::move (out);
    }
};
