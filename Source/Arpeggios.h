// Arpeggios to practice, made as songs with the usual textbook fingerings. No UI here.
#pragma once
#include "Chords.h"

struct Arpeggio
{
    // Fingers for the root, 3rd and 5th, which repeat in each octave. The first and last note can have their own.
    struct Fingers { int root, third, fifth, first, last; };

    juce::String key, signature;
    int pitch = 60, fifths = 0;                 // the lowest note of the right hand, and its place in the circle of fifths
    bool minor = false;
    Fingers right {}, left {};

    juce::String name() const { return key + (minor ? " minor arpeggio" : " major arpeggio"); }

    // Both hands, an octave apart, up and back down twice in 4 bars.
    Song song (int octaves) const
    {
        const int steps[] { 0, minor ? 3 : 4, 7 };
        const int top = 3 * octaves, count = 4 * top + 1;
        const double beats = 3.0 / top;         // quarter notes in one octave, eighths in two
        Song s;
        s.name = name() + ", " + juce::String (octaves) + (octaves == 1 ? " octave" : " octaves");
        s.bpm = 60;
        for (int i = 0; i < count; ++i)
        {
            const int along = i % (2 * top), step = along <= top ? along : 2 * top - along;
            for (int hand : { 1, 0 })           // the lower note first
            {
                const auto& f = hand == 0 ? right : left;
                const int inOctave[] { f.root, f.third, f.fifth };
                Note n { pitch - 12 * hand + 12 * (step / 3) + steps[step % 3], i * beats, i == count - 1 ? 4.0 : beats, hand };
                n.printed = step == 0 ? f.first : step == top ? f.last : inOctave[step % 3];
                n.channel = hand + 1;
                s.notes.push_back (n);
            }
        }
        // what each note is in the chord, for the badge
        const juce::String chord = key + (minor ? "m" : "");
        const int places[] { fifths, fifths + (minor ? -3 : 4), fifths + 1 };
        const char* const parts[] { "root", "3rd", "5th" };
        for (int i = 0; i < 3; ++i)
            s.noteRoles[(pitch + steps[i]) % 12] = { 0, chord, {}, ChordExercise::noteName (places[i]) + " is the " + parts[i] };
        s.length = 16;
        s.prepareSections();
        s.updateFingering();
        return s;
    }

    // Major, then minor, each starting with the keys that have the fewest sharps and flats.
    // The fingers follow the charts of Robert Kelley and the University of Miami (see CLAUDE.md).
    static const std::vector<Arpeggio>& all()
    {
        static const std::vector<Arpeggio> list = []
        {
            const Fingers rightWhite { 1, 2, 3, 1, 5 }, rightBlack { 4, 1, 2, 2, 4 }, rightBbMinor { 2, 3, 1, 2, 2 },
                          leftWhite { 1, 4, 2, 5, 1 }, leftWide { 1, 3, 2, 5, 1 }, leftBlack { 2, 1, 4, 2, 2 }, leftBb { 3, 2, 1, 3, 3 };
            std::vector<Arpeggio> out;
            for (auto kind : { Scale::major, Scale::naturalMinor })
                for (auto& s : Scale::all())
                {
                    if (s.kind != kind) continue;
                    const bool isMinor = kind != Scale::major;
                    const juce::String k (s.key.name);
                    const auto among = [&] (std::initializer_list<const char*> keys) { for (auto* one : keys) if (k == one) return true; return false; };
                    Arpeggio a { k, s.signature(), s.key.pitch, s.key.sharps + (isMinor ? 3 : 0), isMinor, rightWhite, leftWhite };
                    if (isMinor)
                    {
                        if (among ({ "F#", "C#", "G#" })) { a.right = rightBlack; a.left = leftBlack; }
                        if (k == "Bb")                    { a.right = rightBbMinor; a.left = leftBb; }
                    }
                    else
                    {
                        if (among ({ "D", "A", "E", "B", "Gb" })) a.left = leftWide;
                        if (among ({ "Eb", "Ab", "Db" }))         { a.right = rightBlack; a.left = leftBlack; }
                        if (k == "Bb")                            { a.right = rightBlack; a.left = leftBb; }
                    }
                    out.push_back (a);
                }
            return out;
        }();
        return list;
    }
};
