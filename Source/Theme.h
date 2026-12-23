// The colour themes. To add one, add an entry to the list.
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <vector>

struct Theme
{
    const char* name;
    juce::Colour back, lines, text, dimText;
    juce::Colour hand[2][2];            // right then left; each is the colour at the top, then near the keys
    juce::Colour accent, button, bar;   // switched-on buttons, other buttons, the line above the keys
    juce::Colour whiteKey, blackKey;

    static const std::vector<Theme>& all()
    {
        using C = juce::Colour;
        static const std::vector<Theme> list {
            { "Aurora", C (0xff000000), C (0xff1c2f2c), C (0xffeefaf6), C (0xff8fb0a8),
              { { C (0xff36d67a), C (0xff3dffe0) }, { C (0xff6a6cff), C (0xff62b4ff) } },
              C (0xff128a70), C (0xff12211f), C (0xffa8fff0), C (0xffe6ecee), C (0xff0a0d0e) },
            { "Neon", C (0xff000000), C (0xff34204c), C (0xfff6efff), C (0xffa898c4),
              { { C (0xffb34dff), C (0xffff5fd2) }, { C (0xff3a7bff), C (0xff35f0ff) } },
              C (0xff9a34d6), C (0xff1f1433), C (0xffffa6f0), C (0xffebe6f2), C (0xff0d0914) },
            { "Sunset", C (0xff000000), C (0xff43252a), C (0xfffff3e8), C (0xffc4a094),
              { { C (0xffff8a3d), C (0xffffd75e) }, { C (0xff8a5cff), C (0xffdf86ff) } },
              C (0xffc2562a), C (0xff2b171a), C (0xffffd9a0), C (0xfff2ebe4), C (0xff130c0c) },
            { "Sakura", C (0xff000000), C (0xff43304a), C (0xfffff2f7), C (0xffbfa5b6),
              { { C (0xffff8fb8), C (0xffffc4d8) }, { C (0xff9a8cff), C (0xffc9c2ff) } },
              C (0xffc04f82), C (0xff2a1e2f), C (0xffffd3e2), C (0xfff6eef1), C (0xff151017) },
            { "Classic", C (0xff141418), C (0xff3a3a46), C (0xffffffff), C (0xffa0a8b0),
              { { C (0xff5cb8ff), C (0xff5cb8ff) }, { C (0xffff8cd8), C (0xffff8cd8) } },
              C (0xff4f8cf2), C (0xff263238), C (0xffffcc4d), C (0xfff0f0ea), C (0xff0d0d10) },
        };
        return list;
    }

    // the first theme if there is none with that name
    static const Theme& find (const juce::String& name)
    {
        for (auto& t : all()) if (name == t.name) return t;
        return all().front();
    }

    // behind the settings and the lists: a little lighter than behind the notes
    juce::Colour window() const { return back.interpolatedWith (button, 0.5f); }

    // buttons, sliders, menus and the other windows take their colours from here
    void applyToControls() const
    {
        auto& look = juce::LookAndFeel::getDefaultLookAndFeel();
        look.setColour (juce::TextButton::buttonColourId, button);
        look.setColour (juce::TextButton::buttonOnColourId, accent);
        look.setColour (juce::TextButton::textColourOffId, text);
        look.setColour (juce::TextButton::textColourOnId, juce::Colours::white);
        look.setColour (juce::ComboBox::outlineColourId, dimText.withAlpha (0.55f));
        look.setColour (juce::Slider::thumbColourId, hand[0][1]);
        look.setColour (juce::Slider::trackColourId, accent);
        look.setColour (juce::Slider::backgroundColourId, button);
        look.setColour (juce::Slider::textBoxTextColourId, text);
        look.setColour (juce::Slider::textBoxOutlineColourId, dimText.withAlpha (0.55f));
        look.setColour (juce::PopupMenu::backgroundColourId, button);
        look.setColour (juce::PopupMenu::textColourId, text);
        look.setColour (juce::PopupMenu::highlightedBackgroundColourId, accent);
        look.setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
        const auto edge = dimText.withAlpha (0.55f);
        look.setColour (juce::ResizableWindow::backgroundColourId, window());
        look.setColour (juce::Label::textColourId, text);
        look.setColour (juce::ComboBox::backgroundColourId, button);
        look.setColour (juce::ComboBox::textColourId, text);
        look.setColour (juce::ComboBox::arrowColourId, text);
        look.setColour (juce::ListBox::backgroundColourId, button);
        look.setColour (juce::ListBox::outlineColourId, edge);
        look.setColour (juce::ListBox::textColourId, text);
        look.setColour (juce::ToggleButton::textColourId, text);
        look.setColour (juce::ToggleButton::tickColourId, bar);
        look.setColour (juce::ToggleButton::tickDisabledColourId, dimText);
        look.setColour (juce::ScrollBar::thumbColourId, dimText);
        look.setColour (juce::TextEditor::backgroundColourId, button);
        look.setColour (juce::TextEditor::textColourId, text);
        look.setColour (juce::TextEditor::highlightColourId, accent);
        look.setColour (juce::TextEditor::highlightedTextColourId, juce::Colours::white);
        look.setColour (juce::TextEditor::outlineColourId, edge);
        look.setColour (juce::TextEditor::focusedOutlineColourId, bar);
        look.setColour (juce::CaretComponent::caretColourId, text);
        look.setColour (juce::AlertWindow::backgroundColourId, window());
        look.setColour (juce::AlertWindow::textColourId, text);
        look.setColour (juce::AlertWindow::outlineColourId, edge);
    }
};
