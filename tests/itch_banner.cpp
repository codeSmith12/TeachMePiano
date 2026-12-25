// Draws the cover, the banner and the background of the itch.io page, into the itch folder. Light is added up in floating point and
// dithered, so that dark areas have no bands. Built only when asked for.
#include <juce_gui_basics/juce_gui_basics.h>
#include <cmath>
#include <functional>
#include <vector>
using namespace juce;

struct Light { float r = 0, g = 0, b = 0; };
static Light of (uint32 c, float s = 1) { return { (float) ((c >> 16) & 255) / 255 * s, (float) ((c >> 8) & 255) / 255 * s, (float) (c & 255) / 255 * s }; }
static Light mix (Light a, Light b, float t) { return { a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t }; }
static float smooth (float a, float b, float x) { const float t = jlimit (0.0f, 1.0f, (x - a) / (b - a)); return t * t * (3 - 2 * t); }

static const uint32 page = 0x040908, green = 0x36d67a, mint = 0x3dffe0, indigo = 0x6a6cff, sky = 0x62b4ff;

struct Canvas
{
    int w, h; float scale;                  // everything is given in points; scale is pixels for each
    std::vector<Light> px;
    Canvas (float width, float height, float s) : w ((int) (width * s)), h ((int) (height * s)), scale (s), px ((size_t) (w * h)) {}

    void each (Rectangle<float> area, const std::function<void (float, float, Light&)>& f)
    {
        const int x0 = jmax (0, (int) (area.getX() * scale)), x1 = jmin (w, (int) (area.getRight() * scale) + 1);
        const int y0 = jmax (0, (int) (area.getY() * scale)), y1 = jmin (h, (int) (area.getBottom() * scale) + 1);
        for (int y = y0; y < y1; ++y) for (int x = x0; x < x1; ++x) f (((float) x + 0.5f) / scale, ((float) y + 0.5f) / scale, px[(size_t) (y * w + x)]);
    }
    static void add (Light& p, Light c, float s) { p.r += c.r * s; p.g += c.g * s; p.b += c.b * s; }

    void glow (float cx, float cy, float rx, float ry, Light c)
    {
        each ({ cx - rx * 3, cy - ry * 3, rx * 6, ry * 6 }, [=] (float x, float y, Light& p)
        { const float a = (x - cx) / rx, b = (y - cy) / ry; add (p, c, jmax (0.0f, std::exp (-(a * a + b * b)) - 0.0001f)); });
    }

    // blur: 0 is sharp, more is further from the camera. strength: how bright
    void note (Rectangle<float> r, bool right, float blur, float strength)
    {
        const Light top = of (right ? green : indigo), low = of (right ? mint : sky);
        const float corner = jmin (r.getWidth() * 0.26f, 14.0f), reach = r.getWidth() * 3.2f + blur * 3, soft = jmax (0.5f / scale, blur);
        const auto c = r.getCentre(); const float hw = r.getWidth() / 2 - corner, hh = r.getHeight() / 2 - corner;
        each (r.expanded (reach), [=] (float x, float y, Light& p)
        {
            const float dx = std::abs (x - c.x) - hw, dy = std::abs (y - c.y) - hh;
            const float d = std::hypot (jmax (0.0f, dx), jmax (0.0f, dy)) + jmin (0.0f, jmax (dx, dy)) - corner;      // distance to the edge
            const float down = jlimit (0.0f, 1.0f, (y - r.getY()) / r.getHeight());
            const Light colour = mix (top, low, down);
            const float body = 1 - smooth (-soft, soft, d);
            if (body < 1)
            {
                const float out = jmax (0.0f, d), fade = 1 - smooth (reach * 0.55f, reach, out);
                add (p, colour, (1 - body) * strength * fade * (0.42f * std::exp (-out / (r.getWidth() * 0.16f)) + 0.20f * std::exp (-out / (r.getWidth() * 0.75f))));
            }
            if (body <= 0) return;
            if (blur >= 1) return add (p, colour, body * strength);         // out of focus: only light
            const float side = (x - r.getX()) / r.getWidth();
            float shine = 0.92f + 0.16f * (1 - side);                                                    // lit from the left
            shine += 0.38f * std::exp (-std::abs (d + 1.6f) / 1.3f) * (blur < 1 ? 1.0f : 0.0f);          // a bright rim
            Light in { colour.r * shine * strength, colour.g * shine * strength, colour.b * shine * strength };
            const float white = 0.16f * strength * std::exp (-std::pow ((side - 0.27f) / 0.12f, 2.0f)) * (blur < 1 ? 1.0f : 0.0f);
            in.r += white; in.g += white; in.b += white;
            p = mix (p, in, body * jmin (1.0f, 0.35f + strength));
        });
    }

    void spark (float x, float y, float size, Light c, float s) { glow (x, y, size * 4, size * 4, { c.r * s * 0.22f, c.g * s * 0.22f, c.b * s * 0.22f }); glow (x, y, size, size, { s * (0.5f + c.r), s * (0.5f + c.g), s * (0.5f + c.b) }); }

    // where a note meets the keys: a beam of light, smoke and sparks. y is the top of the keys
    void strike (float x, float y, float width, bool right, float power, float rise, Random& rnd)
    {
        const Light c = of (right ? mint : sky), c2 = of (right ? green : indigo);
        each ({ x - width * 3, y - rise, width * 6, rise }, [=] (float px_, float py, Light& p)
        { const float up = (y - py) / rise, a = (px_ - x) / (width * (0.55f + up * 0.9f)); add (p, c, power * 0.30f * std::exp (-a * a) * std::pow (1 - up, 2.2f)); });
        const float seed = rnd.nextFloat() * 100;
        each ({ x - rise * 0.8f, y - rise, rise * 1.6f, rise }, [=] (float px_, float py, Light& p)
        {
            const float up = (y - py) / rise, a = (px_ - x) / (rise * (0.16f + 0.42f * up));
            const float shape = std::exp (-a * a * 1.6f) * smooth (0, 0.06f, up) * std::pow (jmax (0.0f, 1 - up), 1.3f);
            if (shape < 0.004f) return;
            const float bend = fractal (px_ / 90 + seed, py / 90) * 1.6f;
            const float n = fractal (px_ / 62 + bend + seed, py / 78 + bend * 0.7f);
            add (p, mix (c, c2, up), power * 0.62f * shape * std::pow (jlimit (0.0f, 1.0f, n * 1.55f - 0.32f), 1.7f));
        });
        glow (x, y, width * 1.7f, width * 0.55f, { c.r * power * 0.75f, c.g * power * 0.75f, c.b * power * 0.75f });
        for (int i = 0; i < 90; ++i)
        {
            const float up = std::pow (rnd.nextFloat(), 1.7f), spread = (rnd.nextFloat() + rnd.nextFloat() - 1) * (width * 1.1f + rise * 0.52f * up);
            spark (x + spread, y - 4 - up * rise * 0.95f, 0.7f + rnd.nextFloat() * 1.5f, mix (c, c2, rnd.nextFloat() * 0.5f), power * (1 - up * 0.75f) * (0.35f + rnd.nextFloat() * 0.75f));
        }
    }

    static float hash (int x, int y) { uint32 n = (uint32) x * 374761393u + (uint32) y * 668265263u; n = (n ^ (n >> 13)) * 1274126177u; return (float) ((n ^ (n >> 16)) & 0xffff) / 65535.0f; }
    static float noise (float x, float y)
    {
        const int ix = (int) std::floor (x), iy = (int) std::floor (y); const float fx = smooth (0, 1, x - (float) ix), fy = smooth (0, 1, y - (float) iy);
        return jmap (fy, jmap (fx, hash (ix, iy), hash (ix + 1, iy)), jmap (fx, hash (ix, iy + 1), hash (ix + 1, iy + 1)));
    }
    static float fractal (float x, float y) { float s = 0, a = 0.5f; for (int i = 0; i < 5; ++i) { s += a * noise (x, y); x = x * 2.03f + 17; y = y * 2.03f + 9; a *= 0.5f; } return s; }

    // bright light turns white softly instead of being cut off
    Image develop (Random& rnd) const
    {
        Image out (Image::RGB, w, h, true); Image::BitmapData d (out, Image::BitmapData::writeOnly);
        const auto curve = [] (float v) { return v < 0.8f ? v : 0.8f + 0.2f * (1 - std::exp (-(v - 0.8f) / 0.2f)); };
        const auto byte = [&] (float v) { return (uint8) jlimit (0, 255, (int) std::floor (curve (v) * 255 + 0.001f + rnd.nextFloat() * 0.998f)); };
        for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x)
        {
            Light p = px[(size_t) (y * w + x)]; const float over = jmax (0.0f, jmax (p.r, p.g, p.b) - 1) * 0.35f; p.r += over; p.g += over; p.b += over;
            d.setPixelColour (x, y, Colour (byte (p.r), byte (p.g), byte (p.b)));
        }
        return out;
    }
};

static void save (const Image& i, const File& f)
{
    f.deleteFile(); FileOutputStream o (f); JPEGImageFormat j; j.setQuality (0.93f); j.writeImageToStream (i, o); o.flush();
    std::printf ("%s %dx%d %d KB\n", f.getFileName().toRawUTF8(), i.getWidth(), i.getHeight(), (int) (f.getSize() / 1024));
}

struct N { int key; float y, h; bool right; };
struct Scene
{
    const char* name; float W, H, keysTop, pixels; int whites, seed, far; float rise, farTop, farBottom;
    std::vector<int> struck; std::vector<N> notes;
    float titleSize, titleY, subSize, subY;
};

static void draw (const Scene& scene, const File& out)
{
    const float W = scene.W, H = scene.H, keysTop = scene.keysTop; const int whites = scene.whites; const float k = W / (float) whites;
    const auto& struck = scene.struck;
    Random rnd (scene.seed); Canvas c (W, H, scene.pixels);
    c.each ({ 0, 0, W, H }, [&] (float, float y, Light& p) { p = mix (of (0x0e2723), of (page), smooth (0, H * 0.8f, y)); });
    c.glow (W * 0.135f, H * 0.52f, W * 0.22f, H * 0.47f, of (0x2b2f8a, 0.42f)); c.glow (W * 0.865f, H * 0.52f, W * 0.22f, H * 0.47f, of (0x0f7a66, 0.42f)); c.glow (W / 2, scene.titleY + scene.titleSize * 0.6f, W * 0.27f, scene.titleSize * 0.95f, of (0x16705f, 0.30f));

    for (int i = 0; i < scene.far; ++i)            // far away, out of focus
    {
        const float x = rnd.nextFloat() * W, y = scene.farTop + rnd.nextFloat() * (scene.farBottom - scene.farTop), w = 12 + rnd.nextFloat() * 16;
        const float quiet = std::abs (x - W / 2) < W / 4 ? 0.45f : 1.0f;       // calmer behind the words
        c.note ({ x, y, w, w * (2 + rnd.nextFloat() * 4) }, x > W / 2, 4 + rnd.nextFloat() * 4, (0.08f + rnd.nextFloat() * 0.14f) * quiet);
    }
    const auto x = [k] (int key) { return (float) key * k + 9; };
    for (int s : struck) c.strike ((float) s * k + k / 2, keysTop, k * 0.55f, s >= whites / 2, 0.95f, scene.rise, rnd);
    for (auto& n : scene.notes)
        c.note ({ x (n.key), n.y, k - 18, n.h }, n.right, 0, 1);

    // the keys, lit by what is above them
    const auto isStruck = [&] (int i) { for (int s : struck) if (s == i) return true; return false; };
    const auto lightAt = [&] (float px, bool blue) { float s = 0; for (int i : struck) if ((i < whites / 2) == blue) { const float a = (px - ((float) i + 0.5f) * k) / 150; s += std::exp (-a * a); } return s; };
    c.each ({ 0, keysTop, W, H - keysTop }, [&] (float px, float y, Light& p)
    {
        const int i = jlimit (0, whites - 1, (int) (px / k)); const float in = px - (float) i * k, down = (y - keysTop) / (H - keysTop);
        const float edge = smooth (0.6f, 2.2f, in) * smooth (0.6f, 2.2f, k - in);
        Light v = mix (of (0x8ea3a4), of (0xe9f1f1), smooth (0, 0.5f, down)); v = mix (v, of (0xc3d0d1), smooth (0.8f, 1.0f, down));
        v = mix (v, of (sky), jmin (0.62f, lightAt (px, true) * 0.5f * (1 - down * 0.55f))); v = mix (v, of (mint), jmin (0.62f, lightAt (px, false) * 0.5f * (1 - down * 0.55f)));
        if (isStruck (i)) { v = mix (of (i >= whites / 2 ? mint : sky, 1.12f), of (i >= whites / 2 ? 0x1fae96 : 0x3a78d8), down * 0.75f); }
        p = mix (of (0x07100f), v, edge);
    });
    for (int i = 0; i < whites; ++i)
    {
        const int step = i % 7; if (step == 2 || step == 6) continue;       // starts at C
        const float bx = (float) (i + 1) * k, bw = k * 0.29f, bh = (H - keysTop) * 0.6f;
        c.each ({ bx - bw - 16, keysTop, bw * 2 + 32, bh + 18 }, [&] (float px, float y, Light& p)
        {
            const float dx = std::abs (px - bx) - bw, dy = y - keysTop - bh, d = jmax (dx, dy);
            if (d > 0) { const float s = 0.45f * std::exp (-d / 3.2f); p.r *= 1 - s; p.g *= 1 - s; p.b *= 1 - s; return; }
            const float down = (y - keysTop) / bh, side = (px - bx) / bw;
            Light v = mix (of (0x05090a), of (0x1a2325), smooth (0.1f, 0.85f, down)); if (dy > -9) v = mix (v, of (0x39474a), 0.75f * smooth (-9, -7, dy));
            Canvas::add (v, of (0x9fc0c0), 0.16f * std::exp (-std::pow ((std::abs (side) - 0.86f) / 0.06f, 2.0f)));
            Canvas::add (v, of (sky), 0.11f * jmin (1.0f, lightAt (px, true)) * (1 - down * 0.7f)); Canvas::add (v, of (mint), 0.11f * jmin (1.0f, lightAt (px, false)) * (1 - down * 0.7f));
            p = v;
        });
    }
    c.each ({ 0, keysTop - 40, W, 60 }, [&] (float, float y, Light& p) { const float d = std::abs (y - keysTop); Canvas::add (p, of (0xa8fff0), 1.1f * (1 - smooth (1.2f, 2.4f, d)) + (y < keysTop ? 0.30f * std::exp (-d / 9) : 0.10f * std::exp (-d / 7))); });

    // the words, with a soft light behind them
    const auto words = [&] (Graphics& g)
    {
        g.addTransform (AffineTransform::scale (scene.pixels)); g.setColour (Colours::white); g.setFont (FontOptions ("Segoe UI", scene.titleSize, Font::bold)); g.drawText ("TeachMePiano", 0, (int) scene.titleY, (int) W, (int) scene.titleSize, Justification::centred);
        g.setColour (Colour (0xffcdeae2)); g.setFont (FontOptions ("Segoe UI", scene.subSize, Font::plain)); g.drawText ("Learn piano with falling notes", 0, (int) scene.subY, (int) W, (int) (scene.subSize * 1.25f), Justification::centred);
    };
    Image small (Image::ARGB, c.w / 8, c.h / 8, true); { Graphics g (small); g.addTransform (AffineTransform::scale (0.125f)); words (g); }
    { ImageConvolutionKernel blur (25); blur.createGaussianBlur (5.0f); Image soft (Image::ARGB, small.getWidth(), small.getHeight(), true); blur.applyToImage (soft, small, small.getBounds());
      const Image big = soft.rescaled (c.w, c.h, Graphics::highResamplingQuality); const Image::BitmapData d (big, Image::BitmapData::readOnly);
      for (int y = 0; y < c.h; ++y) for (int i = 0; i < c.w; ++i) Canvas::add (c.px[(size_t) (y * c.w + i)], of (0x2fd9bd), 0.34f * d.getPixelColour (i, y).getFloatAlpha()); }
    Image i = c.develop (rnd); { Graphics g (i); words (g); }
    save (i, out.getChildFile (scene.name));
}

// itch shows this at its own size, in the middle. The page covers 960 points there, and the bottom has to be the plain colour of the page.
static void background (const File& out)
{
    const float W = 2560, H = 1440; Random rnd (21); Canvas c (W, H, 1);
    c.each ({ 0, 0, W, H }, [&] (float, float, Light& p) { p = {}; });
    c.each ({ 0, 0, W, H }, [&] (float, float y, Light& p) { Canvas::add (p, of (0x0d2420), 1 - smooth (0, 1000, y)); });
    c.glow (560, 520, 420, 420, of (0x2b2f8a, 0.40f)); c.glow (2000, 520, 420, 420, of (0x0f7a66, 0.40f));
    c.each ({ 0, 0, W, H }, [&] (float x, float y, Light& p) { const float n = Canvas::fractal (x / 260 + 3, y / 260), m = std::pow (jlimit (0.0f, 1.0f, n * 1.6f - 0.4f), 1.6f); Canvas::add (p, mix (of (0x3c4fc0), of (0x16a088), smooth (W * 0.36f, W * 0.64f, x)), 0.22f * m); });
    const auto side = [&] (bool right) { const float a = rnd.nextFloat(); return right ? 1790 + a * 620 : 150 + a * 620; };
    for (int i = 0; i < 44; ++i) { const float w = 12 + rnd.nextFloat() * 18; c.note ({ side (i % 2 == 1), rnd.nextFloat() * 1150 - 60, w, w * (2 + rnd.nextFloat() * 4) }, i % 2 == 1, 4 + rnd.nextFloat() * 5, 0.10f + rnd.nextFloat() * 0.16f); }
    for (auto r : { Rectangle<float> (640, 90, 46, 170), Rectangle<float> (400, 250, 46, 230), Rectangle<float> (700, 440, 46, 130), Rectangle<float> (520, 620, 46, 210), Rectangle<float> (360, 800, 46, 140), Rectangle<float> (660, 930, 46, 160), Rectangle<float> (180, 420, 46, 190) }) c.note (r, false, 0, 0.62f);
    for (auto r : { Rectangle<float> (1870, 180, 46, 210), Rectangle<float> (2110, 70, 46, 150), Rectangle<float> (1820, 540, 46, 150), Rectangle<float> (2030, 420, 46, 240), Rectangle<float> (2170, 730, 46, 160), Rectangle<float> (1880, 860, 46, 200), Rectangle<float> (2360, 380, 46, 180) }) c.note (r, true, 0, 0.62f);
    for (int i = 0; i < 260; ++i) c.spark (side (i % 2 == 1), rnd.nextFloat() * 1250, 0.7f + rnd.nextFloat() * 1.5f, of (i % 2 == 1 ? mint : sky), 0.15f + rnd.nextFloat() * 0.6f);
    c.each ({ 0, 0, W, H }, [&] (float, float y, Light& p) { const float keep = 1 - smooth (900, 1330, y); p = { p.r * keep, p.g * keep, p.b * keep }; Canvas::add (p, of (page), 1); });
    save (c.develop (rnd), out.getChildFile ("background.jpg"));
}

int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI gui;
    const File out (argc > 1 ? File::getCurrentWorkingDirectory().getChildFile (String (argv[1])) : File::getCurrentWorkingDirectory().getChildFile ("itch"));
    if (! out.isDirectory()) return 9;
    draw ({ "banner.jpg", 1920, 640, 500, 2, 28, 7, 26, 360, -40, 380, { 1, 4, 23, 26 },
            { { 1, 300, 196, false }, { 2, 60, 150, false }, { 4, 392, 104, false }, { 5, 300, 74, false }, { 0, 96, 110, false }, { 6, 30, 84, false },
              { 26, 268, 228, true }, { 25, 40, 160, true }, { 23, 360, 136, true }, { 22, 292, 84, true }, { 27, 90, 120, true }, { 21, 24, 84, true } }, 190, 112, 66, 300 }, out);
    draw ({ "cover.jpg", 1260, 1000, 780, 1, 14, 11, 20, 460, -40, 640, { 1, 4, 9, 12 },
            { { 1, 500, 276, false }, { 3, 420, 170, false }, { 4, 650, 126, false }, { 5, 480, 150, false }, { 0, 420, 130, false },
              { 9, 560, 216, true }, { 8, 420, 130, true }, { 12, 600, 176, true }, { 10, 410, 180, true }, { 11, 470, 150, true }, { 13, 400, 200, true } }, 186, 90, 74, 278 }, out);
    background (out);
}
