// Chords to practice, made as songs with the usual textbook fingerings. No UI here.
#pragma once
#include "Scales.h"

struct ChordExercise
{
    enum Kind { inversions, cadence, pop };     // pop: I-V-vi-IV

    // key: the note it starts on (right hand). fifths: the key note's place in the circle of fifths, with C at 0
    juce::String key, signature;
    int pitch = 60, fifths = 0;
    bool minor = false;
    Kind kind = inversions;

    juce::String name() const
    {
        return key + (minor ? " minor" : " major")
             + (kind == inversions ? " chord, inversions" : kind == pop ? " chords, I-V-vi-IV" : minor ? " chords, i-iv-V-i" : " chords, I-IV-V-I");
    }

    // The name of a note from its place in the circle of fifths: 0 is C, 1 is G, -1 is F, 6 is F#, -6 is Gb.
    static juce::String noteName (int fifths)
    {
        const int place = fifths + 1, letter = ((place % 7) + 7) % 7, signs = (place - letter) / 7;
        return juce::String::charToString ("FCGDAEB"[letter]) + juce::String::repeatedString (signs > 0 ? "#" : "b", std::abs (signs));
    }

    // A chord of three notes. position: 0 with its root at the bottom, 1 and 2 are its inversions
    struct Triad
    {
        int root, fifths;               // root: the pitch of the root, which is above the others in an inversion below it
        bool minor;
        int position;
        double start, length;
        int notes[3] {};                // from the lowest

        juce::String name() const
        {
            const int bass = position == 0 ? fifths : position == 2 ? fifths + 1 : fifths + (minor ? -3 : 4);
            return noteName (fifths) + (minor ? "m" : "") + (position == 0 ? juce::String() : "/" + noteName (bass));
        }
        void build()
        {
            const int third = root + (minor ? 3 : 4), fifth = root + 7;
            if (position == 0)      { notes[0] = root;  notes[1] = third;     notes[2] = fifth; }
            else if (position == 1) { notes[0] = third; notes[1] = fifth;     notes[2] = root + 12; }
            else                    { notes[0] = fifth; notes[1] = root + 12; notes[2] = third + 12; }
        }
    };

    std::vector<Triad> triads() const
    {
        std::vector<Triad> out;
        double at = 0;
        const auto add = [&] (int root, int place, bool isMinor, int position, double length)
        {
            Triad t { root, place, isMinor, position, at, length };
            t.build();
            out.push_back (t);
            at += length;
        };
        if (kind == inversions)
        {
            // up to the same chord an octave higher and back down, in 4 bars
            for (int step : { 0, 1, 2, 3, 2, 1, 0 })
                add (pitch + 12 * (step / 3), fifths, minor, step % 3, out.size() == 6 ? 4 : 2);
            return out;
        }
        // Each chord is in the position nearest the one before, so that the hands hardly move.
        const auto one  = [&] { add (pitch, fifths, minor, 0, 4); };
        const auto four = [&] (int position) { add (pitch + 5 - 12, fifths - 1, minor, position, 4); };
        const auto five = [&] { add (pitch + 7 - 12, fifths + 1, false, 1, 4); };       // major in minor keys too
        one();
        if (kind == cadence) { four (2); five(); }
        else                 { five(); add (pitch + 9 - 12, fifths + 3, true, 0, 4); four (1); }
        one();
        return out;
    }

    // Where a chord is in the key: 1 for the key's own chord, 4, 5 or 6.
    int degree (const Triad& t) const
    {
        const int away = t.fifths - fifths;
        return away == -1 ? 4 : away == 1 ? 5 : away == 3 ? 6 : 1;
    }

    // Capitals for major chords, small letters for minor ones.
    juce::String numeral (const Triad& t) const
    {
        const int d = degree (t);
        const juce::String text (d == 4 ? "IV" : d == 5 ? "V" : d == 6 ? "VI" : "I");
        return t.minor ? text.toLowerCase() : text;
    }

    ChordName describe (const Triad& t) const
    {
        static const char* const positions[] { "root position", "1st inversion", "2nd inversion" };
        if (kind == inversions) return { t.start, t.name(), {}, positions[t.position] };
        const int d = degree (t);
        return { t.start, t.name(), numeral (t), juce::String (d) + (d == 1 ? "st" : "th") + " chord of " + key + (minor ? " minor" : " major") };
    }

    // Both hands play the same chords, an octave apart.
    Song song() const
    {
        static const int right[3][3] = { { 1, 3, 5 }, { 1, 2, 5 }, { 1, 3, 5 } }, left[3][3] = { { 5, 3, 1 }, { 5, 3, 1 }, { 5, 2, 1 } };
        Song s;
        s.name = name();
        s.bpm = kind == inversions ? 60 : 80;
        for (auto& t : triads())
        {
            for (int hand : { 1, 0 })           // the lower notes first
                for (int i = 0; i < 3; ++i)
                {
                    Note n { t.notes[i] - 12 * hand, t.start, t.length, hand };
                    n.printed = (hand == 0 ? right : left)[t.position][i];
                    n.channel = hand + 1;
                    s.notes.push_back (n);
                }
            s.chordNames.push_back (describe (t));
            s.length = t.start + t.length;
        }
        s.prepareSections();
        s.updateFingering();
        return s;
    }

    // By kind, each starting with the keys that have the fewest sharps and flats.
    static const std::vector<ChordExercise>& all()
    {
        static const std::vector<ChordExercise> list = []
        {
            std::vector<ChordExercise> out;
            for (auto kind : { inversions, cadence, pop })
                for (auto scaleKind : { Scale::major, Scale::naturalMinor })
                    for (auto& s : Scale::all())
                    {
                        const bool isMinor = scaleKind != Scale::major;
                        if (s.kind != scaleKind || (kind == pop && isMinor)) continue;
                        out.push_back ({ s.key.name, s.signature(), s.key.pitch, s.key.sharps + (isMinor ? 3 : 0), isMinor, kind });
                    }
            return out;
        }();
        return list;
    }
};
