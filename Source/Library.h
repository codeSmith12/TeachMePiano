// Your song library: a folder of MIDI files, plus the songs built into the app.
#pragma once
#include "PickList.h"
#include "HandFiles.h"
#include "Folders.h"

struct SongLibrary
{
    static constexpr const char* builtIn = "built-in:";     // ids of built-in songs start with this

    static juce::File folder()
    {
        return Folders::songs();
    }

    // Songs in subfolders show the subfolder's name, so folders work as levels or collections.
    // The built-in songs stay first, in the order given, and your own come last.
    static constexpr const char* own = "My songs";
    static std::vector<PickItem> items (const juce::File& dir, const std::vector<PickItem>& included)
    {
        std::vector<PickItem> out;
        for (auto& f : dir.findChildFiles (juce::File::findFiles, true, "*.mid;*.midi"))
        {
            const auto parent = f.getParentDirectory();
            out.push_back ({ f.getFullPathName(), f.getFileNameWithoutExtension(),
                             parent == dir ? juce::String() : parent.getRelativePathFrom (dir), own });
        }
        std::sort (out.begin(), out.end(), [] (auto& a, auto& b) { return a.name.compareNatural (b.name) < 0; });
        out.insert (out.begin(), included.begin(), included.end());
        return out;
    }

    // The name a song's progress and heart are kept under
    static juce::String keyOf (const PickItem& i) { return i.id.startsWith (builtIn) ? i.id : i.name; }

    // Moves the favorites to the top, in a group of their own. Where they came from is shown beside them.
    static constexpr const char* favorites = "Favorites";
    static void favoritesFirst (std::vector<PickItem>& items, const juce::StringArray& keys)
    {
        for (auto& i : items)
        {
            i.favorite = keys.contains (keyOf (i));
            if (! i.favorite) continue;
            if (i.note.isEmpty()) i.note = i.group;
            i.group = favorites;
        }
        std::stable_partition (items.begin(), items.end(), [] (auto& i) { return i.favorite; });
    }

    // Copies songs in and leaves the originals alone. Never overwrites: a different song with the
    // same name gets a number. Two files whose names differ only in the hand become one song.
    // Returns the files that could not be added.
    static juce::StringArray add (juce::Array<juce::File> files, const juce::File& dir)
    {
        juce::StringArray failed;
        dir.createDirectory();
        for (int i = 0; i < files.size(); ++i)
            for (int j = i + 1; j < files.size(); ++j)
            {
                const HandFiles pair (files[i], files[j]);
                if (! pair.namesMatch() || files[i].getParentDirectory() != files[j].getParentDirectory()) continue;
                if (! addPair (pair, dir)) failed.add (files[i].getFileName() + " with " + files[j].getFileName());
                files.remove (j);
                files.remove (i--);
                break;
            }
        for (auto& f : files)
        {
            auto target = dir.getChildFile (f.getFileName());
            if (target == f || (target.existsAsFile() && target.hasIdenticalContentTo (f))) continue;
            if (! f.copyFileTo (target.getNonexistentSibling())) failed.add (f.getFileName());
        }
        return failed;
    }

    // Gives a song in the library another name, which is that of its file. Returns why not, or nothing if it worked; then now is where it is.
    static juce::String rename (juce::File song, const juce::String& wanted, const juce::File& dir, juce::File& now)
    {
        const auto name = juce::File::createLegalFileName (wanted.trim()).trimCharactersAtEnd (". ").trim();
        if (name.isEmpty()) return "That name cannot be used, as the song is a file and its name needs letters or numbers.";
        if (! song.existsAsFile()) return "That song is no longer in your library.";
        for (auto& f : dir.findChildFiles (juce::File::findFiles, true, "*.mid;*.midi"))
            if (f != song && f.getFileNameWithoutExtension().equalsIgnoreCase (name)) return "You already have a song called " + name + ".";      // progress goes by the name
        now = song.getSiblingFile (name + song.getFileExtension());
        if (now.getFullPathName() == song.getFullPathName()) return {};
        if (! song.moveFileTo (now)) return "The song could not be renamed. Another program may be using it.";
        return {};
    }

private:
    static bool addPair (const HandFiles& pair, const juce::File& dir)
    {
        juce::MemoryOutputStream song;
        if (! pair.join (song)) return false;
        const auto target = dir.getChildFile (juce::File::createLegalFileName (pair.title()) + ".mid");
        juce::MemoryBlock existing;
        if (target.loadFileAsData (existing) && existing == song.getMemoryBlock()) return true;
        return target.getNonexistentSibling().replaceWithData (song.getData(), song.getDataSize());
    }
};
