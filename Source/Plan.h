// The daily practice plan: chooses what to practice from what you have played. No UI here.
#pragma once
#include "EarTraining.h"

struct Plan
{
    enum Kind { warmUp, trouble, memory, newSong, favourite, ear };

    struct Choice
    {
        juce::String id, title, reason;
        int hands = 3;
        int level = 0;              // from memory: how much to hide, or 0 to leave it as it is
        double section = -1;        // from memory, in a song: where the section to practice starts, or -1 for the whole song
    };

    struct Item
    {
        Kind kind = warmUp;
        std::vector<Choice> choices;        // the best first
        size_t chosen = 0;
        int minutes = 0;

        const Choice& now() const { return choices[chosen]; }
    };

    // What there is to practice, in the order to learn it. Songs are the ones that come with the app.
    struct Piece { juce::String id, title, level {}; bool offer = true; juce::String topic {}; };     // offer: may be suggested before it was ever played
    struct Catalogue
    {
        std::vector<Piece> exercises, songs;
        std::set<juce::String> off;                             // topics you do not want in your plan
        juce::String startLevel;                                // the level of the first new songs, if you have not played harder ones well
        bool rightHandFirst = true;                             // someone without any history starts with one hand
        std::function<bool (const SongProgress&)> canOpen;      // for your own songs, which may have been moved
    };

    // What a plan can be made of, for you to choose from. Kept as the ones turned off, so that new ones are on.
    enum Group { exercises, earTraining, songs };
    struct Topic { juce::String id, name; Group group; };
    static const std::vector<Topic>& topics()
    {
        static const std::vector<Topic> list = []
        {
            std::vector<Topic> out;
            for (auto* n : { "Major scales", "Minor scales", "Melodic minor scales", "Arpeggios", "Chord inversions", "Chord progressions", "7th chords", "9th chords" }) out.push_back ({ n, n, exercises });
            for (int k = 0; k < EarTraining::kinds; ++k) out.push_back ({ EarTraining::id (k), EarTraining::kindName (k), earTraining });
            for (auto k : { trouble, memory, newSong, favourite }) out.push_back ({ kindName (k), kindName (k), songs });
            return out;
        }();
        return list;
    }
    static juce::String groupName (Group g) { return g == exercises ? "Exercises" : g == earTraining ? "Ear training" : "Songs and memory"; }

    int minutes = 15;
    std::vector<Item> items;

    static juce::String kindName (Kind k)
    {
        return k == warmUp ? "Warm-up" : k == trouble ? "Trouble spots" : k == memory ? "From memory" : k == newSong ? "Something new" : k == ear ? "Ear training" : "A song you enjoy";
    }

    //==============================================================================
    // Days are counted by the calendar where you are.
    static int dayOf (juce::Time t) { return (int) std::floor ((double) (t.toMilliseconds() / 1000 + t.getUTCOffsetSeconds()) / 86400.0); }

    static juce::String daysAgo (int days) { return days <= 0 ? juce::String ("today") : days == 1 ? juce::String ("yesterday") : juce::String (days) + " days ago"; }

    // Spaced repetition: after each good day the wait gets longer, 1, 2, 4, 8 and then 16 days. After a rough day it is 1 again.
    struct Review { int lastDay = -1, wait = 0; int due() const { return lastDay + wait; } };
    static Review review (const std::vector<Performance>& runs)
    {
        std::map<int, int> best;            // by day
        for (auto& r : runs) { auto& b = best[dayOf (juce::Time (r.when))]; b = juce::jmax (b, r.percent()); }
        Review out;
        for (auto [day, percent] : best)
        {
            out.lastDay = day;
            if (percent >= 90) out.wait = out.wait == 0 ? 1 : juce::jmin (16, out.wait * 2);
            else if (percent < 80 || out.wait == 0) out.wait = 1;
        }
        return out;
    }

    // One hand well played leads to the other, and then to both.
    static int handsNext (const std::vector<Performance>& runs)
    {
        if (runs.empty()) return 3;
        const int last = runs.back().hands;
        if (last == 3 || runs.back().percent() < 90) return last;
        for (auto& r : runs) if (r.hands == 3 - last && r.percent() >= 90) return 3;
        return 3 - last;
    }

    //==============================================================================
    static Plan make (const std::vector<SongProgress>& all, const Catalogue& catalogue, int minutes, juce::Time now, juce::Random& random)
    {
        const int today = dayOf (now);
        Plan plan;
        plan.minutes = minutes;

        std::map<juce::String, const SongProgress*> played;
        for (auto& s : all) if (! s.runs.empty() && ! s.id.startsWith ("ear:") && ! s.id.startsWith ("read:")) played[s.id] = &s;
        const bool beginner = played.empty() && catalogue.rightHandFirst;
        const auto runsOf = [&] (const juce::String& id) -> const std::vector<Performance>*
        {
            const auto p = played.find (id);
            return p == played.end() ? nullptr : &p->second->runs;
        };

        // Exercises: the one that has waited longest beyond its day, otherwise the next new one.
        struct Due { int overdue; Choice choice; };
        std::vector<Due> due;
        std::vector<Choice> fresh, resting;
        const auto on = [&] (const juce::String& topic) { return catalogue.off.count (topic) == 0; };
        for (auto& e : catalogue.exercises)
        {
            if (! on (e.topic)) continue;
            if (auto* runs = runsOf (e.id))
            {
                const auto r = review (*runs);
                Choice c { e.id, e.title, "Last played " + daysAgo (today - r.lastDay), handsNext (*runs) };
                if (r.due() <= today) { c.reason << ", time to play it again"; due.push_back ({ today - r.due(), c }); }
                else resting.push_back (c);
            }
            else if (fresh.size() < 5 && e.offer)
                fresh.push_back ({ e.id, e.title, beginner ? "A good place to start" : "The next new one to learn", beginner ? 1 : 3 });
        }
        std::stable_sort (due.begin(), due.end(), [] (auto& a, auto& b) { return a.overdue > b.overdue; });
        Item warm { warmUp };
        for (auto& d : due) warm.choices.push_back (d.choice);
        append (warm.choices, fresh);
        append (warm.choices, resting);

        // From memory: exercises that already have notes hidden, or were played well enough to start hiding them.
        Item heart { memory };
        std::vector<Due> byHeart;
        for (auto& e : catalogue.exercises)
        {
            auto* runs = runsOf (e.id);
            if (runs == nullptr || ! on (e.topic)) continue;
            const auto& s = *played[e.id];
            const int ago = today - dayOf (juce::Time (runs->back().when));
            int hands = 0;
            for (int h : { 3, 1, 2 }) if (hands == 0 && s.fading[h].level > 1) hands = h;
            if (hands > 0)
                byHeart.push_back ({ ago, { e.id, e.title,
                    "Level " + juce::String (s.fading[hands].level) + " of " + juce::String (Fading::levels) + ": " + Fading::describe (s.fading[hands].level), hands } });
            else if (runs->back().percent() >= 95)
                byHeart.push_back ({ ago, { e.id, e.title, "You play it well, so try it with some notes hidden", runs->back().hands, 2 } });
        }
        // Songs
        std::map<juce::String, juce::String> titles;
        for (auto& s : catalogue.songs) titles[s.id] = s.title;
        std::vector<const SongProgress*> songs;
        const auto isSong = [&] (const SongProgress& s)
        {
            for (auto* prefix : { "scale:", "chord:", "arpeggio:", "ear:", "read:" }) if (s.id.startsWith (prefix)) return false;
            return titles.count (s.id) > 0 || (! s.id.startsWith ("built-in:") && catalogue.canOpen && catalogue.canOpen (s));
        };
        for (auto& [id, s] : played)
        {
            if (isSong (*s)) songs.push_back (s);
        }
        const auto titleOf = [&] (const juce::String& id) { return titles.count (id) > 0 ? titles[id] : id; };
        const auto agoOf = [&] (const SongProgress& s) { return today - dayOf (juce::Time (s.runs.back().when)); };

        // Trouble spots: songs from the last two weeks that are not at 95% yet, those not practiced this way today first.
        struct Work { bool doneToday; juce::int64 when; Choice choice; };
        std::vector<Work> work;
        for (auto* s : songs)
        {
            const auto& last = s->runs.back();
            if (agoOf (*s) > 14 || last.percent() >= 95) continue;
            std::vector<const Performance*> same;
            for (auto& r : s->runs) if (r.hands == last.hands) same.push_back (&r);
            auto bars = SongProgress::weakBars (same);
            if (bars.empty()) continue;
            bool today2 = false;
            for (auto& d : s->drills) today2 = today2 || dayOf (juce::Time (d.when)) == today;
            const bool one = bars.size() == 1;
            if (bars.size() > 4) bars.resize (4);
            juce::StringArray list;
            for (int b : bars) list.add (juce::String (b));
            work.push_back ({ today2, last.when, { s->id, titleOf (s->id), (one ? "Bar " : "Bars ") + list.joinIntoString (", ") + (one ? " keeps" : " keep") + " going wrong", last.hands } });
        }
        std::sort (work.begin(), work.end(), [] (auto& a, auto& b) { return a.doneToday != b.doneToday ? b.doneToday : a.when > b.when; });
        Item spots { trouble };
        if (on (kindName (trouble))) for (auto& w : work) spots.choices.push_back (w.choice);

        // From memory, songs: only those you turned it on for. The first section you have started on and do not know yet.
        for (auto& s : all)
        {
            if (! s.byHeart || ! isSong (s)) continue;
            const SectionLevel* latest = nullptr;
            for (auto& x : s.sections) if (x.fading.level > 1 && (latest == nullptr || x.when > latest->when)) latest = &x;
            if (latest == nullptr) continue;
            const SectionLevel* part = nullptr;
            for (auto& x : s.sections)
                if (x.hands == latest->hands && x.fading.level > 1 && ! x.fading.known() && (part == nullptr || x.start < part->start)) part = &x;
            Choice c { s.id, titleOf (s.id), "You know the parts you practiced, so try the whole song", latest->hands };
            if (part != nullptr)
            {
                c.reason = part->name + ", level " + juce::String (part->fading.level) + " of " + juce::String (Fading::levels) + ": " + Fading::describeSong (part->fading.level);
                c.section = part->start;
            }
            byHeart.push_back ({ latest->when > 0 ? today - dayOf (juce::Time (latest->when)) : 0, c });
        }
        std::stable_sort (byHeart.begin(), byHeart.end(), [] (auto& a, auto& b) { return a.overdue > b.overdue; });
        if (on (kindName (memory))) for (auto& b : byHeart)
            if ((warm.choices.empty() || b.choice.id != warm.now().id) && (spots.choices.empty() || b.choice.id != spots.now().id)) heart.choices.push_back (b.choice);

        // Something new, when there is no song being worked on: the next song at the level you play well.
        Item next { newSong };
        if (spots.choices.empty() && on (kindName (newSong)))
        {
            size_t from = 0, start = 0;
            while (start < catalogue.songs.size() && catalogue.songs[start].level != catalogue.startLevel) ++start;
            if (start == catalogue.songs.size()) start = 0;
            for (size_t i = 0; i < catalogue.songs.size(); ++i)
                if (auto* runs = runsOf (catalogue.songs[i].id))
                    for (auto& r : *runs)
                        if (r.percent() >= 80)
                            for (from = i; from > 0 && catalogue.songs[from - 1].level == catalogue.songs[i].level;) --from;
            from = juce::jmax (from, start);
            for (int pass = 0; pass < 2; ++pass)
                for (size_t i = pass == 0 ? from : 0; i < (pass == 0 ? catalogue.songs.size() : from) && next.choices.size() < 5; ++i)
                {
                    const auto& s = catalogue.songs[i];
                    if (runsOf (s.id) == nullptr) next.choices.push_back ({ s.id, s.title, beginner ? "An easy first song" : s.level + ", not played yet", beginner ? 1 : 3 });
                }
        }

        // Ear training: the kind that has waited longest. A new kind comes in once you are past the first level of the others.
        Item listen { ear };
        {
            std::vector<Due> kinds;
            bool ready = true;
            Choice fresh2;
            for (int k = 0; k < EarTraining::kinds; ++k)
            {
                const auto id = EarTraining::id (k);
                if (! on (id)) continue;
                const SongProgress* saved = nullptr;
                for (auto& s : all) if (s.id == id && ! s.runs.empty()) saved = &s;
                if (saved == nullptr)
                {
                    if (fresh2.id.isEmpty()) fresh2 = { id, EarTraining::kindName (k), kinds.empty() ? "Find what you hear on the piano" : "A new kind to try" };
                    continue;
                }
                const int ago = today - dayOf (juce::Time (saved->runs.back().when)), level = saved->fading[3].level;
                ready = ready && level > 1;
                kinds.push_back ({ ago, { id, EarTraining::kindName (k), "Level " + juce::String (level) + " of " + juce::String (EarTraining::levels) + ", last played " + daysAgo (ago) } });
            }
            if (fresh2.id.isNotEmpty()) kinds.push_back ({ ready ? 3 : 0, fresh2 });
            std::stable_sort (kinds.begin(), kinds.end(), [] (auto& a, auto& b) { return a.overdue > b.overdue; });
            for (auto& k : kinds) listen.choices.push_back (k.choice);
        }

        // A song you enjoy: good scores and much time spent on it. One of the best three, so that it is not always the same.
        Item fun { favourite };
        std::vector<const SongProgress*> liked;
        if (on (kindName (favourite))) for (auto* s : songs)
            if ((spots.choices.empty() || s->id != spots.now().id) && (heart.choices.empty() || s->id != heart.now().id)) liked.push_back (s);
        const auto best = [] (const SongProgress& s) { int b = 0; for (auto& r : s.runs) b = juce::jmax (b, r.percent()); return b; };
        std::sort (liked.begin(), liked.end(), [&] (auto* a, auto* b)
        {
            const bool restA = agoOf (*a) > 0, restB = agoOf (*b) > 0, goodA = best (*a) >= 80, goodB = best (*b) >= 80;
            return restA != restB ? restA : goodA != goodB ? goodA : a->seconds > b->seconds;
        });
        for (auto* s : liked) fun.choices.push_back ({ s->id, titleOf (s->id), "Best score " + juce::String (best (*s)) + "%, last played " + daysAgo (agoOf (*s)), s->runs.back().hands });
        size_t top = 0;
        while (top < liked.size() && top < 3 && agoOf (*liked[top]) > 0 && best (*liked[top]) >= 80) ++top;
        if (top > 1) fun.chosen = (size_t) random.nextInt ((int) top);

        for (auto* i : { &warm, &spots, &next, &heart, &listen, &fun }) if (! i->choices.empty()) plan.items.push_back (std::move (*i));
        if (! plan.items.empty()) plan.share();
        return plan;
    }

    // Shares the time between the parts, always adding up to the length chosen.
    void share()
    {
        double whole = 0;
        for (auto& i : items) whole += weight (i.kind);
        double before = 0;
        int given = 0;
        for (auto& i : items)
        {
            before += weight (i.kind);
            const int upTo = juce::roundToInt (minutes * before / whole);
            i.minutes = upTo - given;
            given = upTo;
        }
    }

    bool canSwap (size_t index) const { return index < items.size() && nextChoice (index) != items[index].chosen; }
    void swap (size_t index)          { if (index < items.size()) items[index].chosen = nextChoice (index); }

    void skip (size_t index)
    {
        if (index >= items.size()) return;
        items.erase (items.begin() + (std::ptrdiff_t) index);
        if (! items.empty()) share();
    }

private:
    static double weight (Kind k) { return k == trouble || k == newSong ? 6 : 3; }

    // the next one that no other part of the plan uses
    size_t nextChoice (size_t index) const
    {
        const auto& item = items[index];
        for (size_t step = 1; step < item.choices.size(); ++step)
        {
            const size_t at = (item.chosen + step) % item.choices.size();
            bool used = false;
            for (size_t i = 0; i < items.size(); ++i) used = used || (i != index && items[i].now().id == item.choices[at].id);
            if (! used) return at;
        }
        return item.chosen;
    }

    static void append (std::vector<Choice>& to, const std::vector<Choice>& from) { to.insert (to.end(), from.begin(), from.end()); }
};
