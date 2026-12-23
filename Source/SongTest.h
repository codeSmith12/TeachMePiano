// The memory test and timed test screen. It covers the whole window, so there is nothing to read from.
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "Grading.h"

class SongTest : public juce::Component
{
public:
    struct Setup
    {
        std::vector<Note> want;         // the notes to play, sorted by start
        double beatsPerBar = 4;
        juce::String heading;           // for example "right hand, bars 9-16"
        bool timed = false;
        double from = 0, to = 0;        // timed only: first beat, and the beat where it ends by itself
        std::function<double (double)> msPerBeat = [] (double) { return 600.0; };     // at that beat
        juce::Colour background { 0xff141418 };
    };

    std::function<void()> onStart, onStop, onClose;     // start and stop are for the song in a timed test

    explicit SongTest (Setup s) : setup (std::move (s))
    {
        setOpaque (true);
        for (auto* b : { &main, &close })
        {
            addAndMakeVisible (b);
            b->setWantsKeyboardFocus (false);
        }
        main.setColour (juce::TextButton::buttonColourId, juce::LookAndFeel::getDefaultLookAndFeel().findColour (juce::TextButton::buttonOnColourId));
        main.onClick  = [this] { running ? finish() : start(); };
        close.onClick = [this] { if (onClose) onClose(); };
    }

    bool isRunning() const { return running; }

    void start()
    {
        got.clear();
        beat = -1e9;
        running = true;
        update();
        if (onStart) onStart();
    }

    void press (int pitch, double when)
    {
        // keys tried out during the count-in are ignored, but a slightly early first note is not
        if (! running || (setup.timed && when < setup.from - 400 / setup.msPerBeat (setup.from))) return;
        got.push_back ({ pitch, when });
        repaint();
    }

    // timed only: call often with the beat being heard
    void setBeat (double now)
    {
        if (! running || ! setup.timed) return;
        beat = now;
        if (now >= setup.to) finish();
        repaint();
    }

    void finish()
    {
        if (! running) return;
        running = false;
        if (setup.timed)
        {
            // a note counts as missed only once there was time to play it
            const double stopped = beat >= setup.to - 1.5 ? setup.to : beat - 400 / setup.msPerBeat (beat);
            timedResult = gradeTimed (setup.want, got, setup.msPerBeat, stopped, setup.beatsPerBar);
        }
        else
        {
            std::vector<int> pitches;
            for (auto& k : got) pitches.push_back (k.pitch);
            result = gradeMemory (setup.want, pitches, setup.beatsPerBar);
        }
        if (onStop) onStop();
        update();
    }

    void resized() override
    {
        main.setBounds (40, running ? 180 : 300, 150, 32);
        close.setBounds (200, main.getY(), 150, 32);
    }

    void paint (juce::Graphics& g) override
    {
        const juce::Colour white (0xfff2f2f2), gold (0xffffd966);
        g.fillAll (setup.background);
        auto line = [&] (const juce::String& s, int y, float size, juce::Colour c)
        {
            g.setColour (c);
            g.setFont (juce::FontOptions (size));
            g.drawText (s, 40, y, getWidth() - 80, (int) size + 8, juce::Justification::centredLeft);
        };
        if (running)
        {
            line ((setup.timed ? "Timed test: " : "Memory test: ") + setup.heading, 40, 26, white);
            line (setup.timed ? "Play in time with the metronome. Your part is silent."
                              : "Play from memory at your own pace. Nothing is shown until you finish.", 84, 16, white);
            if (setup.timed && beat < setup.from)
                line ("Starting in " + juce::String (juce::jlimit (1, 99, (int) std::ceil (setup.from - juce::jmax (beat, setup.from - 99)))), 116, 40, gold);
            else
                line ("Keys pressed: " + juce::String (got.size()), 120, 16, gold);
            return;
        }
        line ((setup.timed ? "Timed result: " : "Result: ") + setup.heading, 40, 26, white);
        if (setup.timed)
        {
            const auto& r = timedResult;
            line ("Notes " + juce::String (r.notesPercent()) + "%     Timing " + juce::String (r.timingPercent()) + "%", 88, 42, gold);
            line ("Correct: " + juce::String (r.correct) + " of " + juce::String (r.total) + "     Missed: " + juce::String (r.missed)
                      + "     Wrong: " + juce::String (r.wrong), 154, 17, white);
            line ("On time: " + juce::String (r.onTime) + "     Early: " + juce::String (r.early) + "     Late: " + juce::String (r.late), 182, 17, white);
            line (r.correct == 0 ? juce::String ("None of the keys matched the song.")
                  : r.typicalMs == 0 ? juce::String ("Typically right on the beat")
                  : "Typically " + juce::String (std::abs (r.typicalMs)) + " ms " + (r.typicalMs < 0 ? "early" : "late"), 210, 17, white);
            line (advice (r.barsToPractice, "Clean run."), 244, 17, gold);
            return;
        }
        const auto& r = result;
        line (juce::String (r.percent()) + "%", 84, 52, gold);
        line ("Correct notes: " + juce::String (r.correct) + " of " + juce::String (r.attempted) + " up to where you stopped", 154, 17, white);
        line ("Missed: " + juce::String (r.missed) + "     Extra or wrong keys: " + juce::String (r.extra), 182, 17, white);
        line (r.correct == 0 ? "None of the keys matched the song."
                             : "You got to bar " + juce::String (r.reachedBar) + " of " + juce::String (r.lastBar)
                                   + "  (" + juce::String (r.correct) + " of " + juce::String (r.total) + " notes in all)", 210, 17, white);
        line (advice (r.barsToPractice, "No mistakes in what you played."), 244, 17, gold);
    }

private:
    void update()
    {
        main.setButtonText (running ? "Finish and grade" : "Try again");
        close.setButtonText (running ? "Cancel" : "Back to practice");
        resized();
        repaint();
    }

    juce::String advice (const std::set<int>& practice, const juce::String& allGood) const
    {
        if (got.empty()) return "No keys were pressed.";
        if (practice.empty()) return allGood;
        juce::StringArray bars;
        for (int b : practice) if (bars.size() < 20) bars.add (juce::String (b));
        return "Practice these bars: " + bars.joinIntoString (", ") + (practice.size() > 20 ? " and more" : "");
    }

    Setup setup;
    std::vector<TimedKey> got;          // keys pressed, in order
    double beat = -1e9;
    bool running = false;
    MemoryResult result;
    TimedResult timedResult;
    juce::TextButton main, close;
};
