// The screen for the daily practice plan. Covers the whole window, like My progress.
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "Plan.h"
#include "Theme.h"

class PlanPanel : public juce::Component
{
public:
    std::function<void()> onClose, onStart;
    std::function<void (int)> onMinutes;

    PlanPanel (Plan p, const Theme* const& t) : plan (std::move (p)), theme (t)
    {
        setOpaque (true);
        for (auto* b : { &close, &start }) { addAndMakeVisible (b); b->setWantsKeyboardFocus (false); }
        close.onClick = [this] { if (onClose) onClose(); };
        start.onClick = [this] { if (onStart) onStart(); };
        start.setToggleState (true, juce::dontSendNotification);        // stands out as the main one
        for (int minutes : { 10, 15, 20, 30 })
        {
            auto* b = lengths.add (new juce::TextButton (juce::String (minutes) + " min"));
            addAndMakeVisible (b);
            b->setWantsKeyboardFocus (false);
            b->onClick = [this, minutes]
            {
                plan.minutes = minutes;
                if (! plan.items.empty()) plan.share();
                if (onMinutes) onMinutes (minutes);
                update();
            };
        }
        for (int i = 0; i < mostRows; ++i)
        {
            auto* s = swaps.add (new juce::TextButton ("Swap"));
            auto* k = skips.add (new juce::TextButton ("Skip"));
            for (auto* b : { s, k }) { addChildComponent (b); b->setWantsKeyboardFocus (false); }
            s->onClick = [this, i] { plan.swap ((size_t) i); update(); };
            k->onClick = [this, i] { plan.skip ((size_t) i); update(); };
        }
        update();
    }

    const Plan& getPlan() const { return plan; }

    void resized() override
    {
        close.setBounds (getWidth() - 160, 24, 130, 30);
        for (int i = 0; i < lengths.size(); ++i) lengths[i]->setBounds (120 + i * 84, 76, 78, 28);
        for (int i = 0; i < mostRows; ++i)
        {
            const auto r = row (i);
            skips[i]->setBounds (r.getRight() - 82, r.getCentreY() - 15, 70, 30);
            swaps[i]->setBounds (r.getRight() - 160, r.getCentreY() - 15, 70, 30);
        }
        start.setBounds (30, row ((int) plan.items.size()).getY() + 6, 180, 38);
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (theme->back);
        text (g, "Today's practice plan", { 30, 22, getWidth() - 210, 34 }, 24, theme->text);
        text (g, "How long?", { 30, 76, 90, 28 }, 15, theme->dimText);
        for (int i = 0; i < (int) plan.items.size(); ++i)
        {
            const auto& item = plan.items[(size_t) i];
            const auto& c = item.now();
            auto r = row (i);
            g.setColour (theme->button);
            g.fillRoundedRectangle (r.toFloat(), 8);
            g.setColour (theme->accent);
            g.fillRoundedRectangle (r.toFloat().withWidth (5), 2.5f);
            r = r.withTrimmedLeft (18).withTrimmedRight (170);
            auto left = r.removeFromLeft (76);
            text (g, juce::String (item.minutes) + " min", left, 19, theme->bar);
            r.reduce (0, 9);
            const auto hands = c.hands == 1 ? ", right hand" : c.hands == 2 ? ", left hand" : "";
            text (g, Plan::kindName (item.kind), r.removeFromTop (17), 13, theme->dimText);
            text (g, c.title + hands, r.removeFromTop (26), 18, theme->text);
            text (g, c.reason, r.removeFromTop (18), 13.5f, theme->dimText);
        }
        const int y = start.getY();
        if (plan.items.empty()) text (g, "Everything is skipped. Close this and open the plan again to start over.", { 30, y, getWidth() - 60, 38 }, 16, theme->text);
        else text (g, "The app moves on only between playthroughs, never while you are playing.", { 226, y, getWidth() - 256, 38 }, 14, theme->dimText);
    }

private:
    static constexpr int mostRows = 4;

    juce::Rectangle<int> row (int i) const { return { 30, 120 + i * 92, getWidth() - 60, 82 }; }

    void update()
    {
        for (int i = 0; i < mostRows; ++i)
        {
            const bool used = i < (int) plan.items.size();
            swaps[i]->setVisible (used);
            skips[i]->setVisible (used);
            swaps[i]->setEnabled (used && plan.canSwap ((size_t) i));
        }
        for (auto* b : lengths) b->setToggleState (b->getButtonText().getIntValue() == plan.minutes, juce::dontSendNotification);
        start.setVisible (! plan.items.empty());
        resized();
        repaint();
    }

    static void text (juce::Graphics& g, const juce::String& s, juce::Rectangle<int> r, float size, juce::Colour c)
    {
        g.setColour (c);
        g.setFont (juce::FontOptions (size));
        g.drawText (s, r, juce::Justification::centredLeft);
    }

    Plan plan;
    const Theme* const& theme;
    juce::TextButton close { "Back to practice" }, start { "Start (Space)" };
    juce::OwnedArray<juce::TextButton> lengths, swaps, skips;
};
