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

    // The octave buttons that bring all notes from low to high onto this piano: 0 for none, -1 for one octave down.
    // 99 if there is no way.
    int octavesFor (int low, int high) const
    {
        low = juce::jlimit (21, 108, low);
        high = juce::jlimit (21, 108, high);
        for (int by : { 0, -1, 1, -2, 2, -3, 3, -4, 4 })
            if (low >= lowest + by * 12 && high <= highest() + by * 12) return by;
        return 99;
    }

    // What to know before playing a song with notes from low to high, or nothing if it fits as it is.
    juce::String remark (int low, int high) const
    {
        const int by = octavesFor (low, high);
        if (by == 0 || low > high) return {};
        if (by != 99) return juce::String ("use octave ") + (by < 0 ? "down" : "up") + (std::abs (by) > 1 ? " x" + juce::String (std::abs (by)) : juce::String());
        int needed = 88;
        for (auto& s : all()) if (s.keys > keys && s.keys < needed && s.octavesFor (low, high) != 99) needed = s.keys;
        return "needs " + juce::String (needed) + " keys";
    }

    // The lowest and highest note there is to play. Low is above high if there are none.
    static std::pair<int, int> range (const std::vector<Note>& notes)
    {
        int low = 127, high = 0;
        for (auto& n : notes) if (! n.skip) { low = juce::jmin (low, n.pitch); high = juce::jmax (high, n.pitch); }
        return { low, high };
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
