// The songs that come with the app, easiest first. The beginner files are made by Songs/make_songs.ps1,
// the others by Songs/convert_classics.pl; Songs/CREDITS.md says where they come from.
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
        { "Amazing Grace",                "Beginner", AmazingGrace_mid,       AmazingGrace_midSize },
        { "Old French Song (Tchaikovsky)",                     "Medium",   OldFrenchSong_mid, OldFrenchSong_midSize },
        { "Of Foreign Lands and Peoples (Schumann)",           "Medium",   ForeignLands_mid, ForeignLands_midSize },
        { "Arabesque (Burgmuller)",                            "Medium",   BurgmullerArabesque_mid, BurgmullerArabesque_midSize },
        { "Prelude in C (Bach)",                               "Medium",   PreludeInC_mid, PreludeInC_midSize },
        { "Gymnopedie No. 1 (Satie)",                          "Medium",   Gymnopedie1_mid, Gymnopedie1_midSize },
        { "Prelude in A, Op. 28 No. 7 (Chopin)",               "Medium",   PreludeInA_mid, PreludeInA_midSize },
        { "Prelude in E minor, Op. 28 No. 4 (Chopin)",         "Medium",   PreludeInEMinor_mid, PreludeInEMinor_midSize },
        { "Ballade (Burgmuller)",                              "Medium",   BurgmullerBallade_mid, BurgmullerBallade_midSize },
        { "Minuet from Sonata No. 20 (Beethoven)",             "Medium",   SonatinaMinuet_mid, SonatinaMinuet_midSize },
        { "Fur Elise (Beethoven)",                             "Medium",   FurElise_mid, FurElise_midSize },
        { "The Entertainer (Joplin)",                          "Hard",     Entertainer_mid, Entertainer_midSize },
        { "Waltz in B minor, Op. 69 No. 2 (Chopin)",           "Hard",     WaltzInBMinor_mid, WaltzInBMinor_midSize },
        { "Turkish March (Mozart)",                            "Hard",     TurkishMarch_mid, TurkishMarch_midSize },
        { "Raindrop Prelude, Op. 28 No. 15 (Chopin)",          "Hard",     RaindropPrelude_mid, RaindropPrelude_midSize },
        { "Pathetique Sonata, 2nd movement (Beethoven)",       "Hard",     PathetiqueAdagio_mid, PathetiqueAdagio_midSize },
        { "Arabesque No. 1 (Debussy)",                         "Hard",     DebussyArabesque_mid, DebussyArabesque_midSize },
        { "Maple Leaf Rag (Joplin)",                           "Hard",     MapleLeafRag_mid, MapleLeafRag_midSize },
        { "Clair de Lune (Debussy)",                           "Hard",     ClairDeLune_mid, ClairDeLune_midSize },
        { "Pathetique Sonata, 3rd movement (Beethoven)",       "Hard",     PathetiqueRondo_mid, PathetiqueRondo_midSize },
        { "Impromptu in E flat, Op. 90 No. 2 (Schubert)",      "Hard",     ImpromptuInEFlat_mid, ImpromptuInEFlat_midSize },
        { "Etude Op. 25 No. 2, The Bees (Chopin)",             "Expert",   EtudeOp25No2_mid, EtudeOp25No2_midSize },
        { "Etude Op. 25 No. 1, Aeolian Harp (Chopin)",         "Expert",   EtudeOp25No1_mid, EtudeOp25No1_midSize },
        { "Etude Op. 10 No. 9 (Chopin)",                       "Expert",   EtudeOp10No9_mid, EtudeOp10No9_midSize },
        { "Fantaisie-Impromptu (Chopin)",                      "Expert",   FantaisieImpromptu_mid, FantaisieImpromptu_midSize },
        { "Revolutionary Etude, Op. 10 No. 12 (Chopin)",       "Expert",   RevolutionaryEtude_mid, RevolutionaryEtude_midSize },
        { "Black Key Etude, Op. 10 No. 5 (Chopin)",            "Expert",   BlackKeyEtude_mid, BlackKeyEtude_midSize },
        { "Appassionata Sonata, 3rd movement (Beethoven)",     "Expert",   AppassionataFinale_mid, AppassionataFinale_midSize },
        { "Etude Op. 10 No. 2, Chromatic (Chopin)",            "Expert",   EtudeOp10No2_mid, EtudeOp10No2_midSize },
        { "Etude Op. 10 No. 1, Waterfall (Chopin)",            "Expert",   EtudeOp10No1_mid, EtudeOp10No1_midSize },
        { "Ballade No. 4 (Chopin)",                            "Expert",   Ballade4_mid, Ballade4_midSize } };
    return songs;
}

inline std::vector<PickItem> builtInItems()
{
    // by level, easiest first, and by name within each level
    std::vector<PickItem> out;
    for (auto* level : { "Beginner", "Medium", "Hard", "Expert" })
    {
        const auto from = (std::ptrdiff_t) out.size();
        for (auto& s : builtInSongs())
            if (juce::String (s.level) == level) out.push_back ({ juce::String (SongLibrary::builtIn) + s.name, s.name, {}, level });
        std::sort (out.begin() + from, out.end(), [] (auto& a, auto& b) { return a.name.compareNatural (b.name) < 0; });
    }
    return out;
}
