// The window for teaching the buttons of a MIDI controller. Opened from Settings.
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "Buttons.h"

class ButtonsPanel : public juce::Component, private juce::Timer
{
public:
    explicit ButtonsPanel (Buttons& b) : buttons (b)
    {
        for (int i = 0; i < Buttons::actions; ++i)
        {
            auto* t = teach.add (new juce::TextButton ("Teach"));
            auto* f = forget.add (new juce::TextButton ("Forget"));
            for (auto* c : { t, f }) { addAndMakeVisible (c); c->setWantsKeyboardFocus (false); }
            t->onClick = [this, i] { buttons.learning = buttons.learning == i ? -1 : i; update(); };
            f->onClick = [this, i] { buttons.forget (i); update(); };
        }
        setSize (620, top + Buttons::actions * rowHeight + 74);
        update();
        startTimerHz (20);
    }

    ~ButtonsPanel() override { buttons.learning = -1; }

    void update()
    {
        for (int i = 0; i < Buttons::actions; ++i)
        {
            const bool now = buttons.learning == i;
            teach[i]->setButtonText (now ? "Cancel" : "Teach");
            teach[i]->setToggleState (now, juce::dontSendNotification);
            forget[i]->setEnabled (buttons.taught[(size_t) i].id.isNotEmpty());
        }
        repaint();
    }

    void resized() override
    {
        for (int i = 0; i < Buttons::actions; ++i)
        {
            const auto r = row (i);
            forget[i]->setBounds (r.getRight() - 78, r.getY() + 5, 70, 28);
            teach[i]->setBounds (r.getRight() - 154, r.getY() + 5, 70, 28);
        }
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (findColour (juce::ResizableWindow::backgroundColourId));
        const auto text = findColour (juce::ToggleButton::textColourId), dim = findColour (juce::ToggleButton::tickDisabledColourId), bright = findColour (juce::ToggleButton::tickColourId);
        const auto line = [&] (const juce::String& s, juce::Rectangle<int> r, float size, juce::Colour c)
        {
            g.setColour (c);
            g.setFont (juce::FontOptions (size));
            g.drawText (s, r, juce::Justification::centredLeft);
        };
        line ("Use the buttons on your MIDI keyboard while you practice.", { 20, 14, getWidth() - 40, 22 }, 16, text);
        line ("Click Teach, then press the button once. Standard transport buttons (MMC) work without teaching.", { 20, 38, getWidth() - 40, 20 }, 13.5f, dim);
        const double now = juce::Time::getMillisecondCounterHiRes() * 0.001;
        for (int i = 0; i < Buttons::actions; ++i)
        {
            const auto r = row (i);
            const bool lit = now - buttons.pressedAt[(size_t) i] < 0.4;         // to try them out
            g.setColour (lit ? findColour (juce::TextButton::buttonOnColourId) : findColour (juce::TextButton::buttonColourId));
            g.fillRoundedRectangle (r.toFloat(), 6);
            const auto& id = buttons.taught[(size_t) i].id;
            line (Buttons::nameOf (i), r.withTrimmedLeft (12).withWidth (190), 15, text);
            line (buttons.learning == i ? "Press the button now..." : id.isNotEmpty() ? MidiButton::describe (id) : i <= Buttons::next ? juce::String ("Standard message only") : juce::String ("Not set"),
                  r.withTrimmedLeft (206).withTrimmedRight (160), 14, buttons.learning == i ? bright : dim);
        }
        const int y = row (Buttons::actions).getY() + 4;
        line (buttons.lastSeen.isEmpty() ? juce::String ("No button seen yet. Pressed one? Then it may be set up for a music program: see your keyboard's guide.")
                                         : "Last button: " + MidiButton::describe (buttons.lastSeen), { 20, y, getWidth() - 40, 22 }, 13.5f, text);
        line ("While this window is open they only light up here.", { 20, y + 24, getWidth() - 40, 20 }, 13.5f, dim);
    }

private:
    static constexpr int top = 70, rowHeight = 44;
    juce::Rectangle<int> row (int i) const { return { 14, top + i * rowHeight, getWidth() - 28, rowHeight - 6 }; }
    void timerCallback() override { update(); }

    Buttons& buttons;
    juce::OwnedArray<juce::TextButton> teach, forget;
};
