// The panel that shows that you are changing the notes of the song, with what you can do to the ones you picked.
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "NoteEdits.h"
#include "Theme.h"

// Where notes go when you put them in or move them.
struct EditGrid
{
    const char* name;
    double beats;                       // 0: anywhere

    static const std::vector<EditGrid>& all()
    {
        static const std::vector<EditGrid> list { { "1/4", 1 }, { "1/8", 0.5 }, { "1/8 triplet", 1 / 3.0 }, { "1/16", 0.25 }, { "1/16 triplet", 1 / 6.0 }, { "1/32", 0.125 }, { "Off", 0 } };
        return list;
    }

    static const EditGrid& find (const juce::String& name)
    {
        for (auto& g : all()) if (name == g.name) return g;
        return all()[3];
    }

    // The nearest line, or the place it had: notes that were played are seldom exactly on a line, and must not jump there by themselves.
    double nearest (double beat, double was) const
    {
        if (beats <= 0) return beat;
        const double line = std::round (beat / beats) * beats;
        return std::abs (beat - was) < std::abs (beat - line) ? was : line;
    }

    double before (double beat) const { return beats <= 0 ? beat : std::floor (beat / beats + 0.001) * beats; }
};

class EditPanel : public juce::Component
{
public:
    std::function<void (int hand)> onHand;          // 0 right, 1 left, as in Note
    std::function<void()> onRecord, onByKey, onRemove, onUndo, onRedo, onOriginal, onGrid, onDone;

    static constexpr int width = 700, height = 104;

    EditPanel()
    {
        for (auto* b : { &left, &right, &remove, &record, &byKey, &grid, &undo, &redo, &original, &done })
        {
            addAndMakeVisible (b);
            b->setWantsKeyboardFocus (false);
        }
        for (auto* b : { &undo, &redo, &original }) b->getProperties().set ("kind", "quiet");
        grid.getProperties().set ("opens", true);
        left.setConnectedEdges (juce::Button::ConnectedOnRight);
        right.setConnectedEdges (juce::Button::ConnectedOnLeft);
        left.onClick     = [this] { onHand (1); };
        right.onClick    = [this] { onHand (0); };
        remove.onClick   = [this] { onRemove(); };
        record.onClick   = [this] { onRecord(); };
        byKey.onClick    = [this] { onByKey(); };
        undo.onClick     = [this] { onUndo(); };
        redo.onClick     = [this] { onRedo(); };
        original.onClick = [this] { onOriginal(); };
        grid.onClick     = [this] { onGrid(); };
        done.onClick     = [this] { onDone(); };
        remove.setTooltip ("Take the picked notes out of the song (Delete)");
        record.setTooltip ("Counts in and plays the song, and writes down what you play on your piano");
        byKey.setTooltip ("Puts in the notes you press, one step after another. There is no hurry");
        undo.setTooltip ("Take back the last change (Ctrl+Z)");
        redo.setTooltip ("Do it again (Ctrl+Y)");
        original.setTooltip ("Take back all your changes to the notes of this song");
        grid.setTooltip ("How finely notes can be placed");
        setSize (width, height);
    }

    struct State { std::vector<Note> picked; int newHand = 0; double beatsPerBar = 4; bool canUndo = false, canRedo = false, changed = false, recording = false, byKey = false; juce::String grid; };

    void show (const State& s, const Theme* t)
    {
        theme = t;
        const auto& p = s.picked;
        const auto name = [] (const Note& n) { return juce::MidiMessage::getMidiNoteName (n.pitch, true, true, 4); };
        record.setButtonText (s.recording ? "Stop" : "Record");
        record.getProperties().set ("icon", s.recording ? "stop" : "record");
        record.setToggleState (s.recording, juce::dontSendNotification);
        record.setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xffb3263a));
        record.setColour (juce::TextButton::textColourOnId, juce::Colours::white);
        byKey.setToggleState (s.byKey, juce::dontSendNotification);
        byKey.setEnabled (! s.recording);
        help = s.recording ? "Play along on your piano. Click Stop or press Space when you are done, and your notes are put into the song."
             : s.byKey ? "Press a key or a chord to put it at the line, one step after another. Click a place, or use the left and right arrow keys, to move the line."
             : "Double-click an empty place to add a note, or a note to switch its hand. Drag a note to move it, or its top edge to change its length.";
        text = s.recording ? juce::String ("Recording") : p.empty() ? juce::String ("Editing notes")
             : p.size() == 1 ? name (p[0]) + " in bar " + juce::String ((int) (p[0].start / s.beatsPerBar + 0.001) + 1)
             : juce::String (p.size()) + " notes picked";
        const auto all = [&] (int hand) { return p.empty() ? s.newHand == hand : std::all_of (p.begin(), p.end(), [hand] (auto& n) { return n.hand == hand; }); };
        left.setToggleState (all (1), juce::dontSendNotification);
        right.setToggleState (all (0), juce::dontSendNotification);
        left.setTooltip (p.empty() ? "Notes you add are for the left hand" : "Give the picked notes to the left hand");
        right.setTooltip (p.empty() ? "Notes you add are for the right hand" : "Give the picked notes to the right hand");
        for (auto [b, hand] : { std::pair<juce::TextButton*, int> { &left, 1 }, { &right, 0 } })
        {
            b->setColour (juce::TextButton::buttonOnColourId, theme->hand[hand][1].withMultipliedBrightness (0.62f));
            b->setColour (juce::TextButton::textColourOnId, juce::Colours::white);
        }
        remove.setEnabled (! p.empty());
        undo.setEnabled (s.canUndo);
        redo.setEnabled (s.canRedo);
        original.setEnabled (s.changed);
        grid.setButtonText ("Grid: " + s.grid);
        setVisible (true);
        repaint();
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced (10, 7);
        auto top = area.removeFromTop (28);
        done.setBounds (top.removeFromRight (70));
        top.removeFromRight (6);
        redo.setBounds (top.removeFromRight (56));
        undo.setBounds (top.removeFromRight (56));
        original.setBounds (top.removeFromRight (150));
        textRight = original.getX() - 6;
        area.removeFromTop (5);
        auto row = area.removeFromTop (30);
        left.setBounds (row.removeFromLeft (100));
        right.setBounds (row.removeFromLeft (100));
        row.removeFromLeft (10);
        remove.setBounds (row.removeFromLeft (84));
        row.removeFromLeft (10);
        record.setBounds (row.removeFromLeft (92));
        row.removeFromLeft (6);
        byKey.setBounds (row.removeFromLeft (100));
        grid.setBounds (row.removeFromRight (150));
    }

    void paint (juce::Graphics& g) override
    {
        if (theme == nullptr) return;
        const auto r = getLocalBounds().toFloat().reduced (1);
        g.setColour (theme->back.interpolatedWith (theme->button, 0.8f).withAlpha (0.97f));
        g.fillRoundedRectangle (r, 9);
        g.setColour (theme->bar);
        g.drawRoundedRectangle (r, 9, 1.5f);
        g.setColour (theme->text);
        g.setFont (juce::FontOptions (16.0f, juce::Font::bold));
        g.drawText (text, 18, 8, textRight - 18, 24, juce::Justification::centredLeft);
        g.setColour (theme->dimText);
        g.setFont (juce::FontOptions (13.5f));
        g.drawFittedText (help,
                          getLocalBounds().reduced (18, 0).removeFromBottom (28), juce::Justification::centredLeft, 1, 0.8f);
    }

    juce::TextButton left { "Left hand" }, right { "Right hand" }, remove { "Remove" }, record { "Record" }, byKey { "Add by key" }, grid { "Grid" }, undo { "Undo" }, redo { "Redo" }, original { "Put back original" }, done { "Done" };

private:
    juce::String text, help;
    int textRight = 300;
    const Theme* theme = nullptr;
};
