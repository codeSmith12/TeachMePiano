// Audio side: keeps time, plays the backing part, and sounds your keyboard.
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "Song.h"
#include "Take.h"
#include "Pianos.h"
#include "Limiter.h"
#include "Buttons.h"
#include <atomic>

// A plain tone, heard only if the built-in pianos have not loaded.
struct SimpleSound : juce::SynthesiserSound
{
    bool appliesToNote (int) override    { return true; }
    bool appliesToChannel (int) override { return true; }
};

struct SimpleVoice : juce::SynthesiserVoice
{
    double phase = 0, step = 0, level = 0, fade = 1;
    bool canPlaySound (juce::SynthesiserSound*) override { return true; }
    void startNote (int note, float velocity, juce::SynthesiserSound*, int) override
    {
        phase = 0;
        level = velocity * 0.18;
        fade = 0.99997;
        step = juce::MidiMessage::getMidiNoteInHertz (note) / getSampleRate() * juce::MathConstants<double>::twoPi;
    }
    void stopNote (float, bool tail) override
    {
        if (tail) fade = 0.999;
        else { level = 0; clearCurrentNote(); }
    }
    void pitchWheelMoved (int) override {}
    void controllerMoved (int, int) override {}
    void renderNextBlock (juce::AudioBuffer<float>& out, int start, int count) override
    {
        for (int i = start; i < start + count && level > 0; ++i)
        {
            const auto v = (float) (level * (std::sin (phase) + 0.35 * std::sin (2 * phase) + 0.12 * std::sin (3 * phase)));
            for (int c = 0; c < out.getNumChannels(); ++c) out.addSample (c, i, v);
            phase += step;
            level *= fade;
            if (level < 0.0005) { level = 0; clearCurrentNote(); }
        }
    }
};

class Engine : public juce::AudioSource, public juce::MidiInputCallback
{
public:
    juce::CriticalSection lock;                 // guards song and plugin
    Song song;
    std::atomic<double> position { 0 };         // in beats
    std::atomic<bool> playing { false };
    std::atomic<double> speed { 1.0 };
    std::atomic<float> volume { 1.0f };         // 1 is unchanged; applies to the song and your keyboard
    std::atomic<int> softest { 1 }, hardest { 127 };        // the velocities your softest and hardest key presses become
    std::atomic<int> lastPlayed { 0 }, lastSent { 0 };      // your latest key press, before and after that
    std::atomic<bool> pedalDown { false }, pedalUsed { false };     // your own pedal: now, and ever
    std::atomic<int> mutedHands { 0 };          // bit 0 right, bit 1 left
    std::atomic<bool> click { false };          // a metronome while the song plays
    std::atomic<bool> clickAlone { false };     // the same while it stands still, for Wait for me
    juce::MidiKeyboardState keyboard;

    // keys pressed and released, handed to the UI thread
    juce::CriticalSection inputLock;
    struct Key { int pitch; bool down; double beat; float velocity; };      // beat: where the song was, as you heard it
    std::vector<Key> input;
    std::vector<MidiButton> pressed;            // buttons of a MIDI controller, in the same way
    std::array<std::atomic<bool>, 16 * 128> taken[2] {};     // control and program messages of taught buttons: not for the piano
    std::array<std::atomic<int>, 16 * 128> lastControl {};          // the last value of each controller
    std::atomic<bool> teaching { false };                           // the window for teaching buttons is open: a button with the number of the volume must not silence the piano
    std::atomic<double> latency { 0 };          // seconds between making sound and hearing it

    Engine()
    {
        for (int i = 0; i < 32; ++i) synth.addVoice (new SimpleVoice());
        synth.addSound (new SimpleSound());
    }

    void handleIncomingMidiMessage (juce::MidiInput*, const juce::MidiMessage& m) override
    {
        if (const auto b = MidiButton::from (m))
        {
            {
                const juce::ScopedLock sl (inputLock);
                pressed.push_back (*b);
            }
            if (b->kind > MidiButton::program) return;
            const auto at = (size_t) ((b->channel - 1) * 128 + b->number);
            // a slider with the same number as a button still reaches the piano, up to its very ends
            const auto isEnd = [] (int v) { return v == 0 || v == 127; };
            const int before = b->kind == MidiButton::control ? lastControl[at].exchange (b->value) : 0;
            if ((teaching || taken[b->kind][at]) && isEnd (b->value) && isEnd (before)) return;
        }
        if (m.isNoteOn())
        {
            const int sent = adjustVelocity (m.getVelocity());
            lastPlayed = m.getVelocity();
            lastSent = sent;
            auto changed = m;
            changed.setVelocity ((float) sent / 127.0f);
            collector.addMessageToQueue (changed);
            pushTakeEvent ({ TakeEvent::noteOn, m.getNoteNumber(), (float) sent / 127.0f,
                             clockBeat + (m.getTimeStamp() - clockTime - latency) * clockRate, m.getTimeStamp() });
        }
        else
        {
            collector.addMessageToQueue (m);
            if (m.isNoteOff())
                pushTakeEvent ({ TakeEvent::noteOff, m.getNoteNumber(), 0.0f,
                                 clockBeat + (m.getTimeStamp() - clockTime - latency) * clockRate, m.getTimeStamp() });
            else if (m.isSustainPedalOn() || m.isSustainPedalOff())
                pushTakeEvent ({ TakeEvent::pedal, 0, m.isSustainPedalOn() ? 1.0f : 0.0f,
                                 clockBeat + (m.getTimeStamp() - clockTime - latency) * clockRate, m.getTimeStamp() });
        }
        if (m.isSustainPedalOn() || m.isSustainPedalOff())
        {
            pedalDown = m.isSustainPedalOn();
            pedalUsed = true;
        }
        if (m.isNoteOnOrOff())
        {
            const juce::ScopedLock sl (inputLock);
            input.push_back ({ m.getNoteNumber(), m.isNoteOn(), clockBeat + (m.getTimeStamp() - clockTime - latency) * clockRate, (float) adjustVelocity (m.getVelocity()) / 127.0f });
        }
    }

    // spreads 1 to 127 evenly over softest to hardest
    int adjustVelocity (int played) const
    {
        const int low = softest, high = hardest;
        return juce::jlimit (1, 127, juce::roundToInt (low + (played - 1) * (high - low) / 126.0));
    }

    // Drains captured MIDI events (note on/off, post-slider velocity, pedal) from the lock-free ring buffer.
    void drainTakeEvents (std::vector<TakeEvent>& out)
    {
        int r = takeRead.load (std::memory_order_relaxed);
        const int w = takeWrite.load (std::memory_order_acquire);
        while (r != w)
        {
            out.push_back (takeRing[(size_t) r]);
            r = (r + 1) % takeCap;
        }
        takeRead.store (r, std::memory_order_release);
    }

    // Plays back a captured Take through the current sound source without affecting progress or held keys.
    void startReplay (std::shared_ptr<const Take> take, bool withSong, double startSeconds = 0.0)
    {
        const juce::ScopedLock sl (lock);
        playing = false;
        countIn = 0;
        replayTake = std::move (take);
        replayWithSong = withSong;
        replaySec = juce::jmax (0.0, startSeconds);
        replayIndex = 0;
        if (replayTake != nullptr)
        {
            while (replayIndex < replayTake->events.size() && replayTake->events[replayIndex].seconds < replaySec)
                ++replayIndex;
            position = replayTake->beatAtSeconds (replaySec);
        }
        replayActive = replayTake != nullptr && replayTake->valid;
        flush = true;
    }

    void setReplayWithSong (bool withSong)
    {
        const juce::ScopedLock sl (lock);
        replayWithSong = withSong;
        flush = true;
    }

    void seekReplay (double startSeconds)
    {
        const juce::ScopedLock sl (lock);
        if (replayTake == nullptr) return;
        replaySec = juce::jlimit (0.0, replayTake->durationSeconds, startSeconds);
        replayIndex = 0;
        while (replayIndex < replayTake->events.size() && replayTake->events[replayIndex].seconds < replaySec)
            ++replayIndex;
        position = replayTake->beatAtSeconds (replaySec);
        flush = true;
    }

    void stopReplay()
    {
        const juce::ScopedLock sl (lock);
        replayActive = false;
        flush = true;
    }

    bool isReplaying() const       { return replayActive.load(); }
    double getReplaySeconds() const { return replaySec.load(); }

    void silence() { flush = true; }

    void seek (double beat)
    {
        const juce::ScopedLock sl (lock);
        position = juce::jmax (0.0, beat);
        loopPaused = false;
        flush = true;
    }

    // Repeats this range of beats while playing. An end of 0 turns looping off.
    void setLoop (double start, double end)
    {
        const juce::ScopedLock sl (lock);
        loopStart = start;
        loopEnd = end;
    }

    // Clicks for this many beats and then plays, exactly in time.
    void startAfter (double beats)
    {
        const juce::ScopedLock sl (lock);
        countIn = juce::jmax (0.0, beats);
        if (countIn == 0) playing = true;
    }
    void cancelCountIn()
    {
        const juce::ScopedLock sl (lock);
        countIn = 0;
    }
    double getCountIn() const    { return countIn; }        // beats left

    // The end of a loop stops the song at the start of the loop, for you to begin the next time around.
    std::atomic<bool> openEnd { false };        // goes on after the end of the song, for recording
    std::atomic<bool> pauseAtLoop { false }, loopPaused { false };      // loopPaused: it has just done so

    bool isLooping() const       { return loopEnd > loopStart; }
    double getLoopStart() const  { return loopStart; }
    double getLoopEnd() const    { return loopEnd; }

    // Timed test: counts in with the metronome, then plays only what starts between two beats.
    void startTimed (double from, double to, double countIn)
    {
        const juce::ScopedLock sl (lock);
        loopStart = loopEnd = 0;
        this->countIn = 0;
        playFrom = from - 0.02;
        playTo = to - 0.02;
        metronome = true;
        position = from - countIn;
        flush = true;
        playing = true;
    }

    void stopTimed()
    {
        const juce::ScopedLock sl (lock);
        playing = false;
        metronome = false;
        playFrom = -1e9;
        playTo = 1e9;
        flush = true;
    }

    // How the song moved in the latest block, for drawing it smoothly: position only changes once for each block.
    struct Moved { double time = -1, from = 0, rate = 0, seconds = 0; };       // rate: beats a second
    Moved lastMoved() const
    {
        const juce::ScopedLock sl (inputLock);
        return moved;
    }

    // where the song is right now, as you hear it
    double heardBeat() const { return position - latency * song.bpmAt (position) * speed / 60.0; }

    void setPlugin (std::unique_ptr<juce::AudioPluginInstance> next)
    {
        if (next != nullptr && rate > 0) next->prepareToPlay (rate, block);
        const juce::ScopedLock sl (lock);
        plugin.swap (next);
        if (plugin != nullptr) piano.clear();           // frees the recordings
        flush = true;
    }

    juce::AudioPluginInstance* getPlugin() { return plugin.get(); }

    // Plays one of the built-in pianos instead of a plugin.
    void setPiano (std::shared_ptr<const PianoSamples> samples, const PianoStyle& style)
    {
        std::unique_ptr<juce::AudioPluginInstance> old;         // deleted after the lock is let go
        const juce::ScopedLock sl (lock);
        plugin.swap (old);
        piano.use (std::move (samples), style);
        flush = true;
    }
    void setReverb (float amount) { piano.setReverb (amount); }
    bool hasPiano() const { return piano.isReady(); }

    void prepareToPlay (int samples, double sampleRate) override
    {
        const juce::ScopedLock sl (lock);
        rate = sampleRate;
        block = samples;
        synth.setCurrentPlaybackSampleRate (rate);
        piano.prepare (rate);
        limiter.prepare (rate);
        collector.reset (rate);
        if (plugin != nullptr) plugin->prepareToPlay (rate, block);
    }

    void releaseResources() override {}

    void getNextAudioBlock (const juce::AudioSourceChannelInfo& info) override
    {
        info.clearActiveBufferRegion();
        {
            // lets a key press be placed between blocks
            const juce::ScopedLock sl (inputLock);
            clockTime = juce::Time::getMillisecondCounterHiRes() * 0.001;
            clockBeat = position;
            clockRate = playing ? song.bpmAt (position) * speed / 60.0 : 0.0;
        }
        numClicks = 0;
        juce::MidiBuffer midi;
        collector.removeNextBlockOfMessages (midi, info.numSamples);
        keyboard.processNextMidiBuffer (midi, 0, info.numSamples, true);

        const juce::ScopedTryLock sl (lock);
        if (! sl.isLocked()) return;

        // letting go of a key leaves the same note sounding if it is being played for you, until that one ends
        if (replayActive)
        {
            juce::MidiBuffer kept;
            for (const auto m : midi)
                if (! (m.getMessage().isNoteOff() && replaySounding[m.getMessage().getNoteNumber()])) kept.addEvent (m.getMessage(), m.samplePosition);
            midi.swapWith (kept);
        }

        // Stop only what the song started. Keys you are holding keep sounding until you let go.
        auto stopSongNote = [&] (int pitch, int at)
        {
            if (songSounding[pitch] == 0) return;
            songSounding[pitch] = 0;
            if (! keyboard.isNoteOnForChannels (0xffff, pitch)) midi.addEvent (juce::MidiMessage::noteOff (1, pitch), at);
        };

        if (flush.exchange (false))
        {
            for (int p = 0; p < 128; ++p)
            {
                stopSongNote (p, 0);
                if (replaySounding[p])
                {
                    replaySounding[p] = false;
                    if (! keyboard.isNoteOnForChannels (0xffff, p)) midi.addEvent (juce::MidiMessage::noteOff (1, p), 0);
                }
            }
            if (replayPedalDown)
            {
                replayPedalDown = false;
                midi.addEvent (juce::MidiMessage::controllerEvent (1, 64, 0), 0);
            }
        }

        // muting a hand also stops its notes that are already sounding
        for (int p = 0; p < 128; ++p)
            if ((songSounding[p] & mutedHands) != 0) stopSongNote (p, 0);

        const double beatsPerSample = song.bpmAt (position) * speed / 60.0 / rate;
        double startAt = 0;                              // when the song starts partway through this block
        if (countIn > 0 && ! playing)
        {
            const double left = countIn - beatsPerSample * info.numSamples;
            addClicks (position - countIn, position - juce::jmax (0.0, left), beatsPerSample, 0, info.numSamples);
            if (left <= 0)
            {
                startAt = countIn / beatsPerSample;
                playing = true;
            }
            countIn = juce::jmax (0.0, left);
        }
        else if (clickAlone && ! playing)
        {
            // always the plain click, as there is no bar to be in
            const double step = song.pulse(), to = alone + beatsPerSample * info.numSamples;
            if (alone == 0 || to >= step) clicks[numClicks++] = { juce::jlimit (0, info.numSamples - 1, (int) (alone == 0 ? 0 : (step - alone) / beatsPerSample)), false };
            alone = std::fmod (to, step);
        }
        if (! clickAlone) alone = 0;

        if (replayActive && replayTake != nullptr)
        {
            const double fromSec = replaySec.load();
            const double toSec = fromSec + (double) info.numSamples / rate;
            const double fromBeat = replayTake->beatAtSeconds (fromSec);
            const double toBeat = replayTake->beatAtSeconds (toSec);

            while (replayIndex < replayTake->events.size() && replayTake->events[replayIndex].seconds < toSec)
            {
                const auto& ev = replayTake->events[replayIndex++];
                const int at = juce::jlimit (0, info.numSamples - 1, (int) ((ev.seconds - fromSec) * rate));
                if (ev.kind == TakeEvent::noteOn)
                {
                    midi.addEvent (juce::MidiMessage::noteOn (1, ev.pitch, juce::jlimit (0.05f, 1.0f, ev.velocity)), at);
                    replaySounding[ev.pitch] = true;
                }
                else if (ev.kind == TakeEvent::noteOff)
                {
                    if (! keyboard.isNoteOnForChannels (0xffff, ev.pitch)) midi.addEvent (juce::MidiMessage::noteOff (1, ev.pitch), at);     // not a key you are holding
                    replaySounding[ev.pitch] = false;
                }
                else if (ev.kind == TakeEvent::pedal)
                {
                    replayPedalDown = ev.velocity >= 0.5f;
                    midi.addEvent (juce::MidiMessage::controllerEvent (1, 64, replayPedalDown ? 127 : 0), at);
                }
            }

            if (replayWithSong && toBeat > fromBeat)
            {
                const double perSample = (toBeat - fromBeat) / info.numSamples;
                const int savedMuted = mutedHands.load();
                const int backingMute = replayTake->hands == 3 ? 0 : replayTake->hands;
                mutedHands = backingMute;
                playNotes (midi, fromBeat, toBeat, perSample, 0.0, info.numSamples, stopSongNote);
                mutedHands = savedMuted;
            }

            replaySec = toSec;
            position = toBeat;
            if (toSec >= replayTake->durationSeconds + 0.35)
            {
                replayActive = false;
                flush = true;
            }
        }
        else if (playing)
        {
            const double perSample = beatsPerSample;
            double pos = position, at = startAt;         // at: how far into this block, in samples
            bool wraps = true;
            while (wraps && at < info.numSamples)
            {
                double to = pos + perSample * (info.numSamples - at);
                wraps = isLooping() && pos < loopEnd && to >= loopEnd;
                if (wraps) to = loopEnd;
                playNotes (midi, pos, to, perSample, at, info.numSamples, stopSongNote);
                at += (to - pos) / perSample;
                pos = to;
                if (! wraps) break;
                for (int p = 0; p < 128; ++p) stopSongNote (p, juce::jlimit (0, info.numSamples - 1, (int) at));
                pos = loopStart;
                if (pauseAtLoop)
                {
                    playing = false;
                    loopPaused = true;
                    break;
                }
            }
            position = pos;
            if (pos > song.length + 1 && ! openEnd && ! (isLooping() && pos < loopEnd)) playing = false;
        }

        if (plugin != nullptr)
        {
            const int channels = juce::jmax (2, plugin->getTotalNumInputChannels(), plugin->getTotalNumOutputChannels());
            scratch.setSize (channels, info.numSamples, false, false, true);
            scratch.clear();
            plugin->processBlock (scratch, midi);
            for (int c = 0; c < info.buffer->getNumChannels(); ++c)
                info.buffer->copyFrom (c, info.startSample, scratch, juce::jmin (c, 1), 0, info.numSamples);
        }
        else
        {
            juce::AudioBuffer<float> view (info.buffer->getArrayOfWritePointers(), info.buffer->getNumChannels(),
                                           info.startSample, info.numSamples);
            if (piano.isReady()) piano.render (view, midi, info.numSamples);
            else synth.renderNextBlock (view, midi, 0, info.numSamples);
        }

        // glide to the new volume so moving the slider does not click
        const float gain = volume;
        info.buffer->applyGainRamp (info.startSample, info.numSamples, lastGain, gain);
        lastGain = gain;
        playClicks (info, juce::jmin (1.0f, gain));
        limiter.process (*info.buffer, info.startSample, info.numSamples);
        noteMove ((double) info.numSamples / rate);
    }

private:
    void noteMove (double seconds)
    {
        const juce::ScopedLock sl (inputLock);
        const double went = (position - clockBeat) / juce::jmax (0.0001, seconds);
        // back to the start of a loop, or moved to somewhere else: as fast as before
        const double beats = went >= 0 && went < 60 ? went : moved.rate;
        moved = { clockTime, position - beats * seconds, beats, seconds };
    }

    // the song's notes that start or end between two beats
    template <typename Stop>
    void playNotes (juce::MidiBuffer& midi, double from, double to, double perSample, double at, int numSamples, Stop& stopSongNote)
    {
        auto offset = [&] (double beat) { return juce::jlimit (0, numSamples - 1, (int) (at + (beat - from) / perSample)); };
        if (metronome || click) addClicks (from, juce::jmin (to, playTo, metronome ? 1e9 : song.length), perSample, at, numSamples);
        for (auto& n : song.notes)
        {
            if (n.skip || (mutedHands & (1 << n.hand)) != 0) continue;
            const double end = n.start + juce::jmax (n.length, n.ring) - 0.02;
            if (end >= from && end < to) stopSongNote (n.pitch, offset (end));
            if (n.start >= from && n.start < to && n.start >= playFrom && n.start < playTo)
            {
                midi.addEvent (juce::MidiMessage::noteOn (1, n.pitch, juce::jlimit (0.05f, 1.0f, n.velocity)), offset (n.start));
                songSounding[n.pitch] = 1 << n.hand;
            }
        }
    }

    // the beats between two places in the song. at: where the first place is in this block, in samples
    void addClicks (double from, double to, double perSample, double at, int numSamples)
    {
        for (double step = song.pulse(), b = std::ceil (from / step) * step; b < to && numClicks < 16; b += step)
            clicks[numClicks++] = { juce::jlimit (0, numSamples - 1, (int) (at + (b - from) / perSample)), std::fmod (b, song.beatsPerBar) == 0 };
    }

    // metronome: a short beep on each beat, higher on the first beat of a bar
    void playClicks (const juce::AudioSourceChannelInfo& info, float volumeNow)
    {
        for (int i = 0, next = 0; i < info.numSamples; ++i)
        {
            if (next < numClicks && clicks[next].at <= i)
            {
                clickPhase = 0;
                clickLevel = 0.35;
                clickStep = (clicks[next++].accent ? 1600.0 : 1000.0) / rate * juce::MathConstants<double>::twoPi;
            }
            if (clickLevel < 0.0005) continue;
            const auto v = (float) (clickLevel * std::sin (clickPhase)) * volumeNow;
            for (int c = 0; c < info.buffer->getNumChannels(); ++c) info.buffer->addSample (c, info.startSample + i, v);
            clickPhase += clickStep;
            clickLevel *= std::exp (-1.0 / (0.012 * rate));
        }
    }

    void pushTakeEvent (const TakeEvent& ev)
    {
        const int w = takeWrite.load (std::memory_order_relaxed);
        const int next = (w + 1) % takeCap;
        if (next == takeRead.load (std::memory_order_acquire)) return;      // full: drop rather than block MIDI thread
        takeRing[(size_t) w] = ev;
        takeWrite.store (next, std::memory_order_release);
    }

    static constexpr int takeCap = 4096;
    TakeEvent takeRing[takeCap];
    std::atomic<int> takeWrite { 0 }, takeRead { 0 };

    std::shared_ptr<const Take> replayTake;
    std::atomic<bool> replayActive { false };
    std::atomic<double> replaySec { 0.0 };
    bool replayWithSong = false;
    size_t replayIndex = 0;
    bool replaySounding[128] {};
    bool replayPedalDown = false;

    struct Click { int at; bool accent; };
    Click clicks[16];
    int numClicks = 0;
    double clickPhase = 0, clickStep = 0, clickLevel = 0;
    bool metronome = false;                     // these three are guarded by lock
    double playFrom = -1e9, playTo = 1e9;
    std::atomic<double> countIn { 0 };          // beats until the song starts, or 0; changed with lock held
    double alone = 0;                           // beats since the last click of clickAlone. Audio thread only
    double clockTime = 0, clockBeat = 0, clockRate = 0;     // the block now being made; guarded by inputLock
    Moved moved;                                            // guarded by inputLock

    juce::Synthesiser synth;
    BuiltInPiano piano;
    Limiter limiter;
    juce::MidiMessageCollector collector;
    std::unique_ptr<juce::AudioPluginInstance> plugin;
    juce::AudioBuffer<float> scratch;
    std::atomic<bool> flush { false };
    double loopStart = 0, loopEnd = 0;          // changed on the UI thread, guarded by lock
    int songSounding[128] {};                   // notes the song has on: 0 or the hand's bit, as in mutedHands. Audio thread only
    float lastGain = 1;
    double rate = 44100;
    int block = 512;
};
