// Glow, sparks and smoke for the falling notes.
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <algorithm>
#include <array>
#include <map>
#include <vector>

// Pictures that are drawn many times are kept the way the graphics card wants them. Otherwise each time they are drawn, they are converted again.
inline juce::Image forScreen (const juce::Image& image) { return juce::NativeImageType().convert (image); }

// Soft light around a note, fading smoothly to nothing, and a highlight on top of it. Working these
// out is slow, so it is done once for each colour and width and kept as pictures: a top and a bottom
// that are drawn as they are, and a middle that is stretched to the note's length.
class NoteGlow
{
public:
    // draw this before the note
    void drawLight (juce::Graphics& g, juce::Rectangle<float> note, juce::Colour colour)
    {
        const auto& p = light (colour, juce::roundToInt (note.getWidth() * 2));
        // stay on whole screen pixels, so that no gaps show between the pieces
        const float pixel = 1.0f / juce::jmax (0.1f, g.getInternalContext().getPhysicalPixelScaleFactor());
        const auto snap = [pixel] (float v) { return std::round (v / pixel) * pixel; };
        const float left = snap (note.getX() - spread), right = snap (note.getRight() + spread);
        const float top = snap (note.getY() - spread), bottom = snap (note.getBottom() + spread);
        // a short note has no middle: its top and bottom meet at one place, as overlapping would show as a bright line
        const bool isShort = bottom - top <= 2.0f * cell;
        const float topEnd = snap (isShort ? (top + bottom) / 2 : top + cell), bottomStart = isShort ? topEnd : snap (bottom - cell);
        g.setOpacity (1.0f);
        fit (g, p.top, left, top, right, topEnd);
        fit (g, p.middle, left, topEnd, right, bottomStart);
        fit (g, p.bottom, left, bottomStart, right, bottom);
    }

    // draw this after the note
    void drawHighlight (juce::Graphics& g, juce::Rectangle<float> note, float corner)
    {
        const int width = juce::roundToInt (note.getWidth() * 2);
        auto& image = highlights[{ width, juce::roundToInt (corner * 2) }];
        if (image.isNull())
        {
            const int w = juce::jmax (1, width), h = 28 * scale;
            juce::Image made (juce::Image::ARGB, w, h, true, juce::SoftwareImageType());
            {
                juce::Graphics paint (made);
                paint.setGradientFill (juce::ColourGradient::vertical (juce::Colours::white.withAlpha (0.3f), 0, juce::Colours::white.withAlpha (0.0f), (float) h));
                paint.fillRoundedRectangle (0, 0, (float) w, (float) h * 2, corner * scale);
            }
            image = forScreen (made);
        }
        g.setOpacity (1.0f);
        fit (g, image, note.getX(), note.getY(), note.getRight(), note.getY() + juce::jmin (28.0f, note.getHeight()));
    }

private:
    // spread: how far the light reaches; cell: height of the top and bottom; scale: extra detail for sharp screens
    static constexpr int spread = 24, round = 6, cell = spread + round, scale = 2;
    struct Pieces { juce::Image top, middle, bottom; };

    static void fit (juce::Graphics& g, const juce::Image& image, float left, float top, float right, float bottom)
    {
        if (right > left && bottom > top)
            g.drawImageTransformed (image, juce::AffineTransform::scale ((right - left) / (float) image.getWidth(), (bottom - top) / (float) image.getHeight())
                                               .translated (left, top));
    }

    const Pieces& light (juce::Colour colour, int noteWidth)        // width in half units, as scale is 2
    {
        const auto key = std::make_pair (colour.getARGB(), noteWidth);
        const auto found = lights.find (key);
        if (found != lights.end()) return found->second;
        if (lights.size() > 600) lights.clear();        // many window sizes later

        const int width = noteWidth + spread * scale * 2;
        const float corner = juce::jmin ((float) round, (float) noteWidth / (2.0f * scale)), straight = (float) noteWidth / (2.0f * scale) - corner;
        const auto make = [&] (int height, auto beyond)     // beyond: how far a row is past the straight part of the sides
        {
            juce::Image image (juce::Image::ARGB, width, height, true, juce::SoftwareImageType());
            juce::Image::BitmapData data (image, juce::Image::BitmapData::writeOnly);
            for (int y = 0; y < height; ++y)
                for (int x = 0; x < width; ++x)
                {
                    const float dx = juce::jmax (0.0f, std::abs ((x + 0.5f - (float) width / 2) / scale) - straight), dy = beyond ((y + 0.5f) / scale);
                    const float away = juce::jmax (0.0f, std::sqrt (dx * dx + dy * dy) - corner);
                    const float left = juce::jmax (0.0f, 1.0f - away / (float) spread);
                    const float strength = (0.42f * std::exp (-away / 3.5f) + 0.26f * std::exp (-away / 10.0f)) * left * left * (3 - 2 * left);
                    data.setPixelColour (x, y, colour.withAlpha (strength));
                }
            return image;       // converted below, once nothing writes to it
        };
        const float edge = (float) spread + corner;
        return lights[key] = { forScreen (make (cell * scale, [edge] (float y) { return juce::jmax (0.0f, edge - y); })),
                               forScreen (make (4, [] (float) { return 0.0f; })),
                               forScreen (make (cell * scale, [edge] (float y) { return juce::jmax (0.0f, edge - ((float) cell - y)); })) };
    }

    std::map<std::pair<juce::uint32, int>, Pieces> lights;
    std::map<std::pair<int, int>, juce::Image> highlights;
};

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
    static constexpr size_t most = 1500, mostFromSong = 1200;     // the rest is kept for your own keys

    void clear()                { sparks.clear(); }
    size_t size() const         { return sparks.size(); }

    // new sparks along the top of a key
    void emit (float left, float width, float y, juce::Colour colour, int count, size_t limit = most)
    {
        for (int i = 0; i < count && sparks.size() < limit; ++i)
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

    // a firework: sparks flying out in all directions, then falling
    void burst (float x, float y, juce::Colour colour, int count)
    {
        const float strength = 0.7f + 0.6f * random.nextFloat();
        for (int i = 0; i < count && sparks.size() < most; ++i)
        {
            const float angle = random.nextFloat() * juce::MathConstants<float>::twoPi, speed = strength * (90 + 330 * std::sqrt (random.nextFloat()));
            Spark s;
            s.x = x;
            s.y = y;
            s.vx = std::cos (angle) * speed;
            s.vy = std::sin (angle) * speed;
            s.life = 0.9f + 1.1f * random.nextFloat();
            s.size = 1.0f + 1.3f * random.nextFloat();
            s.phase = random.nextFloat() * juce::MathConstants<float>::twoPi;
            s.falls = true;
            s.colour = colour;
            sparks.push_back (s);
        }
    }

    void update (float seconds)
    {
        time += seconds;
        for (auto& s : sparks)
        {
            if (s.falls)
            {
                s.vx -= s.vx * 1.9f * seconds;
                s.vy += (150 - s.vy * 1.9f) * seconds;
                s.x += s.vx * seconds;
                s.y += s.vy * seconds;
                s.age += seconds;
                continue;
            }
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

    void draw (juce::Graphics& g, bool glow)
    {
        for (auto& s : sparks)
        {
            const float left = 1.0f - s.age / s.life;
            const float light = juce::jmin (1.0f, left * 1.6f) * (0.7f + 0.3f * std::sin (s.age * 17 + s.phase));
            const bool wide = glow && s.size > 1.0f;
            const auto& image = picture (s.colour, juce::roundToInt (left * whites), wide);
            const float reach = s.size * (wide ? halo : 1.0f) * (float) image.getWidth() / (float) (image.getWidth() - 2);       // one empty dot at each side
            g.setOpacity (juce::jlimit (0.0f, 1.0f, light));
            g.drawImageTransformed (image, juce::AffineTransform::scale (reach * 2 / (float) image.getWidth()).translated (s.x - reach, s.y - reach));
        }
        g.setOpacity (1.0f);
    }

private:
    static constexpr int whites = 8;            // steps from its own colour to nearly white
    static constexpr float halo = 3.6f;         // how far the light around it reaches

    // One picture of a spark with the light around it is much quicker to draw than three circles.
    const juce::Image& picture (juce::Colour colour, int white, bool wide)
    {
        auto& image = pictures[{ colour.getARGB(), white * 2 + (wide ? 1 : 0) }];
        if (image.isValid()) return image;
        const int dots = wide ? 26 : 8;
        juce::Image made (juce::Image::ARGB, dots, dots, true, juce::SoftwareImageType());
        {
            juce::Graphics g (made);
            const float middle = (float) dots / 2, full = middle - 1, core = wide ? full / halo : full;
            const auto dot = [&] (float r) { g.fillEllipse (middle - r, middle - r, r * 2, r * 2); };
            if (wide)
            {
                g.setColour (colour.withAlpha (0.08f));
                dot (full);
                g.setColour (colour.withAlpha (0.2f));
                dot (core * 1.9f);
            }
            g.setColour (colour.interpolatedWith (juce::Colours::white, 0.55f * (float) white / whites));
            dot (core);
        }
        return image = forScreen (made);
    }
    std::map<std::pair<juce::uint32, int>, juce::Image> pictures;

    struct Spark { float x = 0, y = 0, vx = 0, vy = 0, age = 0, life = 1, size = 1, phase = 0; bool falls = false; juce::Colour colour; };
    std::vector<Spark> sparks;
    juce::Random random;
    float time = 0;
};

// Soft smoke that rises from played notes. Each puff is a small cloudy picture, drawn large and faint.
class Smoke
{
public:
    static constexpr size_t most = 110, mostFromSong = 85;

    void clear()                { puffs.clear(); }
    size_t size() const         { return puffs.size(); }

    void emit (float x, float y, juce::Colour colour, int count, size_t limit = most)
    {
        for (int i = 0; i < count && puffs.size() < limit; ++i)
        {
            Puff p;
            p.x = x + (random.nextFloat() - 0.5f) * 26;
            p.y = y - 8 * random.nextFloat();
            p.vx = (random.nextFloat() - 0.5f) * 26;
            p.vy = -45 - 55 * random.nextFloat();
            p.life = 2.6f + 2.2f * random.nextFloat();
            p.size = 34 + 26 * random.nextFloat();
            p.grow = 34 + 30 * random.nextFloat();
            p.angle = random.nextFloat() * juce::MathConstants<float>::twoPi;
            p.spin = (random.nextFloat() - 0.5f) * 0.7f;
            p.shape = random.nextInt (shapes);
            p.colour = colour;
            puffs.push_back (p);
        }
    }

    void update (float seconds)
    {
        time += seconds;
        for (auto& p : puffs)
        {
            p.vx += (std::sin (p.y * 0.012f + time * 0.7f) * 26 - p.vx * 0.8f) * seconds;
            p.vy += (-26 - p.vy * 0.8f) * seconds;
            p.x += p.vx * seconds;
            p.y += p.vy * seconds;
            p.size += p.grow * seconds;
            p.angle += p.spin * seconds;
            p.age += seconds;
        }
        puffs.erase (std::remove_if (puffs.begin(), puffs.end(), [] (const Puff& p) { return p.age >= p.life; }), puffs.end());
    }

    void draw (juce::Graphics& g)
    {
        for (auto& p : puffs)
        {
            const float left = 1.0f - p.age / p.life;
            const auto& picture = tinted (p.colour)[(size_t) p.shape];
            const float scale = p.size * 2 / pixels;
            g.setOpacity (0.34f * left * left * juce::jmin (1.0f, p.age * 4));      // appears quickly, fades slowly
            g.drawImageTransformed (picture, juce::AffineTransform::translation (-pixels / 2.0f, -pixels / 2.0f)
                                                 .rotated (p.angle).scaled (scale).translated (p.x, p.y));
        }
        g.setOpacity (1.0f);
    }

private:
    static constexpr int shapes = 4, pixels = 96;
    struct Puff { float x = 0, y = 0, vx = 0, vy = 0, age = 0, life = 1, size = 1, grow = 0, angle = 0, spin = 0; int shape = 0; juce::Colour colour; };
    using Pictures = std::array<juce::Image, shapes>;

    // the cloud pictures in one colour, made the first time it is needed
    const Pictures& tinted (juce::Colour colour)
    {
        const auto found = pictures.find (colour.getARGB());
        if (found != pictures.end()) return found->second;
        Pictures made;
        for (int s = 0; s < shapes; ++s)
        {
            juce::Image image (juce::Image::ARGB, pixels, pixels, true, juce::SoftwareImageType());
            juce::Image::BitmapData data (image, juce::Image::BitmapData::writeOnly);
            for (int y = 0; y < pixels; ++y)
                for (int x = 0; x < pixels; ++x)
                {
                    const float dx = (x + 0.5f) * 2 / pixels - 1, dy = (y + 0.5f) * 2 / pixels - 1;
                    const float edge = juce::jmax (0.0f, 1.0f - std::sqrt (dx * dx + dy * dy));
                    const float cloud = 0.55f * noise (x * 0.055f, y * 0.055f, s) + 0.3f * noise (x * 0.12f, y * 0.12f, s + 10) + 0.15f * noise (x * 0.25f, y * 0.25f, s + 20);
                    const float wisp = juce::jlimit (0.0f, 1.0f, (cloud - 0.28f) * 2.0f);
                    data.setPixelColour (x, y, colour.withAlpha (wisp * edge * edge * (3 - 2 * edge)));
                }
            made[(size_t) s] = image;
        }
        for (auto& image : made) image = forScreen (image);
        return pictures[colour.getARGB()] = made;
    }

    // smooth random values from 0 to 1
    static float noise (float x, float y, int seed)
    {
        const int ix = (int) std::floor (x), iy = (int) std::floor (y);
        const auto at = [seed] (int a, int b)
        {
            auto h = (juce::uint32) a * 374761393u + (juce::uint32) b * 668265263u + (juce::uint32) seed * 2147483647u;
            h = (h ^ (h >> 13)) * 1274126177u;
            return (float) ((h ^ (h >> 16)) & 0xffff) / 65535.0f;
        };
        const auto ease = [] (float t) { return t * t * (3 - 2 * t); };
        const float fx = ease (x - (float) ix), fy = ease (y - (float) iy);
        const float top = at (ix, iy) + (at (ix + 1, iy) - at (ix, iy)) * fx;
        const float bottom = at (ix, iy + 1) + (at (ix + 1, iy + 1) - at (ix, iy + 1)) * fx;
        return top + (bottom - top) * fy;
    }

    std::vector<Puff> puffs;
    std::map<juce::uint32, Pictures> pictures;
    juce::Random random;
    float time = 0;
};
