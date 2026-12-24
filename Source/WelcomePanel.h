// The first screen: what kind of pianist are you? Also opened from Settings.
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "Skill.h"
#include "Theme.h"

class WelcomePanel : public juce::Component
{
public:
    std::function<void (const Skill&)> onChoose;
    std::function<void()> onSkip;

    // now: the level chosen before, or empty the first time
    WelcomePanel (const juce::String& now, const Theme* const& t) : theme (t), first (now.isEmpty())
    {
        setOpaque (true);
        for (auto& s : Skill::all())
        {
            auto* c = choices.add (new Choice (s, theme, now == s.id));
            c->setWantsKeyboardFocus (false);
            c->onClick = [this, &s] { if (onChoose) onChoose (s); };
            addAndMakeVisible (c);
        }
        addAndMakeVisible (skip);
        skip.setWantsKeyboardFocus (false);
        skip.getProperties().set ("kind", "quiet");
        skip.onClick = [this] { if (onSkip) onSkip(); };
    }

    void resized() override
    {
        const int w = juce::jmin (720, getWidth() - 60), row = juce::jlimit (78, 98, (getHeight() - 220) / 4);
        const int left = (getWidth() - w) / 2, top = juce::jmax (24, (getHeight() - (4 * row + 170)) / 2);
        heading = { left, top, w, 40 };
        for (int i = 0; i < choices.size(); ++i) choices[i]->setBounds (left, top + 92 + i * row, w, row - 10);
        const int text = juce::roundToInt (juce::GlyphArrangement::getStringWidth (juce::FontOptions (16.5f), skip.getButtonText()));
        skip.setBounds (left - 10, top + 92 + 4 * row + 8, text + 20, 32);
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (theme->back);
        g.setColour (theme->text);
        g.setFont (juce::FontOptions (32.0f, juce::Font::bold));
        g.drawText ("What kind of pianist are you?", heading, juce::Justification::centredLeft);
        g.setColour (theme->dimText);
        g.setFont (juce::FontOptions (16.5f));
        g.drawFittedText (first ? "This sets up your daily plan and the screen. You can change your answer later in Settings."
                                : "This sets up your daily plan and the screen again. Your songs and progress stay as they are.", heading.translated (0, 42).withHeight (24), juce::Justification::centredLeft, 1);
    }

private:
    struct Choice : juce::Button
    {
        Choice (const Skill& s, const Theme* const& t, bool isNow) : Button (s.name), skill (s), theme (t), now (isNow) {}

        void paintButton (juce::Graphics& g, bool over, bool down) override
        {
            const auto r = getLocalBounds().toFloat();
            g.setColour (over || down ? theme->accent.withAlpha (down ? 0.75f : 0.55f) : theme->button);
            g.fillRoundedRectangle (r, 10);
            if (now)
            {
                g.setColour (theme->bar);
                g.drawRoundedRectangle (r.reduced (1), 10, 2);
            }
            auto text = getLocalBounds().reduced (20, (getHeight() - 64) / 2);
            const auto line = [&] (const juce::String& s, int height, float size, int style, juce::Colour c)
            {
                g.setColour (c);
                g.setFont (juce::FontOptions (size, style));
                g.drawFittedText (s, text.removeFromTop (height), juce::Justification::centredLeft, 1, 0.85f);
            };
            auto top = text.removeFromTop (28);
            g.setColour (theme->text);
            g.setFont (juce::FontOptions (21.0f, juce::Font::bold));
            const juce::String name (skill.name);
            const int width = juce::roundToInt (juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), name)) + 14;
            g.drawText (name, top.removeFromLeft (width), juce::Justification::centredLeft, false);
            g.setFont (juce::FontOptions (16.5f));
            g.drawFittedText (skill.about, top, juce::Justification::centredLeft, 1, 0.85f);
            text.removeFromTop (6);
            line (skill.gives, 24, 15.5f, juce::Font::plain, over ? theme->text : theme->dimText);
        }

        const Skill& skill;
        const Theme* const& theme;
        const bool now;
    };

    const Theme* const& theme;
    const bool first;
    juce::OwnedArray<Choice> choices;
    juce::TextButton skip { "Keep my settings as they are" };
    juce::Rectangle<int> heading;
};
