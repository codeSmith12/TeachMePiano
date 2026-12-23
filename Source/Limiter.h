// Keeps loud moments from clipping. It hears the sound 2 ms before it is played, so it can turn down smoothly in time.
// Quieter sound passes through unchanged. No UI here.
#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <vector>

class Limiter
{
public:
    static constexpr float ceiling = 0.89f;             // 1 dB below the most a sound card can play
    static constexpr double delaySeconds = 0.002;

    void prepare (double rate)
    {
        delay = juce::jmax (1, (int) (rate * delaySeconds));
        for (auto& s : sound) s.assign ((size_t) delay, 0.0f);
        gains.assign ((size_t) delay, 1.0f);
        lows.assign ((size_t) delay + 1, {});
        sum = delay;
        at = 0;
        clock = 0;
        first = count = 0;
        gain = 1;
        recover = (float) (1 - std::exp (-1 / (0.15 * rate)));
    }

    void process (juce::AudioBuffer<float>& buffer, int start, int length)
    {
        if (delay == 0) return;
        const int channels = juce::jmin (2, buffer.getNumChannels());
        float* out[2] {};
        for (int c = 0; c < channels; ++c) out[c] = buffer.getWritePointer (c, start);
        const int size = (int) lows.size();
        for (int i = 0; i < length; ++i)
        {
            float peak = 0;
            for (int c = 0; c < channels; ++c)
            {
                if (! std::isfinite (out[c][i])) out[c][i] = 0;
                peak = juce::jmax (peak, std::abs (out[c][i]));
            }
            const float wanted = peak > ceiling ? ceiling / peak : 1.0f;

            // the lowest gain wanted by any sample still to be played: a queue with the lowest at its front
            while (count > 0 && lows[(size_t) ((first + count - 1) % size)].gain >= wanted) --count;
            lows[(size_t) ((first + count++) % size)] = { clock, wanted };
            if (lows[(size_t) first].when < clock - delay) { first = (first + 1) % size; --count; }
            ++clock;

            // down at once, back up slowly; the average over the delay turns the steps into slopes
            gain = juce::jmin (lows[(size_t) first].gain, gain + (1 - gain) * recover);
            if (gain > 0.99999f) gain = 1;
            sum += (double) gain - gains[(size_t) at];
            gains[(size_t) at] = gain;
            const float now = sum > delay - 1.0e-7 ? 1.0f : (float) (sum / delay);
            for (int c = 0; c < channels; ++c) out[c][i] = std::exchange (sound[c][(size_t) at], out[c][i]) * now;
            at = (at + 1) % delay;
        }
    }

private:
    struct Low { juce::int64 when = 0; float gain = 1; };
    std::vector<float> sound[2], gains;
    std::vector<Low> lows;
    double sum = 0;
    juce::int64 clock = 0;
    int delay = 0, at = 0, first = 0, count = 0;
    float gain = 1, recover = 0;
};
