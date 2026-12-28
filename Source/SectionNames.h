// Naming the sections of a song: the box to type a name in, and buttons that tell a right click apart.
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "Theme.h"

class SectionButton : public juce::TextButton
{
public:
    using TextButton::TextButton;
    std::function<void()> onMenu;
    std::function<void()> onExtend;                             // Shift and a click
    std::function<void (const juce::MouseEvent&)> onDrag;       // across other names
    std::function<void()> onDrop;

    void mouseDown (const juce::MouseEvent& e) override
    {
        extended = e.mods.isShiftDown() && ! e.mods.isPopupMenu();
        if (extended) { if (onExtend) onExtend(); }
        else if (! e.mods.isPopupMenu()) TextButton::mouseDown (e);
        else if (onMenu) onMenu();
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (extended || e.mods.isPopupMenu()) return;
        TextButton::mouseDrag (e);
        if (onDrag && e.mouseWasDraggedSinceMouseDown()) onDrag (e);
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        if (extended || e.mods.isPopupMenu()) return;
        const juce::Component::SafePointer<SectionButton> safe (this);
        TextButton::mouseUp (e);                                // a click only if it is let go on the same name
        if (safe != nullptr && onDrop) onDrop();
    }

private:
    bool extended = false;
};

// Enter or Save keeps the name, Escape or Cancel does not.
class NameBox : public juce::Component
{
public:
    std::function<void (juce::String)> onSave;
    std::function<void()> onClose;

    NameBox (const juce::String& question, const juce::String& name, const Theme* t, int longest = 30) : heading (question), theme (t)
    {
        for (auto* c : std::initializer_list<Component*> { &editor, &save, &cancel }) addAndMakeVisible (c);
        editor.setFont (juce::FontOptions (16.0f));
        editor.setInputRestrictions (longest);
        editor.setText (name, false);
        editor.setSelectAllWhenFocused (true);
        editor.onReturnKey = save.onClick = [this] { finish (true); };
        editor.onEscapeKey = cancel.onClick = [this] { finish (false); };
        save.setColour (juce::TextButton::buttonColourId, theme->accent);
        setSize (360, 116);
    }

    void open() { toFront (false); editor.grabKeyboardFocus(); }

    void resized() override
    {
        auto area = getLocalBounds().reduced (16, 12);
        area.removeFromTop (26);
        editor.setBounds (area.removeFromTop (28));
        auto row = area.removeFromBottom (28);
        cancel.setBounds (row.removeFromRight (80));
        row.removeFromRight (8);
        save.setBounds (row.removeFromRight (80));
    }

    void paint (juce::Graphics& g) override
    {
        const auto box = getLocalBounds().toFloat();
        g.setColour (theme->window());
        g.fillRoundedRectangle (box, 9);
        g.setColour (theme->accent);
        g.drawRoundedRectangle (box.reduced (0.75f), 9, 1.5f);
        g.setColour (theme->text);
        g.setFont (juce::FontOptions (15.0f));
        g.drawText (heading, getLocalBounds().reduced (16, 12).removeFromTop (20), juce::Justification::centredLeft);
    }

    juce::TextEditor editor;
    juce::TextButton save { "Save" }, cancel { "Cancel" };

private:
    void finish (bool keep)
    {
        const auto text = editor.getText().trim();
        if (keep && text.isEmpty()) return editor.grabKeyboardFocus();
        const auto done = onSave;               // copies, as closing deletes this
        const auto close = onClose;
        if (close) close();
        if (keep && done) done (text);
    }

    juce::String heading;
    const Theme* theme;
};
