// A walk through the app, one step at a time: a ring around the button it is about, and a card that says what it does.
// You try the real buttons yourself; the tour changes nothing. Shown after the first question, and from Settings.
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "Theme.h"

struct TourStep
{
    juce::Component* target;            // nullptr: about the app as a whole
    juce::String title, text;
    std::function<bool()> tried;        // whether you have just done it, which gets a tick. It never moves on by itself
};

// Around the button. Clicks go through it.
class TourRing : public juce::Component
{
public:
    const Theme* const* theme = nullptr;
    TourRing() { setInterceptsMouseClicks (false, false); }

    void paint (juce::Graphics& g) override
    {
        if (theme == nullptr) return;
        g.setColour ((*theme)->bar);
        g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (1.5f), 9, 2.5f);
    }
};

class TourCard : public juce::Component
{
public:
    std::function<void()> onEnd;
    const Theme* const* theme = nullptr;

    TourCard()
    {
        for (auto* b : { &skip, &back, &next })
        {
            addAndMakeVisible (b);
            b->setWantsKeyboardFocus (false);
        }
        for (auto* b : { &skip, &back }) b->getProperties().set ("kind", "quiet");
        next.setToggleState (true, juce::dontSendNotification);      // the main button
        skip.onClick = [this] { if (onEnd) onEnd(); };
        back.onClick = [this] { go (at - 1); };
        next.onClick = [this] { if (at + 1 < (int) steps.size()) go (at + 1); else if (onEnd) onEnd(); };
    }

    void start (std::vector<TourStep> all)
    {
        steps = std::move (all);
        go (0);
    }

    bool isOn() const                { return ! steps.empty(); }
    void stop()                      { steps.clear(); setVisible (false); }
    const TourStep& step() const     { return steps[(size_t) at]; }
    int number() const               { return at; }

    // small: one line, while you play
    void follow (bool nowSmall)
    {
        const bool did = step().tried && step().tried();
        if (did && ! before) done = true;           // only what happened during this step counts
        before = did;
        if (nowSmall != small || done != shownDone)
        {
            small = nowSmall;
            shownDone = done;
            layOut();
        }
    }

    void paint (juce::Graphics& g) override
    {
        if (theme == nullptr || ! isOn()) return;
        const auto& t = **theme;
        const auto r = getLocalBounds().toFloat().reduced (0.5f);
        g.setColour (t.back.interpolatedWith (t.button, 0.9f).withAlpha (small ? 0.93f : 1.0f));
        g.fillRoundedRectangle (r, 10);
        g.setColour (t.dimText.withAlpha (0.35f));
        g.drawRoundedRectangle (r, 10, 1);
        g.setColour (t.text);
        g.setFont (titleFont());
        const auto title = getLocalBounds().withTrimmedLeft (16).withHeight (small ? getHeight() : 44);
        g.drawFittedText (step().title, title.withRight (small ? next.getX() - 8 : getWidth() - 74), juce::Justification::centredLeft, 1);
        if (small) return;
        g.setColour (t.dimText);
        g.setFont (juce::FontOptions (13.5f));
        g.drawText (juce::String (at + 1) + " of " + juce::String (steps.size()), title.withRight (getWidth() - 16), juce::Justification::centredRight);
        written().draw (g, { 16, 42, (float) width - 32, (float) getHeight() - 42 - 50 });
        if (done)
        {
            const float y = (float) back.getBounds().getCentreY(), x = (float) skip.getRight() + 12;
            juce::Path tick;
            tick.startNewSubPath (x, y);
            tick.lineTo (x + 4, y + 5);
            tick.lineTo (x + 12, y - 5);
            g.setColour (t.bar);
            g.strokePath (tick, juce::PathStrokeType (2.2f));
            g.setFont (juce::FontOptions (14.5f));
            g.drawText ("Done", juce::Rectangle<float> (x + 18, y - 10, 50, 20), juce::Justification::centredLeft);
        }
    }

    static constexpr int width = 430;

private:
    static juce::FontOptions titleFont() { return juce::FontOptions (17.0f, juce::Font::bold); }

    juce::TextLayout written() const
    {
        juce::AttributedString s;
        s.setLineSpacing (3);
        s.append (step().text, juce::FontOptions (15.5f), theme != nullptr ? (*theme)->text : juce::Colours::white);
        juce::TextLayout l;
        l.createLayout (s, (float) width - 32);
        return l;
    }

    void go (int to)
    {
        at = juce::jlimit (0, (int) steps.size() - 1, to);
        done = shownDone = false;
        before = step().tried && step().tried();
        layOut();
    }

    void layOut()
    {
        const bool last = at + 1 == (int) steps.size();
        next.setButtonText (at == 0 && ! small ? "Start" : last ? "Finish" : "Next");
        skip.setVisible (! small && ! last);
        back.setVisible (! small && at > 0);
        if (small)
        {
            const int w = juce::roundToInt (juce::GlyphArrangement::getStringWidth (titleFont(), step().title));
            setSize (16 + w + 14 + 74 + 6, 38);
            next.setBounds (getWidth() - 80, 5, 74, 28);
        }
        else
        {
            setSize (width, 42 + juce::roundToInt (std::ceil (written().getHeight())) + 12 + 50);
            const int y = getHeight() - 42;
            next.setBounds (width - 12 - 84, y, 84, 30);
            back.setBounds (next.getX() - 72, y, 66, 30);
            skip.setBounds (8, y, 90, 30);
        }
        repaint();
    }

    std::vector<TourStep> steps;
    int at = 0;
    bool small = false, done = false, before = false, shownDone = false;
    juce::TextButton skip { "Skip tour" }, back { "Back" }, next { "Next" };
};
