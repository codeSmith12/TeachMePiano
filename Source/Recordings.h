// What you played, kept on disk so that you can hear and watch it again later: one small file for each recording. No UI here.
// Which ones a song has, and how they went, is in its SongProgress.
#pragma once
#include <juce_core/juce_core.h>
#include "Take.h"

class Recordings
{
public:
    static constexpr int most = 20;             // for each song, besides the ones you saved; the oldest goes first

    explicit Recordings (juce::File f) : folder (std::move (f)) {}

    juce::File fileFor (juce::int64 when) const { return folder.getChildFile (juce::String (when) + ".take"); }

    bool save (juce::int64 when, const Take& t) const
    {
        using List = juce::Array<juce::var>;
        auto* top = new juce::DynamicObject();
        const juce::var data (top);
        top->setProperty ("wait", t.fromWait);
        top->setProperty ("memory", t.fromMemory);
        top->setProperty ("hands", t.hands);
        top->setProperty ("from", t.fromBeat);
        top->setProperty ("end", t.endBeat);
        top->setProperty ("seconds", t.durationSeconds);
        List events, notes, missed, timeline;
        for (auto& e : t.events)   events.add (List { (int) e.kind, e.pitch, e.velocity, e.beat, e.seconds });
        for (auto& n : t.notes)    notes.add (List { n.pitch, n.velocity, n.startBeat, n.endBeat, n.startSec, n.endSec, (int) n.status });
        for (auto& m : t.missed)   missed.add (List { m.start, m.length, m.pitch });
        for (auto& p : t.timeline) timeline.add (List { p.sec, p.beat });
        top->setProperty ("events", events);
        top->setProperty ("notes", notes);
        top->setProperty ("missed", missed);
        top->setProperty ("timeline", timeline);

        juce::MemoryOutputStream out;
        {
            juce::GZIPCompressorOutputStream packed (out, 6);
            juce::JSON::writeToStream (packed, data, juce::JSON::FormatOptions().withSpacing (juce::JSON::Spacing::none).withMaxDecimalPlaces (5));
        }
        folder.createDirectory();
        return fileFor (when).replaceWithData (out.getData(), out.getDataSize());
    }

    // nothing if the file is gone or damaged
    std::shared_ptr<const Take> load (juce::int64 when) const
    {
        juce::FileInputStream in (fileFor (when));
        if (! in.openedOk()) return {};
        juce::GZIPDecompressorInputStream unpacked (in);
        const auto data = juce::JSON::parse (unpacked.readEntireStreamAsString());
        if (! data.isObject()) return {};
        auto t = std::make_shared<Take>();
        t->fromWait = data["wait"];
        t->fromMemory = data["memory"];
        t->hands = juce::jlimit (1, 3, (int) data["hands"]);
        t->fromBeat = data["from"];
        t->endBeat = data["end"];
        t->durationSeconds = data["seconds"];
        const auto each = [&data] (const char* name, int size, auto&& use)
        {
            if (auto* list = data[name].getArray())
                for (auto& v : *list) if (auto* a = v.getArray(); a != nullptr && a->size() == size) use (*a);
        };
        const auto key = [] (const juce::var& v) { return juce::jlimit (0, 127, (int) v); };
        each ("events", 5, [&] (auto& a) { t->events.push_back ({ (TakeEvent::Kind) juce::jlimit (0, 2, (int) a[0]), key (a[1]), juce::jlimit (0.0f, 1.0f, (float) a[2]), (double) a[3], (double) a[4] }); });
        each ("notes", 7, [&] (auto& a) { t->notes.push_back ({ key (a[0]), (float) a[1], (double) a[2], (double) a[3], (double) a[4], (double) a[5], (TakeNote::Status) juce::jlimit (0, 3, (int) a[6]) }); });
        each ("missed", 3, [&] (auto& a) { t->missed.push_back ({ (double) a[0], (double) a[1], key (a[2]) }); });
        each ("timeline", 2, [&] (auto& a) { t->timeline.push_back ({ (double) a[0], (double) a[1] }); });
        t->valid = ! t->events.empty() && ! t->notes.empty() && ! t->timeline.empty();
        return t->valid ? t : nullptr;
    }

    void remove (juce::int64 when) const { fileFor (when).deleteFile(); }

private:
    juce::File folder;
};
