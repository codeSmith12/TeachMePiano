// Chords to practice, made as songs with the usual textbook fingerings. No UI here.
#pragma once
#include "Scales.h"

struct ChordExercise
{
    enum Kind { inversions, cadence, pop, jazz };     // pop: I-V-vi-IV, jazz: ii7-V7-Imaj7

    // key: the note it starts on (right hand). fifths: the key note's place in the circle of fifths, with C at 0
    juce::String key, signature;
    int pitch = 60, fifths = 0;
    bool minor = false;
    Kind kind = inversions;
    int seventh = 0;                            // for inversions of a 7th chord: how far the 7th is above the root, 9 (diminished), 10 or 11
    bool ninth = false;                         // with a 9th: the left hand plays the root and the right hand the 3rd, 5th, 7th and 9th

    bool hasSevenths() const { return seventh != 0 || kind == jazz; }

    // What follows the root in the name of a chord: C, Cm, C7, Cmaj7, Cm7, Cdim7, C9, Cmaj9, Cm9
    static juce::String suffix (bool isMinor, int seventh, bool withNinth = false)
    {
        if (withNinth) return suffix (isMinor, seventh).replace ("7", "9");
        if (seventh == 9) return "dim7";
        return juce::String (isMinor ? "m" : "") + (seventh == 11 ? "maj7" : seventh == 10 ? "7" : "");
    }
    // The key signature with this many fifths up from C.
    static juce::String signatureOf (int n)
    {
        return n == 0 ? juce::String ("no sharps or flats") : juce::String (std::abs (n)) + (n > 0 ? " sharp" : " flat") + (std::abs (n) == 1 ? "" : "s");
    }

    juce::String name() const
    {
        if (seventh != 0) return key + suffix (minor, seventh, ninth) + (ninth ? " chord, root in the left hand" : " chord, inversions");
        if (kind == jazz) return key + (ninth ? " major chords, ii9-V9-Imaj9" : " major chords, ii7-V7-Imaj7");
        return key + (minor ? " minor" : " major")
             + (kind == inversions ? " chord, inversions" : kind == pop ? " chords, I-V-vi-IV" : minor ? " chords, i-iv-V-i" : " chords, I-IV-V-I");
    }

    // The name of a note from its place in the circle of fifths: 0 is C, 1 is G, -1 is F, 6 is F#, -6 is Gb.
    static juce::String noteName (int fifths)
    {
        const int place = fifths + 1, letter = ((place % 7) + 7) % 7, signs = (place - letter) / 7;
        return juce::String::charToString ("FCGDAEB"[letter]) + juce::String::repeatedString (signs > 0 ? "#" : "b", std::abs (signs));
    }

    // How far the 5th and 7th are from the root in the circle of fifths.
    static int fifthPlace (int seventh)   { return seventh == 9 ? -6 : 1; }
    static int seventhPlace (int seventh) { return seventh == 11 ? 5 : seventh == 10 ? -2 : -9; }

    // A chord of three notes, or four with a 7th. position: 0 with its root at the bottom, 1 and up are its inversions.
    // With a 9th: the four notes of the right hand, with the 3rd at the bottom in position 0
    struct Chord
    {
        int root, fifths;               // root: the pitch of the root, which is above the others in an inversion below it
        bool minor;
        int position;
        double start, length;
        int seventh = 0;
        bool ninth = false;
        std::vector<int> notes {};      // from the lowest

        juce::String name() const
        {
            if (ninth) return noteName (fifths) + suffix (minor, seventh, true);        // its root is always the lowest note
            const int bass = position == 0 ? fifths : position == 2 ? fifths + fifthPlace (seventh) : position == 3 ? fifths + seventhPlace (seventh) : fifths + (minor ? -3 : 4);
            return noteName (fifths) + suffix (minor, seventh) + (position == 0 ? juce::String() : "/" + noteName (bass));
        }
        void build()
        {
            notes = { root, root + (minor ? 3 : 4), root + (seventh == 9 ? 6 : 7) };
            if (seventh != 0) notes.push_back (root + seventh);
            if (ninth)
            {
                notes.push_back (root + 14);
                notes.erase (notes.begin());
            }
            for (int i = 0; i < position; ++i)          // the lowest goes to the top
            {
                notes.push_back (notes.front() + 12);
                notes.erase (notes.begin());
            }
        }
    };

    std::vector<Chord> chords() const
    {
        std::vector<Chord> out;
        double at = 0;
        const auto add = [&] (int root, int place, bool isMinor, int position, double length, int with = 0)
        {
            Chord t { root, place, isMinor, position, at, length, with, ninth };
            t.build();
            out.push_back (t);
            at += length;
        };
        if (kind == inversions)
        {
            // up to the same chord an octave higher and back down, in 4 bars, or 5 with a 7th
            const int count = seventh != 0 ? 4 : 3;
            for (int i = 0; i <= 2 * count; ++i)
            {
                const int step = i <= count ? i : 2 * count - i;
                add (pitch + 12 * (step / count), fifths, minor, step % count, i == 2 * count ? 4 : 2, seventh);
            }
            return out;
        }
        if (kind == jazz)
        {
            // Only two fingers move from one to the next: D F A C, D F G B, C E G B, or with 9ths F A C E, F A B D, E G B D.
            add (pitch + 2, fifths + 2, true, 0, 4, 10);
            add (pitch + 7 - 12, fifths + 1, false, 2, 4, 10);
            add (pitch, fifths, false, 0, 8, 11);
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

    // Where a chord is in the key: 1 for the key's own chord, 2, 4, 5 or 6.
    int degree (const Chord& t) const
    {
        const int away = t.fifths - fifths;
        return away == -1 ? 4 : away == 1 ? 5 : away == 3 ? 6 : away == 2 ? 2 : 1;
    }

    // Capitals for major chords, small letters for minor ones.
    juce::String numeral (const Chord& t) const
    {
        const int d = degree (t);
        const juce::String text (d == 4 ? "IV" : d == 5 ? "V" : d == 6 ? "VI" : d == 2 ? "II" : "I");
        return (t.minor ? text.toLowerCase() : text) + suffix (false, t.seventh, t.ninth);
    }

    ChordName describe (const Chord& t) const
    {
        static const char* const positions[] { "root position", "1st inversion", "2nd inversion", "3rd inversion" };
        static const char* const lowest[] { "3rd at the bottom", "5th at the bottom", "7th at the bottom", "9th at the bottom" };
        if (kind == inversions && ninth) return { t.start, t.name(), {}, lowest[t.position] };
        if (kind == inversions) return { t.start, t.name(), {}, positions[t.position] };
        const int d = degree (t);
        return { t.start, t.name(), numeral (t), juce::String (d) + (d == 1 ? "st" : d == 2 ? "nd" : "th") + " chord of " + key + (minor ? " minor" : " major") };
    }

    // Both hands play the same chords, an octave apart. With a 9th the left hand has only the root.
    Song song() const
    {
        static const int right[3][3] = { { 1, 3, 5 }, { 1, 2, 5 }, { 1, 3, 5 } }, left[3][3] = { { 5, 3, 1 }, { 5, 3, 1 }, { 5, 2, 1 } };
        // with a 7th: neighbouring fingers where two notes of the chord are next to each other at the outside
        static const int right7[4][4] = { { 1, 2, 3, 5 }, { 1, 2, 4, 5 }, { 1, 2, 3, 5 }, { 1, 2, 3, 5 } }, left7[4][4] = { { 5, 3, 2, 1 }, { 5, 3, 2, 1 }, { 5, 3, 2, 1 }, { 5, 4, 2, 1 } };
        static const int leftRoot[] { 1, 5, 2 };            // for ii9-V9-Imaj9: down a 5th and up a 4th
        Song s;
        s.name = name();
        s.bpm = kind == inversions ? 60 : 80;
        s.sharps = juce::jlimit (-7, 7, minor ? fifths - 3 : seventh == 10 ? fifths - 1 : fifths);
        for (auto& t : chords())
        {
            if (t.ninth)
            {
                const int root = kind == jazz ? t.root - 12 : pitch - 12;           // stays where it is while the right hand moves
                Note n { root, t.start, t.length, 1 };
                n.printed = kind == jazz ? leftRoot[s.chordNames.size()] : 5;
                n.channel = 2;
                s.notes.push_back (n);
            }
            for (int hand : { 1, 0 })           // the lower notes first
                for (size_t i = 0; i < t.notes.size() && ! (t.ninth && hand == 1); ++i)
                {
                    const int shape = t.seventh == 9 ? 0 : t.position;               // a diminished 7th has the same steps in every position
                    Note n { t.notes[i] - 12 * hand, t.start, t.length, hand };
                    n.printed = t.seventh != 0 ? (hand == 0 ? right7 : left7)[shape][i] : (hand == 0 ? right : left)[t.position][i];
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
            // 7th chords: C7, Cmaj7 and Cm7, then ii7-V7-Imaj7. C7 belongs to the key of F, so it has that signature.
            for (int type : { 7, 11, 10 })
                for (auto& s : Scale::all())
                    if (s.kind == (type == 10 ? Scale::naturalMinor : Scale::major))
                        out.push_back ({ s.key.name, type == 7 ? signatureOf (s.key.sharps - 1) : s.signature(), s.key.pitch, s.key.sharps + (type == 10 ? 3 : 0), type == 10, inversions, type == 11 ? 11 : 10 });
            for (auto& s : Scale::all())
                if (s.kind == Scale::major) out.push_back ({ s.key.name, s.signature(), s.key.pitch, s.key.sharps, false, jazz });
            // Diminished 7ths, with the names that need the fewest flats and double flats
            struct Start { const char* name; int pitch, fifths; };
            for (auto& s : { Start { "C", 60, 0 }, { "G", 55, 1 }, { "F", 65, -1 }, { "D", 62, 2 }, { "A", 57, 3 }, { "E", 64, 4 }, { "B", 59, 5 }, { "F#", 66, 6 }, { "C#", 61, 7 }, { "G#", 56, 8 }, { "D#", 63, 9 }, { "A#", 58, 10 } })
                out.push_back ({ s.name, "minor 3rds all the way up", s.pitch, s.fifths, true, inversions, 9 });
            // The same as the 7th chords, with a 9th
            const auto sevenths = out;
            for (auto& c : sevenths)
                if (c.hasSevenths() && c.seventh != 9)
                {
                    out.push_back (c);
                    out.back().ninth = true;
                }
            return out;
        }();
        return list;
    }
};
