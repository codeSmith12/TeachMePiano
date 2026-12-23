// The songs that come with the app, easiest first. The files are made by Songs/make_songs.ps1.
#pragma once
#include "BinaryData.h"
#include "Library.h"

struct BuiltInSong { const char* name; const char* level; const char* data; int size; };

inline const std::vector<BuiltInSong>& builtInSongs()
{
    using namespace BinaryData;
    static const std::vector<BuiltInSong> songs {
        { "Hot Cross Buns",               "Beginner", HotCrossBuns_mid,       HotCrossBuns_midSize },
        { "Mary Had a Little Lamb",       "Beginner", MaryHadALittleLamb_mid, MaryHadALittleLamb_midSize },
        { "Au Clair de la Lune",          "Beginner", AuClairDeLaLune_mid,    AuClairDeLaLune_midSize },
        { "Lightly Row",                  "Beginner", LightlyRow_mid,         LightlyRow_midSize },
        { "Ode to Joy",                   "Beginner", OdeToJoy_mid,           OdeToJoy_midSize },
        { "Twinkle Twinkle Little Star",  "Beginner", TwinkleTwinkle_mid,     TwinkleTwinkle_midSize },
        { "Frere Jacques",                "Beginner", FrereJacques_mid,       FrereJacques_midSize },
        { "London Bridge",                "Beginner", LondonBridge_mid,       LondonBridge_midSize },
        { "When the Saints Go Marching In", "Beginner", WhenTheSaints_mid,    WhenTheSaints_midSize },
        { "Jingle Bells",                 "Beginner", JingleBells_mid,        JingleBells_midSize },
        { "Amazing Grace",                "Beginner", AmazingGrace_mid,       AmazingGrace_midSize } };
    return songs;
}

inline std::vector<PickItem> builtInItems()
{
    std::vector<PickItem> out;
    for (auto& s : builtInSongs()) out.push_back ({ juce::String (SongLibrary::builtIn) + s.name, s.name, juce::String (s.level) + ", built in" });
    return out;
}
