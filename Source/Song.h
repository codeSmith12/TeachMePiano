// Song data and the music logic. No UI here, so a plugin version can reuse it.
#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <algorithm>
#include <vector>
#include "Fingering.h"

struct Section { double start; juce::String name; };

// Guess hands for a one-track file: a beam search that follows where each hand has been.
inline void autoSplit (std::vector<Note>& notes)
{
    struct Hand { double pos, last, lo, hi; };
    struct State { double cost; Hand left, right; int split; int parent; };

    std::vector<std::pair<size_t, size_t>> chords;       // [first, last) into notes
    for (size_t i = 0; i < notes.size();)
    {
        size_t j = i + 1;
        while (j < notes.size() && notes[j].start - notes[i].start <= 0.05) ++j;
        std::sort (notes.begin() + (long) i, notes.begin() + (long) j,
                   [] (const Note& a, const Note& b) { return a.pitch < b.pitch; });
        chords.push_back ({ i, j });
        i = j;
    }

    auto play = [&notes] (Hand& h, size_t from, size_t to, double time, double home) -> double
    {
        if (from == to) return 0.0;
        const double lo = notes[from].pitch, hi = notes[to - 1].pitch, mid = (lo + hi) / 2;
        const double since = time - h.last;
        double cost = 0;
        if (hi - lo > 12)  cost += (hi - lo - 12) * 3;
        if (to - from > 5) cost += double (to - from - 5) * 20;
        cost += std::max (0.0, std::abs (mid - h.pos) - 4) * 0.25 / std::sqrt (std::max (0.25, since));
        if (since < 1) cost += std::max (0.0, std::max (hi, h.hi) - std::min (lo, h.lo) - 12) * 0.4;
        cost += std::abs (mid - home) * 0.04;
        const double drift = (mid - h.pos) * 0.5;
        h = { mid, time, since >= 1 ? lo : std::min (lo, h.lo + drift),
                         since >= 1 ? hi : std::max (hi, h.hi + drift) };
        return cost;
    };

    std::vector<std::vector<State>> history;
    std::vector<State> beam { { 0, { 46, -99, 46, 46 }, { 70, -99, 70, 70 }, 0, -1 } };

    for (auto [first, last] : chords)
    {
        std::vector<State> next;
        for (size_t b = 0; b < beam.size(); ++b)
            for (size_t k = first; k <= last; ++k)       // notes below k go to the left hand
            {
                State s = beam[b];
                s.cost += play (s.left, first, k, notes[first].start, 48);
                s.cost += play (s.right, k, last, notes[first].start, 72);
                s.cost += std::max (0.0, s.left.pos - s.right.pos + 3) * 0.6;
                s.split = (int) k;
                s.parent = (int) b;
                next.push_back (s);
            }
        std::stable_sort (next.begin(), next.end(), [] (const State& a, const State& b) { return a.cost < b.cost; });
        if (next.size() > 120) next.resize (120);
        history.push_back (next);
        beam = next;
    }

    for (int c = (int) chords.size() - 1, s = 0; c >= 0; --c)
    {
        const State& st = history[(size_t) c][(size_t) s];
        for (size_t i = chords[(size_t) c].first; i < chords[(size_t) c].second; ++i)
            notes[i].hand = (int) i < st.split ? 1 : 0;
        s = st.parent;
    }
}

struct Song
{
    std::vector<Note> notes;
    std::vector<Section> sections;
    std::vector<Chord> chords[2];                // for each hand, set by updateFingering
    juce::String name;
    double bpm = 100, length = 0;
    int beatsPerBar = 4;
    bool guessedHands = false;

    bool load (juce::InputStream& in, const juce::String& title)
    {
        juce::MidiFile file;
        if (! file.readFrom (in) || file.getTimeFormat() <= 0) return false;
        const double ticks = file.getTimeFormat();

        Song s;
        s.name = title;
        std::vector<std::vector<Note>> parts;
        bool haveTempo = false;

        for (int t = 0; t < file.getNumTracks(); ++t)
        {
            juce::MidiMessageSequence track (*file.getTrack (t));
            track.updateMatchedPairs();
            std::vector<Note> part;
            for (auto* e : track)
            {
                const auto& m = e->message;
                const double beat = m.getTimeStamp() / ticks;
                if (m.isTempoMetaEvent() && ! haveTempo)
                {
                    s.bpm = 60.0 / m.getTempoSecondsPerQuarterNote();
                    haveTempo = true;                    // one tempo per song for now
                }
                else if (m.isTimeSignatureMetaEvent())
                {
                    int num = 4, den = 4;
                    m.getTimeSignatureInfo (num, den);
                    s.beatsPerBar = juce::jmax (1, num * 4 / juce::jmax (1, den));
                }
                else if (m.isTextMetaEvent() && m.getMetaEventType() == 6)
                    s.sections.push_back ({ beat, m.getTextFromTextMetaEvent() });
                else if (m.isNoteOn() && m.getChannel() != 10 && e->noteOffObject != nullptr)   // 10 = drums
                    part.push_back ({ m.getNoteNumber(), beat,
                                      e->noteOffObject->message.getTimeStamp() / ticks - beat, 0 });
            }
            if (! part.empty()) parts.push_back (std::move (part));
        }
        if (parts.empty()) return false;

        auto byTime = [] (const Note& a, const Note& b) { return a.start != b.start ? a.start < b.start : a.pitch < b.pitch; };

        if (parts.size() > 1)
        {
            // the two busiest tracks are the hands; the higher one is the right hand
            std::stable_sort (parts.begin(), parts.end(), [] (auto& a, auto& b) { return a.size() > b.size(); });
            parts.resize (2);
            auto average = [] (const std::vector<Note>& p) { double sum = 0; for (auto& n : p) sum += n.pitch; return sum / (double) p.size(); };
            if (average (parts[0]) < average (parts[1])) std::swap (parts[0], parts[1]);
            for (int h = 0; h < 2; ++h)
                for (auto n : parts[(size_t) h]) { n.hand = h; s.notes.push_back (n); }
            std::stable_sort (s.notes.begin(), s.notes.end(), byTime);
        }
        else
        {
            s.notes = parts[0];
            std::stable_sort (s.notes.begin(), s.notes.end(), byTime);
            autoSplit (s.notes);
            s.guessedHands = true;
            std::stable_sort (s.notes.begin(), s.notes.end(), byTime);
        }

        for (auto& n : s.notes) s.length = juce::jmax (s.length, n.start + n.length);
        s.prepareSections();
        s.updateFingering();
        *this = std::move (s);
        return true;
    }

    // call again after changing which hand plays a note
    void updateFingering()
    {
        for (int h = 0; h < 2; ++h) chords[h] = fingerHand (notes, h);
    }

    double lengthInBars() const { return std::ceil (length / beatsPerBar - 0.001); }

    // Tidies the file's markers. Without useful ones, makes sections of 8 bars, or longer in long songs.
    void prepareSections()
    {
        std::stable_sort (sections.begin(), sections.end(), [] (auto& a, auto& b) { return a.start < b.start; });
        std::vector<Section> tidy;
        for (auto& m : sections)
            if (m.name.trim().isNotEmpty() && m.start < length && (tidy.empty() || m.start > tidy.back().start + 0.01))
                tidy.push_back ({ m.start, m.name.trim() });
        sections.clear();
        if (tidy.size() >= 2 && tidy.size() <= 40)
        {
            if (! notes.empty() && notes[0].start < tidy[0].start - 0.01) sections.push_back ({ 0, "Start" });
            sections.insert (sections.end(), tidy.begin(), tidy.end());
            return;
        }
        const int bars = juce::jmax (1, (int) lengthInBars());
        int size = 8;
        while (bars > size * 24) size *= 2;
        for (int b = 0; b < bars; b += size)
        {
            const int last = juce::jmin (bars, b + size);
            sections.push_back ({ (double) b * beatsPerBar, last == b + 1 ? "Bar " + juce::String (last)
                                                                        : "Bars " + juce::String (b + 1) + "-" + juce::String (last) });
        }
    }

    // the section playing at this beat, or -1 before the first one
    int sectionAt (double beat) const
    {
        int found = -1;
        for (size_t i = 0; i < sections.size(); ++i) if (sections[i].start <= beat + 0.01) found = (int) i;
        return found;
    }

    double sectionEnd (int i) const
    {
        return i + 1 < (int) sections.size() ? sections[(size_t) i + 1].start : lengthInBars() * beatsPerBar;
    }
};
