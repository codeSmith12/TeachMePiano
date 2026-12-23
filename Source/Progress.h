// Your scores and practice time for each song, kept in one small file per song. No UI here.
#pragma once
#include "Grading.h"

// One playthrough of a song.
struct Performance
{
    enum Kind { along, wait, timed, memory };

    juce::int64 when = 0;               // milliseconds, as juce::Time
    Kind kind = along;
    int hands = 3;                      // 1 right, 2 left, 3 both
    double speed = 1;                   // the slowest it went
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

struct SongProgress
{
    juce::String id;                    // what the file is named after
    double seconds = 0;                 // time spent playing
    std::vector<Performance> runs;      // whole playthroughs, oldest first

    std::vector<HandFix> handFixes;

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
        if (! song.guessedHands) return 0;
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

    // Runs that this one can fairly be compared with: the same kind and hands, and at least as fast.
    std::vector<const Performance*> comparable (const Performance& p) const
    {
        std::vector<const Performance*> out;
        for (auto& r : runs) if (r.kind == p.kind && r.hands == p.hands && r.speed >= p.speed - 0.001) out.push_back (&r);
        return out;
    }

    // how a new run did against the earlier ones; call before adding it
    juce::String compare (const Performance& p) const
    {
        const auto before = comparable (p);
        if (before.empty())
        {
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
        s.seconds = data["seconds"];
        if (auto* list = data["handFixes"].getArray())
            for (auto& v : *list)
                if (auto* f = v.getArray(); f != nullptr && f->size() == 3)
                    s.handFixes.push_back ({ (double) (*f)[0], (int) (*f)[1], juce::jlimit (0, 1, (int) (*f)[2]) });
        if (auto* list = data["runs"].getArray())
            for (auto& v : *list)
            {
                Performance p;
                p.when = v["when"];
                p.kind = (Performance::Kind) juce::jlimit (0, 3, (int) v["kind"]);
                p.hands = juce::jlimit (1, 3, (int) v["hands"]);
                p.speed = v["speed"];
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
        top->setProperty ("runs", list);
        juce::Array<juce::var> fixes;       // start in beats, pitch, hand
        for (auto& f : s.handFixes) fixes.add (juce::Array<juce::var> { f.start, f.pitch, f.hand });
        top->setProperty ("handFixes", fixes);
        folder.createDirectory();
        return fileFor (s.id).replaceWithText (juce::JSON::toString (data));
    }

private:
    juce::File folder;
};
