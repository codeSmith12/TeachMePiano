// The pianos that come with the app: one set of recordings (see Piano/CREDITS.md), voiced in three ways. No UI here.
#pragma once
#include <juce_audio_formats/juce_audio_formats.h>
#include <atomic>
#include <functional>
#include <memory>
#include <thread>
#include <vector>

struct PianoStyle
{
    const char *id, *name, *about;
    float medium, loud;             // how hard you have to play for the medium and loud recordings, 0 to 1
    float open, follow;             // up to about which frequency a hard note sounds, in Hz, plus this many times the note's own
    float attack;                   // how gently a note starts, in ms
    float lowGain, highGain;        // tone, in dB: below 200 Hz and above 3 kHz
    float gain;                     // loudness, in dB
    float release;                  // how slowly a note stops when you let go; 1 is normal
    float reverb;                   // 0 to 1, until you change it

    static const std::vector<PianoStyle>& all()
    {
        static const std::vector<PianoStyle> styles {
            { "built-in:bright", "Bright grand", "Clear and lively. Good for pop, and for hearing every note.",     0.30f, 0.62f, 16000, 3, 0, -1.5f,  4.0f, 3.0f, 1.0f, 0.20f },
            { "built-in:dark",   "Dark grand",   "Warm and round. Good for classical and slow pieces.",             0.50f, 0.88f,  4200, 3, 0,  2.5f, -5.0f, 3.5f, 1.2f, 0.35f },
            { "built-in:felt",   "Soft felt",    "Gentle and intimate, with a soft touch. Good for calm music.", 0.85f, 2.0f,    1700, 2.0f, 7, 0.0f, -6.5f, 3.5f, 1.6f, 0.45f } };
        return styles;
    }

    static bool isBuiltIn (const juce::String& piano) { return piano.startsWith ("built-in:"); }

    static const PianoStyle& find (const juce::String& piano)
    {
        for (auto& s : all()) if (piano == s.id) return s;
        return standard();
    }

    // The one a new player hears: it suits Clair de Lune, the first song (asked for by the owner).
    static const PianoStyle& standard() { return all()[1]; }
};

// The recordings, unpacked. Every third key from A0 to C8 was recorded, each at three loudnesses.
struct PianoSamples
{
    static constexpr int lowest = 21, keys = 30, layers = 3;
    struct Sample
    {
        std::vector<juce::int16> data;      // left and right in turn
        int length = 0;
        double rate = 48000;
    };
    Sample samples[layers][keys];

    static int keyFor (int note)        { return juce::jlimit (0, keys - 1, (note - lowest + 1) / 3); }
    static int noteOf (int key)         { return lowest + 3 * key; }
    static juce::String nameOf (int key, int layer) { return "n" + juce::String (noteOf (key)).paddedLeft ('0', 3) + "_" + juce::String (layer) + "_ogg"; }

    bool unpack (int key, int layer, const void* file, int size)
    {
        juce::OggVorbisAudioFormat ogg;
        std::unique_ptr<juce::AudioFormatReader> reader (ogg.createReaderFor (new juce::MemoryInputStream (file, (size_t) size, false), true));
        if (reader == nullptr || reader->numChannels != 2) return false;
        auto& s = samples[layer][key];
        juce::AudioBuffer<float> all (2, (int) reader->lengthInSamples);
        if (! reader->read (&all, 0, all.getNumSamples(), 0, true, true)) return false;
        s.data.resize ((size_t) all.getNumSamples() * 2);
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < all.getNumSamples(); ++i)
                s.data[(size_t) i * 2 + (size_t) c] = (juce::int16) juce::jlimit (-32767, 32767, juce::roundToInt (all.getSample (c, i) * 32767.0f));
        s.rate = reader->sampleRate;
        s.length = all.getNumSamples();
        return true;
    }
};

// Unpacks the recordings in the background, as it takes a moment.
class PianoLoader : private juce::Thread
{
public:
    using Find = std::function<const char* (const juce::String& name, int& size)>;

    explicit PianoLoader (Find f) : Thread ("Piano loader"), find (std::move (f)) { startThread(); }
    ~PianoLoader() override { stopThread (20000); }

    bool isDone() const { return done; }
    // nothing if a recording could not be read
    std::shared_ptr<const PianoSamples> getResult() const { return done ? result : nullptr; }

private:
    void run() override
    {
        auto samples = std::make_shared<PianoSamples>();
        std::atomic<int> next { 0 };
        std::atomic<bool> good { true };
        auto work = [&]
        {
            for (int i; (i = next++) < PianoSamples::keys * PianoSamples::layers && good && ! threadShouldExit();)
            {
                const int key = i / PianoSamples::layers, layer = i % PianoSamples::layers;
                int size = 0;
                const auto* file = find (PianoSamples::nameOf (key, layer), size);
                if (file == nullptr || ! samples->unpack (key, layer, file, size)) good = false;
            }
        };
        std::vector<std::thread> workers;
        for (int i = juce::jlimit (1, 8, juce::SystemStats::getNumCpus() / 2); --i > 0;) workers.emplace_back (work);
        work();
        for (auto& w : workers) w.join();
        if (good && ! threadShouldExit()) result = samples;
        done = true;
    }

    Find find;
    std::shared_ptr<const PianoSamples> result;
    std::atomic<bool> done { false };
};

// Plays the recordings. Everything except setReverb must be called with the engine's lock held.
class BuiltInPiano
{
public:
    BuiltInPiano()
    {
        for (int i = 0; i < 64; ++i) synth.addVoice (new Voice (*this));
        synth.addSound (new Sound());
    }

    void use (std::shared_ptr<const PianoSamples> s, const PianoStyle& next)
    {
        if (s != samples) synth.allNotesOff (0, false);
        samples = std::move (s);
        style = &next;
        setTone();
    }
    void clear() { synth.allNotesOff (0, false); samples.reset(); }
    bool isReady() const { return samples != nullptr; }

    void setReverb (float amount) { reverbAmount = juce::jlimit (0.0f, 1.0f, amount); }

    void prepare (double sampleRate)
    {
        rate = sampleRate;
        synth.setCurrentPlaybackSampleRate (rate);
        reverb.setSampleRate (rate);
        reverb.reset();
        for (auto& f : tone) for (auto& c : f) c.reset();
        setTone();
    }

    void render (juce::AudioBuffer<float>& out, const juce::MidiBuffer& midi, int count)
    {
        work.setSize (2, count, false, false, true);
        work.clear();
        synth.renderNextBlock (work, midi, 0, count);
        // what is left of notes that had to stop at once, fading over about 5 ms instead of clicking
        const float fade = (float) std::exp (-1 / (0.0015 * rate));
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < count && std::abs (cutOff[c]) > 1.0e-6f; ++i)
            {
                work.addSample (c, i, cutOff[c]);
                cutOff[c] *= fade;
            }
        for (auto& f : tone) for (int c = 0; c < 2; ++c) f[c].processSamples (work.getWritePointer (c), count);

        const float amount = reverbAmount;
        if (amount != lastReverb)
        {
            juce::Reverb::Parameters p;
            p.roomSize = 0.55f + 0.35f * amount;
            p.damping = 0.55f;
            p.width = 1.0f;
            p.dryLevel = 0.5f;                  // unchanged: the class doubles it
            p.wetLevel = 0.9f * std::pow (amount, 1.3f);
            reverb.setParameters (p);
            lastReverb = amount;
        }
        reverb.processStereo (work.getWritePointer (0), work.getWritePointer (1), count);

        if (out.getNumChannels() == 1)
        {
            out.addFrom (0, 0, work, 0, 0, count, 0.5f);
            out.addFrom (0, 0, work, 1, 0, count, 0.5f);
        }
        else for (int c = 0; c < out.getNumChannels(); ++c) out.addFrom (c, 0, work, juce::jmin (c, 1), 0, count);
    }

private:
    struct Sound : juce::SynthesiserSound
    {
        bool appliesToNote (int) override    { return true; }
        bool appliesToChannel (int) override { return true; }
    };

    struct Voice : juce::SynthesiserVoice
    {
        explicit Voice (BuiltInPiano& p) : piano (p) {}
        bool canPlaySound (juce::SynthesiserSound*) override { return true; }

        void startNote (int note, float velocity, juce::SynthesiserSound*, int) override
        {
            sample = nullptr;
            if (piano.samples == nullptr) return clearCurrentNote();
            const auto& style = *piano.style;
            const int key = PianoSamples::keyFor (note), layer = velocity >= style.loud ? 2 : velocity >= style.medium ? 1 : 0;
            const auto& s = piano.samples->samples[layer][key];
            if (s.length < 8) return clearCurrentNote();
            sample = &s;
            at = 0;
            step = s.rate / getSampleRate() * std::pow (2.0, (note - PianoSamples::noteOf (key)) / 12.0);
            level = juce::Decibels::decibelsToGain (style.gain - 30.0f * (1 - velocity));
            fade = 1;
            rise = style.attack > 0 ? 0.0f : 1.0f;
            riseStep = style.attack > 0 ? (float) (1000 / (style.attack * getSampleRate())) : 0.0f;
            // Softer notes are duller. This also hides the steps between the recordings.
            const double hz = juce::MidiMessage::getMidiNoteInHertz (note);
            const double cut = juce::jmin (getSampleRate() * 0.45, style.open * (0.25 + 0.75 * velocity * velocity) + style.follow * hz);
            smooth = (float) (1 - std::exp (-juce::MathConstants<double>::twoPi * cut / getSampleRate()));
            past[0] = past[1] = 0;
            // the shortest strings have no dampers and ring on
            const double seconds = juce::jmap ((double) juce::jlimit (21, 88, note), 21.0, 88.0, 0.13, 0.045) * style.release;
            releaseStep = note > 88 ? 1.0f : (float) std::exp (-1 / (seconds * getSampleRate()));
        }

        void stopNote (float, bool tail) override
        {
            if (tail && sample != nullptr) fade = releaseStep;
            else
            {
                if (sample != nullptr) for (int c = 0; c < 2; ++c) piano.cutOff[c] += last[c];
                sample = nullptr;
                last[0] = last[1] = 0;
                clearCurrentNote();
            }
        }
        void pitchWheelMoved (int) override {}
        void controllerMoved (int, int) override {}

        void renderNextBlock (juce::AudioBuffer<float>& out, int start, int count) override
        {
            if (sample == nullptr) return;
            const auto* data = sample->data.data();
            float* to[] { out.getWritePointer (0, start), out.getWritePointer (1, start) };
            for (int i = 0; i < count; ++i)
            {
                const int n = (int) at;
                if (n + 2 >= sample->length || level < 1.0e-5f)
                {
                    sample = nullptr;
                    return clearCurrentNote();
                }
                const float t = (float) (at - n);
                for (int c = 0; c < 2; ++c)
                {
                    // a smooth curve through the four nearest points
                    const auto* p = data + 2 * n + c;
                    const float a = n > 0 ? p[-2] : 0.0f, b = p[0], d = p[2], e = p[4];
                    const float value = b + 0.5f * t * (d - a + t * (2 * a - 5 * b + 4 * d - e + t * (3 * (b - d) + e - a)));
                    past[c] += smooth * (value / 32768.0f - past[c]);
                    to[c][i] += last[c] = past[c] * level * rise * (2 - rise);
                }
                rise = juce::jmin (1.0f, rise + riseStep);
                at += step;
                level *= fade;
            }
        }

        BuiltInPiano& piano;
        const PianoSamples::Sample* sample = nullptr;
        double at = 0, step = 1;
        float level = 0, fade = 1, releaseStep = 1, smooth = 1, rise = 1, riseStep = 0, past[2] {}, last[2] {};
    };

    void setTone()
    {
        using C = juce::IIRCoefficients;
        for (int c = 0; c < 2; ++c)
        {
            tone[0][c].setCoefficients (C::makeLowShelf (rate, 200, 0.6, juce::Decibels::decibelsToGain (style->lowGain)));
            tone[1][c].setCoefficients (C::makeHighShelf (rate, 3000, 0.6, juce::Decibels::decibelsToGain (style->highGain)));
        }
    }

    std::shared_ptr<const PianoSamples> samples;
    const PianoStyle* style = &PianoStyle::all().front();
    juce::Synthesiser synth;
    juce::IIRFilter tone[2][2];
    juce::Reverb reverb;
    juce::AudioBuffer<float> work;
    float cutOff[2] {};
    std::atomic<float> reverbAmount { 0 };
    float lastReverb = -1;
    double rate = 44100;
};
