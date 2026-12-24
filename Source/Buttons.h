// The buttons of a MIDI controller: play, stop, back, next and a few more. No UI here.
// Standard transport messages work by themselves. Other buttons send something that differs from one model to another, so they
// are taught: pick an action, then press the button.
#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <map>
#include <optional>

// What a button sent.
struct MidiButton
{
    enum Kind { control, program, machine, start, stop };       // machine: MIDI Machine Control
    Kind kind = control;
    int channel = 0, number = 0, value = 127;

    static std::optional<MidiButton> from (const juce::MidiMessage& m)
    {
        if (m.isController())
        {
            // Pedals and the messages that belong to others are never buttons. The numbers of wheels and volume can be: a Nektar Impact GX
            // uses low numbers for its buttons. Buttons::feed tells them apart by how they move.
            const int n = m.getControllerNumber();
            for (int never : { 0, 32, 38 }) if (n == never) return {};
            if ((n >= 64 && n <= 69) || (n >= 96 && n <= 101) || n >= 120) return {};
            return MidiButton { control, m.getChannel(), n, m.getControllerValue() };
        }
        if (m.isProgramChange()) return MidiButton { program, m.getChannel(), m.getProgramChangeNumber() };
        if (m.isMidiMachineControlMessage()) return MidiButton { machine, 0, (int) m.getMidiMachineControlCommand() };
        if (m.isMidiStart() || m.isMidiContinue()) return MidiButton { start };
        if (m.isMidiStop()) return MidiButton { stop };
        return {};
    }

    juce::String id() const
    {
        static const char* const names[] { "control", "program", "machine", "start", "stop" };
        return juce::String (names[kind]) + ":" + juce::String (channel) + ":" + juce::String (number);
    }

    // for people
    static juce::String describe (const juce::String& id)
    {
        const auto parts = juce::StringArray::fromTokens (id, ":", "");
        const juce::String kind = parts[0];
        if (kind == "start" || kind == "stop") return "MIDI " + kind;
        if (kind == "machine") return "MMC " + parts[2];
        return kind.substring (0, 1).toUpperCase() + kind.substring (1) + " " + parts[2] + " on channel " + parts[1];
    }
};

struct Buttons
{
    enum Action { play, stop, back, next, restart, wait, loop };
    static constexpr int actions = 7;

    static juce::String nameOf (int action)
    {
        static const char* const names[] { "Play (same as Space)", "Stop, or close", "Back one note", "Forward one note", "From the start", "Wait for me on or off", "Loop section on or off" };
        return names[action];
    }

    // The standard message for an action, understood without teaching.
    static int standard (const MidiButton& b)
    {
        using M = juce::MidiMessage;
        if (b.kind == MidiButton::start) return play;
        if (b.kind == MidiButton::stop) return stop;
        if (b.kind != MidiButton::machine) return -1;
        switch (b.number)
        {
            case M::mmc_play: case M::mmc_deferredplay: return play;
            case M::mmc_stop: case M::mmc_pause:        return stop;
            case M::mmc_rewind:                         return back;
            case M::mmc_fastforward:                    return next;
            default:                                    return -1;
        }
    }

    struct Taught
    {
        juce::String id;
        bool releases = false;          // it also sends something when let go, which is not another press
    };
    std::array<Taught, actions> taught;
    int learning = -1;                  // the action waiting for a button, or -1
    juce::String lastSeen;              // the latest button pressed, to see whether it sends anything at all
    std::array<double, actions> pressedAt {};
    std::function<void()> onChange;     // something to save

    // Call with everything a button sent, and the time in seconds. Returns the action to do now, or -1.
    int feed (const MidiButton& b, double now)
    {
        const auto id = b.id();
        const bool low = b.kind == MidiButton::control && b.value < 64;
        // A button jumps between 0 and 127. A wheel or slider passes values between them, also on its way to either end.
        const bool between = b.kind == MidiButton::control && b.value != 0 && b.value != 127;
        if (between) movedAt[id] = now;
        const auto moved = movedAt.find (id);
        const bool knob = between || (b.kind == MidiButton::control && moved != movedAt.end() && now - moved->second < 1);
        auto& high = highAt[id];
        const double since = high > 0 ? now - high : 1e9;
        if (! low && ! knob) high = now;
        if (! knob) lastSeen = id;
        if (learning >= 0)
        {
            if (knob || (low && since < 1.5)) return -1;            // a knob, or letting go of the button taught before
            for (auto& t : taught) if (t.id == id) t = {};          // a button does one thing
            taught[(size_t) learning] = { id, false };
            pressedAt[(size_t) learning] = now;
            justTaught = id;
            learning = -1;
            if (onChange) onChange();
            return -1;
        }
        if (knob) return -1;
        int action = -1;
        for (int i = 0; i < actions; ++i)
        {
            auto& t = taught[(size_t) i];
            if (t.id != id) continue;
            // Some buttons send 127 when pressed and 0 when let go. Others take turns: 127 for one press, 0 for the next.
            // A quick 0 after a 127 tells them apart, best of all while teaching, as then it is pressed only once.
            if (low && ! t.releases && since < (id == justTaught ? 0.6 : 0.15))
            {
                t.releases = true;
                if (onChange) onChange();
            }
            if (low && t.releases) return -1;
            action = i;
        }
        justTaught = {};
        if (action < 0) action = standard (b);
        if (action >= 0) pressedAt[(size_t) action] = now;
        return action;
    }

    void forget (int action)
    {
        taught[(size_t) action] = {};
        if (onChange) onChange();
    }

    juce::String toString() const
    {
        juce::StringArray out;
        for (auto& t : taught) out.add (t.id + (t.releases ? ":r" : ""));
        return out.joinIntoString ("|");
    }

    void fromString (const juce::String& text)
    {
        taught = {};
        const auto parts = juce::StringArray::fromTokens (text, "|", "");
        for (int i = 0; i < juce::jmin (actions, parts.size()); ++i)
        {
            const bool r = parts[i].endsWith (":r");
            taught[(size_t) i] = { r ? parts[i].dropLastCharacters (2) : parts[i], r };
        }
    }

private:
    std::map<juce::String, double> highAt, movedAt;     // when each last sent a high value, and one between 0 and 127
    juce::String justTaught;
};
