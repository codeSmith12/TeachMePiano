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
    std::function<void (const std::set<juce::String>&)> onTopics;       // the topics turned off, to be saved at each change
    std::function<Plan()> newPlan;

    PlanPanel (Plan p, std::set<juce::String> topicsOff, const Theme* const& t) : plan (std::move (p)), off (std::move (topicsOff)), theme (t)
    {
        setOpaque (true);
        for (auto* b : { &close, &start, &include }) { addAndMakeVisible (b); b->setWantsKeyboardFocus (false); }
        close.onClick = [this] { if (onClose) onClose(); };
        start.onClick = [this] { pressMain(); };
        include.onClick = [this] { choose (! choosing); };
        for (auto& topic : Plan::topics())
        {
            auto* b = ticks.add (new juce::ToggleButton (topic.name));
            addChildComponent (b);
            b->setWantsKeyboardFocus (false);
            b->onClick = [this, b, id = topic.id] { setTopic (id, b->getToggleState()); update(); };
        }
        for (auto g : { Plan::exercises, Plan::earTraining, Plan::songs })          // each group as a whole
        {
            auto* b = groupTicks.add (new juce::ToggleButton (Plan::groupName (g)));
            addChildComponent (b);
            b->setWantsKeyboardFocus (false);
            b->onClick = [this, b, g]
            {
                for (auto& topic : Plan::topics()) if (topic.group == g) setTopic (topic.id, b->getToggleState());
                update();
            };
        }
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
            k->onClick = [this, i] { plan.skip ((size_t) i); skipped = true; update(); };
        }
        update();
    }

    const Plan& getPlan() const { return plan; }

    // Space: start the plan, or go back to it from the choices
    void pressMain()
    {
        if (choosing) choose (false);
        else if (! plan.items.empty() && onStart) onStart();
    }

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
        include.setBounds (120 + lengths.size() * 84 + 20, 76, 160, 28);
        start.setBounds (30, choosing ? topicsTop + 40 + 9 * tickHeight() : row ((int) plan.items.size()).getY() + 6, 180, 38);

        const int column = (getWidth() - 60) / 3;
        int next[3] {};
        for (int i = 0; i < ticks.size(); ++i)
        {
            const int g = Plan::topics()[(size_t) i].group;
            ticks[i]->setBounds (30 + g * column + 26, topicsTop + 36 + tickHeight() * next[g]++, column - 36, tickHeight());
        }
        for (int g = 0; g < groupTicks.size(); ++g) groupTicks[g]->setBounds (30 + g * column + 6, topicsTop, column - 16, 32);
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (theme->back);
        text (g, choosing ? "What your plan can include" : "Today's practice plan", { 30, 22, getWidth() - 210, 34 }, 24, theme->text);
        if (choosing) return paintChoices (g);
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
            r.reduce (0, (r.getHeight() - 62) / 2);
            const auto hands = c.hands == 1 ? ", right hand" : c.hands == 2 ? ", left hand" : "";
            text (g, Plan::kindName (item.kind), r.removeFromTop (17), 13, theme->dimText);
            text (g, c.title + hands, r.removeFromTop (26), 18, theme->text);
            text (g, c.reason, r.removeFromTop (18), 13.5f, theme->dimText);
        }
        const int y = start.getY();
        if (plan.items.empty()) text (g, ticksOn() == 0 ? "Everything is turned off. Click Choose what's in it and tick what you want to practice." : skipped ? "Everything is skipped. Close this and open the plan again to start over."
                                                         : "There is nothing to do yet with only these. Click Choose what's in it to add more.", { 30, y, getWidth() - 60, 38 }, 16, theme->text);
        else text (g, "The app moves on only between playthroughs, never while you are playing.", { 226, y, getWidth() - 256, 38 }, 14, theme->dimText);
    }

private:
    static constexpr int mostRows = 5, topicsTop = 124;

    int tickHeight() const { return juce::jlimit (26, 34, (getHeight() - topicsTop - 100) / 9); }

    // smaller in a small window, so that all of them fit
    juce::Rectangle<int> row (int i) const
    {
        const int step = juce::jlimit (70, 92, (getHeight() - 120 - 54) / mostRows);
        return { 30, 120 + i * step, getWidth() - 60, step - (step > 80 ? 10 : 6) };
    }

    int ticksOn() const
    {
        int n = 0;
        for (auto& t : Plan::topics()) n += off.count (t.id) == 0;
        return n;
    }

    void setTopic (const juce::String& id, bool on)
    {
        changed = true;
        if (on) off.erase (id);
        else off.insert (id);
        if (onTopics) onTopics (off);
    }

    void choose (bool open)
    {
        if (! open && changed && newPlan)
        {
            plan = newPlan();
            skipped = false;
        }
        changed = false;
        choosing = open;
        update();
    }

    void paintChoices (juce::Graphics& g)
    {
        text (g, "Tick what you want to be asked to practice. You can still open anything yourself.", { 30, 62, getWidth() - 60, 22 }, 15, theme->dimText);
        text (g, "A plan picks a few of these each day.", { 30, 84, getWidth() - 60, 22 }, 15, theme->dimText);
        const int column = (getWidth() - 60) / 3;
        g.setColour (theme->button);
        for (int i = 0; i < 3; ++i) g.fillRoundedRectangle (juce::Rectangle<int> (30 + i * column, topicsTop - 6, column - 10, 46 + 8 * tickHeight()).toFloat(), 8);
    }

    void update()
    {
        for (int i = 0; i < mostRows; ++i)
        {
            const bool used = ! choosing && i < (int) plan.items.size();
            swaps[i]->setVisible (used);
            skips[i]->setVisible (used);
            swaps[i]->setEnabled (used && plan.canSwap ((size_t) i));
        }
        for (auto* b : lengths)
        {
            b->setToggleState (b->getButtonText().getIntValue() == plan.minutes, juce::dontSendNotification);
            b->setVisible (! choosing);
        }
        for (int i = 0; i < ticks.size(); ++i)
        {
            ticks[i]->setToggleState (off.count (Plan::topics()[(size_t) i].id) == 0, juce::dontSendNotification);
            ticks[i]->setVisible (choosing);
        }
        for (int g = 0; g < groupTicks.size(); ++g)
        {
            bool any = false;
            for (auto& t : Plan::topics()) any = any || (t.group == g && off.count (t.id) == 0);
            groupTicks[g]->setToggleState (any, juce::dontSendNotification);
            groupTicks[g]->setVisible (choosing);
        }
        include.setVisible (! choosing);
        start.setButtonText (choosing ? "Done (Space)" : "Start (Space)");
        start.setVisible (choosing || ! plan.items.empty());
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
    std::set<juce::String> off;                 // topics
    bool choosing = false, changed = false, skipped = false;
    const Theme* const& theme;
    juce::TextButton close { "Back to practice" }, start { "Start (Space)" }, include { "Choose what's in it" };
    juce::OwnedArray<juce::ToggleButton> ticks, groupTicks;
    juce::OwnedArray<juce::TextButton> lengths, swaps, skips;
};
