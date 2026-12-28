// Joins two MIDI files, one for each hand, into one song. No UI here.
#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <memory>

// Two names that differ only in the hand, such as "Song left" and "Song right", or "Song LH" and "Song RH".
struct HandNames
{
    int left = -1;                  // which of the two is the left hand, 0 or 1; -1 if the names do not tell
    juce::String song;              // the name without the hand, which can be empty

    static HandNames find (const juce::String& a, const juce::String& b)
    {
        for (int l = 0; l < 2; ++l)
        {
            const auto& left = l == 0 ? a : b;
            const auto& right = l == 0 ? b : a;
            for (auto [word, other] : { std::pair<const char*, const char*> { "left", "right" }, { "lh", "rh" }, { "l", "r" } })
            {
                const int size = (int) juce::String (word).length();
                for (int at = left.indexOfIgnoreCase (word); at >= 0; at = left.indexOfIgnoreCase (at + 1, word))
                {
                    const auto before = left.substring (0, at), after = left.substring (at + size);
                    // the short ones have to stand alone
                    if (size < 3 && (juce::CharacterFunctions::isLetter (before.getLastCharacter())
                                     || juce::CharacterFunctions::isLetter (after[0]))) continue;
                    if ((before + other + after).equalsIgnoreCase (right)) return { l, without (before, after) };
                }
            }
        }
        return {};
    }

private:
    static juce::String without (const juce::String& before, juce::String after)
    {
        const juce::String gaps (" -_.,");
        const auto rest = after.trimCharactersAtStart (gaps);
        if (rest.startsWithIgnoreCase ("hand") && ! juce::CharacterFunctions::isLetter (rest[4])) after = rest.substring (4);
        auto name = before.trimCharactersAtEnd (gaps) + " " + after.trimCharactersAtStart (gaps);
        name = name.replace ("( )", "").replace ("[ ]", "").replace ("()", "").replace ("[]", "");
        return name.trimCharactersAtStart (gaps).trimCharactersAtEnd (gaps);
    }
};

struct HandFiles
{
    juce::File files[2];
    HandNames names;

    HandFiles (const juce::File& a, const juce::File& b)
        : files { a, b }, names (HandNames::find (a.getFileNameWithoutExtension(), b.getFileNameWithoutExtension()))
    {
        // always in the same order, whichever was picked first: the right hand, or else by name
        if (namesMatch() ? names.left == 0 : b.getFileName().compareNatural (a.getFileName()) < 0) std::swap (files[0], files[1]);
        if (namesMatch()) names.left = 1;
    }

    bool namesMatch() const { return names.left >= 0; }

    // both files' places, one on each line
    juce::String paths() const { return files[0].getFullPathName() + "\n" + files[1].getFullPathName(); }

    juce::String title() const
    {
        if (names.song.isNotEmpty()) return names.song;
        if (namesMatch()) return files[0].getParentDirectory().getFileName();       // just "left" and "right"
        return files[0].getFileNameWithoutExtension() + " + " + files[1].getFileNameWithoutExtension();
    }

    // Writes one MIDI file with a track for each hand. If the names do not tell which hand is which,
    // the tracks have no names and Song::load takes the higher one as the right hand.
    bool join (juce::OutputStream& out) const
    {
        juce::MidiFile in[2];
        int ticks = 0;
        for (int i = 0; i < 2; ++i)
        {
            juce::FileInputStream stream (files[i]);
            if (! stream.openedOk() || ! in[i].readFrom (stream, false) || in[i].getTimeFormat() <= 0) return false;
            ticks = juce::jmax (ticks, (int) in[i].getTimeFormat());
        }

        juce::MidiMessageSequence timing, hands[2];
        bool haveTempo = false, haveBar = false, haveMarkers = false;
        for (int i = 0; i < 2; ++i)
        {
            const double scale = ticks / (double) in[i].getTimeFormat();
            bool tempo = false, bar = false, markers = false, notes = false;
            for (int t = 0; t < in[i].getNumTracks(); ++t)
                for (auto* e : *in[i].getTrack (t))
                {
                    auto m = e->message;
                    m.setTimeStamp (std::round (m.getTimeStamp() * scale));
                    // both files usually repeat these, so take each kind from the first file that has it
                    if (m.isTempoMetaEvent())              { tempo = true;   if (! haveTempo) timing.addEvent (m); }
                    else if (m.isTimeSignatureMetaEvent()) { bar = true;     if (! haveBar) timing.addEvent (m); }
                    else if (m.isMetaEvent() && m.getMetaEventType() == 6) { markers = true; if (! haveMarkers) timing.addEvent (m); }
                    else if (m.isMetaEvent() && m.getMetaEventType() != 1) continue;     // 1 = text, which can hold fingers
                    else if (m.getChannel() == 10) continue;                             // drums
                    else
                    {
                        // a channel for each hand, so that their pedals stay apart
                        if (m.getChannel() > 0) m.setChannel (i + 1);
                        notes = notes || m.isNoteOn();
                        hands[i].addEvent (m);
                    }
                }
            if (! notes) return false;
            haveTempo = haveTempo || tempo;
            haveBar = haveBar || bar;
            haveMarkers = haveMarkers || markers;
        }

        juce::MidiFile joined;
        joined.setTicksPerQuarterNote (ticks);
        joined.addTrack (timing);
        for (int i = 0; i < 2; ++i)
        {
            juce::MidiMessageSequence track;
            if (namesMatch()) track.addEvent (juce::MidiMessage::textMetaEvent (3, names.left == i ? "Left hand" : "Right hand"));
            track.addSequence (hands[i], 0);
            joined.addTrack (track);
        }
        return joined.writeTo (out);
    }
};
