// Glow and sparks for the falling notes.
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <algorithm>
#include <vector>

// soft light around a note, made of a few faint larger shapes
inline void drawGlow (juce::Graphics& g, juce::Rectangle<float> r, float corner, juce::Colour colour)
{
    constexpr int layers = 6;
    for (int i = layers; i >= 1; --i)
    {
        const float grow = (float) i * 2.3f;
        g.setColour (colour.withAlpha (0.11f * (1.0f - (float) i / (layers + 1))));
        g.fillRoundedRectangle (r.expanded (grow), corner + grow);
    }
}

// the burst of light where a note meets the keys
inline void drawFlare (juce::Graphics& g, juce::Point<float> centre, float radius, juce::Colour colour, float strength)
{
    juce::ColourGradient light (juce::Colours::white.interpolatedWith (colour, 0.2f).withAlpha (0.9f * strength), centre,
                                colour.withAlpha (0.0f), centre.translated (radius, 0), true);
    light.addColour (0.18, colour.brighter (0.3f).withAlpha (0.55f * strength));
    light.addColour (0.5, colour.withAlpha (0.16f * strength));
    g.setGradientFill (light);
    g.fillRect (juce::Rectangle<float> (radius * 2, radius * 2).withCentre (centre));
}

class Sparks
{
public:
    static constexpr size_t most = 1500;

    void clear()                { sparks.clear(); }
    size_t size() const         { return sparks.size(); }

    // new sparks along the top of a key
    void emit (float left, float width, float y, juce::Colour colour, int count)
    {
        for (int i = 0; i < count && sparks.size() < most; ++i)
        {
            Spark s;
            s.x = left + width * random.nextFloat();
            s.y = y;
            s.vx = (random.nextFloat() - 0.5f) * 110;
            s.vy = -60 - 300 * random.nextFloat() * random.nextFloat();
            s.life = 0.9f + 1.9f * random.nextFloat();
            s.size = 0.7f + 1.3f * random.nextFloat() * random.nextFloat();
            s.phase = random.nextFloat() * juce::MathConstants<float>::twoPi;
            s.colour = colour;
            sparks.push_back (s);
        }
    }

    void update (float seconds)
    {
        time += seconds;
        for (auto& s : sparks)
        {
            // rise, slow down, and drift in slow swirls shared by nearby sparks
            const float swirl = std::sin (s.y * 0.021f + time * 1.1f) + 0.6f * std::sin (s.x * 0.017f - time * 0.8f + s.phase * 0.25f);
            s.vx += (swirl * 95 - s.vx * 1.5f) * seconds;
            s.vy += (-45 - s.vy * 1.5f) * seconds;
            s.x += s.vx * seconds;
            s.y += s.vy * seconds;
            s.age += seconds;
        }
        sparks.erase (std::remove_if (sparks.begin(), sparks.end(), [] (const Spark& s) { return s.age >= s.life; }), sparks.end());
    }

    void draw (juce::Graphics& g, bool glow) const
    {
        for (auto& s : sparks)
        {
            const float left = 1.0f - s.age / s.life;
            const float light = juce::jmin (1.0f, left * 1.6f) * (0.7f + 0.3f * std::sin (s.age * 17 + s.phase));
            const auto dot = [&] (float r) { g.fillEllipse (s.x - r, s.y - r, r * 2, r * 2); };
            if (glow && s.size > 1.0f)
            {
                g.setColour (s.colour.withAlpha (light * 0.08f));
                dot (s.size * 3.6f);
                g.setColour (s.colour.withAlpha (light * 0.2f));
                dot (s.size * 1.9f);
            }
            g.setColour (s.colour.interpolatedWith (juce::Colours::white, 0.55f * left).withAlpha (light));
            dot (s.size);
        }
    }

private:
    struct Spark { float x = 0, y = 0, vx = 0, vy = 0, age = 0, life = 1, size = 1, phase = 0; juce::Colour colour; };
    std::vector<Spark> sparks;
    juce::Random random;
    float time = 0;
};
