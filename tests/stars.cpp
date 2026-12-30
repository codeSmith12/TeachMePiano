// Stars, practice time by day, and the order of the song library.
#include <juce_audio_utils/juce_audio_utils.h>
#include <cstdio>
#include <map>
#include <set>
#define private public
#include "Progress.h"
#include "BuiltInSongs.h"
#include "Theme.h"
#undef private
using namespace juce;
int main()
{
    ScopedJuceInitialiser_GUI gui;
    int bad = 0; auto ok = [&] (const char* n, bool b) { bad += ! b; std::printf ("%s  %s\n", b ? "PASS" : "FAIL", n); };
    auto run = [] (Performance::Kind kind, int percent, int hands = 3, double speed = 1) { Performance p; p.kind = kind; p.hands = hands; p.speed = speed; p.total = 100; p.correct = percent; return p; };
    using P = Performance;
    ok ("limits", Stars::earned (run (P::along, 74)) == 0 && Stars::earned (run (P::along, 75)) == 1 && Stars::earned (run (P::along, 89)) == 1 && Stars::earned (run (P::along, 90)) == 2 && Stars::earned (run (P::along, 94)) == 2 && Stars::earned (run (P::along, 95)) == 3);
    ok ("Wait for me: two at most", Stars::earned (run (P::wait, 100)) == 2 && Stars::earned (run (P::wait, 80)) == 1);
    ok ("slowly: two at most", Stars::earned (run (P::along, 100, 3, 0.9)) == 2 && Stars::earned (run (P::along, 100, 3, 1.2)) == 3);
    ok ("tests count", Stars::earned (run (P::memory, 96)) == 3 && Stars::earned (run (P::timed, 96)) == 3 && Stars::earned (run (P::timed, 96, 3, 0.5)) == 2);
    ok ("one hand earns none", Stars::earned (run (P::along, 100, 1)) == 0 && Stars::earned (run (P::along, 100, 2)) == 0);
    { SongProgress s; ok ("none yet", s.stars() == 0); s.runs = { run (P::along, 92), run (P::along, 30) }; ok ("a bad run does not take stars away", s.stars() == 2); }

    const auto dir = File::createTempFile ("stars"); const auto file = dir.getChildFile ("practice-days.json");
    {
        PracticeLog log (file); const Time now (2027, 2, 1, 0, 30);         // half past midnight on March 1, 2027
        log.add (60, now); log.add (30, now); log.add (100, now - RelativeTime::hours (1)); log.add (1000, now - RelativeTime::days (6)); log.add (5000, now - RelativeTime::days (7));
        ok ("today starts at midnight", log.lastDays (1, now) == 90); ok ("7 days, over the end of a month", log.lastDays (7, now) == 1190); ok ("saves", log.save());
        PracticeLog again (file); ok ("reads back", again.lastDays (7, now) == 1190 && again.lastDays (8, now) == 6190);
        file.replaceWithText ("{ broken"); PracticeLog broken (file); ok ("a damaged file starts again", broken.lastDays (7, now) == 0);
    }

    const auto items = builtInItems(); StringArray groups; bool sorted = true;
    for (size_t i = 0; i < items.size(); ++i) { if (i == 0 || items[i].group != items[i - 1].group) groups.add (items[i].group); else sorted &= items[i - 1].name.compareNatural (items[i].name) < 0; }
    ok ("levels in order, each once, all songs", groups.joinIntoString (" ") == "Beginner Medium Hard Expert" && items.size() == builtInSongs().size()); ok ("by name in each level", sorted);
    dir.createDirectory(); dir.getChildFile ("AAA mine.mid").replaceWithText ("x"); const auto all = SongLibrary::items (dir, items); ok ("your own songs last", all.back().name == "AAA mine" && all.back().group == "My songs");

    PickList list ("", "song", "Open"); auto withStars = all; for (auto& i : withStars) i.stars = 0; withStars[0].stars = 3; withStars[1].stars = 1; list.setItems (withStars);
    String chosen; list.onChoose = [&] (const String& id) { chosen = id; };
    ok ("5 headings, counted as no songs", list.getNumRows() == (int) all.size() + 5 && list.getNameForRow (0) == "Beginner" && list.status.getText() == "42 songs"); ok ("stars are added up", list.shown[0].note == "4 of 33 stars");
    list.choose (0); ok ("a heading cannot be opened", chosen.isEmpty()); list.choose (1); ok ("a song can", chosen == all[0].id);
    Theme::find ("Sunset").applyToControls(); { auto i = list.createComponentSnapshot (list.getLocalBounds()); auto f = File::getSpecialLocation (File::tempDirectory).getChildFile ("FallingNotesTestOut"); f.createDirectory(); f = f.getChildFile ("stars_list.png"); f.deleteFile(); FileOutputStream o (f); PNGImageFormat().writeImageToStream (i, o); }
    list.list.selectRow (11); list.list.selectRow (12); ok ("the arrow keys skip a heading", list.list.getSelectedRow() == 13); list.list.selectRow (12); ok ("upwards too", list.list.getSelectedRow() == 11); list.list.selectRow (0); ok ("and stop at the first song", list.list.getSelectedRow() == 1);
    list.filter.setText ("chopin", false); list.update(); ok ("filtering keeps headings with songs", list.shown[0].name == "Medium" && list.isItem (1) && ! list.isItem (3)); list.filter.setText ("expert", false); list.update(); ok ("filter by level", list.getNumRows() == 11);
    { auto some = all; SongLibrary::favoritesFirst (some, { "AAA mine", all[20].id, "a song that is gone" });
      ok ("favorites first, in the order of the library", some.size() == all.size() && some[0].id == all[20].id && some[1].name == "AAA mine" && some[2].id == all[0].id && some[0].group == "Favorites" && some[1].group == "Favorites" && some[2].group == "Beginner");
      ok ("and say where they came from", some[0].note == all[20].group && some[1].note == "My songs"); some = all; SongLibrary::favoritesFirst (some, {}); ok ("none: as before", some[0].id == all[0].id && some[0].group == "Beginner" && ! some[0].favorite); }
    dir.deleteRecursively(); std::printf ("%d failed\n", bad); return bad;
}
