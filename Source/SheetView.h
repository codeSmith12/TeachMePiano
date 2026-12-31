// Draws written music on two staves. The symbols come from Bravura (Fonts/Bravura-OFL.txt).
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>
#include "BinaryData.h"
#include "Effects.h"
#include "Sheet.h"
#include "Theme.h"

// One unit is the distance between two lines. Every symbol is kept as an outline, with its own zero point.
struct MusicSymbols
{
    enum Symbol { brace = 0xe000, trebleClef = 0xe050, bassClef = 0xe062, time0 = 0xe080, wholeNote = 0xe0a2, halfNote = 0xe0a3, blackNote = 0xe0a4, dot = 0xe1e7,
                  flagUp = 0xe240, flagDown = 0xe241, flat = 0xe260, natural = 0xe261, sharp = 0xe262, doubleSharp = 0xe263, doubleFlat = 0xe264, wholeRest = 0xe4e3, triplet3 = 0xe883 };

    static const juce::Path& get (int symbol)
    {
        static std::map<int, juce::Path> made;
        auto& p = made[symbol];
        if (p.isEmpty())
        {
            static const auto face = juce::Typeface::createSystemTypefaceFor (BinaryData::Bravura_otf, (size_t) BinaryData::Bravura_otfSize);
            juce::GlyphArrangement a;
            a.addLineOfText (juce::Font (juce::FontOptions (face).withPointHeight (400.0f)), juce::String::charToString ((juce::juce_wchar) symbol), 0, 0);
            a.createPath (p);
            p.applyTransform (juce::AffineTransform::scale (0.01f));        // its height is four of these units
        }
        return p;
    }
};

// Where everything of one line of music goes: some bars, from left to right. In units, as above.
struct SheetLine
{
    int first = 0, last = 0;                                // bars, without the last
    float header = 0, width = 0;                            // of clef, key and time signature, and of all of it
    std::vector<std::pair<int, float>> columns;             // ticks and where they are, in order, with the end of the line
    std::vector<float> barLines;

    float xOf (double tick) const
    {
        if (columns.empty()) return header;
        if (tick <= columns.front().first) return columns.front().second;
        for (size_t i = 1; i < columns.size(); ++i)
            if (tick < columns[i].first)
            {
                const auto& a = columns[i - 1]; const auto& b = columns[i];
                return a.second + (b.second - a.second) * (float) ((tick - a.first) / juce::jmax (1, b.first - a.first));
            }
        return columns.back().second;
    }
};

class SheetView
{
public:
    // Colours for one drawing of it
    struct Look
    {
        juce::Colour lines, back, now;                      // now: behind the notes to play
        std::function<juce::Colour (size_t note)> note;     // transparent if it is hidden
    };

    // The staves, from the top line of the upper one: how much room is needed above, between and below
    struct Room { float above = 2.5f, between = 6, below = 2.5f; float height() const { return above + 4 + between + 4 + below; } };

    void setMusic (Sheet s)
    {
        sheet = std::move (s);
        room = {};
        const auto low = [&] (int h, const Sheet::Item& i) { return (float) (sheet.middleStep (h) - i.heads.front().name.step) * 0.5f - 2; };      // below the lowest line
        const auto high = [&] (int h, const Sheet::Item& i) { return (float) (i.heads.back().name.step - sheet.middleStep (h)) * 0.5f - 2; };
        float under = 0, over = 0;
        for (int h = 0; h < 2; ++h)
            for (auto& i : sheet.items[h])
            {
                if (i.isRest()) continue;
                if (h == 0) { room.above = juce::jmax (room.above, high (h, i) + 1.6f); under = juce::jmax (under, low (h, i)); }
                else { room.below = juce::jmax (room.below, low (h, i) + 1.6f); over = juce::jmax (over, high (h, i)); }
            }
        room.between = juce::jmax (room.between, juce::jmax (under, over) + 2.5f, under + over + 0.5f);
    }

    const Sheet& music() const { return sheet; }
    const Room& space() const { return room; }

    // overlap: the last bar of a line comes back at the start of the next, so that you always see what comes next
    std::vector<SheetLine> lines (float width, bool overlap) const
    {
        std::vector<SheetLine> out;
        for (int at = 0; at < sheet.bars;)
        {
            SheetLine line;
            line.first = at;
            line.width = width;
            line.header = headerWidth (at == 0);
            float used = line.header;
            std::vector<std::pair<int, float>> parts;           // each column with the room after it, or -1 for a bar line
            int end = at;
            while (end < sheet.bars)
            {
                const auto bar = columnsOf (end);
                float w = barPadding;
                for (auto& c : bar) w += c.second;
                if (end > at && used + w > width) break;
                used += w;
                parts.insert (parts.end(), bar.begin(), bar.end());
                parts.push_back ({ -1, barPadding });
                ++end;
            }
            line.last = end;
            const float stretch = juce::jmin (sheet.plain ? 1.0f : 1.7f, (width - line.header) / juce::jmax (1.0f, used - line.header));
            float x = line.header;
            for (auto& [tick, w] : parts)
            {
                if (tick < 0) { line.barLines.push_back (x); x += w * stretch; }
                else { line.columns.push_back ({ tick, x + accidentalsAt (tick) }); x += w * stretch; }
            }
            line.width = line.barLines.back();
            line.columns.push_back ({ end * sheet.barTicks, line.width - 0.5f });
            const int bars = end - at;
            out.push_back (std::move (line));
            if (end >= sheet.bars) break;
            at = overlap && bars > 2 ? end - 1 : end;
        }
        return out;
    }

    //==============================================================================
    // at: the left end of the top line of the upper staff. unit: from line to line, in pixels
    void drawLine (juce::Graphics& g, const SheetLine& line, juce::Point<float> at, float unit, const Look& look) const
    {
        const Pen pen { g, at, unit };
        g.setColour (look.lines);
        for (int h = 0; h < 2; ++h)
            for (int l = 0; l < 5; ++l) pen.rect (0, top (h) + (float) l - 0.05f, line.width, 0.1f);
        if (! sheet.plain) pen.rect (-0.05f, 0, 0.16f, top (1) + 4);
        {
            auto b = MusicSymbols::get (MusicSymbols::brace);
            const auto r = b.getBounds();
            b.applyTransform (juce::AffineTransform::translation (-r.getRight(), -r.getY()).scaled (0.9f / r.getWidth(), (top (1) + 4) / r.getHeight()).translated (-0.35f, 0));
            pen.path (b);
        }
        if (! sheet.plain) for (float x : line.barLines) pen.rect (x - 0.08f, 0, 0.16f, top (1) + 4);
        if (line.last >= sheet.bars && ! sheet.plain) pen.rect (line.width - 0.7f, 0, 0.16f, top (1) + 4);     // the end
        drawHeader (pen, line);

        for (int h = 0; h < 2; ++h)
        {
            const auto [from, to] = itemsIn (h, line);
            for (size_t i = from; i < to;)
            {
                size_t end = i + 1;
                const auto& item = sheet.items[h][i];
                if (item.beam >= 0) while (end < to && sheet.items[h][end].beam == item.beam) ++end;
                drawGroup (pen, line, h, i, end, look);
                i = end;
            }
            drawTies (pen, line, h, from, to, look);
        }
    }

    // Light behind these notes, and the notes themselves brighter
    void drawNow (juce::Graphics& g, const SheetLine& line, juce::Point<float> at, float unit, const std::vector<size_t>& notes, double tick, const Look& look) const
    {
        const Pen pen { g, at, unit };
        for (int h = 0; h < 2; ++h)
        {
            const auto [from, to] = itemsIn (h, line);
            for (size_t i = from; i < to; ++i)
            {
                const auto& item = sheet.items[h][i];
                if (item.at > tick + 1 || item.at + item.length <= tick) continue;
                const auto place = placeOf (h, item, isUp (h, i, i + 1));
                for (size_t k = 0; k < item.heads.size(); ++k)
                {
                    const auto c = look.note (item.heads[k].note);
                    if (c.isTransparent() || std::find (notes.begin(), notes.end(), item.heads[k].note) == notes.end()) continue;
                    const float x = line.xOf (item.at) + place[k], y = yOf (h, item.heads[k].name.step);
                    g.setColour (c.withAlpha (0.28f));
                    pen.circle (x, y, 1.5f);
                    g.setColour (c.withAlpha (0.45f));
                    pen.circle (x, y, 1.0f);
                    g.setColour (look.now);
                    pen.symbol (headOf (item), x - headWidth / 2, y);
                }
            }
        }
    }

    float top (int hand) const { return hand == 0 ? 0 : 4 + room.between; }
    float yOf (int hand, int step) const { return top (hand) + 2 - (float) (step - sheet.middleStep (hand)) * 0.5f; }

private:
    static constexpr float headWidth = 1.18f, stem = 0.12f, barPadding = 1.6f, accidentalWidth = 1.05f;

    struct Pen
    {
        juce::Graphics& g;
        juce::Point<float> at;
        float unit;
        juce::AffineTransform place() const { return juce::AffineTransform::scale (unit).translated (at); }
        void path (const juce::Path& p) const { g.fillPath (p, place()); }
        void symbol (int s, float x, float y) const { g.fillPath (MusicSymbols::get (s), juce::AffineTransform::translation (x, y).followedBy (place())); }
        void rect (float x, float y, float w, float h) const { g.fillRect (at.x + x * unit, at.y + y * unit, w * unit, juce::jmax (h * unit, 0.8f)); }
        void circle (float x, float y, float r) const { g.fillEllipse (juce::Rectangle<float> (2 * r * unit, 2 * r * unit).withCentre ({ at.x + x * unit, at.y + y * unit })); }
    };

    float headerWidth (bool withTime) const { return 3.9f + (float) std::abs (sheet.sharps) * 0.95f + (withTime && ! sheet.plain ? 2.6f : 0.0f) + 1.2f; }

    // Each moment in a bar with the room after it: longer notes get more, but not twice as much for twice as long.
    std::vector<std::pair<int, float>> columnsOf (int bar) const
    {
        const int from = bar * sheet.barTicks, to = from + sheet.barTicks;
        std::set<int> at { from };
        for (auto& list : sheet.items)
            for (auto i = std::lower_bound (list.begin(), list.end(), from, before); i != list.end() && i->at < to; ++i) if (! i->wholeBar) at.insert (i->at);
        std::vector<std::pair<int, float>> out;
        for (auto i = at.begin(); i != at.end(); ++i)
        {
            const int next = std::next (i) == at.end() ? to : *std::next (i);
            out.push_back ({ *i, juce::jmax (1.9f, 4.2f * std::pow ((float) (next - *i) / Sheet::beat, 0.5f)) + accidentalsAt (*i) });
        }
        return out;
    }

    static bool before (const Sheet::Item& i, int tick) { return i.at < tick; }

    float accidentalsAt (int tick) const
    {
        int most = 0;
        for (auto& list : sheet.items)
        {
            const auto i = std::lower_bound (list.begin(), list.end(), tick, before);
            if (i == list.end() || i->at != tick) continue;
            const auto c = accidentalColumns (*i);
            for (int x : c) most = juce::jmax (most, x + 1);
        }
        return (float) most * accidentalWidth;
    }

    // Accidentals of a chord that are close together go side by side.
    static std::vector<int> accidentalColumns (const Sheet::Item& i)
    {
        std::vector<int> out (i.heads.size(), -1);
        std::vector<int> lowest;                                // in each column so far
        for (size_t k = i.heads.size(); k-- > 0;)
        {
            if (! i.heads[k].accidental) continue;
            const int step = i.heads[k].name.step;
            size_t c = 0;
            while (c < lowest.size() && lowest[c] - step < 6) ++c;
            if (c == lowest.size()) lowest.push_back (step); else lowest[c] = step;
            out[k] = (int) c;
        }
        return out;
    }

    std::pair<size_t, size_t> itemsIn (int hand, const SheetLine& line) const
    {
        const auto& list = sheet.items[hand];
        const auto at = [&] (int bar) { return (size_t) (std::lower_bound (list.begin(), list.end(), bar * sheet.barTicks, before) - list.begin()); };
        return { at (line.first), at (line.last) };
    }

    void drawHeader (const Pen& pen, const SheetLine& line) const
    {
        static const int sharpAt[7] { 38, 35, 39, 36, 33, 37, 34 }, flatAt[7] { 34, 37, 33, 36, 32, 35, 31 };      // on the staff with the treble clef
        for (int h = 0; h < 2; ++h)
        {
            const bool bass = sheet.bassClef[h];
            pen.symbol (bass ? MusicSymbols::bassClef : MusicSymbols::trebleClef, 0.7f, top (h) + (bass ? 1.0f : 3.0f));
            float x = 3.9f;
            for (int i = 0; i < std::abs (sheet.sharps); ++i, x += 0.95f)
                pen.symbol (sheet.sharps > 0 ? MusicSymbols::sharp : MusicSymbols::flat, x, yOf (h, (sheet.sharps > 0 ? sharpAt : flatAt)[i] - (bass ? 14 : 0)));
            if (line.first > 0 || sheet.plain) continue;
            const auto number = [&] (int n, float y)
            {
                const auto digits = juce::String (n);
                float left = x + 1.2f - 0.85f * (float) digits.length();
                for (int i = 0; i < digits.length(); ++i, left += 1.7f) pen.symbol (MusicSymbols::time0 + (int) (digits[i] - '0'), left, y);
            };
            number (sheet.timeTop, top (h) + 1);
            number (sheet.timeBottom, top (h) + 3);
        }
    }

    static int headOf (const Sheet::Item& i) { return i.value == 0 ? MusicSymbols::wholeNote : i.value == 1 ? MusicSymbols::halfNote : MusicSymbols::blackNote; }

    // Stems point to the middle of the staff, from the note that is the furthest away.
    bool isUp (int hand, size_t from, size_t to) const
    {
        const auto& list = sheet.items[hand];
        if (to == from + 1 && list[from].beam >= 0)         // one of a group: as the whole group
        {
            while (from > 0 && list[from - 1].beam == list[to - 1].beam) --from;
            while (to < list.size() && list[to].beam == list[from].beam) ++to;
        }
        int high = 0, low = 0;
        for (size_t i = from; i < to; ++i)
        {
            if (list[i].isRest()) continue;
            high = juce::jmax (high, list[i].heads.back().name.step - sheet.middleStep (hand));
            low = juce::jmax (low, sheet.middleStep (hand) - list[i].heads.front().name.step);
        }
        return low > high;
    }

    // Where each head is beside its column: next to each other for neighbours, as they would overlap.
    std::vector<float> placeOf (int, const Sheet::Item& item, bool up) const
    {
        std::vector<float> out (item.heads.size(), 0.0f);
        const int n = (int) item.heads.size();
        for (int k = 1; k < n; ++k)
        {
            const size_t a = (size_t) (up ? k - 1 : n - k), b = (size_t) (up ? k : n - 1 - k);
            if (std::abs (item.heads[a].name.step - item.heads[b].name.step) <= 1 && out[a] == 0.0f) out[b] = up ? headWidth - stem : stem - headWidth;
        }
        return out;
    }

    // One note, chord or rest, or all under one beam
    void drawGroup (const Pen& pen, const SheetLine& line, int hand, size_t from, size_t to, const Look& look) const
    {
        auto& g = pen.g;
        const auto& list = sheet.items[hand];
        if (list[from].isRest())
        {
            const auto& r = list[from];
            const float x = r.wholeBar ? (line.xOf (r.at) + endOfBar (line, r.at)) / 2 : line.xOf (r.at);
            const int value = r.wholeBar ? 0 : r.value;
            g.setColour (look.lines);
            pen.symbol (MusicSymbols::wholeRest + value, x - 0.55f, top (hand) + (value == 0 ? 1.0f : 2.0f));
            if (r.triplet) drawTriplet (pen, line, hand, from, true, look.lines);
            return;
        }

        const bool up = isUp (hand, from, to);
        bool anyHidden = false;
        for (size_t i = from; i < to; ++i) anyHidden = anyHidden || look.note (list[i].heads[0].note).isTransparent();
        const bool beamed = to - from > 1 && ! anyHidden;       // a beam would show where the hidden ones are

        struct Stem { float x, base, tip; };                    // base: at the head that is closest to the stem's end
        std::vector<Stem> stems;
        const float side = headWidth / 2 - stem / 2;
        for (size_t i = from; i < to; ++i)
        {
            const float x = line.xOf (list[i].at) + (up ? side : -side), low = yOf (hand, list[i].heads.front().name.step), high = yOf (hand, list[i].heads.back().name.step);
            const float base = up ? high : low, middle = top (hand) + 2;
            float tip = base + (up ? -3.5f : 3.5f);
            tip = up ? juce::jmin (tip, middle) : juce::jmax (tip, middle);
            stems.push_back ({ x, base, tip });
        }
        if (beamed)
        {
            // straight from the first to the last, not too steep, and far enough from every note
            const float width = juce::jmax (0.1f, stems.back().x - stems.front().x);
            const float slope = juce::jlimit (-1.0f, 1.0f, (stems.back().base - stems.front().base) * 0.5f) / width;
            float start = up ? 1e6f : -1e6f;
            for (auto& s : stems)
            {
                const float wanted = s.base + (up ? -3.2f : 3.2f) - slope * (s.x - stems.front().x);
                start = up ? juce::jmin (start, wanted) : juce::jmax (start, wanted);
            }
            for (auto& s : stems) s.tip = start + slope * (s.x - stems.front().x);
        }

        for (size_t i = from; i < to; ++i)
        {
            const auto& item = list[i];
            const auto& s = stems[i - from];
            const float x = line.xOf (item.at);
            if (look.note (item.heads[0].note).isTransparent())     // when to play, but not what
            {
                g.setColour (look.lines.withMultipliedAlpha (0.7f));
                for (int k = 0; k < 4; ++k) pen.rect (x - 0.06f, top (hand) + 0.25f + (float) k, 0.12f, 0.5f);
                continue;
            }
            const auto place = placeOf (hand, item, up);
            const auto beside = accidentalColumns (item);
            const float lowest = juce::jmin (0.0f, *std::min_element (place.begin(), place.end()));
            drawLedger (pen, hand, item, x, look);
            for (size_t k = 0; k < item.heads.size(); ++k)
            {
                const auto& head = item.heads[k];
                const float y = yOf (hand, head.name.step);
                g.setColour (look.note (head.note));
                pen.symbol (headOf (item), x + place[k] - headWidth / 2, y);
                if (item.dots > 0) pen.symbol (MusicSymbols::dot, x + headWidth / 2 + 0.45f + juce::jmax (0.0f, *std::max_element (place.begin(), place.end())), (head.name.step - sheet.middleStep (hand)) % 2 == 0 ? y - 0.5f : y);
                if (beside[k] >= 0)
                {
                    const int a = head.name.alter;
                    pen.symbol (a > 1 ? MusicSymbols::doubleSharp : a == 1 ? MusicSymbols::sharp : a == 0 ? MusicSymbols::natural : a == -1 ? MusicSymbols::flat : MusicSymbols::doubleFlat,
                                x + lowest - headWidth / 2 - 0.15f - accidentalWidth * (float) (beside[k] + 1), y);
                }
            }
            g.setColour (look.note (item.heads[up ? item.heads.size() - 1 : 0].note));
            if (item.value > 0)
            {
                const float other = yOf (hand, (up ? item.heads.front() : item.heads.back()).name.step);
                pen.rect (s.x - stem / 2, juce::jmin (other, s.tip), stem, std::abs (other - s.tip));
                if (item.value > 2 && ! beamed) pen.symbol ((up ? MusicSymbols::flagUp : MusicSymbols::flagDown) + 2 * (item.value - 3), s.x - stem / 2, s.tip);
            }
        }
        if (beamed)
        {
            for (int level = 3; level <= 5; ++level)
                for (size_t i = from; i < to; ++i)
                {
                    if (list[i].value < level) continue;
                    size_t j = i;
                    while (j + 1 < to && list[j + 1].value >= level) ++j;
                    float a = stems[i - from].x - stem / 2, b = stems[j - from].x + stem / 2;
                    if (i == j) { if (i > from) a = b - 1.1f; else b = a + 1.1f; }
                    const float slope = (stems.back().tip - stems.front().tip) / juce::jmax (0.1f, stems.back().x - stems.front().x);
                    const auto y = [&] (float x) { return stems.front().tip + slope * (x - stems.front().x) + (up ? 0.75f : -0.75f) * (float) (level - 3) - (up ? 0.0f : 0.5f); };
                    juce::Path beam;
                    beam.addQuadrilateral (a, y (a), b, y (b), b, y (b) + 0.5f, a, y (a) + 0.5f);
                    g.setColour (look.note (list[i].heads[0].note));
                    pen.path (beam);
                    i = j;
                }
        }
        if (list[from].triplet && ! anyHidden) drawTriplet (pen, line, hand, from, up, look.note (list[from].heads[0].note), beamed ? (stems.front().tip + stems.back().tip) / 2 : stems.front().tip);
    }

    // The 3 over the notes of one beat, at its first
    void drawTriplet (const Pen& pen, const SheetLine& line, int hand, size_t at, bool up, juce::Colour colour, float end = -1e6f) const
    {
        const auto& list = sheet.items[hand];
        const int b = list[at].at / Sheet::beat;
        if (at > 0 && list[at - 1].triplet && list[at - 1].at / Sheet::beat == b) return;
        size_t last = at;
        while (last + 1 < list.size() && list[last + 1].triplet && list[last + 1].at / Sheet::beat == b) ++last;
        if (end < -1e5f) end = top (hand);
        pen.g.setColour (colour);
        pen.symbol (MusicSymbols::triplet3, (line.xOf (list[at].at) + line.xOf (list[last].at)) / 2 - 0.4f, up ? end - 0.5f : end + 1.8f);
    }

    void drawLedger (const Pen& pen, int hand, const Sheet::Item& item, float x, const Look& look) const
    {
        const int middle = sheet.middleStep (hand);
        pen.g.setColour (look.lines);
        for (int s = middle + 6; s <= item.heads.back().name.step; s += 2) pen.rect (x - 1.0f, yOf (hand, s) - 0.07f, 2.0f, 0.14f);
        for (int s = middle - 6; s >= item.heads.front().name.step; s -= 2) pen.rect (x - 1.0f, yOf (hand, s) - 0.07f, 2.0f, 0.14f);
    }

    void drawTies (const Pen& pen, const SheetLine& line, int hand, size_t from, size_t to, const Look& look) const
    {
        const auto& list = sheet.items[hand];
        const auto curve = [&] (float a, float b, float y, bool above, juce::Colour c)
        {
            const float d = above ? -1.0f : 1.0f, middle = (a + b) / 2, bend = juce::jmin (1.3f, 0.5f + (b - a) * 0.12f);
            juce::Path p;
            p.startNewSubPath (a, y + d * 0.6f);
            p.quadraticTo (middle, y + d * (0.6f + bend), b, y + d * 0.6f);
            p.quadraticTo (middle, y + d * (0.35f + bend), a, y + d * 0.6f);
            pen.g.setColour (c);
            pen.path (p);
        };
        for (size_t i = from; i < to; ++i)
            for (auto& h : list[i].heads)
            {
                const auto c = look.note (h.note);
                if (c.isTransparent()) continue;
                const bool above = list[i].heads.size() > 1 ? &h == &list[i].heads.back() : ! isUp (hand, i, i + 1);
                const float x = line.xOf (list[i].at), y = yOf (hand, h.name.step);
                if (h.ties) curve (x + 0.6f, i + 1 < to ? line.xOf (list[i + 1].at) - 0.6f : line.width - 0.2f, y, above, c);
                if (h.tied && i == from) curve (x - 1.8f, x - 0.6f, y, above, c);
            }
    }

    float endOfBar (const SheetLine& line, int tick) const
    {
        const size_t bar = (size_t) (tick / sheet.barTicks - line.first);
        return bar < line.barLines.size() ? line.barLines[bar] : line.width;
    }

    Sheet sheet;
    Room room;
};

// The song on the screen: one line of music above the falling notes, or as many as fit. It turns to the next line a bar early.
class SongSheet
{
public:
    // Everything that changes how it looks, except the place in the song. colours: any number that is different when the colours are
    void draw (juce::Graphics& g, juce::Rectangle<float> area, const Song& song, double beat, bool manyLines, const std::vector<size_t>& notesNow, juce::int64 colours, const SheetView::Look& look)
    {
        if (const auto k = keyOf (song); k != key) { key = k; view.setMusic (Sheet::write (song)); laidOut = {}; }
        place = area;
        if (view.music().bars == 0) return;
        if (laidOut != area || many != manyLines) layOut (area, manyLines);
        if (tooFree()) return;

        const double tick = beat * Sheet::beat;
        const size_t line = lineAt (tick), first = pageOf (line);
        const float scale = juce::jmax (1.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
        if (picture.isNull() || first != drawnFrom || colours != drawnColours || scale != drawnScale) render (first, colours, scale, look);
        g.setOpacity (1.0f);
        g.drawImageTransformed (picture, juce::AffineTransform::scale (1 / scale).translated (area.getPosition()));

        // where you are, and what is behind you less bright
        const auto at = placeOf (line - first);
        const float x = at.x + lines[line].xOf (tick) * unit, top = at.y - view.space().above * unit, height = view.space().height() * unit;
        const juce::Rectangle<float> played (at.x + (lines[line].header - 1) * unit, top, juce::jmax (0.0f, x - at.x - (lines[line].header + 0.2f) * unit), height);
        g.setColour (look.back.withAlpha (0.55f));
        g.fillRect (played.getIntersection (area));
        g.setColour (look.now.withAlpha (0.14f));
        g.fillRoundedRectangle (juce::Rectangle<float> (x - 1.3f * unit, top, 2.6f * unit, height).getIntersection (area), 5);
        view.drawNow (g, lines[line], at, unit, notesNow, tick, look);
    }

    bool tooFree() const { return view.music().fit < 0.7; }     // played without a steady beat: writing it down would be a mess

    // the beat of the note closest to this place, or -1
    double beatAt (juce::Point<float> p) const
    {
        if (! place.contains (p) || lines.empty() || tooFree()) return -1;
        const float height = view.space().height() * unit;
        const size_t line = juce::jmin (lines.size() - 1, drawnFrom + (size_t) juce::jlimit (0, perPage - 1, (int) ((p.y - place.getY()) / height)));
        const float x = (p.x - placeOf (0).x) / unit;
        int best = -1;
        float least = 4;
        for (size_t i = 0; i + 1 < lines[line].columns.size(); ++i)
            if (const float d = std::abs (lines[line].columns[i].second - x); d < least) { least = d; best = lines[line].columns[i].first; }
        return best < 0 ? -1 : best / (double) Sheet::beat;
    }

private:
    // a number that is another one after any change to the notes
    static juce::int64 keyOf (const Song& song)
    {
        juce::uint64 k = 1469598103934665603u;
        const auto mix = [&k] (juce::uint64 v) { k = (k ^ v) * 1099511628211u; };
        mix (song.notes.size()); mix ((juce::uint64) (song.beatsPerBar * 100)); mix ((juce::uint64) (song.sharps + 100));
        for (auto& n : song.notes) { mix ((juce::uint64) (n.pitch * 2 + n.hand)); mix ((juce::uint64) (juce::int64) std::llround (n.start * 960)); mix ((juce::uint64) std::llround (n.length * 960)); }
        return (juce::int64) k;
    }

    void layOut (juce::Rectangle<float> area, bool manyLines)
    {
        laidOut = area;
        many = manyLines;
        picture = {};
        const float height = view.space().height();
        unit = juce::jlimit (2.5f, manyLines ? 9.5f : 8.5f, area.getHeight() / height);
        perPage = manyLines ? juce::jmax (1, (int) (area.getHeight() / (height * unit))) : 1;
        lines = view.lines ((area.getWidth() - 2 * margin) / unit, perPage == 1);
    }

    size_t lineAt (double tick) const
    {
        const int bar = (int) std::floor (tick / view.music().barTicks + 0.001);
        size_t found = 0;
        for (size_t i = 0; i < lines.size(); ++i) if (lines[i].first <= bar) found = i;
        return found;
    }

    // the last line of a page is the first one of the next, again to see what comes next
    size_t pageOf (size_t line) const { const size_t step = (size_t) juce::jmax (1, perPage - 1); return line / step * step; }

    juce::Point<float> placeOf (size_t row) const
    {
        const float height = view.space().height() * unit, over = juce::jmax (0.0f, (place.getHeight() - height * (float) perPage) / (float) (perPage + 1));
        return { place.getX() + margin, place.getY() + over + (float) row * (height + over) + view.space().above * unit };
    }

    void render (size_t first, juce::int64 colours, float scale, const SheetView::Look& look)
    {
        drawnFrom = first;
        drawnColours = colours;
        drawnScale = scale;
        juce::Image made (juce::Image::ARGB, juce::jmax (1, juce::roundToInt (place.getWidth() * scale)), juce::jmax (1, juce::roundToInt (place.getHeight() * scale)), true, juce::SoftwareImageType());
        {
            juce::Graphics g (made);
            g.addTransform (juce::AffineTransform::translation (-place.getX(), -place.getY()).scaled (scale));
            for (size_t i = first; i < juce::jmin (lines.size(), first + (size_t) perPage); ++i) 
            {
                const auto at = placeOf (i - first);
                view.drawLine (g, lines[i], at, unit, look);
                g.setColour (look.lines);
                g.setFont (juce::FontOptions (12.0f));
                g.drawText (juce::String (lines[i].first + 1), juce::Rectangle<float> (at.x, at.y - 15 - unit, 40, 13), juce::Justification::centredLeft, false);
            }
        }
        picture = forScreen (made);
    }

    static constexpr float margin = 26;
    SheetView view;
    std::vector<SheetLine> lines;
    juce::Rectangle<float> place, laidOut;
    juce::Image picture;
    juce::int64 key = 0, drawnColours = 0;
    size_t drawnFrom = 0;
    float unit = 8, drawnScale = 1;
    int perPage = 1;
    bool many = false;
};
