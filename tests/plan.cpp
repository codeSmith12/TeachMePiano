// The daily practice plan, from made-up histories.
#include "Plan.h"
#include <cstdio>
using namespace juce;
int main()
{
    int bad = 0; auto ok = [&] (const char* n, bool b) { bad += ! b; std::printf ("%s  %s\n", b ? "PASS" : "FAIL", n); };
    const Time now (2027, 2, 10, 18, 0); const int today = Plan::dayOf (now);
    Plan::Catalogue cat; cat.canOpen = [] (const SongProgress& s) { return s.path == "there"; };
    for (auto* n : { "scale:C", "chord:C", "scale:G", "chord:G", "scale:F", "scale:D", "scale:A" }) cat.exercises.push_back ({ n, String (n).fromFirstOccurrenceOf (":", false, false) });
    for (int i = 0; i < 6; ++i) cat.songs.push_back ({ "built-in:B" + String (i), "B" + String (i), "Beginner" });
    for (int i = 0; i < 6; ++i) cat.songs.push_back ({ "built-in:M" + String (i), "M" + String (i), "Medium" });
    auto run = [&] (int daysAgo, int percent, int hands = 3, std::set<int> bars = {}) { Performance p; p.when = (now - RelativeTime::days (daysAgo)).toMilliseconds(); p.hands = hands; p.total = 100; p.correct = percent; p.bars = bars; return p; };
    auto song = [&] (const char* id, std::vector<Performance> runs, double seconds = 100, const char* path = "") { SongProgress s; s.id = id; s.runs = std::move (runs); s.seconds = seconds; s.path = path; return s; };
    auto make = [&] (const std::vector<SongProgress>& all, int minutes = 15, int = 1) { static Random r (1); return Plan::make (all, cat, minutes, now, r); };
    auto find = [] (const Plan& p, Plan::Kind k) -> const Plan::Item* { for (auto& i : p.items) if (i.kind == k) return &i; return nullptr; };
    auto sums = [&] (const std::vector<SongProgress>& all) { bool good = true; for (int m : { 10, 15, 20, 30 }) { const auto p = make (all, m); int sum = 0; for (auto& i : p.items) { sum += i.minutes; good &= i.minutes > 0; } good &= sum == m; } return good; };

    { auto wait = [&] (std::vector<Performance> r) { return Plan::review (r).wait; };
      ok ("waits 1, 2, 4, 8, 16, 16 days", wait ({ run (90, 95) }) == 1 && wait ({ run (90, 95), run (89, 95) }) == 2 && wait ({ run (90, 95), run (89, 95), run (87, 95) }) == 4 && wait ({ run (90, 95), run (89, 95), run (87, 95), run (83, 95) }) == 8 && wait ({ run (90, 95), run (89, 95), run (87, 95), run (83, 95), run (75, 95), run (59, 95) }) == 16);
      ok ("a rough day starts again", wait ({ run (90, 95), run (89, 95), run (87, 60) }) == 1); ok ("a middling day changes nothing", wait ({ run (90, 95), run (89, 95), run (87, 85) }) == 2); ok ("many runs on one day count once", wait ({ run (5, 95), run (5, 99), run (5, 40) }) == 1); }
    ok ("midnight starts a new day", Plan::dayOf (Time (2027, 2, 11, 0, 1)) == today + 1 && Plan::dayOf (Time (2027, 2, 10, 0, 1)) == today);
    ok ("right hand, then left, then both", Plan::handsNext ({ run (1, 95, 1) }) == 2 && Plan::handsNext ({ run (2, 95, 1), run (1, 95, 2) }) == 3 && Plan::handsNext ({ run (1, 70, 1) }) == 1 && Plan::handsNext ({ run (1, 95) }) == 3);

    { const auto p = make ({}); ok ("no history: C with the right hand, then the first song", p.items.size() == 2 && p.items[0].now().id == "scale:C" && p.items[0].now().hands == 1 && p.items[1].kind == Plan::newSong && p.items[1].now().id == "built-in:B0" && p.items[0].minutes == 5 && p.items[1].minutes == 10); ok ("and the time adds up", sums ({})); }

    const std::vector<SongProgress> full { song ("scale:C", { run (9, 96) }), song ("chord:C", { run (3, 97) }), song ("scale:G", { run (0, 97) }),
        song ("built-in:B0", { run (4, 98) }, 900), song ("built-in:B1", { run (2, 70, 3, { 3, 7 }) }, 500), song ("built-in:B2", { run (30, 60, 3, { 1 }) }, 50) };
    { const auto p = make (full); ok ("four parts, in order", p.items.size() == 4 && p.items[0].kind == Plan::warmUp && p.items[1].kind == Plan::trouble && p.items[2].kind == Plan::memory && p.items[3].kind == Plan::favourite);
      ok ("3, 6, 3 and 3 minutes", p.items[0].minutes == 3 && p.items[1].minutes == 6 && p.items[2].minutes == 3 && p.items[3].minutes == 3); ok ("time adds up", sums (full));
      ok ("the exercise that waited longest", p.items[0].now().id == "scale:C" && p.items[0].now().reason == "Last played 9 days ago, time to play it again"); std::printf ("      %s\n", p.items[1].now().reason.toRawUTF8());
      ok ("the song in progress, with its bars", p.items[1].now().id == "built-in:B1" && p.items[1].now().reason == "Bars 3, 7 keep going wrong"); ok ("from memory: another exercise", p.items[2].now().id == "chord:C" && p.items[2].now().level == 2); ok ("a song played well", p.items[3].now().id == "built-in:B0"); }
    { auto rest = full; rest[0] = song ("scale:C", { run (0, 96) }); rest[1] = song ("chord:C", { run (0, 97) }); const auto p = make (rest); ok ("nothing due: a new exercise", p.items[0].now().id == "chord:G" && p.items[0].now().hands == 3); }
    { std::vector<SongProgress> due; for (auto& e : cat.exercises) due.push_back (song (e.id.toRawUTF8(), { run (5, 92) })); due[3].runs = { run (12, 92) }; const auto p = make (due); ok ("everything due: the longest overdue first", p.items[0].now().id == "chord:G"); ok ("time adds up without songs", sums (due) && find (p, Plan::favourite) == nullptr && find (p, Plan::newSong) != nullptr); }
    { auto faded = full; faded[0].runs = { run (40, 96) }; faded[2].fading[1].level = 4; faded[2].runs = { run (20, 90, 1) }; const auto p = make (faded); auto* h = find (p, Plan::memory); auto w = p.items[0].now().id; ok ("from memory: its level and hand", w == "scale:C" && h->now().id == "scale:G" && h->now().hands == 1 && h->now().level == 0 && h->now().reason.startsWith ("Level 4 of 5")); }

    { std::vector<SongProgress> own { song ("Mine", { run (1, 60, 3, { 2 }) }, 100, "there"), song ("Gone", { run (0, 50, 3, { 4 }) }, 9000, "moved") }; const auto p = make (own); bool gone = false; for (auto& i : p.items) for (auto& c : i.choices) gone |= c.id == "Gone"; ok ("your own songs, but not missing files", find (p, Plan::trouble)->now().id == "Mine" && ! gone); }
    { auto older = full; older.push_back (song ("built-in:Removed", { run (1, 50, 3, { 1 }) })); bool there = false; for (auto& i : make (older).items) for (auto& c : i.choices) there |= c.id == "built-in:Removed"; ok ("no built-in song that is not there any more", ! there); }
    { auto good = full; good[4].runs = { run (2, 97) }; good.push_back (song ("built-in:M2", { run (3, 96) })); const auto p = make (good); ok ("nothing to fix: a new song at your level", find (p, Plan::trouble) == nullptr && find (p, Plan::newSong)->now().id == "built-in:M0"); }

    { auto later = full; later[0].runs.push_back (run (0, 95)); later[4].drills.push_back ({ 2, 3, 3, now.toMilliseconds(), 1 }); later.push_back (song ("built-in:B3", { run (5, 65, 3, { 9 }) })); later[3].runs.push_back (run (0, 99)); const auto p = make (later);
      ok ("second plan of the day: other things", p.items[0].now().id != "scale:C" && find (p, Plan::trouble)->now().id == "built-in:B3" && find (p, Plan::favourite)->now().id != "built-in:B0"); }
    { auto many = full; for (auto* id : { "built-in:B3", "built-in:B4", "built-in:B5" }) many.push_back (song (id, { run (3, 99) }, 800)); std::set<String> seen; for (int s = 0; s < 40; ++s) seen.insert (find (make (many, 15, s), Plan::favourite)->now().id); ok ("the favourite changes", seen.size() == 3); }
    { auto p = make (full); std::set<String> seen; bool twice = false; for (int i = 0; i < 20; ++i) { p.swap (0); seen.insert (p.items[0].now().id); std::set<String> ids; for (auto& x : p.items) twice |= ! ids.insert (x.now().id).second; } ok ("swapping goes around, never the same thing twice", seen.size() == 6 && ! twice);
      p.skip (1); int sum = 0; for (auto& i : p.items) sum += i.minutes; ok ("skipping gives its time to the others", p.items.size() == 3 && sum == 15); p.skip (0); p.skip (0); ok ("one left has it all", p.items[0].minutes == 15); p.skip (0); ok ("none left", p.items.empty()); }
    std::printf ("%d failed\n", bad); return bad;
}
