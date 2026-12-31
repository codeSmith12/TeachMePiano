// Scales to practice, made as songs with the usual textbook fingerings. No UI here.
#pragma once
#include "Song.h"

struct Scale
{
    enum Kind { major, naturalMinor, harmonicMinor, melodicMinor };      // melodic: the 6th and 7th are raised going up, and not coming down

    // The seven fingers belong to the seven notes of an octave, starting with the key note, and repeat in
    // each octave. The first and last note can have their own.
    struct Fingers { const char* cycle; int first, last; };
    struct Key { const char* name; int pitch, sharps; Fingers right, left; };    // sharps: below 0 for flats

    Key key;
    Kind kind;

    juce::String name() const
    {
        return juce::String (key.name) + (kind == major ? " major" : kind == naturalMinor ? " natural minor" : kind == harmonicMinor ? " harmonic minor" : " melodic minor");
    }

    juce::String signature() const
    {
        const int n = std::abs (key.sharps);
        if (n == 0) return "no sharps or flats";
        return juce::String (n) + (key.sharps > 0 ? " sharp" : " flat") + (n == 1 ? "" : "s");
    }

    // Both hands, an octave apart, up and back down in 4 bars.
    Song song (int octaves) const
    {
        static const int steps[4][7] = { { 0, 2, 4, 5, 7, 9, 11 }, { 0, 2, 3, 5, 7, 8, 10 }, { 0, 2, 3, 5, 7, 8, 11 }, { 0, 2, 3, 5, 7, 9, 11 } };
        // going up, the raised notes of these two would put the right thumb on a black key
        static const Fingers rightUp { "2312341", 2, 3 };
        const juce::String k (key.name);
        const bool other = kind == melodicMinor && (k == "F#" || k == "C#");
        const int top = 7 * octaves;
        const double beats = 7.0 / top;             // quarter notes in one octave, eighths in two
        Song s;
        s.name = name() + " scale, " + juce::String (octaves) + (octaves == 1 ? " octave" : " octaves");
        s.bpm = 60;
        s.sharps = key.sharps;
        for (int i = 0; i <= 2 * top; ++i)
        {
            const int step = i <= top ? i : 2 * top - i;
            const double length = i == 2 * top ? 2.0 : beats;
            const int form = kind == melodicMinor && i > top ? naturalMinor : kind;
            for (int hand : { 1, 0 })           // the lower note first
            {
                const auto& f = hand == 1 ? key.left : other && i < top ? rightUp : key.right;
                Note n { key.pitch - 12 * hand + 12 * (step / 7) + steps[form][step % 7], i * beats, length, hand };
                n.printed = step == 0 ? f.first : step == top ? f.last : f.cycle[step % 7] - '0';
                n.channel = hand + 1;
                s.notes.push_back (n);
            }
        }
        s.length = 16;
        s.prepareSections();
        s.updateFingering();
        return s;
    }

    // Each kind starts with the keys that have the fewest sharps and flats.
    static const std::vector<Scale>& all()
    {
        static const std::vector<Scale> scales = []
        {
            const Fingers rightC { "1231234", 1, 5 }, rightF { "1234123", 1, 4 }, rightBb { "4123123", 2, 4 },
                          rightEb { "3123412", 3, 3 }, rightAb { "3412312", 3, 3 },
                          leftC { "1432132", 5, 1 }, leftB { "1321432", 4, 1 }, leftBb { "3214321", 3, 3 }, leftGb { "4321321", 4, 4 };
            const std::vector<Key> majors {
                { "C",  60,  0, rightC, leftC },   { "G",  55,  1, rightC, leftC },   { "F",  65, -1, rightF, leftC },
                { "D",  62,  2, rightC, leftC },   { "Bb", 58, -2, rightBb, leftBb }, { "A",  57,  3, rightC, leftC },
                { "Eb", 63, -3, rightEb, leftBb }, { "E",  64,  4, rightC, leftC },   { "Ab", 56, -4, rightAb, leftBb },
                { "B",  59,  5, rightC, leftB },   { "Db", 61, -5, { "2312341", 2, 2 }, leftBb },
                { "Gb", 66, -6, { "2341231", 2, 2 }, leftGb } };
            const std::vector<Key> minors {
                { "A",  57,  0, rightC, leftC },   { "E",  64,  1, rightC, leftC },   { "D",  62, -1, rightC, leftC },
                { "B",  59,  2, rightC, leftB },   { "G",  55, -2, rightC, leftC },   { "F#", 66,  3, rightAb, leftGb },
                { "C",  60, -3, rightC, leftC },   { "C#", 61,  4, rightAb, leftBb }, { "F",  65, -4, rightF, leftC },
                { "G#", 56,  5, rightAb, { "3213214", 3, 3 } },                       { "Bb", 58, -5, rightBb, { "2132143", 2, 2 } },
                { "Eb", 63, -6, rightEb, { "2143213", 2, 2 } } };
            std::vector<Scale> out;
            for (auto& k : majors) out.push_back ({ k, major });
            for (auto kind : { naturalMinor, harmonicMinor, melodicMinor })
                for (auto& k : minors) out.push_back ({ k, kind });
            return out;
        }();
        return scales;
    }
};
