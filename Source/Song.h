// Song data and the music logic. No UI here, so a plugin version can reuse it.
#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <algorithm>
#include <map>
#include <set>
#include <vector>
#include "Fingering.h"
#include "HandFiles.h"

struct Tempo { double start, bpm; };
struct Section { double start; juce::String name; bool automatic = false; };      // automatic: named after its bars
struct ChordName { double start; juce::String name, numeral, detail; };      // numeral: its number in the key, such as IV, or empty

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

struct Pedal { double down, up; };           // in beats

struct Song
{
    std::vector<Note> notes;
    std::vector<Section> sections;
    std::vector<Chord> chords[2];                // for each hand, set by updateFingering
    std::vector<ChordName> chordNames;          // shown beside the notes, for chord exercises
    std::map<int, ChordName> noteRoles;         // for arpeggios: what each note (0 is C, 11 is B) is in the chord
    std::vector<Tempo> tempos;                  // changes after the start, in order; bpm is the first
    std::map<int, std::vector<Pedal>> pedalsOf; // the same for each channel
    std::vector<Pedal> pedals;                  // when the sustain pedal is held, in order, not overlapping
    juce::String name;
    double bpm = 100, length = 0;
    double beatsPerBar = 4;                     // in quarter notes, so 1.5 for 3/8
    int timeBottom = 0;                         // the lower number of the time signature, 0 if not known
    int sharps = 99;                            // of the key signature, below 0 for flats, 99 if not known
    bool guessedHands = false;

    // onlyNotes: quickly, without working out hands, fingers, pedal and sections
    bool load (juce::InputStream& in, const juce::String& title, bool onlyNotes = false)
    {
        juce::MidiFile file;
        if (! file.readFrom (in, false) || file.getTimeFormat() <= 0) return false;
        const double ticks = file.getTimeFormat();

        Song s;
        s.name = title;
        struct Part { std::vector<Note> notes; juce::String name; };
        std::vector<Part> parts;
        bool haveTempo = false;
        std::map<int, std::vector<std::pair<double, bool>>> pedalMoves;     // by channel: when, and whether it went down

        for (int t = 0; t < file.getNumTracks(); ++t)
        {
            juce::MidiMessageSequence track (*file.getTrack (t));
            const auto ends = endsOf (track);
            std::map<int, size_t> played;                                   // how many notes of each key so far
            track.updateMatchedPairs();
            std::vector<Note> part;
            juce::String trackName;
            std::vector<std::pair<double, std::pair<int, int>>> printed;    // fingers from the score: when, pitch, finger
            for (auto* e : track)
            {
                const auto& m = e->message;
                const double beat = m.getTimeStamp() / ticks;
                if (m.isTempoMetaEvent())
                {
                    const double bpm = juce::jlimit (5.0, 1000.0, 60.0 / juce::jmax (0.001, m.getTempoSecondsPerQuarterNote()));
                    if (! haveTempo) s.bpm = bpm;
                    else s.tempos.push_back ({ beat, bpm });
                    haveTempo = true;
                }
                else if (m.isTimeSignatureMetaEvent())
                {
                    int num = 4, den = 4;
                    m.getTimeSignatureInfo (num, den);
                    s.beatsPerBar = juce::jmax (0.25, num * 4.0 / juce::jmax (1, den));
                    s.timeBottom = juce::jmax (1, den);
                }
                else if (m.isKeySignatureMetaEvent()) { if (s.sharps == 99) s.sharps = m.getKeySignatureNumberOfSharpsOrFlats(); }
                else if (m.isTextMetaEvent() && m.getMetaEventType() == 1 && m.getTextFromTextMetaEvent().startsWith ("finger "))
                {
                    // written by Songs/convert_classics.pl: finger, pitch, number
                    const auto words = juce::StringArray::fromTokens (m.getTextFromTextMetaEvent(), " ", {});
                    const int finger = words[2].getIntValue();
                    if (finger >= 1 && finger <= 5) printed.push_back ({ beat, { words[1].getIntValue(), finger } });
                }
                else if (m.isTrackNameEvent())
                    trackName = m.getTextFromTextMetaEvent();
                else if (m.isTextMetaEvent() && m.getMetaEventType() == 6)
                    s.sections.push_back ({ beat, m.getTextFromTextMetaEvent() });
                else if (m.isSustainPedalOn() || m.isSustainPedalOff())
                    pedalMoves[m.getChannel()].push_back ({ beat, m.isSustainPedalOn() });
                else if (m.isNoteOn() && m.getChannel() != 10 && e->noteOffObject != nullptr)   // 10 = drums
                {
                    Note n { m.getNoteNumber(), beat,
                             e->noteOffObject->message.getTimeStamp() / ticks - beat, 0, 0, m.getChannel() };
                    const auto own = ends.find (keyOf (m));
                    if (own != ends.end())
                        if (const double end = own->second[played[own->first]++] / ticks; end > beat) n.length = end - beat;
                    const float v = m.getFloatVelocity();
                    if (v > 0.0f) n.velocity = v;
                    part.push_back (n);
                }
            }
            // both lists are in order of time
            size_t from = 0;
            for (auto& [when, what] : printed)
            {
                while (from < part.size() && part[from].start < when - 0.01) ++from;
                for (size_t i = from; i < part.size() && part[i].start < when + 0.01; ++i)
                    if (part[i].pitch == what.first) part[i].printed = what.second;
            }
            if (! part.empty()) parts.push_back ({ std::move (part), trackName });
        }
        if (parts.empty()) return false;
        std::stable_sort (s.tempos.begin(), s.tempos.end(), [] (auto& a, auto& b) { return a.start < b.start; });

        auto byTime = [] (const Note& a, const Note& b) { return a.start != b.start ? a.start < b.start : a.pitch < b.pitch; };

        if (parts.size() > 1)
        {
            // the two busiest tracks are the hands; their names can tell which is which, or else the higher one is the right hand
            std::stable_sort (parts.begin(), parts.end(), [] (auto& a, auto& b) { return a.notes.size() > b.notes.size(); });
            parts.resize (2);
            auto average = [] (const Part& p) { double sum = 0; for (auto& n : p.notes) sum += n.pitch; return sum / (double) p.notes.size(); };
            const int left = HandNames::find (parts[0].name, parts[1].name).left;
            if (left == 0 || (left < 0 && average (parts[0]) < average (parts[1]))) std::swap (parts[0], parts[1]);
            for (int h = 0; h < 2; ++h)
                for (auto n : parts[(size_t) h].notes) { n.hand = h; s.notes.push_back (n); }
            std::stable_sort (s.notes.begin(), s.notes.end(), byTime);
        }
        else
        {
            s.notes = parts[0].notes;
            std::stable_sort (s.notes.begin(), s.notes.end(), byTime);
            if (! onlyNotes) autoSplit (s.notes);
            s.guessedHands = true;
            std::stable_sort (s.notes.begin(), s.notes.end(), byTime);
        }

        for (auto& n : s.notes) s.length = juce::jmax (s.length, n.start + n.length);
        if (! onlyNotes)
        {
            s.applyPedal (pedalMoves);
            s.prepareSections();
            s.updateFingering();
        }
        *this = std::move (s);
        return true;
    }

    static int keyOf (const juce::MidiMessage& m) { return m.getChannel() * 128 + m.getNoteNumber(); }

    // When each note of a key ends, for keys that are struck again just before they are let go: the first release belongs to the first
    // note. JUCE (also in MidiFile::readFrom, unless told not to) gives it to both, which leaves the second one too short to see. Without a release for every note, JUCE's way is better.
    static std::map<int, std::vector<double>> endsOf (const juce::MidiMessageSequence& track)
    {
        struct Key { std::vector<double> starts, ends; bool odd = false; };
        std::map<int, Key> keys;
        for (auto* e : track)
        {
            const auto& m = e->message;
            if (m.isNoteOn()) keys[keyOf (m)].starts.push_back (m.getTimeStamp());
            else if (m.isNoteOff())
            {
                auto& k = keys[keyOf (m)];
                if (k.ends.size() < k.starts.size()) k.ends.push_back (m.getTimeStamp());
                else k.odd = true;
            }
        }
        std::map<int, std::vector<double>> found;
        for (auto& [key, k] : keys)
        {
            if (k.odd || k.ends.size() != k.starts.size()) continue;
            for (size_t i = 0; i + 1 < k.ends.size(); ++i) k.ends[i] = juce::jmin (k.ends[i], k.starts[i + 1]);
            found[key] = std::move (k.ends);
        }
        return found;
    }

    // Works out when the pedal is held, and how long it keeps each note sounding.
    void applyPedal (std::map<int, std::vector<std::pair<double, bool>>>& moves)
    {
        const double end = length + 0.9;        // the song stops soon after this
        auto& held = pedalsOf;
        held.clear();
        for (auto& [channel, list] : moves)
        {
            std::stable_sort (list.begin(), list.end(), [] (auto& a, auto& b) { return a.first < b.first; });
            double down = -1;
            const auto add = [&, c = channel] (double up) { if (down >= 0 && up > down) held[c].push_back ({ down, up }); down = -1; };
            for (auto& [beat, pressed] : list)
            {
                if (! pressed) add (juce::jmin (beat, end));
                else if (down < 0) down = beat;
            }
            add (end);
        }

        // the pedals of the channels that are played, joined together
        std::set<int> played;
        for (auto& n : notes) played.insert (n.channel);
        pedals.clear();
        for (int c : played) pedals.insert (pedals.end(), held[c].begin(), held[c].end());
        std::sort (pedals.begin(), pedals.end(), [] (auto& a, auto& b) { return a.down < b.down; });
        std::vector<Pedal> joined;
        for (auto& p : pedals)
            if (! joined.empty() && p.down < joined.back().up) joined.back().up = juce::jmax (joined.back().up, p.up);
            else joined.push_back (p);
        pedals = std::move (joined);
        ringNotes();
    }

    // call again after changing the notes
    void ringNotes()
    {
        // A channel without a pedal of its own shares the others': often each hand has a channel,
        // but the pedal is only in one. A note stops ringing when its key is played again.
        double nextStart[128];
        std::fill (std::begin (nextStart), std::end (nextStart), 1e9);
        for (auto n = notes.rbegin(); n != notes.rend(); ++n)
        {
            const auto own = pedalsOf.find (n->channel);
            const auto& mine = own == pedalsOf.end() || own->second.empty() ? pedals : own->second;
            const double release = n->start + n->length;
            auto p = std::lower_bound (mine.begin(), mine.end(), release, [] (const Pedal& a, double beat) { return a.up <= beat; });
            n->ring = p != mine.end() && p->down < release ? juce::jmin (p->up, nextStart[n->pitch]) - n->start : 0.0;
            if (n->ring <= n->length) n->ring = 0;
            nextStart[n->pitch] = juce::jmin (nextStart[n->pitch], n->start);
        }
    }

    bool isPedalDown (double beat) const
    {
        for (auto& p : pedals) if (p.down <= beat && beat < p.up) return true;
        return false;
    }

    // call again after changing which hand plays a note
    void updateFingering()
    {
        for (int h = 0; h < 2; ++h) chords[h] = fingerHand (notes, h, [this] (double beat) { return 60 / bpmAt (beat); });
    }

    double bpmAt (double beat) const
    {
        double now = bpm;
        for (auto& t : tempos) { if (t.start > beat + 0.001) break; now = t.bpm; }
        return now;
    }

    // how far apart the metronome clicks: quarter notes, unless they do not fit the bar
    double pulse() const
    {
        if (std::fmod (beatsPerBar, 1.0) == 0) return 1;
        return beatsPerBar > 1.5 && std::fmod (beatsPerBar, 1.5) == 0 ? 1.5 : 0.5;
    }

    // After changing the notes. fileLength: how long it was before any changes. The last section keeps a bar at least.
    void fitLength (double fileLength)
    {
        double end = 0;
        for (auto& n : notes) end = juce::jmax (end, n.start + n.length);
        length = juce::jmax (end, sections.empty() ? 0.0 : juce::jmin (fileLength, sections.back().start + beatsPerBar));
        nameAutomatic();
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
        for (int b = 0; b < bars; b += size) sections.push_back ({ (double) b * beatsPerBar, {}, true });
        nameAutomatic();
    }

    // "Bars 9-16", for the sections without a name of their own
    void nameAutomatic()
    {
        for (int i = 0; i < (int) sections.size(); ++i)
        {
            auto& s = sections[(size_t) i];
            if (! s.automatic) continue;
            const int first = (int) std::floor (s.start / beatsPerBar + 0.01) + 1;
            const int last = juce::jmax (first, (int) std::ceil (sectionEnd (i) / beatsPerBar - 0.01));
            s.name = first == last ? "Bar " + juce::String (last) : "Bars " + juce::String (first) + "-" + juce::String (last);
        }
    }

    // Your own changes to the sections. An empty name means that it is named after its bars.
    void setSection (double start, const juce::String& name)
    {
        const bool automatic = name.isEmpty();
        auto at = std::find_if (sections.begin(), sections.end(), [&] (auto& s) { return s.start > start - 0.02; });
        if (at != sections.end() && at->start < start + 0.02) { at->name = name; at->automatic = automatic; }
        else sections.insert (at, { start, name, automatic });
        nameAutomatic();
    }

    // The one before it gets its bars, or for the first the one after it.
    void removeSection (int i)
    {
        if (sections.size() < 2 || i < 0 || i >= (int) sections.size()) return;
        if (i == 0) sections[1].start = sections[0].start;
        sections.erase (sections.begin() + i);
        nameAutomatic();
    }

    // Leaves only those with a name, and the first, as something has to come before them.
    void removeAutomaticSections()
    {
        if (sections.empty()) return;
        sections.erase (std::remove_if (sections.begin() + 1, sections.end(), [] (auto& s) { return s.automatic; }), sections.end());
        nameAutomatic();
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
