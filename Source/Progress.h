// Your scores and practice time for each song, kept in one small file per song. No UI here.
#pragma once
#include "Grading.h"
#include "Fading.h"
#include "NoteEdits.h"

// One playthrough of a song.
struct Performance
{
    enum Kind { along, wait, timed, memory };

    juce::int64 when = 0;               // milliseconds, as juce::Time
    Kind kind = along;
    int hands = 3;                      // 1 right, 2 left, 3 both
    double speed = 1;                   // the slowest it went
    int level = 1;                      // how much was hidden, see Fading
    int total = 0, correct = 0, wrong = 0;
    int onTime = 0, early = 0, late = 0, typicalMs = 0;     // not marked in Wait for me and the memory test
    int streak = 0;                     // most notes in a row without a mistake; 0 if not counted
    double seconds = 0;
    std::set<int> bars;                 // to practice
    HandScore hand[2];                  // right, left; empty in runs saved before hands were marked
    bool whole = true;                  // from the start to the end

    bool hasHands() const     { return hands == 3 && hand[0].total > 0 && hand[1].total > 0; }
    bool hasTiming() const    { return kind == along || kind == timed; }
    int missed() const        { return total - correct; }
    double accuracy() const   { return total + wrong > 0 ? (double) correct / (total + wrong) : 0; }
    // 100 only for a perfect run
    int percent() const       { return correct == total && wrong == 0 ? 100 : juce::jmin (99, juce::roundToInt (100 * accuracy())); }
    int timingPercent() const { return correct > 0 ? juce::roundToInt (100.0 * onTime / correct) : 0; }

    juce::String kindName() const  { return kind == along ? "Playing along" : kind == wait ? "Wait for me" : kind == timed ? "Timed test" : "Memory test"; }
    juce::String handsName() const { return hands == 1 ? "right hand" : hands == 2 ? "left hand" : "both hands"; }
    juce::String speedText() const { return juce::String (juce::roundToInt (speed * 100)) + "%"; }

    void take (const TimedResult& r)
    {
        total = r.total;
        correct = r.correct;
        wrong = r.wrong;
        onTime = r.onTime;
        early = r.early;
        late = r.late;
        typicalMs = r.typicalMs;
        streak = r.streak;
        bars = r.barsToPractice;
        for (int h = 0; h < 2; ++h) hand[h] = r.hand[h];
    }
};

inline juce::String durationText (double seconds)
{
    const int minutes = (int) (seconds / 60);
    if (minutes < 1) return juce::String ((int) seconds) + " s";
    return minutes < 60 ? juce::String (minutes) + " min" : juce::String (minutes / 60) + " h " + juce::String (minutes % 60) + " min";
}

// A note whose guessed hand you switched.
struct HandFix { double start; int pitch, hand; };

// A note you left out, as the file is wrong or you cannot reach it.
struct SkippedNote { double start; int pitch; };

// When a trouble spot was last drilled and the highest speed reached on it.
struct DrillRecord
{
    int firstBar = 1, lastBar = 1, hands = 3;
    juce::int64 when = 0;               // milliseconds, as juce::Time
    double speed = 0;
};

// Three stars for each song, for whole playthroughs with both hands. The third is for really playing it: at full speed,
// or from memory, without the song waiting for you.
struct Stars
{
    static constexpr int most = 3;
    static constexpr int percent[most] { 75, 90, 95 };

    static int earned (const Performance& p)
    {
        if (p.hands != 3 || ! p.whole) return 0;
        const bool really = p.kind == Performance::memory || (p.kind != Performance::wait && p.speed >= 0.995);
        const int score = p.percent();
        return score >= percent[2] && really ? 3 : score >= percent[1] ? 2 : score >= percent[0] ? 1 : 0;
    }

    static juce::String next (int have)         // what the next star takes; empty if there are none left
    {
        if (have >= most) return {};
        return "Next star: " + juce::String (percent[have]) + "% with both hands" + (have == 2 ? ", using Play at full speed" : "");
    }
};

// How well you know one section of a song by heart, for each choice of hands.
struct SectionLevel
{
    double start = 0;                   // in beats
    int hands = 3;
    Fading fading;
    juce::int64 when = 0;               // last practiced, in milliseconds as juce::Time; 0 if never
    juce::String name;
};

// How one section went in a memory or timed test, of the whole song or only a part of it.
struct SectionScore
{
    double start = 0, end = 0;          // in beats; a section with other bars is another one
    int hands = 3;
    Performance::Kind kind = Performance::memory;
    juce::int64 when = 0;
    int percent = 0;
    double speed = 1;
    juce::String name;

    bool sameBars (double from, double to) const { return std::abs (start - from) < 0.02 && std::abs (end - to) < 0.02; }
};

// Something you played that is kept to hear again. What was played is in a file of its own, see Recordings.
struct Recording
{
    juce::int64 when = 0;               // also the name of its file
    Performance::Kind kind = Performance::along;
    int hands = 3, percent = 0;
    double seconds = 0;
    juce::String part;                  // "Whole song", or which part
    bool saved = false;                 // by you: kept until you no longer want it
    juce::String dateText() const { const juce::Time t (when); return t.formatted (t.getYear() == juce::Time::getCurrentTime().getYear() ? "%d %b, %H:%M" : "%d %b %Y, %H:%M"); }
};

struct SongProgress
{
    juce::String id;                    // what the file is named after
    juce::String path;                  // where your own song is; a left and right hand file on two lines
    double seconds = 0;                 // time spent playing
    std::vector<Performance> runs;      // whole playthroughs, oldest first

    juce::String notes;                 // what you wrote about it
    std::vector<HandFix> handFixes;
    std::vector<SkippedNote> skipped;
    NoteEdits edits;                    // your changes to its notes
    Fading fading[4];                   // by the hands practiced: 1 right, 2 left, 3 both
    std::vector<DrillRecord> drills;
    std::map<juce::String, int> misses;  // ear training: questions to bring back more often
    std::vector<Section> ownSections;   // all of the song's sections, if you changed them
    bool byHeart = false;               // songs only hide notes once you turn it on
    std::vector<SectionLevel> sections;
    std::vector<SectionScore> sectionScores;    // oldest first
    std::vector<Recording> recordings;          // oldest first

    // the best so far, at least as fast, or -1
    int bestOf (const SectionScore& s) const
    {
        int best = -1;
        for (auto& x : sectionScores) if (x.kind == s.kind && x.hands == s.hands && x.sameBars (s.start, s.end) && x.speed >= s.speed - 0.001) best = juce::jmax (best, x.percent);
        return best;
    }

    Recording* recording (juce::int64 when)
    {
        for (auto& r : recordings) if (r.when == when) return &r;
        return nullptr;
    }

    // Takes out the oldest ones that you have not saved, and says which.
    std::vector<juce::int64> dropRecordings (int most)
    {
        std::vector<juce::int64> gone;
        for (auto extra = std::count_if (recordings.begin(), recordings.end(), [] (auto& r) { return ! r.saved; }) - most; extra > 0; --extra)
        {
            const auto oldest = std::find_if (recordings.begin(), recordings.end(), [] (auto& r) { return ! r.saved; });
            gone.push_back (oldest->when);
            recordings.erase (oldest);
        }
        return gone;
    }

    void add (SectionScore s)
    {
        const auto same = [&s] (const SectionScore& x) { return x.kind == s.kind && x.hands == s.hands && x.sameBars (s.start, s.end); };
        if (std::count_if (sectionScores.begin(), sectionScores.end(), same) >= 50) sectionScores.erase (std::find_if (sectionScores.begin(), sectionScores.end(), same));
        sectionScores.push_back (std::move (s));
    }

    // After the sections have changed: forgets levels of ones that are gone, and that you knew ones whose bars are not the same.
    void sectionsChanged (const Song& before, const Song& after)
    {
        const auto endOf = [] (const Song& song, double start)
        {
            for (int i = 0; i < (int) song.sections.size(); ++i)
                if (std::abs (song.sections[(size_t) i].start - start) < 0.02) return std::pair<int, double> { i, song.sectionEnd (i) };
            return std::pair<int, double> { -1, 0 };
        };
        for (size_t k = sections.size(); k-- > 0;)
        {
            auto& s = sections[k];
            const auto now = endOf (after, s.start);
            if (now.first < 0) { sections.erase (sections.begin() + (std::ptrdiff_t) k); continue; }
            s.name = after.sections[(size_t) now.first].name;
            if (std::abs (now.second - endOf (before, s.start).second) > 0.02) s.fading.clean = 0;
        }
    }

    // Puts your own sections into a song that has just been loaded. Ones past its end are skipped, in case the file has changed.
    void applySections (Song& song) const
    {
        std::vector<Section> own;
        for (auto& s : ownSections) if (s.start >= 0 && s.start < song.length && (own.empty() || s.start > own.back().start + 0.02)) own.push_back (s);
        if (own.empty()) return;
        song.sections = own;
        song.nameAutomatic();
    }

    const SectionLevel* findSection (double start, int hands) const
    {
        for (auto& s : sections) if (s.hands == hands && std::abs (s.start - start) < 0.02) return &s;
        return nullptr;
    }

    SectionLevel& section (double start, int hands)
    {
        if (auto* s = findSection (start, hands)) return const_cast<SectionLevel&> (*s);
        sections.push_back ({ start, hands });
        return sections.back();
    }

    int stars() const
    {
        int most = 0;
        for (auto& r : runs) most = juce::jmax (most, Stars::earned (r));
        return most;
    }

    void recordDrill (int firstBar, int lastBar, int hands, juce::int64 when, double speed)
    {
        for (auto& d : drills)
            if (d.firstBar == firstBar && d.lastBar == lastBar && d.hands == hands)
            {
                d.when = when;
                d.speed = juce::jmax (d.speed, speed);
                return;
            }
        drills.push_back ({ firstBar, lastBar, hands, when, speed });
    }

    // Remembers that a note is now played by the hand it has. Switching it back forgets it again.
    void switched (const Note& n)
    {
        for (auto f = handFixes.begin(); f != handFixes.end(); ++f)
            if (f->pitch == n.pitch && std::abs (f->start - n.start) < 0.01)
            {
                if (f->hand != n.hand) handFixes.erase (f);
                return;
            }
        handFixes.push_back ({ n.start, n.pitch, n.hand });
    }

    // Puts your corrections into a song that has just been loaded. Ones without a matching note are
    // skipped, in case the file has changed. Returns how many were used.
    int applyHandFixes (Song& song) const
    {
        int used = 0;
        for (auto& f : handFixes)
            for (auto& n : song.notes)
                if (n.pitch == f.pitch && std::abs (n.start - f.start) < 0.01)
                {
                    if (n.hand != f.hand) n.printed = 0;        // it was for the other hand
                    n.hand = f.hand;
                    ++used;
                    break;
                }
        if (used > 0) song.updateFingering();
        return used;
    }

    // Remembers that a note is now left out, or no longer.
    void skipChanged (const Note& n)
    {
        if (n.skip) return skipped.push_back ({ n.start, n.pitch });
        for (auto s = skipped.begin(); s != skipped.end(); ++s)
            if (s->pitch == n.pitch && std::abs (s->start - n.start) < 0.01) { skipped.erase (s); return; }
    }

    // Before a note is changed or taken out: what was saved for it would not find it any more. Returns whether it was left out.
    bool forget (const Note& n)
    {
        const auto same = [&n] (auto& x) { return x.pitch == n.pitch && std::abs (x.start - n.start) < 0.01; };
        if (auto f = std::find_if (handFixes.begin(), handFixes.end(), same); f != handFixes.end()) handFixes.erase (f);
        if (auto s = std::find_if (skipped.begin(), skipped.end(), same); n.skip && s != skipped.end()) skipped.erase (s);
        return n.skip;
    }

    // Puts your changes into the notes of a song: file holds them as they were loaded.
    void applyEdits (Song& song, const std::vector<Note>& file) const
    {
        song.notes = edits.apply (file);
        song.ringNotes();
        song.updateFingering();
        applyHandFixes (song);
        applySkips (song);
    }

    void applySkips (Song& song) const
    {
        for (auto& s : skipped)
            for (auto& n : song.notes)
                if (! n.skip && n.pitch == s.pitch && std::abs (n.start - s.start) < 0.01) { n.skip = true; break; }
        if (! skipped.empty()) song.updateFingering();
    }

    // Runs that this one can fairly be compared with: the same kind and hands, at least as fast and with at least as much hidden.
    std::vector<const Performance*> comparable (const Performance& p) const
    {
        std::vector<const Performance*> out;
        for (auto& r : runs) if (r.kind == p.kind && r.hands == p.hands && r.speed >= p.speed - 0.001 && r.level >= p.level) out.push_back (&r);
        return out;
    }

    // how a new run did against the earlier ones; call before adding it
    juce::String compare (const Performance& p) const
    {
        const auto before = comparable (p);
        if (before.empty())
        {
            for (auto& r : runs)
                if (r.kind == p.kind && r.hands == p.hands && r.speed >= p.speed - 0.001) return "Your first time at this level. This is the score to beat.";
            for (auto& r : runs) if (r.kind == p.kind && r.hands == p.hands) return "Your first time at this speed. This is the score to beat.";
            return "Your first full run. This is the score to beat.";
        }
        double best = 0;
        for (auto* r : before) best = juce::jmax (best, r->accuracy());
        int bestPercent = 0;
        for (auto* r : before) bestPercent = juce::jmax (bestPercent, r->percent());
        const int last = before.back()->percent(), change = p.percent() - last;
        if (p.percent() == 100) return bestPercent == 100 ? "Another perfect run!" : "Perfect! Your best before was " + juce::String (bestPercent) + "%.";
        if (p.accuracy() > best + 1e-9) return "New best! Your best before was " + juce::String (bestPercent) + "%.";
        const auto moved = change > 0 ? "Up " + juce::String (change) + "% from last time." : change < 0 ? "Last time was " + juce::String (last) + "%." : juce::String ("The same as last time.");
        return moved + " Your best is " + juce::String (bestPercent) + "%.";
    }

    // the bars that went wrong most often in the latest runs given, worst first
    static std::vector<int> weakBars (const std::vector<const Performance*>& of, size_t most = 8)
    {
        std::map<int, int> count;
        const size_t from = of.size() > 5 ? of.size() - 5 : 0, runsUsed = of.size() - from;
        for (size_t i = from; i < of.size(); ++i) for (int b : of[i]->bars) ++count[b];
        std::vector<std::pair<int, int>> order;                 // how often, bar
        for (auto [bar, times] : count) if (times > 1 || runsUsed == 1) order.push_back ({ -times, bar });
        std::sort (order.begin(), order.end());
        std::vector<int> out;
        for (auto& o : order) if (out.size() < most) out.push_back (o.second);
        return out;
    }
};

// How long you practiced on each day, over all songs and exercises.
class PracticeLog
{
public:
    explicit PracticeLog (juce::File f) : file (std::move (f))
    {
        const auto data = juce::JSON::parse (file.loadFileAsString());
        if (auto* o = data.getDynamicObject())
            for (auto& d : o->getProperties()) days[d.name.toString()] = juce::jmax (0.0, (double) d.value);
    }

    void add (double seconds, juce::Time now = juce::Time::getCurrentTime()) { days[nameOf (now)] += seconds; }

    // today and the days before it, this many in all
    double lastDays (int count, juce::Time now = juce::Time::getCurrentTime()) const
    {
        // counted from noon, so that a change of the clocks cannot skip a day
        const juce::Time noon (now.getYear(), now.getMonth(), now.getDayOfMonth(), 12, 0);
        double sum = 0;
        for (int i = 0; i < count; ++i)
            if (const auto d = days.find (nameOf (noon - juce::RelativeTime::days (i))); d != days.end()) sum += d->second;
        return sum;
    }

    bool save() const
    {
        auto* o = new juce::DynamicObject();
        const juce::var data (o);
        for (auto& [day, seconds] : days) o->setProperty (day, seconds);
        file.getParentDirectory().createDirectory();
        return file.replaceWithText (juce::JSON::toString (data));
    }

private:
    static juce::String nameOf (juce::Time t) { return t.formatted ("%Y-%m-%d"); }

    juce::File file;
    std::map<juce::String, double> days;        // seconds
};

class ProgressStore
{
public:
    explicit ProgressStore (juce::File f) : folder (std::move (f)) {}

    juce::File fileFor (const juce::String& id) const
    {
        return folder.getChildFile (juce::File::createLegalFileName (id.fromLastOccurrenceOf (":", false, false)).substring (0, 80)
                                        + "-" + juce::String::toHexString (id.hashCode64()) + ".json");
    }

    SongProgress load (const juce::String& id) const
    {
        SongProgress s;
        s.id = id;
        const auto file = fileFor (id);
        if (! file.existsAsFile()) return s;
        const auto data = juce::JSON::parse (file.loadFileAsString());
        if (! data.isObject())
        {
            // damaged: keep it aside instead of writing over it
            file.moveFileTo (file.withFileExtension (".damaged").getNonexistentSibling());
            return s;
        }
        return parse (data, id);
    }

    // For a song that got another name. keepOld: another song still has the old one. Returns false if nothing was changed.
    bool rename (const juce::String& from, const juce::String& to, const juce::String& path, bool keepOld) const
    {
        const auto old = fileFor (from);
        if (from == to || ! old.existsAsFile()) return true;
        auto s = load (from);
        s.id = to;
        s.path = path;
        if (keepOld) s.recordings.clear();      // they stay with the other song
        if (! save (s)) return false;
        if (! keepOld) old.deleteFile();
        return true;
    }

    // Loads every saved song progress file in the folder (oldest/damaged files skipped safely).
    std::vector<SongProgress> loadAll() const
    {
        std::vector<SongProgress> out;
        if (! folder.isDirectory()) return out;
        for (auto& file : folder.findChildFiles (juce::File::findFiles, false, "*.json"))
        {
            const auto data = juce::JSON::parse (file.loadFileAsString());
            if (! data.isObject()) continue;
            const juce::String id = data["song"].toString();
            if (id.isEmpty()) continue;
            out.push_back (parse (data, id));
        }
        return out;
    }

    static juce::String displayName (const juce::String& id)
    {
        if (id.startsWith ("built-in:")) return id.fromFirstOccurrenceOf (":", false, false);
        if (id.startsWith ("scale:")) return id.fromFirstOccurrenceOf (":", false, false) + " (scale)";
        if (id.startsWith ("chord:") || id.startsWith ("arpeggio:")) return id.fromFirstOccurrenceOf (":", false, false);
        return id;
    }

private:
    static SongProgress parse (const juce::var& data, const juce::String& id)
    {
        SongProgress s;
        s.id = id;
        s.seconds = data["seconds"];
        s.path = data["path"].toString();
        s.notes = data["notes"].toString();
        if (auto* list = data["handFixes"].getArray())
            for (auto& v : *list)
                if (auto* f = v.getArray(); f != nullptr && f->size() == 3)
                    s.handFixes.push_back ({ (double) (*f)[0], (int) (*f)[1], juce::jlimit (0, 1, (int) (*f)[2]) });
        if (auto* list = data["skipped"].getArray())
            for (auto& v : *list)
                if (auto* f = v.getArray(); f != nullptr && f->size() == 2) s.skipped.push_back ({ (double) (*f)[0], (int) (*f)[1] });
        s.edits = NoteEdits::from (data["noteEdits"]);
        if (auto* list = data["fading"].getArray())
            for (int h = 1; h <= juce::jmin (3, list->size()); ++h)
            {
                auto* f = list->getReference (h - 1).getArray();
                if (f == nullptr || f->size() != 2) continue;
                s.fading[h].level = juce::jlimit (1, Fading::levels, (int) (*f)[0]);
                s.fading[h].clean = juce::jmax (0, (int) (*f)[1]);
            }
        if (auto* list = data["ownSections"].getArray())     // start in beats, name; without a name it is named after its bars
            for (auto& v : *list)
                if (auto* a = v.getArray(); a != nullptr && a->size() == 2)
                    s.ownSections.push_back ({ (double) (*a)[0], (*a)[1].toString(), (*a)[1].toString().isEmpty() });
        if (auto* list = data["misses"].getDynamicObject())
            for (auto& m : list->getProperties()) s.misses[m.name.toString()] = juce::jlimit (1, 6, (int) m.value);
        s.byHeart = data["byHeart"];
        if (auto* list = data["sections"].getArray())
            for (auto& v : *list)
                if (auto* a = v.getArray(); a != nullptr && a->size() == 6)
                {
                    auto& to = s.section ((double) (*a)[0], juce::jlimit (1, 3, (int) (*a)[1]));
                    to.fading.level = juce::jlimit (1, Fading::levels, (int) (*a)[2]);
                    to.fading.clean = juce::jmax (0, (int) (*a)[3]);
                    to.when = (juce::int64) (*a)[4];
                    to.name = (*a)[5].toString();
                }
        if (auto* list = data["sectionScores"].getArray())
            for (auto& v : *list)
                if (auto* a = v.getArray(); a != nullptr && a->size() == 8)
                    s.sectionScores.push_back ({ (double) (*a)[0], (double) (*a)[1], juce::jlimit (1, 3, (int) (*a)[2]), (Performance::Kind) juce::jlimit (0, 3, (int) (*a)[3]),
                                                 (juce::int64) (*a)[4], juce::jlimit (0, 100, (int) (*a)[5]), (double) (*a)[6], (*a)[7].toString() });
        if (auto* list = data["recordings"].getArray())
            for (auto& v : *list)
                if (auto* a = v.getArray(); a != nullptr && a->size() == 6)
                    s.recordings.push_back ({ (juce::int64) (*a)[0], (Performance::Kind) juce::jlimit (0, 3, (int) (*a)[1]), juce::jlimit (1, 3, (int) (*a)[2]),
                                              juce::jlimit (0, 100, (int) (*a)[3]), (double) (*a)[4], (*a)[5].toString() });
        if (auto* list = data["savedRecordings"].getArray())
            for (auto& v : *list) if (auto* r = s.recording ((juce::int64) v)) r->saved = true;
        if (auto* list = data["drills"].getArray())
            for (auto& v : *list)
                if (v.isObject())
                {
                    DrillRecord d;
                    d.firstBar = juce::jmax (1, (int) v.getProperty ("firstBar", 1));
                    d.lastBar = juce::jmax (d.firstBar, (int) v.getProperty ("lastBar", d.firstBar));
                    d.hands = juce::jlimit (1, 3, (int) v.getProperty ("hands", 3));
                    d.when = v.getProperty ("when", 0);
                    d.speed = juce::jmax (0.0, (double) v.getProperty ("speed", 0.0));
                    s.drills.push_back (d);
                }
        if (auto* list = data["runs"].getArray())
            for (auto& v : *list)
            {
                Performance p;
                p.when = v["when"];
                p.kind = (Performance::Kind) juce::jlimit (0, 3, (int) v["kind"]);
                p.hands = juce::jlimit (1, 3, (int) v["hands"]);
                p.speed = v["speed"];
                p.level = juce::jlimit (1, Fading::levels, (int) v.getProperty ("level", 1));
                p.total = v["total"];
                p.correct = v["correct"];
                p.wrong = v["wrong"];
                p.onTime = v["onTime"];
                p.early = v["early"];
                p.late = v["late"];
                p.typicalMs = v["typicalMs"];
                p.streak = v["streak"];
                p.seconds = v["seconds"];
                if (auto* bars = v["bars"].getArray()) for (auto& b : *bars) p.bars.insert ((int) b);
                for (int h = 0; h < 2; ++h)
                    if (auto* a = v[h == 0 ? "right" : "left"].getArray(); a != nullptr && a->size() == 3)
                        p.hand[h] = { (int) (*a)[0], (int) (*a)[1], (int) (*a)[2] };
                s.runs.push_back (p);
            }
        return s;
    }

public:
    bool save (const SongProgress& s) const
    {
        juce::Array<juce::var> list;
        for (auto& p : s.runs)
        {
            auto* o = new juce::DynamicObject();
            list.add (juce::var (o));
            o->setProperty ("when", p.when);
            o->setProperty ("kind", (int) p.kind);
            o->setProperty ("hands", p.hands);
            o->setProperty ("speed", p.speed);
            if (p.level > 1) o->setProperty ("level", p.level);
            o->setProperty ("total", p.total);
            o->setProperty ("correct", p.correct);
            o->setProperty ("wrong", p.wrong);
            o->setProperty ("onTime", p.onTime);
            o->setProperty ("early", p.early);
            o->setProperty ("late", p.late);
            o->setProperty ("typicalMs", p.typicalMs);
            o->setProperty ("streak", p.streak);
            o->setProperty ("seconds", p.seconds);
            juce::Array<juce::var> bars;
            for (int b : p.bars) bars.add (b);
            o->setProperty ("bars", bars);
            for (int h = 0; h < 2; ++h)      // notes in the song, right, wrong keys
                o->setProperty (h == 0 ? "right" : "left", juce::Array<juce::var> { p.hand[h].total, p.hand[h].correct, p.hand[h].wrong });
        }
        auto* top = new juce::DynamicObject();
        const juce::var data (top);
        top->setProperty ("song", s.id);
        top->setProperty ("seconds", s.seconds);
        if (s.path.isNotEmpty()) top->setProperty ("path", s.path);
        if (s.notes.isNotEmpty()) top->setProperty ("notes", s.notes);
        top->setProperty ("runs", list);
        juce::Array<juce::var> fixes;       // start in beats, pitch, hand
        for (auto& f : s.handFixes) fixes.add (juce::Array<juce::var> { f.start, f.pitch, f.hand });
        top->setProperty ("handFixes", fixes);
        if (! s.skipped.empty())
        {
            juce::Array<juce::var> out;     // start in beats, pitch
            for (auto& n : s.skipped) out.add (juce::Array<juce::var> { n.start, n.pitch });
            top->setProperty ("skipped", out);
        }
        if (! s.edits.empty()) top->setProperty ("noteEdits", s.edits.toVar());
        juce::Array<juce::var> levels;      // level and clean runs, for the right hand, the left and both
        for (int h = 1; h <= 3; ++h) levels.add (juce::Array<juce::var> { s.fading[h].level, s.fading[h].clean });
        top->setProperty ("fading", levels);
        if (! s.misses.empty())
        {
            auto* o = new juce::DynamicObject();
            for (auto& [key, count] : s.misses) o->setProperty (key, count);
            top->setProperty ("misses", juce::var (o));
        }
        if (! s.ownSections.empty())
        {
            juce::Array<juce::var> own;
            for (auto& x : s.ownSections) own.add (juce::Array<juce::var> { x.start, x.automatic ? juce::String() : x.name });
            top->setProperty ("ownSections", own);
        }
        if (s.byHeart) top->setProperty ("byHeart", true);
        if (! s.sections.empty())
        {
            juce::Array<juce::var> sectionList;     // start in beats, hands, level, clean runs, when, name
            for (auto& x : s.sections) sectionList.add (juce::Array<juce::var> { x.start, x.hands, x.fading.level, x.fading.clean, x.when, x.name });
            top->setProperty ("sections", sectionList);
        }
        if (! s.sectionScores.empty())
        {
            juce::Array<juce::var> out;     // start and end in beats, hands, kind, when, percent, speed, name
            for (auto& x : s.sectionScores) out.add (juce::Array<juce::var> { x.start, x.end, x.hands, (int) x.kind, x.when, x.percent, x.speed, x.name });
            top->setProperty ("sectionScores", out);
        }
        if (! s.recordings.empty())
        {
            juce::Array<juce::var> kept;
            for (auto& r : s.recordings) if (r.saved) kept.add (r.when);
            if (! kept.isEmpty()) top->setProperty ("savedRecordings", kept);
            juce::Array<juce::var> out;     // when, kind, hands, percent, seconds, part
            for (auto& r : s.recordings) out.add (juce::Array<juce::var> { r.when, (int) r.kind, r.hands, r.percent, r.seconds, r.part });
            top->setProperty ("recordings", out);
        }
        if (! s.drills.empty())
        {
            juce::Array<juce::var> drillList;
            for (auto& d : s.drills)
            {
                auto* o = new juce::DynamicObject();
                drillList.add (juce::var (o));
                o->setProperty ("firstBar", d.firstBar);
                o->setProperty ("lastBar", d.lastBar);
                o->setProperty ("hands", d.hands);
                o->setProperty ("when", d.when);
                o->setProperty ("speed", d.speed);
            }
            top->setProperty ("drills", drillList);
        }
        folder.createDirectory();
        return fileFor (s.id).replaceWithText (juce::JSON::toString (data));
    }

private:
    juce::File folder;
};
