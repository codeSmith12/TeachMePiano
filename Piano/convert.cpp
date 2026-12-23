// Makes the recordings in this folder from the Salamander Grand Piano (see CREDITS.md).
// Usage: convert <folder with A0v5.flac and so on> <output folder>
// For each recorded key and loudness: cuts the silence before the hammer, evens out the loudness between keys,
// shortens the end with a fade, and writes a small Ogg file named after the MIDI note and the layer.
#include <juce_audio_formats/juce_audio_formats.h>
#include <cstdio>
using namespace juce;

struct Take { int note, layer; AudioBuffer<float> audio; double rate; float db; };

static double rms (const AudioBuffer<float>& a, int from, int count)
{
    double sum = 0;
    count = jmin (count, a.getNumSamples() - from);
    for (int c = 0; c < a.getNumChannels(); ++c)
        for (int i = from; i < from + count; ++i) sum += square ((double) a.getSample (c, i));
    return std::sqrt (sum / jmax (1, count * a.getNumChannels()));
}

int main (int argc, char** argv)
{
    if (argc < 3) return 1;
    const File in { String (CharPointer_UTF8 (argv[1])) }, out { String (CharPointer_UTF8 (argv[2])) };
    const int velocities[] { 5, 10, 15 };
    const char* names[] { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    std::vector<Take> takes;
    FlacAudioFormat flac;
    for (int layer = 0; layer < 3; ++layer)
        for (int note = 21; note <= 108; note += 3)
        {
            const auto file = in.getChildFile (names[note % 12] + String (note / 12 - 1) + "v" + String (velocities[layer]) + ".flac");
            std::unique_ptr<AudioFormatReader> reader (flac.createReaderFor (file.createInputStream().release(), true));
            if (reader == nullptr) { std::printf ("cannot read %s\n", file.getFullPathName().toRawUTF8()); return 1; }
            Take t { note, layer, AudioBuffer<float> (2, (int) reader->lengthInSamples), reader->sampleRate, 0 };
            reader->read (&t.audio, 0, t.audio.getNumSamples(), 0, true, true);

            // the start: the first sample above 2% of the peak, and 2 ms before it
            const float peak = t.audio.getMagnitude (0, t.audio.getNumSamples());
            int start = 0;
            while (start < t.audio.getNumSamples() && jmax (std::abs (t.audio.getSample (0, start)), std::abs (t.audio.getSample (1, start))) < peak * 0.02f) ++start;
            const int lead = (int) (t.rate * 0.002);
            start = jmax (0, start - lead);

            // the end: when it is 55 dB below the start, but low keys keep at most 14 s and high ones less
            const double most = jmap ((double) note, 21.0, 108.0, 14.0, 3.0);
            const int step = (int) (t.rate * 0.1), limit = jmin (t.audio.getNumSamples() - start, (int) (t.rate * most));
            const double loud = rms (t.audio, start, (int) (t.rate * 0.3));
            int length = step;
            while (length + step < limit && rms (t.audio, start + length, step) > loud * 0.0018) length += step;
            AudioBuffer<float> cut (2, length);
            for (int c = 0; c < 2; ++c) cut.copyFrom (c, 0, t.audio, c, start, length);
            cut.applyGainRamp (0, lead, 0, 1);
            const int fade = length * 2 / 5;            // a long, curved fade is not noticed
            for (int i = 0; i < fade; ++i)
            {
                const float g = square ((float) (fade - i) / (float) fade);
                for (int c = 0; c < 2; ++c) cut.setSample (c, length - fade + i, cut.getSample (c, length - fade + i) * g);
            }
            t.audio = std::move (cut);
            t.db = (float) Decibels::gainToDecibels (rms (t.audio, 0, (int) (t.rate * 0.5)));
            std::printf ("%d layer %d: lead %d ms, %.1f s, %.1f dB\n", note, layer, (int) (1000 * start / t.rate), length / t.rate, t.db);
            takes.push_back (std::move (t));
        }

    // Every layer gets the same loudness, as the app sets that from how hard you play. Keys that stand out from
    // their neighbours are moved to the average around them; the slope from low to high keys stays, and is the
    // same in each layer.
    float mean[3] {}, slope[30] {};
    for (int k = 0; k < 90; ++k) mean[k / 30] += takes[(size_t) k].db / 30;
    for (int k = 0; k < 90; ++k) slope[k % 30] += (takes[(size_t) k].db - mean[k / 30]) / 3;
    int64 total = 0;
    for (int layer = 0; layer < 3; ++layer)
    {
        const Take* t = &takes[(size_t) layer * 30];
        for (int i = 0; i < 30; ++i)
        {
            float around = 0;
            int n = 0;
            for (int k = jmax (0, i - 3); k <= jmin (29, i + 3); ++k, ++n) around += slope[k];
            around /= (float) n;
            auto audio = t[i].audio;
            audio.applyGain (Decibels::decibelsToGain (-24.0f + around - t[i].db));
            const float peak = audio.getMagnitude (0, audio.getNumSamples());
            if (peak > 0.95f) { std::printf ("%d layer %d: peak %.2f lowered\n", t[i].note, layer, peak); audio.applyGain (0.95f / peak); }
            const auto file = out.getChildFile ("n" + String (t[i].note).paddedLeft ('0', 3) + "_" + String (layer) + ".ogg");
            file.deleteFile();
            OggVorbisAudioFormat ogg;
            const int quality = ogg.getQualityOptions().indexOf ("128 kbps");
            std::unique_ptr<OutputStream> stream (file.createOutputStream().release());
            auto writer = ogg.createWriterFor (stream, AudioFormatWriterOptions{}.withSampleRate (t[i].rate).withNumChannels (2)
                                                          .withBitsPerSample (16).withQualityOptionIndex (quality));
            if (writer == nullptr || ! writer->writeFromAudioSampleBuffer (audio, 0, audio.getNumSamples())) return 1;
            writer.reset();
            total += file.getSize();
        }
    }
    std::printf ("%.1f MB\n", (double) total / 1e6);
    return 0;
}
