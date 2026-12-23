// Audio side: keeps time, plays the backing part, and sounds your keyboard.
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "Song.h"
#include <atomic>

// A plain placeholder piano until real samples are added.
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
    std::atomic<int> mutedHands { 0 };          // bit 0 right, bit 1 left
    juce::MidiKeyboardState keyboard;

    // keys pressed and released, handed to the UI thread
    juce::CriticalSection inputLock;
    std::vector<juce::MidiMessage> input;

    Engine()
    {
        for (int i = 0; i < 32; ++i) synth.addVoice (new SimpleVoice());
        synth.addSound (new SimpleSound());
    }

    void handleIncomingMidiMessage (juce::MidiInput*, const juce::MidiMessage& m) override
    {
        collector.addMessageToQueue (m);
        if (m.isNoteOnOrOff())
        {
            const juce::ScopedLock sl (inputLock);
            input.push_back (m);
        }
    }

    void silence() { flush = true; }

    void seek (double beat)
    {
        const juce::ScopedLock sl (lock);
        position = juce::jmax (0.0, beat);
        flush = true;
    }

    void setPlugin (std::unique_ptr<juce::AudioPluginInstance> next)
    {
        if (next != nullptr && rate > 0) next->prepareToPlay (rate, block);
        const juce::ScopedLock sl (lock);
        plugin.swap (next);
        flush = true;
    }

    juce::AudioPluginInstance* getPlugin() { return plugin.get(); }

    void prepareToPlay (int samples, double sampleRate) override
    {
        const juce::ScopedLock sl (lock);
        rate = sampleRate;
        block = samples;
        synth.setCurrentPlaybackSampleRate (rate);
        collector.reset (rate);
        if (plugin != nullptr) plugin->prepareToPlay (rate, block);
    }

    void releaseResources() override {}

    void getNextAudioBlock (const juce::AudioSourceChannelInfo& info) override
    {
        info.clearActiveBufferRegion();
        juce::MidiBuffer midi;
        collector.removeNextBlockOfMessages (midi, info.numSamples);
        keyboard.processNextMidiBuffer (midi, 0, info.numSamples, true);

        const juce::ScopedTryLock sl (lock);
        if (! sl.isLocked()) return;

        // Stop only what the song started. Keys you are holding keep sounding until you let go.
        auto stopSongNote = [&] (int pitch, int at)
        {
            if (songSounding[pitch] == 0) return;
            songSounding[pitch] = 0;
            if (! keyboard.isNoteOnForChannels (0xffff, pitch)) midi.addEvent (juce::MidiMessage::noteOff (1, pitch), at);
        };

        if (flush.exchange (false))
            for (int p = 0; p < 128; ++p) stopSongNote (p, 0);

        // muting a hand also stops its notes that are already sounding
        for (int p = 0; p < 128; ++p)
            if ((songSounding[p] & mutedHands) != 0) stopSongNote (p, 0);

        if (playing)
        {
            const double from = position, perSample = song.bpm * speed / 60.0 / rate;
            const double to = from + perSample * info.numSamples;
            auto offset = [&] (double beat) { return juce::jlimit (0, info.numSamples - 1, (int) ((beat - from) / perSample)); };
            for (auto& n : song.notes)
            {
                if (mutedHands & (1 << n.hand)) continue;
                const double end = n.start + n.length - 0.02;
                if (end >= from && end < to) stopSongNote (n.pitch, offset (end));
                if (n.start >= from && n.start < to)
                {
                    midi.addEvent (juce::MidiMessage::noteOn (1, n.pitch, 0.7f), offset (n.start));
                    songSounding[n.pitch] = 1 << n.hand;
                }
            }
            position = to;
            if (to > song.length + 1) playing = false;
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
            synth.renderNextBlock (view, midi, 0, info.numSamples);
        }

        // glide to the new volume so moving the slider does not click
        const float gain = volume;
        info.buffer->applyGainRamp (info.startSample, info.numSamples, lastGain, gain);
        lastGain = gain;
    }

private:
    juce::Synthesiser synth;
    juce::MidiMessageCollector collector;
    std::unique_ptr<juce::AudioPluginInstance> plugin;
    juce::AudioBuffer<float> scratch;
    std::atomic<bool> flush { false };
    int songSounding[128] {};                   // notes the song has on: 0 or the hand's bit, as in mutedHands. Audio thread only
    float lastGain = 1;
    double rate = 44100;
    int block = 512;
};
