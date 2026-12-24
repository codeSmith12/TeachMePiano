// Where the app keeps things. It was called Falling Notes until Dec 24, 2026: whoever has a folder with that name keeps using it,
// so that no progress, piano settings or songs are lost or end up in two places.
#pragma once
#include <juce_core/juce_core.h>

struct Folders
{
    static juce::String pick (const juce::File& parent, const juce::String& name, const juce::String& before)
    {
        return parent.getChildFile (before).isDirectory() ? before : name;
    }

    // progress, settings and what plugins had set; the name of a folder in the user's application data
    static juce::String data()
    {
        const auto parent = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
       #if JUCE_MAC
        if (parent.getChildFile ("Application Support/Falling Notes").isDirectory()) return "Falling Notes";
       #endif
        return pick (parent, "TeachMePiano", "Falling Notes");
    }

    static juce::File songs()
    {
        const auto parent = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory);
        return parent.getChildFile (pick (parent, "TeachMePiano Songs", "Falling Notes Songs"));
    }
};
