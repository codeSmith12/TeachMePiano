// Your own notes about the song that is open. A small window over the falling notes that never stops you from playing:
// drag it by its top, and make it larger at its corner. It stays until you close it.
#pragma once
#include "Theme.h"

class NotesPanel : public juce::Component
{
public:
    const Theme* const* theme = nullptr;
    std::function<void()> onChange;                     // at every change
    std::function<void()> onDone;                       // you stopped typing in it: time to save
    std::function<void()> onClose;

    NotesPanel()
    {
        addAndMakeVisible (editor);
        addAndMakeVisible (close);
        addAndMakeVisible (corner);
        editor.setMultiLine (true);
        editor.setReturnKeyStartsNewLine (true);
        editor.setFont (juce::FontOptions (16.0f));
        editor.setIndents (8, 6);
        editor.onTextChange = [this] { if (onChange) onChange(); };
        editor.onFocusLost  = [this] { if (onDone) onDone(); };
        editor.onEscapeKey = close.onClick = [this] { if (onClose) onClose(); };
        close.getProperties().set ("kind", "quiet");
        close.setWantsKeyboardFocus (false);
        limits.setMinimumSize (240, 150);
        limits.setMinimumOnscreenAmounts (0xffffff, 0xffffff, 0xffffff, 0xffffff);
        setSize (340, 230);
    }

    // Another song, or the same one again. This is not a change of yours.
    void show (const juce::String& text, bool exercise)
    {
        const auto hint = juce::String ("Write down anything about this ") + (exercise ? "exercise" : "song");
        editor.setTextToShowWhenEmpty (hint, (*theme)->dimText);
        editor.setText (text, false);
    }

    bool isTyping() const { return editor.hasKeyboardFocus (true); }

    // after the window has become smaller
    void keepInside() { limits.setBoundsForComponent (this, getBounds(), false, false, false, false); }

    void resized() override
    {
        auto area = getLocalBounds().reduced (10);
        auto top = area.removeFromTop (26);
        close.setBounds (top.removeFromRight (58));
        area.removeFromTop (6);
        area.removeFromBottom (6);
        editor.setBounds (area);
        corner.setBounds (getWidth() - 16, getHeight() - 16, 14, 14);
    }

    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat().reduced (0.5f);
        g.setColour ((*theme)->back.interpolatedWith ((*theme)->button, 0.9f));
        g.fillRoundedRectangle (r, 10);
        g.setColour ((*theme)->dimText.withAlpha (0.35f));
        g.drawRoundedRectangle (r, 10, 1);
        g.setColour ((*theme)->text);
        g.setFont (juce::FontOptions (16.0f, juce::Font::bold));
        g.drawText ("Notes", 14, 10, getWidth() - 90, 26, juce::Justification::centredLeft);
    }

    void lookAndFeelChanged() override { editor.applyColourToAllText (findColour (juce::TextEditor::textColourId)); }

    // What you type must not reach the app's shortcuts, such as undo, and the wheel must not move the song.
    bool keyPressed (const juce::KeyPress& k) override
    {
        const auto mods = k.getModifiers();
        return ! mods.isAltDown() && (! mods.isCommandDown() || juce::CharacterFunctions::toLowerCase ((juce::juce_wchar) k.getKeyCode()) == 'z');
    }
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override {}

    void mouseDown (const juce::MouseEvent& e) override { dragger.startDraggingComponent (this, e); }
    void mouseDrag (const juce::MouseEvent& e) override { dragger.dragComponent (this, e, &limits); moved = true; }

    bool moved = false;         // by you: it opens there again
    juce::TextEditor editor;
    juce::TextButton close { "Close" };

private:
    juce::ComponentBoundsConstrainer limits;
    juce::ComponentDragger dragger;
    juce::ResizableCornerComponent corner { this, &limits };
};
