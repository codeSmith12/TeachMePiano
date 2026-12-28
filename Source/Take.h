// Captures your last playthrough (keys, velocities, pedal, beats and real seconds) for Hear it back. No UI here.
#pragma once
#include "Grading.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <vector>

struct TakeEvent
{
    enum Kind : uint8_t { noteOn, noteOff, pedal };
    Kind kind = noteOn;
    int pitch = 0;              // MIDI note number, or 0 for pedal
    float velocity = 0.0f;      // 0..1 post-slider velocity (noteOn), or 1/0 (pedal down/up)
    double beat = 0;            // song beat when it happened
    double seconds = 0;         // real seconds since take started
};

struct TakeNote
{
    enum Status : uint8_t { onTime, early, late, wrong };
    int pitch = 0;
    float velocity = 0.7f;
    double startBeat = 0, endBeat = 0;
    double startSec = 0, endSec = 0;
    Status status = onTime;
};

struct Take
{
    bool valid = false;
    bool fromWait = false;
    bool fromMemory = false;                // a memory test: no beat to follow, so nothing is early or late
    int hands = 3;
    double fromBeat = 0, endBeat = 0;
    double durationSeconds = 0;
    std::vector<TakeEvent> events;          // sorted by seconds, starting at 0
    std::vector<TakeNote> notes;            // paired note-on/note-off with grading status
    std::set<size_t> missedIndices;         // indices into the written wantedNotes that were missed
    struct Missed { double start, length; int pitch; };
    std::vector<Missed> missed;             // the same notes, for when the song's hands or skipped notes have changed since

    struct BeatPoint { double sec, beat; };
    std::vector<BeatPoint> timeline;        // monotonic (sec, beat) pairs for Wait for me playback

    double beatAtSeconds (double sec) const
    {
        if (timeline.empty()) return fromBeat;
        if (sec <= timeline.front().sec) return timeline.front().beat;
        if (sec >= timeline.back().sec) return timeline.back().beat;
        auto it = std::lower_bound (timeline.begin(), timeline.end(), sec,
                                    [] (const BeatPoint& p, double s) { return p.sec < s; });
        if (it == timeline.begin()) return it->beat;
        const auto& b = *it;
        const auto& a = *(it - 1);
        const double span = b.sec - a.sec;
        if (span <= 1e-6) return b.beat;
        return a.beat + (b.beat - a.beat) * ((sec - a.sec) / span);
    }

    double secondsAtBeat (double beat) const
    {
        if (timeline.empty()) return 0;
        if (beat <= timeline.front().beat) return timeline.front().sec;
        if (beat >= timeline.back().beat) return timeline.back().sec;
        for (size_t i = 1; i < timeline.size(); ++i)
            if (timeline[i].beat >= beat)
            {
                const auto& a = timeline[i - 1], & b = timeline[i];
                const double span = b.beat - a.beat;
                if (span <= 1e-6) return a.sec;
                return a.sec + (b.sec - a.sec) * ((beat - a.beat) / span);
            }
        return timeline.back().sec;
    }

    static Take build (std::vector<TakeEvent> raw, bool fromWait, int hands, double fromBeat, double endBeat,
                       const std::vector<Note>& want, const std::function<double (double)>& msPerBeat,
                       const std::vector<int>* matched = nullptr)       // for each key, its note in want if already known, or -1
    {
        Take t;
        if (raw.empty()) return t;

        std::stable_sort (raw.begin(), raw.end(), [] (const TakeEvent& a, const TakeEvent& b) { return a.seconds < b.seconds; });

        // Trim any leading noteOff/pedal-up before the first noteOn, and shift t=0 to the first event.
        size_t first = 0;
        while (first < raw.size() && raw[first].kind != TakeEvent::noteOn) ++first;
        if (first >= raw.size()) return t;
        const double t0 = raw[first].seconds;

        t.valid = true;
        t.fromWait = fromWait;
        t.hands = hands;
        t.fromBeat = fromBeat;
        t.endBeat = endBeat;

        double maxSec = 0;
        for (size_t i = first; i < raw.size(); ++i)
        {
            auto e = raw[i];
            e.seconds = std::max (0.0, e.seconds - t0);
            maxSec = std::max (maxSec, e.seconds);
            t.events.push_back (e);
        }
        t.durationSeconds = maxSec;

        // Build monotonic beat timeline for scrubbing and Wait-for-me visual sync.
        double lastBeat = fromBeat;
        t.timeline.push_back ({ 0.0, fromBeat });
        for (auto& e : t.events)
        {
            if (e.kind == TakeEvent::noteOn)
            {
                lastBeat = std::max (lastBeat, e.beat);
                if (e.seconds > t.timeline.back().sec + 1e-4)
                    t.timeline.push_back ({ e.seconds, lastBeat });
                else
                    t.timeline.back().beat = std::max (t.timeline.back().beat, lastBeat);
            }
        }
        if (endBeat > lastBeat)
            t.timeline.push_back ({ t.durationSeconds + 0.25, endBeat });

        // Pair noteOn and noteOff into TakeNotes.
        std::map<int, size_t> active;
        for (auto& e : t.events)
        {
            if (e.kind == TakeEvent::noteOn)
            {
                TakeNote n;
                n.pitch = e.pitch;
                n.velocity = e.velocity;
                n.startBeat = e.beat;
                n.endBeat = e.beat + 0.5;
                n.startSec = e.seconds;
                n.endSec = std::min (t.durationSeconds, e.seconds + 0.35);
                active[e.pitch] = t.notes.size();
                t.notes.push_back (n);
            }
            else if (e.kind == TakeEvent::noteOff)
            {
                auto it = active.find (e.pitch);
                if (it != active.end())
                {
                    auto& n = t.notes[it->second];
                    n.endBeat = std::max (n.startBeat + 0.12, e.beat);
                    n.endSec = std::max (n.startSec + 0.04, e.seconds);
                    active.erase (it);
                }
            }
        }
        for (auto& [pitch, idx] : active)
        {
            auto& n = t.notes[idx];
            n.endSec = std::max (n.startSec + 0.05, t.durationSeconds);
            n.endBeat = std::max (n.startBeat + 0.25, t.beatAtSeconds (n.endSec));
        }

        // Match TakeNotes against written notes using the same 400ms / 120ms rule as gradeTimed.
        std::vector<bool> used (want.size(), false);
        for (size_t k = 0; k < t.notes.size(); ++k)
        {
            auto& tn = t.notes[k];
            if (matched != nullptr)
            {
                const int note = k < matched->size() ? (*matched)[k] : -1;
                tn.status = note >= 0 ? TakeNote::onTime : TakeNote::wrong;
                if (note >= 0) used[(size_t) note] = true;
                continue;
            }
            int best = -1;
            double gap = fromWait ? 0.15 : 400.0 / std::max (1.0, msPerBeat (tn.startBeat));
            for (size_t i = 0; i < want.size(); ++i)
            {
                const double d = std::abs (want[i].start - tn.startBeat);
                if (! used[i] && want[i].pitch == tn.pitch && d <= gap) { best = (int) i; gap = d; }
            }
            if (best < 0)
            {
                // Wait for me: pressing a note again while it still sounds is not wrong, as in the score
                bool again = false;
                for (auto& w : want)
                    again = again || (fromWait && w.pitch == tn.pitch && w.start <= tn.startBeat + 0.02 && w.start + w.length > tn.startBeat + 0.02);
                tn.status = again ? TakeNote::onTime : TakeNote::wrong;
                continue;
            }
            used[(size_t) best] = true;
            if (fromWait)
            {
                tn.status = TakeNote::onTime;
            }
            else
            {
                const double offMs = (tn.startBeat - want[(size_t) best].start) * msPerBeat (tn.startBeat);
                tn.status = std::abs (offMs) <= 120.0 ? TakeNote::onTime
                          : offMs < 0 ? TakeNote::early : TakeNote::late;
            }
        }
        for (size_t i = 0; i < want.size(); ++i)
            if (! used[i])
            {
                t.missedIndices.insert (i);
                t.missed.push_back ({ want[i].start, want[i].length, want[i].pitch });
            }

        return t;
    }

    // A memory test is played at your own pace. Each key that matched a note is put where that note is written, and
    // everything else in between by when it happened, so that the song moves along as you played it.
    static Take fromMemoryTest (std::vector<TakeEvent> raw, int hands, double fromBeat, double endBeat, const std::vector<Note>& want,
                                const std::vector<TimedKey>& got, const std::vector<int>& noteFor, const std::function<double (double)>& msPerBeat)
    {
        std::stable_sort (raw.begin(), raw.end(), [] (const TakeEvent& a, const TakeEvent& b) { return a.seconds < b.seconds; });
        std::vector<int> matched;
        std::vector<BeatPoint> anchors;
        size_t next = 0;
        for (auto& e : raw)
        {
            if (e.kind != TakeEvent::noteOn) continue;
            int note = -1;
            if (next < got.size() && next < noteFor.size() && got[next].pitch == e.pitch) note = noteFor[next++];
            matched.push_back (note);
            if (note < 0) continue;
            const double beat = want[(size_t) note].start;
            if (anchors.empty() || beat > anchors.back().beat) anchors.push_back ({ e.seconds, beat });
        }
        if (anchors.empty()) return {};                         // nothing to compare with
        const auto beatAt = [&] (double sec)
        {
            if (sec <= anchors.front().sec) return anchors.front().beat;
            for (size_t i = 1; i < anchors.size(); ++i)
                if (sec < anchors[i].sec)
                {
                    const auto& a = anchors[i - 1], & b = anchors[i];
                    return a.beat + (b.beat - a.beat) * (sec - a.sec) / (b.sec - a.sec);
                }
            const auto& last = anchors.back();
            return std::min (last.beat + 4, last.beat + (sec - last.sec) * 1000 / std::max (1.0, msPerBeat (last.beat)));
        };
        size_t key = 0;
        for (auto& e : raw)
        {
            const int note = e.kind == TakeEvent::noteOn ? matched[key++] : -1;
            e.beat = note >= 0 ? want[(size_t) note].start : beatAt (e.seconds);
        }
        auto t = build (std::move (raw), false, hands, fromBeat, std::min (endBeat, anchors.back().beat + 1), want, msPerBeat, &matched);
        t.fromMemory = true;
        return t;
    }
};
