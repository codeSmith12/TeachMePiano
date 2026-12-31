// Arpeggios to practice, made as songs with the usual textbook fingerings. No UI here.
#pragma once
#include "Chords.h"

struct Arpeggio
{
    // Fingers for the root, 3rd, 5th and 7th, which repeat in each octave. The first and last note can have their own.
    struct Fingers { int root, third, fifth, first, last, seventh = 0; };

    juce::String key, signature;
    int pitch = 60, fifths = 0;                 // the lowest note of the right hand, and its place in the circle of fifths
    bool minor = false;
    Fingers right {}, left {};
    int seventh = 0;                            // how far the 7th is above the root, 9 (diminished), 10 or 11, or 0 without one

    juce::String name() const { return seventh != 0 ? key + ChordExercise::suffix (minor, seventh) + " arpeggio" : key + (minor ? " minor arpeggio" : " major arpeggio"); }

    // Both hands, an octave apart, up and back down twice in 4 bars, or 5 with a 7th.
    Song song (int octaves) const
    {
        const int steps[] { 0, minor ? 3 : 4, seventh == 9 ? 6 : 7, seventh };
        const int size = seventh != 0 ? 4 : 3, top = size * octaves, count = 4 * top + 1;
        const double beats = (double) size / top;         // quarter notes in one octave, eighths in two
        Song s;
        s.name = name() + ", " + juce::String (octaves) + (octaves == 1 ? " octave" : " octaves");
        s.bpm = 60;
        s.sharps = juce::jlimit (-7, 7, minor ? fifths - 3 : seventh == 10 ? fifths - 1 : fifths);
        for (int i = 0; i < count; ++i)
        {
            const int along = i % (2 * top), step = along <= top ? along : 2 * top - along;
            for (int hand : { 1, 0 })           // the lower note first
            {
                const auto& f = hand == 0 ? right : left;
                const int inOctave[] { f.root, f.third, f.fifth, f.seventh };
                Note n { pitch - 12 * hand + 12 * (step / size) + steps[step % size], i * beats, i == count - 1 ? 4.0 : beats, hand };
                n.printed = step == 0 ? f.first : step == top ? f.last : inOctave[step % size];
                n.channel = hand + 1;
                s.notes.push_back (n);
            }
        }
        // what each note is in the chord, for the badge
        const juce::String chord = key + ChordExercise::suffix (minor, seventh);
        const int places[] { fifths, fifths + (minor ? -3 : 4), fifths + ChordExercise::fifthPlace (seventh), fifths + ChordExercise::seventhPlace (seventh) };
        const char* const parts[] { "root", "3rd", "5th", "7th" };
        for (int i = 0; i < size; ++i)
        {
            const auto note = ChordExercise::noteName (places[i]);
            const auto key2 = note.endsWith ("bb") ? " (" + juce::MidiMessage::getMidiNoteName (pitch + steps[i], true, false, 4) + ")" : juce::String();      // where to find it
            s.noteRoles[(pitch + steps[i]) % 12] = { 0, chord, {}, note + key2 + " is the " + parts[i] };
        }
        s.length = 4 * size + 4;
        s.prepareSections();
        s.updateFingering();
        return s;
    }

    // The usual rule for arpeggios with a 7th: 1 2 3 4 in each octave, with the thumb on the root if that is a white key.
    // From a black key it goes on the first white key on the way: up for the right hand, down for the left. This gives the fingers
    // of Fergus Black's guides for all C7 and Cdim7 kinds of chords (see CLAUDE.md), and the same rule is used for maj7 and m7.
    void setFingersWithSeventh()
    {
        const int steps[] { 0, minor ? 3 : 4, seventh == 9 ? 6 : 7, seventh };
        const auto white = [&] (int i) { return ! juce::MidiMessage::isMidiNoteBlack (pitch + steps[i]); };
        int up = 0, down = 0;                   // which note of the chord gets each thumb. All black keys: as if white
        if (! white (0))
        {
            for (int i = 3; i > 0; --i) if (white (i)) up = i;
            for (int i = 1; i < 4; ++i) if (white (i)) down = i;
        }
        const auto r = [up] (int i) { return (i - up + 4) % 4 + 1; };
        const auto l = [down] (int i) { return (down - i + 4) % 4 + 1; };
        right = { r (0), r (1), r (2), up == 0 ? 1 : up == 1 ? 2 : r (0), up == 0 ? 5 : r (0), r (3) };       // starting on 2 is easier than 4
        left  = { l (0), l (1), l (2), down == 0 ? 5 : l (0), l (0), l (3) };
    }

    // Major, then minor, then the ones with a 7th, each starting with the keys that have the fewest sharps and flats.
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
            for (auto& c : ChordExercise::all())
            {
                if (c.seventh == 0 || c.ninth) continue;
                Arpeggio a { c.key, c.signature, c.pitch, c.fifths, c.minor, {}, {}, c.seventh };
                a.setFingersWithSeventh();
                out.push_back (a);
            }
            return out;
        }();
        return list;
    }
};
