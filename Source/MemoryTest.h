// The memory test screen. It covers the whole window, so there is nothing to read from.
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "Grading.h"

class MemoryTest : public juce::Component
{
public:
    std::function<void()> onClose;

    // who and part are shown in the heading, for example "right hand" and "bars 9-16"
    MemoryTest (std::vector<Note> notes, int beats, const juce::String& who, const juce::String& part)
        : want (std::move (notes)), beatsPerBar (beats), heading (who + ", " + part)
    {
        setOpaque (true);
        for (auto* b : { &main, &close })
        {
            addAndMakeVisible (b);
            b->setWantsKeyboardFocus (false);
        }
        main.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff4f8cf2));
        main.onClick  = [this] { running ? finish() : start(); };
        close.onClick = [this] { if (onClose) onClose(); };
        start();
    }

    bool isRunning() const { return running; }

    void press (int pitch)
    {
        if (! running) return;
        got.push_back (pitch);
        repaint();
    }

    void finish()
    {
        result = gradeMemory (want, got, beatsPerBar);
        running = false;
        update();
    }

    void resized() override
    {
        main.setBounds (40, running ? 170 : 300, 150, 32);
        close.setBounds (200, main.getY(), 150, 32);
    }

    void paint (juce::Graphics& g) override
    {
        const juce::Colour white (0xfff2f2f2), gold (0xffffd966);
        g.fillAll (juce::Colour (0xff141418));
        auto line = [&] (const juce::String& s, int y, float size, juce::Colour c)
        {
            g.setColour (c);
            g.setFont (juce::FontOptions (size));
            g.drawText (s, 40, y, getWidth() - 80, (int) size + 8, juce::Justification::centredLeft);
        };
        if (running)
        {
            line ("Memory test: " + heading, 40, 26, white);
            line ("Play from memory at your own pace. Nothing is shown until you finish.", 84, 16, white);
            line ("Keys pressed: " + juce::String (got.size()), 120, 16, gold);
            return;
        }
        const auto& r = result;
        line ("Result: " + heading, 40, 26, white);
        line (juce::String (r.percent()) + "%", 84, 52, gold);
        line ("Correct notes: " + juce::String (r.correct) + " of " + juce::String (r.attempted) + " up to where you stopped", 154, 17, white);
        line ("Missed: " + juce::String (r.missed) + "     Extra or wrong keys: " + juce::String (r.extra), 182, 17, white);
        line (r.correct == 0 ? "None of the keys matched the song."
                             : "You got to bar " + juce::String (r.reachedBar) + " of " + juce::String (r.lastBar)
                                   + "  (" + juce::String (r.correct) + " of " + juce::String (r.total) + " notes in all)", 210, 17, white);
        line (advice(), 244, 17, gold);
    }

private:
    void start()
    {
        got.clear();
        running = true;
        update();
    }

    void update()
    {
        main.setButtonText (running ? "Finish and grade" : "Try again");
        close.setButtonText (running ? "Cancel" : "Back to practice");
        resized();
        repaint();
    }

    juce::String advice() const
    {
        if (got.empty()) return "No keys were pressed.";
        if (result.barsToPractice.empty()) return "No mistakes in what you played.";
        juce::StringArray bars;
        for (int b : result.barsToPractice) if (bars.size() < 20) bars.add (juce::String (b));
        return "Practice these bars: " + bars.joinIntoString (", ") + (result.barsToPractice.size() > 20 ? " and more" : "");
    }

    std::vector<Note> want;
    int beatsPerBar;
    juce::String heading;
    std::vector<int> got;               // keys pressed, in order
    bool running = true;
    MemoryResult result;
    juce::TextButton main, close;
};
