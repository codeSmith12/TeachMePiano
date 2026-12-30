// Changing several notes at once, to correct guessed hands or to skip notes: finds where the notes you picked come back, and the panel to change them with.
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <set>
#include <vector>
#include "Song.h"
#include "Theme.h"

struct Repeats
{
    static constexpr double loose = 0.12;       // in beats: played notes are never exactly on the beat

    enum Scope { these, sameBeat, everywhere };     // sameBeat: at the same place in any bar, for a single note

    // All notes that belong to the picked ones, with those themselves. Several notes come back where the same keys follow
    // each other with the same spacing; other notes may sound in between. notes are in order of time.
    static std::set<size_t> find (const std::vector<Note>& notes, const std::set<size_t>& picked, Scope scope, double beatsPerBar)
    {
        std::set<size_t> out;
        for (auto i : picked) if (i < notes.size()) out.insert (i);
        if (scope == these || out.empty()) return out;
        const std::vector<size_t> shape (out.begin(), out.end());
        const auto& first = notes[shape[0]];

        if (shape.size() == 1)
        {
            for (size_t i = 0; i < notes.size(); ++i)
            {
                if (notes[i].pitch != first.pitch) continue;
                const double apart = std::abs (std::remainder (notes[i].start - first.start, beatsPerBar));
                if (scope == everywhere || apart <= loose) out.insert (i);
            }
            return out;
        }
        for (size_t begin = 0; begin < notes.size(); ++begin)
        {
            if (notes[begin].pitch != first.pitch) continue;
            std::vector<size_t> found { begin };
            for (size_t k = 1; k < shape.size(); ++k)
            {
                // from the note before, so that small differences do not add up
                const double due = notes[found.back()].start + notes[shape[k]].start - notes[shape[k - 1]].start;
                size_t best = notes.size();
                double nearest = loose;
                for (size_t i = lowerBound (notes, due - loose); i < notes.size() && notes[i].start <= due + loose; ++i)
                    if (const double off = std::abs (notes[i].start - due); notes[i].pitch == notes[shape[k]].pitch && off <= nearest
                                                                            && std::find (found.begin(), found.end(), i) == found.end()) { best = i; nearest = off; }
                if (best == notes.size()) break;
                found.push_back (best);
            }
            if (found.size() == shape.size()) out.insert (found.begin(), found.end());
        }
        return out;
    }

private:
    static size_t lowerBound (const std::vector<Note>& notes, double beat)
    {
        return (size_t) (std::lower_bound (notes.begin(), notes.end(), beat, [] (const Note& n, double b) { return n.start < b; }) - notes.begin());
    }
};

// Says which notes are picked. First choose how many of them to change, then the hand, or to skip them.
class HandPicker : public juce::Component
{
public:
    std::function<void (Repeats::Scope)> onScope;
    std::function<void (int hand)> onHand;          // 0 right, 1 left, as in Note
    std::function<void (bool)> onSkip;              // false brings them back
    std::function<void()> onUndo, onClose, onSection;

    static constexpr int width = 640, height = 78;

    HandPicker()
    {
        for (auto* b : { &only, &beat, &all, &left, &right, &skip, &section, &undo, &done })
        {
            addAndMakeVisible (b);
            b->setWantsKeyboardFocus (false);
        }
        for (auto* b : { &only, &beat, &all, &undo, &done }) b->getProperties().set ("kind", "quiet");
        only.onClick = [this] { onScope (Repeats::these); };
        beat.onClick = [this] { onScope (Repeats::sameBeat); };
        all.onClick  = [this] { onScope (Repeats::everywhere); };
        left.onClick  = [this] { onHand (1); };
        right.onClick = [this] { onHand (0); };
        skip.onClick = [this] { onSkip (! allSkipped); };
        section.onClick = [this] { onSection(); };
        section.setTooltip ("Start a new section of the song at this note, to loop it or jump to it");
        undo.onClick = [this] { onUndo(); };
        done.onClick = [this] { onClose(); };
        beat.setTooltip ("The same key at the same place in the bar, in the whole song");
        left.setTooltip ("Make the outlined notes left hand");
        right.setTooltip ("Make the outlined notes right hand");
        undo.setTooltip ("Take back the last change (Ctrl+Z)");
        setSize (width, height);
    }

    void show (const std::vector<Note>& notes, const std::set<size_t>& picked, Repeats::Scope scope, double beatsPerBar, bool canUndo, const Theme* t, bool canSwitch = true, bool canStart = false)
    {
        theme = t;
        const auto count = [&] (Repeats::Scope s) { return (int) Repeats::find (notes, picked, s, beatsPerBar).size(); };
        const int many = (int) picked.size();
        juce::StringArray names;
        for (auto i : picked) if (names.size() < 8) names.add (juce::MidiMessage::getMidiNoteName (notes[i].pitch, true, true, 4));
        text = (many == 1 ? "Note: " : juce::String (many) + " notes: ") + names.joinIntoString (" ") + (many > names.size() ? " ..." : "");
        only.setButtonText (many == 1 ? "Only this one" : "Only these");
        beat.setVisible (many == 1);
        beat.setButtonText ("Same place in the bar (" + juce::String (count (Repeats::sameBeat)) + ")");
        const int found = count (Repeats::everywhere);
        all.setButtonText (many == 1 ? "Every " + names[0] + " (" + juce::String (found) + ")"
                                     : found == many ? juce::String ("Does not come back") : "Everywhere they repeat (" + juce::String (found) + " notes)");
        all.setEnabled (found > many);
        all.setTooltip (many == 1 ? "This key in the whole song" : "Wherever the same notes follow each other the same way, in the whole song");
        only.setToggleState (scope == Repeats::these, juce::dontSendNotification);
        beat.setToggleState (scope == Repeats::sameBeat, juce::dontSendNotification);
        all.setToggleState (scope == Repeats::everywhere, juce::dontSendNotification);
        undo.setEnabled (canUndo);
        section.setVisible (canStart);
        left.setVisible (canSwitch);            // not where the file says which hand plays what
        right.setVisible (canSwitch);
        const auto changed = Repeats::find (notes, picked, scope, beatsPerBar);
        allSkipped = std::all_of (changed.begin(), changed.end(), [&] (size_t i) { return notes[i].skip; });
        skip.setButtonText ((allSkipped ? "Bring back " : "Skip ") + (changed.size() == 1 ? juce::String ("this note") : juce::String (changed.size()) + " notes"));
        skip.setTooltip (allSkipped ? "Play the outlined notes again" : "Leave the outlined notes out: they make no sound and you do not have to play them");
        left.setColour (juce::TextButton::buttonColourId, theme->hand[1][1].withMultipliedBrightness (0.62f));
        right.setColour (juce::TextButton::buttonColourId, theme->hand[0][1].withMultipliedBrightness (0.62f));
        for (auto* b : { &left, &right }) b->setColour (juce::TextButton::textColourOffId, juce::Colours::white);
        setVisible (true);
        resized();
        repaint();
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced (10, 7);
        auto top = area.removeFromTop (28);
        done.setBounds (top.removeFromRight (62));
        skip.setBounds (top.removeFromRight (156).withTrimmedRight (6));
        if (section.isVisible()) section.setBounds (top.removeFromRight (150).withTrimmedRight (6));
        textRight = (section.isVisible() ? section.getX() : skip.getX()) - 6;
        auto row = area.removeFromBottom (30);
        undo.setBounds (row.removeFromRight (56));
        if (right.isVisible())
        {
            right.setBounds (row.removeFromRight (92).withTrimmedRight (4));
            left.setBounds (row.removeFromRight (92).withTrimmedRight (4));
        }
        row.removeFromRight (8);
        only.setBounds (row.removeFromLeft (98));
        if (beat.isVisible()) beat.setBounds (row.removeFromLeft (168).withTrimmedLeft (4));
        all.setBounds (row.withTrimmedLeft (4));
    }

    void paint (juce::Graphics& g) override
    {
        if (theme == nullptr) return;
        g.setColour (theme->back.interpolatedWith (theme->button, 0.8f).withAlpha (0.96f));
        g.fillRoundedRectangle (getLocalBounds().toFloat(), 9);
        g.setColour (theme->text);
        g.setFont (juce::FontOptions (15.0f));
        g.drawText (text, 18, 8, textRight - 18, 24, juce::Justification::centredLeft);
    }

    juce::TextButton only, beat, all, left { "Left hand" }, right { "Right hand" }, skip { "Skip" }, section { "Start section here" }, undo { "Undo" }, done { "Done" };

private:
    juce::String text;
    bool allSkipped = false;
    int textRight = 540;
    const Theme* theme = nullptr;
};
