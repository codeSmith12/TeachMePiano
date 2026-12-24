// Playing with the computer's keyboard: which key is which note. No UI here.
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <array>
#include <map>
#if JUCE_WINDOWS
extern "C" __declspec (dllimport) unsigned int __stdcall MapVirtualKeyW (unsigned int, unsigned int);
extern "C" __declspec (dllimport) short __stdcall GetAsyncKeyState (int);
#endif

struct ComputerKeys
{
    // The row of A is the white keys from C, and the row above it the black ones. scan: the place of the key, which is the same
    // whatever is printed on it.
    struct Key { char letter; int scan, step; };
    static const std::array<Key, 18>& all()
    {
        static const std::array<Key, 18> keys { {
            { 'A', 0x1e, 0 }, { 'W', 0x11, 1 }, { 'S', 0x1f, 2 }, { 'E', 0x12, 3 }, { 'D', 0x20, 4 }, { 'F', 0x21, 5 }, { 'T', 0x14, 6 }, { 'G', 0x22, 7 }, { 'Y', 0x15, 8 },
            { 'H', 0x23, 9 }, { 'U', 0x16, 10 }, { 'J', 0x24, 11 }, { 'K', 0x25, 12 }, { 'O', 0x18, 13 }, { 'L', 0x26, 14 }, { 'P', 0x19, 15 }, { ';', 0x27, 16 }, { '\'', 0x28, 17 } } };
        return keys;
    }
    static constexpr int downScan = 0x2c, upScan = 0x2d;            // Z and X

    // On Windows it goes by the place of the key, elsewhere by its letter.
    static bool isPressed (int scan, char letter)
    {
       #if JUCE_WINDOWS
        juce::ignoreUnused (letter);
        return (GetAsyncKeyState ((int) MapVirtualKeyW ((unsigned int) scan, 1)) & 0x8000) != 0;
       #else
        juce::ignoreUnused (scan);
        return juce::KeyPress::isKeyCurrentlyDown (letter);
       #endif
    }

    int lowest = 60;                                                // the note of A
    std::function<bool (int scan, char letter)> isDown = isPressed;
    std::map<int, int> held;                                        // by scan: the note it plays, which stays when the octave changes

    // Calls play (note, down) for each key that changed. allowed: false lets go of everything, as when the window is not in front.
    void follow (bool allowed, const std::function<void (int, bool)>& play)
    {
        for (auto& k : all())
        {
            const auto h = held.find (k.scan);
            const bool down = allowed && isDown (k.scan, k.letter);
            if (down == (h != held.end())) continue;
            if (down) { play (held[k.scan] = lowest + k.step, true); continue; }
            const int note = h->second;
            held.erase (h);
            bool other = false;                                     // the same note by another key, after changing the octave
            for (auto& [scan, n] : held) other = other || n == note;
            if (! other) play (note, false);
        }
        const bool down = allowed && isDown (downScan, 'Z'), up = allowed && isDown (upScan, 'X');
        if (down && ! wasDown) lowest = juce::jmax (24, lowest - 12);
        if (up && ! wasUp) lowest = juce::jmin (84, lowest + 12);
        wasDown = down;
        wasUp = up;
    }

    // The letter on the key that plays this note, or an empty text.
    juce::String letterFor (int note) const
    {
        for (auto& k : all()) if (lowest + k.step == note) return juce::String::charToString ((juce::juce_wchar) (juce::uint8) k.letter);
        return {};
    }

private:
    bool wasDown = false, wasUp = false;
};
