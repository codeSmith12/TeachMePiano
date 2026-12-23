// Your song library: a folder of MIDI files, plus the songs built into the app.
#pragma once
#include "PickList.h"

struct SongLibrary
{
    static constexpr const char* builtIn = "built-in:";     // ids of built-in songs start with this

    static juce::File folder()
    {
        return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Falling Notes Songs");
    }

    // Songs in subfolders show the subfolder's name, so folders work as levels or collections.
    // The built-in songs stay first, in the order given.
    static std::vector<PickItem> items (const juce::File& dir, const std::vector<PickItem>& included)
    {
        std::vector<PickItem> out;
        for (auto& f : dir.findChildFiles (juce::File::findFiles, true, "*.mid;*.midi"))
        {
            const auto parent = f.getParentDirectory();
            out.push_back ({ f.getFullPathName(), f.getFileNameWithoutExtension(),
                             parent == dir ? juce::String() : parent.getRelativePathFrom (dir) });
        }
        std::sort (out.begin(), out.end(), [] (auto& a, auto& b) { return a.name.compareNatural (b.name) < 0; });
        out.insert (out.begin(), included.begin(), included.end());
        return out;
    }

    // Copies songs in and leaves the originals alone. Never overwrites: a different song with the
    // same name gets a number. Returns the files that could not be copied.
    static juce::StringArray add (const juce::Array<juce::File>& files, const juce::File& dir)
    {
        juce::StringArray failed;
        dir.createDirectory();
        for (auto& f : files)
        {
            auto target = dir.getChildFile (f.getFileName());
            if (target == f || (target.existsAsFile() && target.hasIdenticalContentTo (f))) continue;
            if (! f.copyFileTo (target.getNonexistentSibling())) failed.add (f.getFileName());
        }
        return failed;
    }
};
