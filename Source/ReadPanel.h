// The reading screen: a staff, and the keys below it. The keys show nothing about the answer until you have given yours.
#pragma once
#include "Reading.h"
#include "SheetView.h"

class ReadPanel : public juce::Component
{
public:
    std::function<void()> onSave, onClose;

    ReadPanel (int whichKind, SongProgress& saved, const Theme* const& th) : kind (whichKind), progress (saved), theme (th)
    {
        setOpaque (true);
        for (auto* b : { &main, &show, &close }) { addAndMakeVisible (b); b->setWantsKeyboardFocus (false); }
        main.setToggleState (true, juce::dontSendNotification);
        main.onClick = [this] { pressMain(); };
        show.onClick = [this] { if (state == asking) answered (false); };
        close.onClick = [this] { if (onClose) onClose(); };
        for (int l = 1; l <= Reading::levels; ++l)
        {
            auto* b = levelButtons.add (new juce::TextButton ("Level " + juce::String (l)));
            addAndMakeVisible (b);
            b->setWantsKeyboardFocus (false);
            b->onClick = [this, l] { setLevel (l); };
        }
        view.setMusic (Sheet::write (Song(), true));
        update();
    }

    int level() const { return progress.fading[3].level; }

    // Space: start, or go on
    void pressMain()
    {
        if (state == ready || state == finished) startRound();
        else if (state == right || state == wrong) next();
    }

    void press (int pitch)
    {
        held.insert (pitch);
        repaint();
        if (state == right && goOnAt > 0) return;
        if (state != asking && (state != wrong || fixed)) return;
        const bool good = pitch == question.answer[done];
        if (state == asking && ! good) { played = pitch; return answered (false); }
        done = good ? done + 1 : pitch == question.answer[0] ? 1 : 0;       // after a mistake you may start again
        if (done < question.answer.size()) return;
        if (state == asking) { readingTime += clock() - askedAt; ++readIn; return answered (true); }
        fixed = true;
        goOnAt = clock() + 0.8;
        update();
    }

    void release (int pitch) { held.erase (pitch); releasedAt = clock(); repaint(); }

    // call often
    void tick() { if (goOnAt > 0 && clock() >= goOnAt && held.empty() && clock() >= releasedAt + 0.25) next(); }

    void resized() override
    {
        close.setBounds (getWidth() - 160, 24, 130, 30);
        for (int i = 0; i < levelButtons.size(); ++i) levelButtons[i]->setBounds (30 + i * 88, 96, 82, 28);
        const int y = keysTop() - 50;
        main.setBounds (30, y, 190, 38);
        show.setBounds (230, y, 130, 38);
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (theme->back);
        text (g, "Reading: " + Reading::kindName (kind), { 30, 22, getWidth() - 210, 34 }, 24, theme->text);
        text (g, Reading::about (kind), { 30, 60, getWidth() - 60, 22 }, 15, theme->dimText);
        text (g, Reading::describe (kind, level()), { 30 + 88 * Reading::levels + 8, 96, getWidth() - 520, 28 }, 15, theme->text);

        for (int i = 0; i < Reading::perRound && state != ready; ++i)       // green when right, red when wrong
        {
            const auto dot = juce::Rectangle<float> (30 + (float) i * 22, 139, 14, 14);
            const bool over = i < (int) results.size();
            g.setColour (! over ? theme->button : results[(size_t) i] ? theme->accent : wrongColour());
            g.fillEllipse (dot);
            if (! over && i == (int) results.size() && state != finished) { g.setColour (theme->bar); g.drawEllipse (dot.reduced (0.5f), 1.5f); }
        }
        text (g, headline(), { 30, 162, getWidth() - 60, 32 }, 24, state == wrong && ! fixed ? wrongColour().brighter (0.2f) : theme->text);
        g.setColour (theme->dimText);
        g.setFont (juce::FontOptions (16.0f));
        g.drawFittedText (detail(), { 30, 196, getWidth() - 60, 38 }, juce::Justification::topLeft, 2, 0.9f);
        paintStaff (g);
        paintKeys (g);
    }

private:
    enum State { ready, asking, right, wrong, finished };
    static constexpr int low = 36, high = 84;           // the keys shown

    static double clock() { return juce::Time::getMillisecondCounterHiRes() * 0.001; }
    static juce::Colour wrongColour() { return juce::Colour (0xffff5252); }
    int keysTop() const { return getHeight() - juce::jlimit (90, 170, getHeight() / 5) - 20; }

    void setLevel (int l)
    {
        progress.fading[3].level = l;
        results.clear();
        change = 0;
        state = ready;
        goOnAt = 0;
        view.setMusic (Sheet::write (Song(), true));
        if (onSave) onSave();
        update();
    }

    void startRound()
    {
        results.clear();
        change = readIn = 0;
        readingTime = 0;
        pool = Reading::all (kind, level(), random);
        next();
    }

    void next()
    {
        goOnAt = 0;
        if ((int) results.size() >= Reading::perRound) return finish();
        if (pool.empty()) return;
        question = EarTraining::pick (pool, progress.misses, question.key, random);
        notes = question.song();
        view.setMusic (Sheet::write (notes, true));
        done = 0;
        played = -1;
        fixed = false;
        state = asking;
        askedAt = clock();
        update();
    }

    void answered (bool good)
    {
        results.push_back (good);
        if (question.answer.size() <= 2) EarTraining::remember (progress.misses, question.learned(), good);
        state = good ? right : wrong;
        done = 0;
        if (good) goOnAt = clock() + 0.6;
        update();
    }

    void finish()
    {
        state = finished;
        const int good = (int) std::count (results.begin(), results.end(), true);
        Performance p;
        p.when = juce::Time::currentTimeMillis();
        p.kind = Performance::memory;
        p.level = level();
        p.total = Reading::perRound;
        p.correct = good;
        progress.runs.push_back (p);
        const int to = EarTraining::levelAfter (level(), good);
        change = to - level();
        progress.fading[3].level = to;
        view.setMusic (Sheet::write (Song(), true));
        if (onSave) onSave();
        update();
    }

    juce::String headline() const
    {
        switch (state)
        {
            case ready:    return "Ready when you are.";
            case asking:   return question.answer.size() == 1 ? "Play this note." : "Play these notes.";
            case right:    return "Right! " + question.name;
            case wrong:    return (fixed ? "That's it! " : "Answer: ") + question.name;
            default:       return juce::String ((int) std::count (results.begin(), results.end(), true)) + " of " + juce::String (Reading::perRound) + " right. "
                                  + (change > 0 ? "Up to level " + juce::String (level()) + "!" : change < 0 ? "Back to level " + juce::String (level()) + " for now."
                                     : results.size() > 0 && std::count (results.begin(), results.end(), true) >= 8 ? "This is the top level!" : "Good practice, same level again.");
        }
    }

    juce::String detail() const
    {
        switch (state)
        {
            case ready:    return "Ten questions. 8 or more right go up a level, 5 or fewer go down. Take your time: being right comes first, speed comes by itself.";
            case asking:   return question.prompt;
            case right:    return {};
            case wrong:
            {
                juce::String s;
                if (played >= 0)
                    s = (played - question.answer[0]) % 12 == 0 && question.answer.size() == 1 ? "You played " + Reading::noteName (played) + ": the right letter, in another octave. " : "You played " + Reading::noteName (played) + ". ";
                const auto how = Reading::explain (kind, question);
                return s + how + (how.isEmpty() ? "" : " ") + (fixed ? "" : "Now play it right, or press Space to go on.");
            }
            default:
            {
                int best = 0;
                for (auto& r : progress.runs) if (r.level == progress.runs.back().level) best = juce::jmax (best, r.correct);
                return "Best at level " + juce::String (progress.runs.back().level) + ": " + juce::String (best) + " of " + juce::String (Reading::perRound) + "."
                       + (readIn == 0 ? juce::String() : " Right answers took you " + juce::String (readingTime / readIn, 1) + " seconds on average.");
            }
        }
    }

    void paintStaff (juce::Graphics& g)
    {
        const juce::Rectangle<float> area (30, 238, (float) getWidth() - 60, (float) (keysTop() - 60 - 238));
        // the same room for every question, so that the staves do not jump, and the way they are printed: middle C in the middle
        const float above = 3.4f, below = 3.4f, unit = juce::jlimit (5.0f, 15.0f, area.getHeight() / (above + 4 + view.space().between + 4 + below));
        const float width = juce::jmin (area.getWidth() / unit, 46.0f);
        auto lines = view.lines (width, false);
        SheetLine line;
        if (lines.empty()) { line.barLines = { width }; }
        else line = lines[0];
        const float wide = juce::jmax (22.0f, line.columns.empty() ? 0.0f : line.columns.back().second + 2);
        line.width = wide;
        const juce::Point<float> at (area.getCentreX() - wide * unit / 2, area.getY() + (area.getHeight() - (above + 8 + view.space().between + below) * unit) / 2 + above * unit);
        const auto colour = [&] (size_t) { return state == asking ? theme->text : state == wrong && ! fixed ? wrongColour().brighter (0.3f) : theme->hand[0][0]; };
        view.drawLine (g, line, at, unit, { theme->dimText, theme->back, theme->text, colour });
        if (state != right && state != wrong && ! (state == asking && done > 0)) return;
        // names under the notes once you have answered, and a mark at the ones you have played
        for (size_t i = 0; i < notes.notes.size(); ++i)
        {
            const float x = at.x + line.xOf (notes.notes[i].start * Sheet::beat) * unit;
            const float y = at.y + (view.top (question.hand) + (question.hand == 0 ? -2.6f : 7.0f)) * unit;
            const auto place = juce::Rectangle<float> (60, 20).withCentre ({ x, y });
            if (state == asking) { if (i < done) { g.setColour (theme->accent.brighter (0.3f)); g.fillEllipse (juce::Rectangle<float> (7, 7).withCentre ({ x, y })); } continue; }
            g.setColour (theme->text);
            g.setFont (juce::FontOptions (16.0f));
            g.drawText (Reading::noteName (notes.notes[i].pitch), place, juce::Justification::centred, false);
        }
    }

    void paintKeys (juce::Graphics& g)
    {
        const auto isBlack = [] (int p) { return juce::MidiMessage::isMidiNoteBlack (p); };
        int whites = 0;
        for (int p = low; p <= high; ++p) whites += ! isBlack (p);
        const auto area = juce::Rectangle<int> (30, keysTop(), getWidth() - 60, getHeight() - keysTop() - 20).toFloat();
        const float w = area.getWidth() / (float) whites;
        const bool open = state == right || state == wrong;
        for (int black = 0; black < 2; ++black)
        {
            float x = area.getX();
            for (int p = low; p <= high; ++p)
            {
                const bool b = isBlack (p);
                const auto r = b ? juce::Rectangle<float> (x - w * 0.3f, area.getY(), w * 0.6f, area.getHeight() * 0.62f) : juce::Rectangle<float> (x, area.getY(), w, area.getHeight()).reduced (0.75f, 0);
                if (! b) x += w;
                if (b != (black == 1)) continue;
                const bool inAnswer = open && std::find (question.answer.begin(), question.answer.end(), p) != question.answer.end();
                auto colour = b ? theme->blackKey : theme->whiteKey;
                if (held.count (p) > 0) colour = colour.interpolatedWith (theme->dimText, 0.6f);
                if (inAnswer) colour = theme->hand[0][0];
                if (state == wrong && ! fixed && p == played && ! inAnswer) colour = wrongColour();
                g.setColour (colour);
                g.fillRoundedRectangle (r, 3);
                if (b) { g.setColour (theme->dimText.withAlpha (0.5f)); g.drawRoundedRectangle (r, 3, 1); }
                const auto label = r.withTop (r.getBottom() - 24);
                g.setFont (juce::FontOptions (13.0f));
                g.setColour (juce::Colour (0xff101014));
                if (state == asking && p == question.given)
                {
                    g.setColour (theme->accent);
                    g.fillEllipse (juce::Rectangle<float> (12, 12).withCentre (label.getCentre()));
                }
                else if (inAnswer || p == 60) g.drawFittedText (Reading::noteName (p), label.toNearestInt(), juce::Justification::centred, 1, 0.6f);
            }
        }
    }

    void update()
    {
        for (int i = 0; i < levelButtons.size(); ++i) levelButtons[i]->setToggleState (i + 1 == level(), juce::dontSendNotification);
        main.setButtonText (state == ready ? "Start (Space)" : state == finished ? "Another round (Space)" : (int) results.size() >= Reading::perRound ? "See the result (Space)" : "Next (Space)");
        main.setVisible (state != asking);
        show.setVisible (state == asking);
        show.setBounds (main.getBounds().withWidth (130));
        repaint();
    }

    static void text (juce::Graphics& g, const juce::String& s, juce::Rectangle<int> r, float size, juce::Colour c)
    {
        g.setColour (c);
        g.setFont (juce::FontOptions (size));
        g.drawText (s, r, juce::Justification::centredLeft);
    }

    const int kind;
    SongProgress& progress;
    const Theme* const& theme;
    State state = ready;
    std::vector<ReadQuestion> pool;
    ReadQuestion question;
    Song notes;                         // the question, as it is on the staff
    SheetView view;
    size_t done = 0;                    // how many of its notes you have played
    int played = -1, change = 0, readIn = 0;        // played: the wrong key
    bool fixed = false;
    std::vector<bool> results;
    double askedAt = 0, goOnAt = 0, releasedAt = 0, readingTime = 0;
    std::set<int> held;
    juce::Random random;
    juce::TextButton main, show { "Show me" }, close { "Back to practice" };
    juce::OwnedArray<juce::TextButton> levelButtons;
};
