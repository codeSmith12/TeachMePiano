// The ear training screen. Covers the whole window. The keys show nothing about the answer until you have given yours.
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "EarTraining.h"
#include "Theme.h"

class EarPanel : public juce::Component
{
public:
    std::function<void (const std::vector<EarNote>&)> onPlay;
    std::function<void()> onStop, onSave, onClose;

    // As a part of the daily plan: how to go on to the next part, and the seconds left for this one. It only ever goes on when you say so.
    struct InPlan { juce::String next; std::function<double()> left; std::function<void()> goOn; };

    EarPanel (int whichKind, SongProgress& saved, std::vector<EarTraining::Tune> t, const Theme* const& th)
        : kind (whichKind), progress (saved), tunes (std::move (t)), theme (th)
    {
        setOpaque (true);
        for (auto* b : { &main, &again, &show, &onward, &close }) { addAndMakeVisible (b); b->setWantsKeyboardFocus (false); }
        main.setToggleState (true, juce::dontSendNotification);
        main.onClick = [this] { pressMain(); };
        again.onClick = [this] { hear(); };
        show.onClick = [this] { if (state == asking) answered (false); };
        close.onClick = [this] { if (onClose) onClose(); };
        onward.onClick = [this] { if (timeUp) startRound(); else if (inPlan.goOn) inPlan.goOn(); };
        for (int l = 1; l <= EarTraining::levels; ++l)
        {
            auto* b = levelButtons.add (new juce::TextButton ("Level " + juce::String (l)));
            addAndMakeVisible (b);
            b->setWantsKeyboardFocus (false);
            b->onClick = [this, l] { setLevel (l); };
        }
        update();
    }

    int level() const { return progress.fading[3].level; }

    void setPlan (InPlan p) { inPlan = std::move (p); update(); }

    // Space: start, hear it again, or go on
    void pressMain()
    {
        if (state == finished && timeUp) { if (inPlan.goOn) inPlan.goOn(); }
        else if (state == ready || state == finished) startRound();
        else if (state == asking) hear();
        else next();
    }

    void press (int pitch)
    {
        held.insert (pitch);
        repaint();
        if (state == asking)
        {
            if (clock() < listenUntil) return;              // still listening
            const auto s = answer.press (question, pitch);
            if (s != EarAnswer::waiting) answered (s == EarAnswer::right);
        }
        else if (state == wrong && clock() >= listenUntil)  // playing it right is the way on
        {
            hearAt = 0;                                     // you are already playing it
            const auto s = answer2.press (question, pitch);
            if (s == EarAnswer::right) { fixed = true; goOnAt = clock() + 1.0; update(); }
            else if (s == EarAnswer::wrong) answer2 = {};
        }
    }

    void release (int pitch) { held.erase (pitch); releasedAt = clock(); repaint(); }

    // call often
    void tick()
    {
        if (goOnAt > 0 && clock() >= goOnAt && held.empty() && clock() >= releasedAt + afterRelease) next();
        if (hearAt > 0 && clock() >= hearAt)
        {
            hearAt = 0;
            if (onPlay) onPlay (question.sound);
        }
    }

    void resized() override
    {
        close.setBounds (getWidth() - 160, 24, 130, 30);
        for (int i = 0; i < levelButtons.size(); ++i) levelButtons[i]->setBounds (30 + i * 88, 96, 82, 28);
        const int y = keysTop() - 58;
        main.setBounds (30, y, 190, 38);
        again.setBounds (230, y, 130, 38);
        show.setBounds (again.isVisible() ? 370 : 230, y, 130, 38);
        onward.setBounds (230, y, 130, 38);
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (theme->back);
        text (g, "Ear training: " + EarTraining::kindName (kind), { 30, 22, getWidth() - 210, 34 }, 24, theme->text);
        text (g, EarTraining::about (kind), { 30, 60, getWidth() - 60, 22 }, 15, theme->dimText);
        text (g, EarTraining::describe (kind, level()), { 30 + 88 * EarTraining::levels + 8, 96, getWidth() - 520, 28 }, 15, theme->text);

        // the ten questions: a tick, a cross, or still to come
        for (int i = 0; i < EarTraining::perRound && state != ready; ++i)
        {
            const auto dot = juce::Rectangle<float> (30 + (float) i * 34, 146, 24, 24);
            const bool over = i < (int) results.size();
            g.setColour (! over ? theme->button : results[(size_t) i] ? theme->accent : wrongColour());
            g.fillEllipse (dot);
            if (! over && i == (int) results.size() && state != finished) { g.setColour (theme->bar); g.drawEllipse (dot.reduced (1), 2); }
            if (! over) continue;
            g.setColour (juce::Colours::white);
            const auto c = dot.getCentre();
            juce::Path mark;
            if (results[(size_t) i]) { mark.startNewSubPath (c.x - 5, c.y); mark.lineTo (c.x - 1.5f, c.y + 4); mark.lineTo (c.x + 5, c.y - 4); }
            else { mark.startNewSubPath (c.x - 4, c.y - 4); mark.lineTo (c.x + 4, c.y + 4); mark.startNewSubPath (c.x + 4, c.y - 4); mark.lineTo (c.x - 4, c.y + 4); }
            g.strokePath (mark, juce::PathStrokeType (2.2f));
        }

        text (g, headline(), { 30, 186, getWidth() - 60, 36 }, 26, state == wrong && ! fixed ? wrongColour().brighter (0.2f) : theme->text);
        text (g, detail(), { 30, 226, getWidth() - 60, 24 }, 16, theme->dimText);
        paintKeys (g);
    }

private:
    enum State { ready, asking, right, wrong, finished };

    static double clock() { return juce::Time::getMillisecondCounterHiRes() * 0.001; }
    static juce::Colour wrongColour() { return juce::Colour (0xffff5252); }
    int keysTop() const { return getHeight() - juce::jlimit (110, 190, getHeight() / 4) - 24; }

    void setLevel (int l)
    {
        progress.fading[3].level = l;
        results.clear();
        change = 0;
        timeUp = false;
        state = ready;
        goOnAt = hearAt = 0;
        if (onStop) onStop();
        if (onSave) onSave();
        update();
    }

    void startRound()
    {
        results.clear();
        change = 0;
        timeUp = false;
        pool = EarTraining::all (kind, level(), tunes);
        next();
    }

    void next()
    {
        goOnAt = hearAt = 0;
        if ((int) results.size() >= EarTraining::perRound) return finish();
        if (pool.empty()) return;
        question = EarTraining::pick (pool, progress.misses, question.key, random);
        answer = answer2 = {};
        fixed = false;
        state = asking;
        hear();
        update();
    }

    void hear()
    {
        if (state == ready || state == finished) return;
        hearAt = 0;
        if (state == asking) answer = {};                   // a fresh try
        listenUntil = clock() + (state == asking ? question.listenUntil() : 0);
        if (onPlay) onPlay (question.sound);
        repaint();
    }

    void answered (bool good)
    {
        results.push_back (good);
        EarTraining::remember (progress.misses, question.learned(), good);
        state = good ? right : wrong;
        if (good) goOnAt = clock() + 1.4;
        else
        {
            hearAt = clock() + 0.7;                         // so that you hear it while you see it, but your own note first
            listenUntil = clock() + 0.3;                    // not the rest of a chord you were still pressing
        }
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
        p.total = EarTraining::perRound;
        p.correct = good;
        progress.runs.push_back (p);
        const int to = EarTraining::levelAfter (level(), good);
        change = to - level();
        progress.fading[3].level = to;
        timeUp = inPlan.left && inPlan.left() <= 0;
        if (onSave) onSave();
        update();
    }

    juce::String headline() const
    {
        const int good = (int) std::count (results.begin(), results.end(), true);
        switch (state)
        {
            case ready:    return "Ready when you are.";
            case asking:   return "Listen, then play it.";
            case right:    return "Right! " + question.name;
            case wrong:    return fixed ? "That's it! " + question.name : "Answer: " + question.name;
            default:       return juce::String (good) + " of " + juce::String (EarTraining::perRound) + " right. "
                                  + (change > 0 ? "Up to level " + juce::String (level()) + "!" : change < 0 ? "Back to level " + juce::String (level()) + " for now."
                                     : good >= 8 ? "This is the top level!" : "Good practice, same level again.");
        }
    }

    juce::String detail() const
    {
        switch (state)
        {
            case ready:    return "Ten questions. 8 or more right go up a level, 5 or fewer go down. Answer on your piano.";
            case asking:   return question.prompt;
            case right:    return answer.octaves == 0 ? juce::String() : "You played it " + juce::String (std::abs (answer.octaves)) + (std::abs (answer.octaves) == 1 ? " octave " : " octaves ") + (answer.octaves > 0 ? "higher" : "lower") + ", which is fine.";
            case wrong:
            {
                juce::StringArray names, tune;
                for (int p : answer.played) names.add (EarTraining::noteName (p));
                if (kind == EarTraining::melodies) for (int p : question.answer) tune.add (EarTraining::noteName (p));      // the keys do not show the order
                return (tune.isEmpty() ? juce::String() : "It goes " + tune.joinIntoString (", ") + ". ") + (names.isEmpty() ? juce::String() : "You played " + names.joinIntoString (", ") + ". ") + (fixed ? "" : "Now play it right, or press Space to go on.");
            }
            default:
            {
                int best = 0, rounds = 0;
                for (auto& r : progress.runs) if (r.level == progress.runs.back().level) { best = juce::jmax (best, r.correct); ++rounds; }
                return "Best at level " + juce::String (progress.runs.back().level) + ": " + juce::String (best) + " of " + juce::String (EarTraining::perRound)
                       + ", in " + juce::String (rounds) + (rounds == 1 ? " round." : " rounds.")
                       + (! inPlan.left ? juce::String() : timeUp ? juce::String (" The time for this part of your plan is up.")
                          : " About " + juce::String (juce::jmax (1, juce::roundToInt (inPlan.left() / 60))) + " min left for this part of your plan.");
            }
        }
    }

    void paintKeys (juce::Graphics& g)
    {
        const int low = 48, high = 84;
        const auto isBlack = [] (int p) { return juce::MidiMessage::isMidiNoteBlack (p); };
        int whites = 0;
        for (int p = low; p <= high; ++p) whites += ! isBlack (p);
        const auto area = juce::Rectangle<int> (30, keysTop(), getWidth() - 60, getHeight() - keysTop() - 24).toFloat();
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
                const bool mistake = state == wrong && ! fixed && ! inAnswer && p != question.given && std::find (answer.played.begin(), answer.played.end(), p) != answer.played.end();
                auto colour = b ? theme->blackKey : theme->whiteKey;
                if (held.count (p) > 0) colour = colour.interpolatedWith (theme->dimText, 0.6f);
                if (inAnswer) colour = theme->hand[0][0];
                if (mistake) colour = wrongColour();
                g.setColour (colour);
                g.fillRoundedRectangle (r, 3);
                if (b) { g.setColour (theme->dimText.withAlpha (0.5f)); g.drawRoundedRectangle (r, 3, 1); }
                const auto label = r.withTop (r.getBottom() - 26);
                g.setFont (juce::FontOptions (13.0f));
                g.setColour (juce::Colour (0xff101014));
                if (inAnswer) g.drawFittedText (EarTraining::noteName (p), label.toNearestInt(), juce::Justification::centred, 1, 0.6f);
                else if (mistake) g.drawText ("x", label, juce::Justification::centred);
                else if ((state == asking || open) && p == question.given)      // told before you answer
                {
                    g.setColour (theme->accent);
                    g.fillEllipse (juce::Rectangle<float> (12, 12).withCentre (label.getCentre()));
                }
                else if (p % 12 == 0) g.drawText (EarTraining::noteName (p), label, juce::Justification::centred);
            }
        }
    }

    void update()
    {
        for (int i = 0; i < levelButtons.size(); ++i) levelButtons[i]->setToggleState (i + 1 == level(), juce::dontSendNotification);
        main.setButtonText (state == ready ? "Start (Space)" : state == asking ? "Hear it again (Space)" : state == finished ? (timeUp ? inPlan.next : juce::String ("Another round")) + " (Space)"
                            : (int) results.size() >= EarTraining::perRound ? "See the result (Space)" : "Next (Space)");
        again.setVisible (state == right || state == wrong);
        show.setVisible (state == asking);
        onward.setButtonText (timeUp ? juce::String ("Another round") : inPlan.next);
        onward.setVisible (inPlan.goOn != nullptr && (state == ready || state == finished));
        resized();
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
    const std::vector<EarTraining::Tune> tunes;
    const Theme* const& theme;
    State state = ready;
    std::vector<EarQuestion> pool;
    EarQuestion question;
    EarAnswer answer, answer2;          // yours, and playing it right after a mistake
    bool fixed = false;
    std::vector<bool> results;
    int change = 0;
    static constexpr double afterRelease = 0.6;      // seconds of quiet between your note and the next question
    double listenUntil = 0, goOnAt = 0, hearAt = 0, releasedAt = 0;
    std::set<int> held;
    InPlan inPlan;
    bool timeUp = false;                // the time for this part of the plan was up when the round ended
    juce::Random random;
    juce::TextButton main, again { "Hear it again" }, show { "I don't know" }, onward, close { "Back to practice" };
    juce::OwnedArray<juce::TextButton> levelButtons;
};
