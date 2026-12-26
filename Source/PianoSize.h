// How many keys your piano has. The screen always shows that many, so that it looks the same for every song.
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "Song.h"

struct PianoSize
{
    int keys, lowest;                           // the lowest key as shipped; octave buttons can move it
    int highest() const { return lowest + keys - 1; }

    static const std::vector<PianoSize>& all()
    {
        static const std::vector<PianoSize> sizes { { 88, 21 }, { 76, 28 }, { 73, 28 }, { 61, 36 }, { 49, 36 }, { 37, 48 }, { 32, 41 }, { 25, 48 } };
        return sizes;
    }

    static const PianoSize& find (int keys)
    {
        for (auto& s : all()) if (s.keys == keys) return s;
        return all().front();
    }

    // Widens the range if the song has notes outside it, because they still have to be shown.
    // Returns true if it did.
    static bool fit (const std::vector<Note>& notes, int& low, int& high)
    {
        const int l = low, h = high;
        for (auto& n : notes)
        {
            low = juce::jmin (low, juce::jmax (21, n.pitch));
            high = juce::jmax (high, juce::jmin (108, n.pitch));
        }
        while (isBlackKey (low)) --low;
        while (isBlackKey (high)) ++high;
        return low < l || high > h;
    }
};

// The Settings window: the piano's size, then sound and MIDI.
class SettingsPanel : public juce::Component
{
public:
    SettingsPanel (juce::AudioDeviceManager& devices, int keysNow, std::function<void (int)> onChange)
        : audio (devices, 0, 0, 2, 2, true, false, true, false)
    {
        for (auto* c : std::initializer_list<juce::Component*> { &label, &size, &audio }) addAndMakeVisible (c);
        label.setJustificationType (juce::Justification::centredRight);
        for (auto& s : PianoSize::all()) size.addItem (juce::String (s.keys) + " keys", s.keys);
        size.setSelectedId (PianoSize::find (keysNow).keys, juce::dontSendNotification);
        size.onChange = [this, onChange] { onChange (size.getSelectedId()); };
        setSize (500, 500);
    }

    // playing with the computer's keyboard, and the buttons of a MIDI keyboard
    void addInput (bool computerKeys, std::function<void (bool)> onKeys, std::function<void()> onButtons, std::function<void()> onLevel = {}, std::function<void()> onAbout = {}, std::function<void()> onTour = {})
    {
        for (auto* c : std::initializer_list<juce::Component*> { &keys, &buttons }) addAndMakeVisible (c);
        addChildComponent (level);
        addChildComponent (about);
        addChildComponent (tour);
        tour.setVisible (onTour != nullptr);
        tour.onClick = std::move (onTour);
        about.setVisible (onAbout != nullptr);
        about.onClick = std::move (onAbout);
        level.setVisible (onLevel != nullptr);
        level.onClick = std::move (onLevel);
        keys.setToggleState (computerKeys, juce::dontSendNotification);
        keys.onClick = [this, onKeys] { onKeys (keys.getToggleState()); };
        buttons.onClick = std::move (onButtons);
        setSize (500, 540);
    }

    void resized() override
    {
        // lined up with the audio settings, which start their boxes 35% across
        const int split = getWidth() * 35 / 100;
        label.setBounds (0, 14, split, 24);
        size.setBounds (split, 14, 160, 24);
        about.setBounds (split + 192, 13, 110, 26);
        keys.setBounds (split - 4, 44, 194, 26);
        tour.setBounds (split + 192, 43, 110, 26);
        buttons.setBounds (split, 74, 186, 26);
        level.setBounds (split + 192, 74, 110, 26);
        audio.setBounds (getLocalBounds().withTrimmedTop (keys.isVisible() ? 108 : 46));
    }

    void paint (juce::Graphics& g) override { g.fillAll (findColour (juce::ResizableWindow::backgroundColourId)); }

private:
    juce::Label label { {}, "Keys on your piano:" };
    juce::ComboBox size;
    juce::ToggleButton keys { "Play with the computer keyboard" };
    juce::TextButton buttons { "MIDI keyboard buttons..." }, level { "Your level..." }, about { "About..." }, tour { "Show the tour" };
    juce::AudioDeviceSelectorComponent audio;
};
