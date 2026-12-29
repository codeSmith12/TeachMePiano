// The result card shown after a playthrough or practice session, and the progress screen for a song.
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "Progress.h"
#include "PickList.h"
#include "Recordings.h"
#include "Theme.h"

inline juce::String barList (const std::vector<int>& bars)
{
    juce::StringArray out;
    for (int b : bars) out.add (juce::String (b));
    return out.joinIntoString (", ");
}

// A box in the middle of the window with a few lines of text and buttons. The first button is also the space bar's.
class ResultCard : public juce::Component
{
public:
    struct Content
    {
        juce::String title, subtitle, big, headline;
        juce::String hand[2];               // right and left, shown side by side if not empty
        int stars = -1;                     // of 3, or -1 to show none
        juce::StringArray lines;
        std::vector<std::pair<juce::String, std::function<void()>>> buttons;
    };

    ResultCard (Content c, const Theme* const& t) : content (std::move (c)), theme (t)
    {
        for (auto& b : content.buttons)
        {
            auto* button = buttons.add (new juce::TextButton (b.first));
            button->setWantsKeyboardFocus (false);
            button->onClick = b.second;
            addAndMakeVisible (button);
        }
        if (! buttons.isEmpty()) buttons[0]->setToggleState (true, juce::dontSendNotification);      // stands out as the main one
        setSize (560, 208 + content.lines.size() * 23 + handSpace() + starSpace());
    }

    void pressMain() { if (! content.buttons.empty()) content.buttons[0].second(); }

    void resized() override
    {
        const int gap = 10, n = buttons.size();
        const int width = n > 0 ? juce::jmin (130, (getWidth() - 40 - (n - 1) * gap) / n) : 130;
        int x = (getWidth() - n * width - (n - 1) * gap) / 2;
        for (auto* b : buttons) { b->setBounds (x, getHeight() - 48, width, 32); x += width + gap; }
    }

    void paint (juce::Graphics& g) override
    {
        const auto box = getLocalBounds().toFloat().reduced (1);
        g.setColour (theme->back.interpolatedWith (theme->button, 0.6f).withAlpha (0.94f));
        g.fillRoundedRectangle (box, 14);
        g.setColour (theme->accent);
        g.drawRoundedRectangle (box, 14, 2);
        auto line = [&] (const juce::String& s, int y, float size, juce::Colour c)
        {
            g.setColour (c);
            g.setFont (juce::FontOptions (size));
            g.drawFittedText (s, 20, y, getWidth() - 40, (int) size + 8, juce::Justification::centred, 1);
        };
        line (content.title, 14, 22, theme->text);
        line (content.subtitle, 44, 14, theme->dimText);
        line (content.big, 66, 38, theme->text);
        if (content.stars >= 0) drawStars (g, juce::Rectangle<float> (132, 40).withCentre ({ getWidth() * 0.5f, 134.0f }), content.stars, theme->dimText.withAlpha (0.6f));
        line (content.headline, 116 + starSpace(), 17, theme->bar);
        int y = 146 + starSpace();
        if (handSpace() > 0)
        {
            for (int h = 0; h < 2; ++h)
            {
                const juce::Rectangle<float> half (h == 1 ? 40.0f : getWidth() / 2 + 8.0f, (float) y, getWidth() / 2 - 48.0f, 34);
                g.setColour (theme->button);
                g.fillRoundedRectangle (half, 7);
                g.setColour (theme->hand[h][1]);        // the colour of that hand's notes
                g.fillRoundedRectangle (half.withWidth (5), 2.5f);
                g.setColour (theme->text);
                g.setFont (juce::FontOptions (16.0f));
                g.drawText (content.hand[h], half, juce::Justification::centred);
            }
            y += handSpace();
        }
        for (auto& s : content.lines) { line (s, y, 15, theme->text); y += 23; }
    }

private:
    int starSpace() const { return content.stars >= 0 ? 44 : 0; }
    int handSpace() const { return content.hand[0].isNotEmpty() ? 44 : 0; }

    Content content;
    const Theme* const& theme;
    juce::OwnedArray<juce::TextButton> buttons;
};

// How one song has gone over time. Covers the whole window.
class ProgressPanel : public juce::Component
{
public:
    std::function<void()> onClose;
    std::function<void (int hands)> onDrill;
    std::function<void()> onPlan;
    std::function<void (const juce::String& id, juce::int64 when)> onRecording;
    std::function<void (const juce::String& id, juce::int64 when, bool saved)> onSave;

    // automatic: the playthroughs, or the sections if there are only scores for those
    enum View { automatic, playthroughs, sections, recordings };

    ProgressPanel (const juce::String& songName, SongProgress p, const Theme* const& t, std::vector<SongProgress> others = {}, juce::String practiceText = {}, View first = automatic)
        : allPractice (std::move (practiceText)), currentId (p.id), name (songName), progress (std::move (p)), theme (t)
    {
        setOpaque (true);
        addAndMakeVisible (close);
        close.setWantsKeyboardFocus (false);
        close.onClick = [this] { if (onClose) onClose(); };
        addAndMakeVisible (plan);
        plan.setWantsKeyboardFocus (false);
        plan.onClick = [this] { if (onPlan) onPlan(); };
        addAndMakeVisible (drill);
        drill.setWantsKeyboardFocus (false);
        drill.onClick = [this] { if (onDrill) onDrill (shown.empty() ? 0 : shown.back()->hands); };

        // Build list of songs: current song first, then other saved songs (most recently played first).
        songs.push_back (progress);
        std::vector<SongProgress> rest;
        for (auto& o : others)
            if (o.id.isNotEmpty() && o.id != currentId && (! o.runs.empty() || o.seconds > 0))
                rest.push_back (std::move (o));
        std::sort (rest.begin(), rest.end(), [] (const SongProgress& a, const SongProgress& b)
        {
            const juce::int64 ta = a.runs.empty() ? 0 : a.runs.back().when;
            const juce::int64 tb = b.runs.empty() ? 0 : b.runs.back().when;
            if (ta != tb) return ta > tb;
            return a.seconds > b.seconds;
        });
        for (auto& o : rest) songs.push_back (std::move (o));

        songChoice.setWantsKeyboardFocus (false);
        songChoice.setColour (juce::ComboBox::backgroundColourId, theme->button);
        for (int i = 0; i < (int) songs.size(); ++i)
        {
            const auto label = i == 0 ? songName : ProgressStore::displayName (songs[(size_t) i].id);
            songChoice.addItem (label, i + 1);
        }
        songChoice.onChange = [this] { selectSong (songChoice.getSelectedId() - 1); };
        if (songs.size() > 1)
        {
            addAndMakeVisible (songChoice);
            songChoice.setSelectedId (1, juce::dontSendNotification);
        }

        choice.setWantsKeyboardFocus (false);
        choice.setColour (juce::ComboBox::backgroundColourId, theme->button);
        choice.onChange = [this] { view == sections ? selectSections (choice.getSelectedId()) : select (choice.getSelectedId()); };
        for (auto [button, to] : { std::pair<juce::TextButton*, View> { &playthroughTab, playthroughs }, { &sectionTab, sections }, { &recordingTab, recordings } })
        {
            addAndMakeVisible (button);
            button->setWantsKeyboardFocus (false);
            button->getProperties().set ("kind", "quiet");
            button->onClick = [this, v = to] { show (v); };
        }
        view = first != automatic ? first : progress.runs.empty() && ! progress.sectionScores.empty() ? sections : playthroughs;
        selectSong (0);
    }

    void resized() override
    {
        close.setBounds (getWidth() - 160, 24, 130, 30);
        drill.setBounds (getWidth() - 350, 24, 180, 30);
        plan.setBounds (getWidth() - 480, 24, 120, 30);
        if (songChoice.isVisible())
        {
            songChoice.setBounds (30, 72, 320, 28);
            choice.setBounds (362, 72, 280, 28);
        }
        else choice.setBounds (30, 72, 300, 28);
        playthroughTab.setBounds (30, 110, 124, 28);
        sectionTab.setBounds (160, 110, 100, 28);
        recordingTab.setBounds (266, 110, 116, 28);
        placeRows();
    }

    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& wheel) override
    {
        if (view == playthroughs || wheel.deltaY == 0) return;
        firstRow += wheel.deltaY > 0 ? -1 : 1;
        placeRows();
        repaint();
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        int found = -1;
        if (view == playthroughs && plot.expanded (12, 12).contains (e.position) && ! plotted().empty())
        {
            float nearest = 1e9f;
            for (int i = 0; i < (int) plotted().size(); ++i)
                if (const float d = std::abs (point (i).x - e.position.x); d < nearest) { nearest = d; found = i; }
        }
        if (found != hovered) { hovered = found; repaint(); }
    }
    void mouseExit (const juce::MouseEvent&) override { hovered = -1; repaint(); }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (theme->back);
        text (g, "My progress: " + name, { 30, 22, getWidth() - 520, 34 }, 24, theme->text);
        // over all songs, not only this one
        const juce::Rectangle<int> practice (660, 68, getWidth() - 690, 36);
        g.setColour (theme->accent.withAlpha (0.35f));
        if (allPractice.isNotEmpty()) g.fillRoundedRectangle (practice.toFloat(), 8);
        g.setColour (theme->text);
        const bool narrow = practice.getWidth() < 380;          // then on two lines
        g.setFont (juce::FontOptions (narrow ? 13.0f : 15.0f));
        g.drawFittedText (allPractice, practice.reduced (narrow ? 4 : 10, 0), juce::Justification::centred, narrow ? 2 : 1);
        if (view == sections) return drawSections (g);
        if (view == recordings) return drawRecordings (g);
        if (shown.empty())
        {
            text (g, "No finished playthroughs yet.", { 30, 150, getWidth() - 60, 26 }, 18, theme->text);
            text (g, "Play this song from the start to the end with Play or Wait for me, and your scores will show up here.",
                  { 30, 180, getWidth() - 60, 24 }, 15, theme->dimText);
            text (g, "Practice time so far: " + durationText (progress.seconds), { 30, 210, getWidth() - 60, 24 }, 15, theme->dimText);
            return;
        }

        const Performance* best = shown.front();
        for (auto* r : shown) if (r->accuracy() >= best->accuracy()) best = r;
        const bool atSpeed = best->kind == Performance::along || best->kind == Performance::timed;
        const int recent = average (0), before = shown.size() >= 6 ? average (5) : -1;
        struct Tile { juce::String label, value, note; };
        const Tile tiles[] {
            { "Practice time on this song", durationText (progress.seconds), "all kinds of practice" },
            { "Times finished", juce::String (shown.size()), "last on " + juce::Time (shown.back()->when).formatted ("%d %b") },
            { "Best accuracy", juce::String (best->percent()) + "%", atSpeed ? "at " + best->speedText() + " speed" : juce::String() },
            { "Last 5 on average", juce::String (recent) + "%", before < 0 ? juce::String ("needs 6 runs to compare")
                                                                : recent > before ? "up from " + juce::String (before) + "% before that"
                                                                : recent < before ? "down from " + juce::String (before) + "% before that" : juce::String ("the same as before that") } };
        const int tileWidth = (getWidth() - 60 - 3 * 12) / 4;
        for (int i = 0; i < 4; ++i)
        {
            const juce::Rectangle<int> r (30 + i * (tileWidth + 12), 148, tileWidth, 86);
            g.setColour (theme->button);
            g.fillRoundedRectangle (r.toFloat(), 8);
            text (g, tiles[i].label, r.reduced (12, 0).withY (154).withHeight (20), 13, theme->dimText);
            text (g, tiles[i].value, r.reduced (12, 0).withY (174).withHeight (34), 27, theme->text);
            text (g, tiles[i].note, r.reduced (12, 0).withY (209).withHeight (18), 12.5f, theme->dimText);
        }

        const int rows = juce::jlimit (3, 8, (getHeight() - 514) / 22);
        const int tableTop = getHeight() - 24 - (rows + 1) * 22;
        drawChart (g, { 30, 248, getWidth() - 60, tableTop - 248 - 44 });
        const auto weak = SongProgress::weakBars (shown);
        text (g, weak.empty() ? juce::String ("No bar keeps going wrong. Nice!") : "Bars that keep going wrong lately: " + barList (weak),
              { 30, tableTop - 34, getWidth() - 60, 24 }, 16, theme->bar);
        drawTable (g, tableTop, rows);
        if (hovered >= 0 && hovered < (int) plotted().size()) drawTip (g);
    }

private:
    static int idOf (const Performance& r) { return (int) r.kind * 4 + r.hands; }

    void selectSong (int index)
    {
        if (index < 0 || index >= (int) songs.size()) return;
        progress = songs[(size_t) index];
        name = index == 0 ? songChoice.getItemText (0) : ProgressStore::displayName (progress.id);
        drill.setEnabled (progress.id == currentId);
        shown.clear();
        recentRuns.clear();
        hovered = -1;
        if (! progress.runs.empty()) select (idOf (progress.runs.back()));
        listens.clear();
        saves.clear();
        for (size_t i = progress.recordings.size(); i-- > 0;)       // newest first
        {
            auto* b = listens.add (new juce::TextButton ("Hear it back"));
            b->setWantsKeyboardFocus (false);
            b->onClick = [this, when = progress.recordings[i].when] { if (onRecording) onRecording (progress.id, when); };
            addChildComponent (b);
            auto* keep = saves.add (new juce::TextButton (progress.recordings[i].saved ? "Saved" : "Save"));
            keep->setToggleState (progress.recordings[i].saved, juce::dontSendNotification);
            keep->setWantsKeyboardFocus (false);
            keep->setTooltip ("Saved ones are kept for as long as you like");
            keep->onClick = [this, keep, index, i]
            {
                auto& r = progress.recordings[i];
                r.saved = songs[(size_t) index].recordings[i].saved = ! r.saved;
                keep->setButtonText (r.saved ? "Saved" : "Save");
                keep->setToggleState (r.saved, juce::dontSendNotification);
                if (onSave) onSave (progress.id, r.when, r.saved);
            };
            addChildComponent (keep);
        }
        show (view);
    }

    void show (View v)
    {
        view = v;
        firstRow = 0;
        hovered = -1;
        playthroughTab.setToggleState (view == playthroughs, juce::dontSendNotification);
        sectionTab.setToggleState (view == sections, juce::dontSendNotification);
        recordingTab.setToggleState (view == recordings, juce::dontSendNotification);
        choice.clear (juce::dontSendNotification);
        choice.setVisible (false);
        rows.clear();
        if (view == sections && ! progress.sectionScores.empty())
        {
            std::set<int> ids;
            for (auto& s : progress.sectionScores) ids.insert ((int) s.kind * 4 + s.hands);
            for (int id : ids) choice.addItem (kindText (id), id);
            const auto& last = progress.sectionScores.back();
            const int id = (int) last.kind * 4 + last.hands;
            addAndMakeVisible (choice);
            choice.setSelectedId (id, juce::dontSendNotification);
            selectSections (id);
        }
        else if (view == playthroughs) listRuns();
        placeRows();
        repaint();
    }

    static juce::String kindText (int id)
    {
        Performance p;
        p.kind = (Performance::Kind) (id / 4);
        p.hands = id % 4;
        return p.kindName() + ", " + p.handsName();
    }

    // One row for each section, in the order of the song. After changing sections there can be scores for bars that overlap: the newest count.
    void selectSections (int id)
    {
        rows.clear();
        for (auto s = progress.sectionScores.rbegin(); s != progress.sectionScores.rend(); ++s)
        {
            if ((int) s->kind * 4 + s->hands != id) continue;
            bool known = false, overlaps = false;
            for (auto& r : rows)
            {
                if (r.last->sameBars (s->start, s->end))
                {
                    known = true;
                    ++r.times;
                    r.best = juce::jmax (r.best, s->percent);
                }
                else overlaps = overlaps || (s->start < r.last->end - 0.02 && s->end > r.last->start + 0.02);
            }
            if (! known && ! overlaps) rows.push_back ({ &*s, s->percent, 1 });
        }
        std::sort (rows.begin(), rows.end(), [] (auto& a, auto& b) { return a.last->start < b.last->start; });
        firstRow = 0;
        repaint();
    }

    void listRuns()
    {
        std::map<int, int> count;
        for (auto& r : progress.runs) ++count[idOf (r)];
        for (auto [id, n] : count)
        {
            Performance p2;
            p2.kind = (Performance::Kind) (id / 4);
            p2.hands = id % 4;
            choice.addItem (p2.kindName() + ", " + p2.handsName() + " (" + juce::String (n) + ")", id);
        }
        choice.setVisible (! progress.runs.empty());
        if (! progress.runs.empty())
        {
            addAndMakeVisible (choice);
            choice.setSelectedId (idOf (progress.runs.back()), juce::dontSendNotification);
            select (idOf (progress.runs.back()));
        }
        else repaint();
    }

    void select (int id)
    {
        shown.clear();
        for (auto& r : progress.runs) if (idOf (r) == id) shown.push_back (&r);
        const size_t most = 40;             // on the chart
        recentRuns.assign (shown.begin() + (std::ptrdiff_t) (shown.size() > most ? shown.size() - most : 0), shown.end());
        hovered = -1;
        repaint();
    }

    //==============================================================================
    static constexpr int listTop = 184, rowHeight = 34;
    int rowsThatFit() const { return juce::jmax (1, (getHeight() - listTop - 44) / rowHeight); }

    // keeps the list in range, and each button beside its recording
    void placeRows()
    {
        const int count = view == sections ? (int) rows.size() : view == recordings ? listens.size() : 0;
        firstRow = juce::jlimit (0, juce::jmax (0, count - rowsThatFit()), firstRow);
        for (int i = 0; i < listens.size(); ++i)
        {
            const int at = i - firstRow;
            listens[i]->setVisible (view == recordings && at >= 0 && at < rowsThatFit());
            listens[i]->setBounds (getWidth() - 30 - 120, listTop + at * rowHeight + 3, 120, 28);
            saves[i]->setVisible (listens[i]->isVisible());
            saves[i]->setBounds (listens[i]->getX() - 78, listens[i]->getY(), 70, 28);
        }
    }

    void drawEmpty (juce::Graphics& g, const juce::String& what, const juce::String& how) const
    {
        text (g, what, { 30, 150, getWidth() - 60, 26 }, 18, theme->text);
        g.setColour (theme->dimText);
        g.setFont (juce::FontOptions (15.0f));
        g.drawFittedText (how, { 30, 180, getWidth() - 60, 44 }, juce::Justification::topLeft, 2);
    }

    void drawMore (juce::Graphics& g, int count) const
    {
        if (count > rowsThatFit())
            text (g, juce::String (firstRow + 1) + " to " + juce::String (juce::jmin (count, firstRow + rowsThatFit())) + " of " + juce::String (count) + ". Scroll for more.",
                  { getWidth() - 330, getHeight() - 34, 300, 22 }, 13, theme->dimText, juce::Justification::centredRight);
    }

    void drawSections (juce::Graphics& g) const
    {
        if (rows.empty()) return drawEmpty (g, "No section scores yet.", "Take a memory test of the whole song (under Memory) or of a few sections (under Loop). Each section you play to its end gets its own score here.");
        const int wide = getWidth() - 60, name = wide * 30 / 100, bar = wide * 24 / 100, rest = (wide - name - bar) / 4;
        const bool timed = rows.front().last->kind == Performance::timed;
        const auto cell = [&] (int column, int y, const juce::String& s, juce::Colour c, float size) { text (g, s, { column < 0 ? 30 : 30 + name + bar + column * rest, y, (column < 0 ? name : rest) - 10, rowHeight }, size, c); };
        const auto head = theme->dimText;
        cell (-1, listTop - 34, "Section", head, 13.5f);
        text (g, "Last time", { 30 + name, listTop - 34, bar, rowHeight }, 13.5f, head);
        cell (0, listTop - 34, "Best", head, 13.5f);
        cell (1, listTop - 34, "Times tested", head, 13.5f);
        cell (2, listTop - 34, "Last tested", head, 13.5f);
        if (timed) cell (3, listTop - 34, "Speed", head, 13.5f);
        g.setColour (theme->lines);
        g.fillRect (30, listTop - 4, wide, 1);
        const Row* weakest = &rows.front();
        for (auto& r : rows) if (r.last->percent < weakest->last->percent) weakest = &r;
        for (int i = firstRow; i < (int) rows.size() && i < firstRow + rowsThatFit(); ++i)
        {
            const auto& r = rows[(size_t) i];
            const int y = listTop + (i - firstRow) * rowHeight;
            cell (-1, y, r.last->name, theme->text, 15);
            const juce::Rectangle<float> track (30.0f + (float) name, (float) y + 14, (float) bar - 70, 6);
            g.setColour (theme->button);
            g.fillRoundedRectangle (track, 3);
            g.setColour (theme->accent);
            g.fillRoundedRectangle (track.withWidth (track.getWidth() * (float) r.last->percent / 100), 3);
            text (g, juce::String (r.last->percent) + "%", { (int) track.getRight() + 8, y, 54, rowHeight }, 15, theme->text);
            cell (0, y, juce::String (r.best) + "%", theme->text, 15);
            cell (1, y, juce::String (r.times), theme->text, 15);
            cell (2, y, juce::Time (r.last->when).formatted ("%d %b, %H:%M"), theme->text, 14);
            if (timed) cell (3, y, juce::String (juce::roundToInt (r.last->speed * 100)) + "%", theme->text, 15);
        }
        text (g, weakest->last->percent >= 95 ? juce::String ("Every section you tested is going well!") : "Needs the most practice: " + weakest->last->name,
              { 30, getHeight() - 36, getWidth() - 370, 24 }, 16, theme->bar);
        drawMore (g, (int) rows.size());
    }

    void drawRecordings (juce::Graphics& g) const
    {
        const auto& all = progress.recordings;
        if (all.empty()) return drawEmpty (g, "No recordings yet.", "When you finish a song or a test, what you played is kept here, to hear and watch again. The last " + juce::String (Recordings::most) + " of each song are kept, and all that you save.");
        const int wide = getWidth() - 60 - 208;
        const int widths[] { wide * 17 / 100, wide * 27 / 100, wide * 38 / 100, wide * 9 / 100, wide * 9 / 100 };
        const auto line = [&] (int y, const juce::StringArray& cells, juce::Colour c, float size)
        {
            int x = 30;
            for (int i = 0; i < cells.size(); ++i) { text (g, cells[i], { x, y, widths[i] - 8, rowHeight }, size, c); x += widths[i]; }
        };
        line (listTop - 34, { "When", "What", "Part", "Score", "Length" }, theme->dimText, 13.5f);
        g.setColour (theme->lines);
        g.fillRect (30, listTop - 4, getWidth() - 60, 1);
        for (int i = firstRow; i < (int) all.size() && i < firstRow + rowsThatFit(); ++i)
        {
            const auto& r = all[all.size() - 1 - (size_t) i];
            line (listTop + (i - firstRow) * rowHeight, { r.dateText(), kindText ((int) r.kind * 4 + r.hands), r.part, juce::String (r.percent) + "%", durationText (r.seconds) }, theme->text, 14.5f);
        }
        text (g, "The last " + juce::String (Recordings::most) + " of each song are kept, and all that you save.", { 30, getHeight() - 34, 400, 22 }, 13, theme->dimText);
        drawMore (g, (int) all.size());
    }

    const std::vector<const Performance*>& plotted() const { return recentRuns; }

    // of 5 runs, leaving out this many of the latest
    int average (size_t skip) const
    {
        double sum = 0;
        int n = 0;
        for (size_t i = shown.size() - juce::jmin (skip, shown.size()); i-- > 0 && n < 5; ++n) sum += shown[i]->accuracy();
        return n > 0 ? juce::roundToInt (100 * sum / n) : 0;
    }

    juce::Point<float> point (int i) const
    {
        const int n = (int) plotted().size();
        const float x = n < 2 ? plot.getCentreX() : plot.getX() + 8 + (plot.getWidth() - 16) * (float) i / (float) (n - 1);
        return { x, plot.getBottom() - plot.getHeight() * (float) plotted()[(size_t) i]->accuracy() };
    }

    static void text (juce::Graphics& g, const juce::String& s, juce::Rectangle<int> r, float size, juce::Colour c,
                      juce::Justification j = juce::Justification::centredLeft)
    {
        g.setColour (c);
        g.setFont (juce::FontOptions (size));
        g.drawText (s, r, j);
    }

    void drawChart (juce::Graphics& g, juce::Rectangle<int> area)
    {
        text (g, "Accuracy of each playthrough", area.removeFromTop (22), 14, theme->dimText);
        plot = area.withTrimmedLeft (42).withTrimmedTop (8).withTrimmedBottom (20).toFloat();
        for (int p = 0; p <= 100; p += 25)
        {
            const float y = plot.getBottom() - plot.getHeight() * (float) p / 100;
            g.setColour (theme->lines);
            g.fillRect (plot.getX(), y, plot.getWidth(), 1.0f);
            text (g, juce::String (p) + "%", { area.getX(), (int) y - 8, 36, 16 }, 12, theme->dimText, juce::Justification::centredRight);
        }
        const auto& runs = plotted();
        const int n = (int) runs.size(), foot = (int) plot.getBottom() + 4;
        auto day = [&] (int i) { return juce::Time (runs[(size_t) i]->when).formatted ("%d %b"); };
        if (n > 1) text (g, day (0), { (int) plot.getX(), foot, 80, 16 }, 12, theme->dimText);
        text (g, day (n - 1), { (int) plot.getRight() - 80, foot, 80, 16 }, 12, theme->dimText, juce::Justification::centredRight);

        const auto colour = theme->hand[0][1];
        juce::Path line;
        for (int i = 0; i < n; ++i) i == 0 ? line.startNewSubPath (point (i)) : line.lineTo (point (i));
        g.setColour (colour);
        g.strokePath (line, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        for (int i = 0; i < n; ++i)
        {
            const auto p = point (i);
            const float r = i == hovered ? 6.0f : 4.0f;
            g.setColour (theme->back);
            g.fillEllipse (p.x - r - 2, p.y - r - 2, r * 2 + 4, r * 2 + 4);
            g.setColour (colour);
            g.fillEllipse (p.x - r, p.y - r, r * 2, r * 2);
        }
        const auto last = point (n - 1);
        text (g, juce::String (runs.back()->percent()) + "%", juce::Rectangle<int> (46, 18).withCentre (last.toInt().translated (n > 1 ? -20 : 0, last.y < plot.getY() + 24 ? 16 : -16)),
              14, theme->text, juce::Justification::centred);
    }

    void drawTip (juce::Graphics& g)
    {
        const auto& r = *plotted()[(size_t) hovered];
        const auto p = point (hovered);
        g.setColour (theme->dimText.withAlpha (0.5f));
        g.fillRect (p.x, plot.getY(), 1.0f, plot.getHeight());
        auto box = juce::Rectangle<float> (200, r.hasTiming() ? 66.0f : 46.0f).withPosition (p.x + 14, plot.getY() + 6);
        if (box.getRight() > plot.getRight()) box.setX (p.x - 14 - box.getWidth());
        g.setColour (theme->button);
        g.fillRoundedRectangle (box, 6);
        g.setColour (theme->dimText);
        g.drawRoundedRectangle (box, 6, 1);
        auto rows = box.toNearestInt().reduced (10, 4);
        text (g, juce::Time (r.when).formatted ("%d %b %Y, %H:%M"), rows.removeFromTop (19), 13, theme->dimText);
        text (g, "Accuracy " + juce::String (r.percent()) + "%", rows.removeFromTop (19), 14, theme->text);
        if (r.hasTiming()) text (g, "On time " + juce::String (r.timingPercent()) + "%, speed " + r.speedText(), rows.removeFromTop (19), 13, theme->text);
    }

    void drawTable (juce::Graphics& g, int top, int rows)
    {
        const bool timing = shown.back()->hasTiming();
        const bool both = shown.back()->hands == 3;
        juce::StringArray heads { "When", "Accuracy" };
        if (both) heads.addArray (juce::StringArray { "Left", "Right" });
        heads.addArray (juce::StringArray { "Missed", "Wrong keys" });
        if (timing) heads.addArray (juce::StringArray { "On time", "Speed" });
        bool levels = false;
        for (auto* r : shown) levels = levels || r->level > 1;
        if (levels) heads.add ("Level");
        heads.add ("Streak");
        const int width = (getWidth() - 60) / heads.size();
        auto row = [&] (int y, const juce::StringArray& cells, juce::Colour c)
        {
            for (int i = 0; i < cells.size(); ++i) text (g, cells[i], { 30 + i * width, y, width - 6, 22 }, 13.5f, c);
        };
        row (top, heads, theme->dimText);
        g.setColour (theme->lines);
        g.fillRect (30, top + 21, getWidth() - 60, 1);
        for (int i = 0; i < rows && i < (int) shown.size(); ++i)
        {
            const auto& r = *shown[shown.size() - 1 - (size_t) i];
            juce::StringArray cells { juce::Time (r.when).formatted ("%d %b, %H:%M"), juce::String (r.percent()) + "%" };
            if (both)
                for (int h : { 1, 0 }) cells.add (r.hasHands() ? juce::String (r.hand[h].percent()) + "%" : juce::String ("-"));
            cells.addArray (juce::StringArray { juce::String (r.missed()), juce::String (r.wrong) });
            if (timing) cells.addArray (juce::StringArray { juce::String (r.timingPercent()) + "%", r.speedText() });
            if (levels) cells.add (juce::String (r.level));
            cells.add (r.streak > 0 ? juce::String (r.streak) : juce::String ("-"));
            row (top + 22 * (i + 1), cells, theme->text);
        }
    }

    juce::String allPractice, currentId, name;
    SongProgress progress;
    std::vector<SongProgress> songs;
    const Theme* const& theme;
    std::vector<const Performance*> shown, recentRuns;      // of the chosen kind, oldest first; the second is what the chart shows
    juce::Rectangle<float> plot;
    int hovered = -1;
    juce::ComboBox songChoice, choice;
    struct Row { const SectionScore* last; int best, times; };
    View view = playthroughs;
    std::vector<Row> rows;                                  // of the sections
    int firstRow = 0;                                       // the first one on the screen, in both lists
    juce::OwnedArray<juce::TextButton> listens, saves;      // for each recording, newest first
    juce::TextButton playthroughTab { "Playthroughs" }, sectionTab { "Sections" }, recordingTab { "Recordings" };
    juce::TextButton drill { "Practice trouble spots" };
    juce::TextButton plan { "Practice plan" };
    juce::TextButton close { "Back to practice" };
};
