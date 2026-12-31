// Turns a song into written music: names of notes, note values, rests, ties, beams and accidentals. No drawing here, see SheetView.h.
// A MIDI file only has keys and times, so this is a reading of it: each hand is one voice, and a printed score can look different.
#pragma once
#include "Song.h"

struct Sheet
{
    static constexpr int beat = 48;                 // ticks in a quarter note: 16ths, 32nds and triplets all fit

    struct Name { int step, alter; };               // step: counted in white keys, 28 is middle C; alter: 1 for a sharp, -1 for a flat
    struct Head { size_t note; Name name; bool accidental = false, tied = false, ties = false; };        // tied: from the one before, ties: to the next
    struct Item
    {
        int at = 0, length = 0;                     // in ticks, from the start of the song
        int value = 2, dots = 0;                    // 0 whole, 1 half, 2 quarter, 3 eighth, 4 sixteenth...
        bool triplet = false, wholeBar = false;     // wholeBar: a rest for all of it
        std::vector<Head> heads;                    // from low to high; none for a rest
        int beam = -1;                              // the same for notes under one beam
        bool isRest() const { return heads.empty(); }
    };

    std::vector<Item> items[2];                     // for each hand, in order
    bool bassClef[2] { false, true };
    int bars = 0, barTicks = 4 * beat, sharps = 0, timeTop = 4, timeBottom = 4;
    double fit = 1;                                 // how much of it falls on the beats and their parts; below 0.7 it is played too freely to write down
    bool plain = false;                             // only notes: no bars, rests or time signature

    int middleStep (int hand) const { return bassClef[hand] ? 22 : 34; }       // the middle line: D3 or B4

    //==============================================================================
    static bool inKey (int pitch, int sharps) { return (1 << (((pitch % 12) * 7 + 120 - sharps + 1) % 12)) & 0x7f; }

    // In this key, a black key is F# or Gb: whichever is closer to the key.
    static Name nameOf (int pitch, int sharps)
    {
        // along the circle of fifths, C is 0 and G is 1
        int fifths = (pitch % 12) * 7 % 12;
        while (fifths > sharps + 8) fifths -= 12;
        while (fifths < sharps - 3) fifths += 12;
        static const int letters[7] { 3, 0, 4, 1, 5, 2, 6 };        // F C G D A E B
        const int place = fifths + 1, turn = (place + 70) / 7 - 10;
        const int letter = letters[place - 7 * turn];
        return { (pitch - turn) / 12 * 7 - 7 + letter, turn };
    }

    static juce::String text (Name n)
    {
        return juce::String::charToString ((juce::juce_wchar) "CDEFGAB"[n.step % 7]) + (n.alter > 0 ? juce::String::repeatedString ("#", n.alter) : juce::String::repeatedString ("b", -n.alter)) + juce::String (n.step / 7);
    }

    // The sharp or flat that the key signature gives to this line or space
    static int signatureOf (int step, int sharps)
    {
        static const int order[7] { 1, 3, 5, 0, 2, 4, 6 };          // when C D E F G A B get their sharp
        const int place = order[step % 7];
        return sharps > place ? 1 : -sharps > 6 - place ? -1 : 0;
    }

    // The key with the fewest notes outside it. What the file says counts, unless it clearly does not fit: many files say C.
    static int keyOf (const Song& song)
    {
        const auto outside = [&] (int k) { int n = 0; for (auto& x : song.notes) n += ! inKey (x.pitch, k); return n; };
        int best = 0, fewest = outside (0);
        for (int k : { -1, 1, -2, 2, -3, 3, -4, 4, -5, 5, -6 }) if (const int n = outside (k); n < fewest) { best = k; fewest = n; }
        if (song.sharps >= -7 && song.sharps <= 7 && outside (song.sharps) <= fewest + (int) song.notes.size() / 10) return song.sharps;
        return best;
    }

    //==============================================================================
    static Sheet write (const Song& song, bool plain = false)
    {
        Sheet s;
        s.plain = plain;
        s.sharps = plain && song.sharps <= 7 ? song.sharps : keyOf (song);
        s.barTicks = juce::jmax (beat / 4, juce::roundToInt (song.beatsPerBar * beat));
        s.timeBottom = song.timeBottom > 0 ? song.timeBottom : s.barTicks % beat == 0 ? 4 : 8;
        s.timeTop = juce::roundToInt (song.beatsPerBar * s.timeBottom / 4);
        const auto places = s.findPlaces (song);

        int end = 0;
        std::map<int, std::vector<size_t>> groups[2];
        for (size_t i = 0; i < song.notes.size(); ++i)
        {
            auto& g = groups[song.notes[i].hand == 1 ? 1 : 0][places[i]];
            if (std::none_of (g.begin(), g.end(), [&] (size_t k) { return song.notes[k].pitch == song.notes[i].pitch; })) g.push_back (i);
            end = juce::jmax (end, places[i] + 1);
        }
        s.bars = (end + s.barTicks - 1) / s.barTicks;
        const int all = s.bars * s.barTicks;

        for (int h = 0; h < 2; ++h)
        {
            double sum = 0, count = 0;
            for (auto& n : song.notes) if ((n.hand == 1) == (h == 1)) { sum += n.pitch; ++count; }
            if (! plain && count > 0) s.bassClef[h] = h == 1 ? sum / count < 62 : sum / count < 55;
            int done = 0;
            for (auto g = groups[h].begin(); g != groups[h].end(); ++g)
            {
                const auto after = std::next (g);
                const int next = after == groups[h].end() ? all : after->first;
                if (g->first > done) s.add (h, done, g->first - done, {}, song);
                double longest = 0;
                for (auto i : g->second) longest = juce::jmax (longest, song.notes[i].length * beat);
                const int length = lengthOf (longest, next - g->first, g->first % 12 != 0);
                std::sort (g->second.begin(), g->second.end(), [&] (size_t a, size_t b) { return song.notes[a].pitch < song.notes[b].pitch; });
                s.add (h, g->first, length, g->second, song);
                done = g->first + length;
            }
            if (done < all) s.add (h, done, all - done, {}, song);
            s.addAccidentals (h);
            s.addBeams (h);
        }
        return s;
    }

private:
    // Where each note belongs. For each beat, the simplest division that its notes fall on.
    std::vector<int> findPlaces (const Song& song)
    {
        std::map<int, std::vector<size_t>> beats;
        for (size_t i = 0; i < song.notes.size(); ++i) beats[(int) std::floor (song.notes[i].start + 0.05)].push_back (i);
        std::vector<int> out (song.notes.size());
        int off = 0;
        for (auto& [b, notes] : beats)
        {
            double least = 1e9;
            int chosen = 12;
            const auto error = [&, b = b] (size_t i, int grid) { const double t = (song.notes[i].start - b) * beat; return std::abs (t - std::round (t / grid) * grid); };
            for (int grid : { 48, 24, 12, 16, 8, 6 })
            {
                double worst = 0;
                for (auto i : notes) worst = juce::jmax (worst, error (i, grid));
                if (worst < least - 0.4) { least = worst; chosen = grid; }
                if (worst <= 1.5) break;
            }
            for (auto i : notes)
            {
                off += error (i, chosen) > 1.5;
                out[i] = juce::jmax (0, b * beat + juce::roundToInt ((song.notes[i].start - b) * beat / chosen) * chosen);
            }
        }
        fit = song.notes.empty() ? 1 : 1 - (double) off / (double) song.notes.size();
        return out;
    }

    // Notes are often let go a little early, which is not written as a rest.
    static int lengthOf (double held, int gap, bool triplet)
    {
        if (held >= gap * 0.85 || (gap <= beat && held >= gap * 0.4)) return gap;
        for (int v : { 6, 12, 24, 36, 48, 72, 96, 144, 192, 288, 384 })
        {
            if (triplet && v < beat) continue;
            if (v < held * 0.95) continue;
            return v >= gap || gap - v < 12 ? gap : v;
        }
        return gap;
    }

    bool isCompound() const { return timeBottom == 8 && timeTop % 3 == 0; }        // 6/8 has two beats of three eighths

    // How much of this can be one note or rest here.
    int pieceAt (int place, int left, bool rest) const
    {
        const int off = place % beat;
        if (off % 6 != 0 || left % 6 != 0)          // triplets
        {
            const int toBeat = beat - off;
            for (int v : { 32, 16, 8 }) if (v <= juce::jmin (left, toBeat)) return v;
            return juce::jmin (left, toBeat);
        }
        for (int v : { 192, 144, 96, 72, 48, 36, 24, 18, 12, 6 })
        {
            if (v > left) continue;
            const bool dotted = v == 144 || v == 72 || v == 36 || v == 18;
            if (isCompound())
            {
                const int in = place % 72;
                if (v == 144 ? place % 144 == 0 : v == 72 ? in == 0 : v != 192 && v != 96 && in + v <= 72 && place % juce::jmin (v, 24) == 0 && (! rest || ! dotted)) return v;
                continue;
            }
            if (rest) { if (! dotted && place % v == 0 && (v < 96 || barTicks % 96 == 0)) return v; continue; }
            if (off == 0 || (v == 48 && off == 24) || (v == 24 && off == 12)) return v;
            if (off + v <= beat && place % (dotted ? v / 3 : juce::jmin (v, 12)) == 0) return v;
        }
        return juce::jmin (left, 6);
    }

    static void setValue (Item& i)
    {
        struct Value { int length, value, dots; bool triplet; };
        static const Value all[] { { 192, 0, 0, false }, { 144, 1, 1, false }, { 96, 1, 0, false }, { 72, 2, 1, false }, { 48, 2, 0, false }, { 36, 3, 1, false }, { 24, 3, 0, false },
                                   { 18, 4, 1, false }, { 12, 4, 0, false }, { 6, 5, 0, false }, { 32, 2, 0, true }, { 16, 3, 0, true }, { 8, 4, 0, true } };
        const Value* best = &all[9];
        for (auto& v : all) if (std::abs (v.length - i.length) < std::abs (best->length - i.length)) best = &v;
        i.value = best->value;
        i.dots = best->dots;
        i.triplet = best->triplet;
    }

    // Adds a chord or a rest, in as many pieces as it takes to stay inside the bars and to show the beats.
    void add (int hand, int at, int length, const std::vector<size_t>& notes, const Song& song)
    {
        const bool rest = notes.empty();
        if (rest && plain) return;
        bool first = true;
        while (length > 0)
        {
            const int place = at % barTicks, inBar = juce::jmin (length, barTicks - place);
            Item i;
            i.at = at;
            i.wholeBar = rest && inBar == barTicks;
            i.length = i.wholeBar ? inBar : pieceAt (place, inBar, rest);
            setValue (i);
            at += i.length;
            length -= i.length;
            for (auto n : notes) i.heads.push_back ({ n, nameOf (song.notes[n].pitch, sharps), false, ! first, length > 0 });
            first = false;
            items[hand].push_back (std::move (i));
        }
    }

    // One is written when a note differs from the key signature, or from what was written before it in the bar.
    void addAccidentals (int hand)
    {
        std::map<int, int> now;
        int bar = -1;
        for (auto& i : items[hand])
        {
            if (const int b = i.at / barTicks; b != bar) { now.clear(); bar = b; }
            for (auto& h : i.heads)
            {
                const auto was = now.find (h.name.step);
                const int expected = was == now.end() ? signatureOf (h.name.step, sharps) : was->second;
                if (h.tied) continue;
                h.accidental = h.name.alter != expected;
                now[h.name.step] = h.name.alter;
            }
        }
    }

    void addBeams (int hand)
    {
        auto& list = items[hand];
        const int unit = isCompound() ? 72 : beat;
        const auto isShort = [] (const Item& i) { return ! i.isRest() && i.value >= 3; };
        const auto groupOf = [&] (const Item& i) { return i.at / barTicks * 1000 + i.at % barTicks / unit; };
        int group = 0;
        for (size_t i = 0; i < list.size();)
        {
            size_t j = i + 1;
            if (isShort (list[i])) while (j < list.size() && isShort (list[j]) && groupOf (list[j]) == groupOf (list[i])) ++j;
            if (j - i > 1) for (size_t k = i; k < j; ++k) list[k].beam = group;
            ++group;
            i = j;
        }
        // four eighths in half a bar are easier to read under one beam
        if (barTicks % 96 != 0) return;
        for (size_t i = 0; i + 3 < list.size(); ++i)
        {
            bool join = list[i].at % barTicks % 96 == 0;
            for (size_t k = i; k < i + 4; ++k) join = join && list[k].beam >= 0 && list[k].length == 24;
            if (join) for (size_t k = i; k < i + 4; ++k) list[k].beam = list[i].beam;
        }
    }
};
