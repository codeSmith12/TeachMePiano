// The Load piano list: installed plugins by file name. Nothing is opened until you pick one.
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PickList.h"
#include "Folders.h"
#include <set>

// Keeps each plugin's own settings (chosen piano, knobs and so on) between sessions.
struct PluginSettings
{
    static juce::File fileFor (const juce::String& plugin)
    {
        const auto name = juce::File::isAbsolutePath (plugin) ? juce::File (plugin).getFileNameWithoutExtension() : juce::String ("plugin");
        return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                   .getChildFile (Folders::data() + "/pianos")
                   .getChildFile (juce::File::createLegalFileName (name + "-" + juce::String::toHexString (plugin.hashCode64()) + ".state"));
    }

    static bool save (juce::AudioProcessor& p, const juce::File& file)
    {
        juce::MemoryBlock data;
        p.getStateInformation (data);
        if (data.isEmpty()) return false;
        file.getParentDirectory().createDirectory();
        return file.replaceWithData (data.getData(), data.getSize());
    }

    // The file is set aside while the plugin reads it. If bad settings crash the plugin,
    // it starts with its defaults next time instead of crashing again.
    static bool restore (juce::AudioProcessor& p, const juce::File& file)
    {
        juce::MemoryBlock data;
        if (! file.existsAsFile() || ! file.loadFileAsData (data) || data.isEmpty()) return false;
        const auto aside = file.withFileExtension (".trying");
        file.moveFileTo (aside);
        p.setStateInformation (data.getData(), (int) data.getSize());
        aside.moveFileTo (file);
        return true;
    }
};

// Installed plugins by file name. Ones loaded before come first.
struct PluginList
{
    static juce::String nameOf (const juce::String& plugin)
    {
        return juce::File::isAbsolutePath (plugin) ? juce::File (plugin).getFileNameWithoutExtension() : plugin;
    }

    static std::vector<PickItem> items (juce::AudioPluginFormatManager& formats)
    {
        juce::StringArray files, used;
        for (auto* f : formats.getFormats())
            files.addArray (f->searchPathsForPlugins (f->getDefaultLocationsToSearch(), true, false));
        usedFile().readLines (used);

        std::vector<PickItem> out;
        for (auto& f : files) out.push_back ({ f, nameOf (f), used.contains (f) ? "used before" : "" });
        std::sort (out.begin(), out.end(), [&] (auto& a, auto& b)
        {
            const int ua = used.indexOf (a.id), ub = used.indexOf (b.id);
            if ((ua < 0) != (ub < 0)) return ua >= 0;
            if (ua != ub) return ua < ub;
            const int order = a.name.compareIgnoreCase (b.name);
            return order != 0 ? order < 0 : a.id.length() < b.id.length();
        });
        // leave out second copies of the same plugin
        std::set<juce::String> seen;
        out.erase (std::remove_if (out.begin(), out.end(), [&] (auto& p) { return ! seen.insert (p.name.toLowerCase()).second; }), out.end());
        return out;
    }

    // call when a plugin has loaded, so it is listed first next time
    static void remember (const juce::String& file)
    {
        juce::StringArray lines;
        usedFile().readLines (lines);
        lines.removeEmptyStrings();
        lines.removeString (file);
        lines.insert (0, file);
        usedFile().getParentDirectory().createDirectory();
        usedFile().replaceWithText (lines.joinIntoString ("\n"));
    }

private:
    static juce::File usedFile()
    {
        return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile (Folders::data() + "/used-plugins.txt");
    }
};
