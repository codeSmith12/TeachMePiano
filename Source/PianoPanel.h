// The window for the built-in pianos: which one, and how much reverb.
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "Pianos.h"

class PianoPanel : public juce::Component
{
public:
    std::function<void (const PianoStyle&)> onChoose;
    std::function<void (float)> onReverb;

    PianoPanel()
    {
        for (auto& p : PianoStyle::all())
        {
            auto* b = buttons.add (new juce::TextButton (p.name));
            b->onClick = [this, &p] { if (onChoose) onChoose (p); };
            addAndMakeVisible (b);
        }
        addAndMakeVisible (reverb);
        reverb.setTitle ("Reverb");
        reverb.setRange (0, 100, 1);
        reverb.setTextValueSuffix ("%");
        reverb.setTextBoxStyle (juce::Slider::TextBoxRight, true, 50, 20);
        reverb.onValueChange = [this] { if (onReverb) onReverb ((float) reverb.getValue() / 100.0f); };
        setSize (480, 210);
    }

    void select (const PianoStyle& p, float amount)
    {
        chosen = &p;
        for (int i = 0; i < buttons.size(); ++i) buttons[i]->setToggleState (&PianoStyle::all()[(size_t) i] == chosen, juce::dontSendNotification);
        reverb.setValue (amount * 100, juce::dontSendNotification);
        reverb.setDoubleClickReturnValue (true, p.reverb * 100);
        repaint();
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced (16);
        auto top = area.removeFromTop (36);
        const int width = (top.getWidth() - 16) / 3;
        for (auto* b : buttons) { b->setBounds (top.removeFromLeft (width)); top.removeFromLeft (8); }
        reverb.setBounds (area.withTrimmedTop (44).removeFromTop (26).withTrimmedLeft (64));
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (findColour (juce::ResizableWindow::backgroundColourId));
        auto area = getLocalBounds().reduced (16).withTrimmedTop (44);
        g.setColour (findColour (juce::Label::textColourId));
        g.setFont (juce::FontOptions (14.0f));
        if (chosen != nullptr) g.drawFittedText (chosen->about, area.removeFromTop (24), juce::Justification::centredLeft, 1);
        g.setFont (juce::FontOptions (15.0f));
        g.drawText ("Reverb", area.withTrimmedTop (12).removeFromTop (26), juce::Justification::centredLeft);
        g.setColour (findColour (juce::Label::textColourId).withAlpha (0.6f));
        g.setFont (juce::FontOptions (12.0f));
        g.drawFittedText ("Recordings: Salamander Grand Piano V3 by Alexander Holm, adapted.\nLicense: CC BY 3.0, creativecommons.org/licenses/by/3.0",
                          getLocalBounds().reduced (16, 12).removeFromBottom (32), juce::Justification::centredLeft, 2);
    }

private:
    juce::OwnedArray<juce::TextButton> buttons;
    juce::Slider reverb { juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight };
    const PianoStyle* chosen = nullptr;
};

// Closing or Escape hides it.
struct PianoWindow : juce::DocumentWindow
{
    PianoWindow() : DocumentWindow ("Built-in piano", juce::Colours::darkgrey, closeButton)
    {
        setUsingNativeTitleBar (true);
        setContentNonOwned (&panel, true);
        centreWithSize (getWidth(), getHeight());
    }
    void closeButtonPressed() override { setVisible (false); }
    bool keyPressed (const juce::KeyPress& k) override
    {
        if (k != juce::KeyPress::escapeKey) return DocumentWindow::keyPressed (k);
        setVisible (false);
        return true;
    }
    PianoPanel panel;
};
