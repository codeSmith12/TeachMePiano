// Draws see-through hands over the keyboard that glide to the next notes, with numbered fingertips.
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "Song.h"

class HandOverlay
{
public:
    // room the hands need below the keys, given the height for notes, keys and hands together
    static float spaceFor (float height) { return juce::jlimit (56.0f, 160.0f, height * 0.265f); }

    struct View
    {
        juce::Rectangle<float> keyboard;
        const juce::Rectangle<float>* key;      // where each of the 128 pitches is; empty if not shown
        float white, space;                     // width of a white key, room below the keys
        double now, beatsPerSecond;
        bool playing, glow;
    };

    void draw (juce::Graphics& g, const Song& song, int hand, const View& v, juce::Colour colour)
    {
        const double clock = juce::Time::getMillisecondCounterHiRes() * 0.001;
        const float seconds = (float) (clock - lastDrawn);
        lastDrawn = clock;

        const auto& chords = song.chords[hand];
        double travel = 1;
        const int index = chordFor (chords, v, travel);
        if (index < 0) return;
        const auto& chord = chords[(size_t) index];

        Pose target;
        if (! findPose (target, song, chord, hand, v)) return;

        // Glide there. Fast passages move faster, so that the hand still arrives in time. After a
        // change of song or window size, or if it was not being drawn, it starts in place.
        const bool jump = seconds > 0.3f || v.white != lastWhite || v.keyboard != lastKeyboard;
        lastWhite = v.white;
        lastKeyboard = v.keyboard;
        const float time = v.playing ? juce::jlimit (0.02f, 0.09f, (float) travel * 0.16f) : 0.09f;
        for (int f = 1; f <= 5; ++f)
        {
            auto& t = pose.tip[f];
            const auto& to = target.tip[f];
            t.used = to.used;
            if (jump) { t = to; continue; }
            glide (t.x, t.speedX, to.x, time, seconds);
            glide (t.y, t.speedY, to.y, time, seconds);
            t.press += (to.press - t.press) * (1 - std::exp (-seconds / 0.035f));
            t.shown += ((to.used ? 1.0f : 0.0f) - t.shown) * (1 - std::exp (-seconds / 0.06f));
        }

        if (jump) { pose.palm = target.palm; pose.spread = target.spread; }
        else
        {
            glide (pose.palm.x, pose.palm.speedX, target.palm.x, time, seconds);
            glide (pose.palm.y, pose.palm.speedY, target.palm.y, time, seconds);
            pose.spread += (target.spread - pose.spread) * (1 - std::exp (-seconds * 2 / time));
        }

        bool same = ! jump && colour == lastColour && v.glow == lastGlow;
        same = same && std::abs (pose.palm.x - drawn.palm.x) < 0.05f && std::abs (pose.palm.y - drawn.palm.y) < 0.05f && std::abs (pose.spread - drawn.spread) < 0.02f;
        for (int f = 1; f <= 5; ++f)
            same = same && std::abs (pose.tip[f].x - drawn.tip[f].x) < 0.05f && std::abs (pose.tip[f].y - drawn.tip[f].y) < 0.05f
                        && std::abs (pose.tip[f].press - drawn.tip[f].press) < 0.01f;
        if (! same)
        {
            shape (hand, v, colour);        // skipped while the hand is still
            drawn = pose;
            lastColour = colour;
            lastGlow = v.glow;
        }
        g.setOpacity (1.0f);
        g.drawImageTransformed (image, juce::AffineTransform::scale (1.0f / detail).translated (area.getX(), area.getY()));
        drawTips (g, v, colour);
    }

    juce::Point<float> getTip (int finger) const { return { pose.tip[finger].x, pose.tip[finger].y }; }

    // Which chord the hand should be at, or heading for. travel is how many seconds it has to get there.
    static int chordFor (const std::vector<Chord>& chords, const View& v, double& travel)
    {
        int last = -1;
        while (last + 1 < (int) chords.size() && chords[(size_t) last + 1].start <= v.now + 0.02) ++last;
        const int next = last + 1 < (int) chords.size() ? last + 1 : -1;
        if (last < 0 || next < 0) return last < 0 ? next : last;

        const double from = chords[(size_t) last].start, to = chords[(size_t) next].start;
        travel = (to - from) / juce::jmax (0.01, v.beatsPerSecond);
        const bool leave = v.playing && v.now >= juce::jmax (from + 0.45 * (to - from), to - 0.35 * v.beatsPerSecond);
        return leave || v.now >= chords[(size_t) last].end ? next : last;
    }

private:
    struct Tip { float x = 0, y = 0, speedX = 0, speedY = 0, press = 0, shown = 0; bool used = false; };
    struct Pose { Tip tip[6], palm; float spread = 0; };    // tip 1 is the thumb; palm: the middle of the knuckles; spread: between knuckles

    // The hand's measurements. A finger is always about the same length: the palm moves to suit it.
    struct Size
    {
        float thick, length, step;          // half the width of a finger, length of the middle finger, a key's width between fingertips
        explicit Size (const View& v)
            : thick (juce::jlimit (5.5f, 11.8f, v.white * 0.27f)),
              length (juce::jmin (thick * 8.2f, v.space * 0.42f + v.keyboard.getHeight() * 0.3f)), step (v.white * 0.95f) {}
        float finger (int f) const   { static constexpr float part[6] { 0, 0.9f, 0.9f, 1.0f, 0.92f, 0.72f }; return length * part[f]; }
        float knuckle (int f) const  { static constexpr float part[6] { 0, 0, 0.06f, 0, 0.04f, 0.15f }; return length * part[f]; }      // how far below the middle one
    };

    // how far up a finger of this length reaches when it also goes this far sideways
    static float rise (float length, float sideways) { return std::sqrt (juce::jmax (length * length * 0.35f, length * length - sideways * sideways)); }

    static juce::Point<float> knuckleAt (const Pose& p, const Size& s, int f, float dir)
    {
        return { p.palm.x + dir * ((float) f - 3.5f) * p.spread, p.palm.y + s.knuckle (f) };
    }

    // the thumb leaves the side of the palm, well below the fingers
    static float thumbSide (const Pose& p, const Size& s)  { return 1.5f * p.spread + s.thick * 0.1f; }
    static float thumbDrop (const Size& s)                 { return s.thick * 4.9f; }

    static juce::Point<float> thumbAt (const Pose& p, const Size& s, float dir)
    {
        return { p.palm.x - dir * thumbSide (p, s), p.palm.y + thumbDrop (s) };
    }

    // where the fingers go for a chord; the ones not in use rest beside the others
    static bool findPose (Pose& p, const Song& song, const Chord& chord, int hand, const View& v)
    {
        const float top = v.keyboard.getY(), height = v.keyboard.getHeight(), bottom = v.keyboard.getBottom();
        const float dir = hand == 0 ? 1.0f : -1.0f;
        const Size s (v);
        const bool now = chord.start <= v.now + 0.02 && v.now < chord.end;
        bool any = false;
        for (auto i : chord.notes)
        {
            const auto& n = song.notes[i];
            const auto& k = v.key[n.pitch];
            if (n.finger < 1 || n.finger > 5 || k.isEmpty()) continue;
            auto& t = p.tip[n.finger];
            t.x = k.getCentreX();
            t.y = top + height * ((isBlackKey (n.pitch) ? 0.44f : n.finger == 1 ? 0.9f : 0.7f) - (now ? 0 : 0.02f));
            t.press = now ? 1.0f : 0.0f;
            t.shown = 1;
            t.used = any = true;
        }
        if (! any) return false;

        // the knuckles spread for wide chords
        float least = 1e9f, most = -1e9f;
        int first = 0, last = 0;
        for (int f = 2; f <= 5; ++f)
            if (p.tip[f].used)
            {
                if (first == 0) first = f;
                last = f;
                least = juce::jmin (least, p.tip[f].x);
                most = juce::jmax (most, p.tip[f].x);
            }
        const float apart = last > first ? (most - least) / (float) (last - first) : s.step;
        p.spread = juce::jlimit (s.thick * 2.3f, s.thick * 3.0f, apart * 0.6f);

        // the palm goes where the fingers in use reach best
        const float thumb = s.finger (1), natural = juce::jmin (s.step, p.spread + s.length * 0.24f);
        float x = 0, y = 0;
        int count = 0;
        for (int f = 1; f <= 5; ++f)
            if (p.tip[f].used)
            {
                x += f == 1 ? p.tip[1].x + dir * (thumbSide (p, s) + thumb * 0.92f) : p.tip[f].x - dir * ((float) f - 3.5f) * natural;
                ++count;
            }
        p.palm.x = x / (float) count;
        for (int f = 1; f <= 5; ++f)
            if (p.tip[f].used)
                y += f == 1 ? p.tip[1].y + rise (thumb, p.tip[1].x - thumbAt (p, s, dir).x) - thumbDrop (s)
                            : p.tip[f].y + rise (s.finger (f), p.tip[f].x - knuckleAt (p, s, f, dir).x) - s.knuckle (f);
        p.palm.y = juce::jlimit (bottom + s.thick * 2.2f, bottom + v.space * 0.5f, y / (float) count);

        // The fingers not in use keep their length, a little apart, without crossing the ones that are.
        const float loose = juce::jmin (s.step, p.spread + s.length * 0.16f), gap = s.thick * 2.1f;
        for (int f = 2; f <= 5; ++f)
        {
            auto& t = p.tip[f];
            if (t.used) continue;
            int below = f - 1, above = f + 1;
            while (below > 1 && ! p.tip[below].used) --below;
            while (above < 6 && ! p.tip[above].used) ++above;
            t.x = p.palm.x + dir * ((float) f - 3.5f) * loose;
            if (below > 1 && above < 6)
                t.x = p.tip[below].x + (p.tip[above].x - p.tip[below].x) * (float) (f - below) / (float) (above - below);
            else for (int other = 2; other <= 5; ++other)
                if (p.tip[other].used)
                {
                    const float room = p.tip[other].x + dir * (float) (f - other) * gap;
                    t.x = (f > other) == (dir > 0) ? juce::jmax (t.x, room) : juce::jmin (t.x, room);
                }
            // always a clear gap beside the thumb
            if (p.tip[1].used)
            {
                const float room = p.tip[1].x + dir * s.thick * (3.6f + 2.1f * (float) (f - 2));
                t.x = dir > 0 ? juce::jmax (t.x, room) : juce::jmin (t.x, room);
            }
            const auto root = knuckleAt (p, s, f, dir);
            t.y = juce::jmax (top + height * 0.12f, root.y - rise (s.finger (f) * 0.97f, t.x - root.x));
        }
        if (! p.tip[1].used)
        {
            const auto root = thumbAt (p, s, dir);
            p.tip[1].x = root.x - dir * thumb * 0.8f;
            p.tip[1].y = root.y - thumb * 0.6f;
        }
        return true;
    }

    // moves smoothly towards a place, slowing down as it arrives
    static void glide (float& at, float& speed, float to, float time, float seconds)
    {
        const float w = 2 / time, x = w * seconds, fade = 1 / (1 + x + 0.48f * x * x + 0.235f * x * x * x);
        const float away = at - to, push = (speed + w * away) * seconds;
        speed = (speed - w * push) * fade;
        at = to + (away + push) * fade;
    }

    // a rounded stick that changes thickness along its length
    struct Bone
    {
        float x, y, dx, dy, invLength, r1, dr;
        Bone() = default;
        Bone (juce::Point<float> a, juce::Point<float> b, float ra, float rb)
            : x (a.x), y (a.y), dx (b.x - a.x), dy (b.y - a.y), invLength (1.0f / juce::jmax (0.01f, dx * dx + dy * dy)), r1 (ra), dr (rb - ra) {}
        float distance (float px, float py) const
        {
            px -= x; py -= y;
            const float t = juce::jlimit (0.0f, 1.0f, (px * dx + py * dy) * invLength);
            const float ox = px - dx * t, oy = py - dy * t;
            return std::sqrt (ox * ox + oy * oy) - r1 - dr * t;
        }
    };

    // the back of the hand and the wrist, as one solid outline with rounded corners
    struct Palm
    {
        static constexpr int corners = 6;
        juce::Point<float> at[corners];
        float round = 0;
        float distance (float px, float py) const
        {
            float least = 1e12f;
            bool in = false;
            for (int i = 0, j = corners - 1; i < corners; j = i++)
            {
                const float ex = at[j].x - at[i].x, ey = at[j].y - at[i].y, wx = px - at[i].x, wy = py - at[i].y;
                const float t = juce::jlimit (0.0f, 1.0f, (wx * ex + wy * ey) / juce::jmax (0.01f, ex * ex + ey * ey));
                const float ox = wx - ex * t, oy = wy - ey * t;
                least = juce::jmin (least, ox * ox + oy * oy);
                if ((at[i].y > py) != (at[j].y > py) && px < ex * (py - at[i].y) / ey + at[i].x) in = ! in;
            }
            return (in ? -1.0f : 1.0f) * std::sqrt (least) - round;
        }
    };

    // Works out the picture of the hand. The bones are blended into one smooth surface, and each point
    // is coloured by how far it is from the edge.
    void shape (int hand, const View& v, juce::Colour colour)
    {
        using P = juce::Point<float>;
        const auto* t = pose.tip;
        const Size s (v);
        const float dir = hand == 0 ? 1.0f : -1.0f, u = s.thick, bottom = v.keyboard.getBottom();
        const auto spot = [&] (float across, float below) { return P (pose.palm.x + dir * across * u, pose.palm.y + below * u); };
        const auto index = knuckleAt (pose, s, 2, dir), little = knuckleAt (pose, s, 5, dir);
        const Palm palm { { index + P (-dir * u * 0.05f, u * 0.55f), little + P (dir * u * 0.02f, u * 0.55f), spot (2.7f, 8.4f), spot (2.6f, 20), spot (-2.3f, 20), spot (-2.3f, 8.8f) }, u * 0.95f };

        Bone bones[16];
        int count = 0;
        static constexpr float size[6] { 0, 1.1f, 1.0f, 1.04f, 1.0f, 0.86f };
        for (int f = 2; f <= 5; ++f)
        {
            const auto root = knuckleAt (pose, s, f, dir) + P (0, u * 0.4f);
            // one smooth taper from knuckle to tip
            bones[count++] = { root, { t[f].x, t[f].y }, u * size[f] * 1.1f, u * size[f] * 0.88f };
        }
        const P base = thumbAt (pose, s, dir);
        bones[count++] = { spot (-0.8f, 7.2f), base, u * 1.8f, u * 1.45f };
        bones[count++] = { base, { t[1].x, t[1].y }, u * 1.45f, u * 0.95f };

        // the part of the screen it covers
        float left = 1e9f, right = -1e9f, top = 1e9f;
        for (int i = 0; i < count; ++i)
        {
            const auto& b = bones[i];
            left = juce::jmin (left, b.x, b.x + b.dx);
            right = juce::jmax (right, b.x, b.x + b.dx);
            top = juce::jmin (top, b.y, b.y + b.dy);
        }
        const float margin = u * 1.8f + 10;
        left = juce::jmin (left, pose.palm.x - u * 4);
        right = juce::jmax (right, pose.palm.x + u * 4);
        area = { std::floor (left - margin), std::floor (top - margin), std::ceil (right - left + margin * 2), 0 };
        area.setBottom (bottom + v.space);
        const int w = juce::jlimit (1, 1600, (int) (area.getWidth() * detail)), h = juce::jlimit (1, 600, (int) (area.getHeight() * detail));
        if (image.getWidth() < w || image.getHeight() < h || image.getWidth() > w + 200)
            image = juce::Image (juce::Image::ARGB, w + 60, h + 20, true, juce::SoftwareImageType());
        else
            image.clear (image.getBounds());

        const float red = colour.getFloatRed(), green = colour.getFloatGreen(), blue = colour.getFloatBlue();
        const float blend = u * 0.8f, fadeFrom = pose.palm.y + u * 3.5f, fadeLength = juce::jmax (10.0f, juce::jmin (u * 9, bottom + v.space - fadeFrom));
        juce::Image::BitmapData data (image, 0, 0, w, h, juce::Image::BitmapData::writeOnly);

        P nail[6], lie[6];                      // the middle of each nail, and the way the finger points
        for (int f = 1; f <= 5; ++f)
        {
            const P tip (t[f].x, t[f].y);
            const P from = f == 1 ? base : knuckleAt (pose, s, f, dir);
            lie[f] = (tip - from) / juce::jmax (1.0f, tip.getDistanceFrom (from));
            nail[f] = tip + lie[f] * u * 0.05f;
        }

        // Work in small squares: empty ones are skipped, and each looks only at the bones near it
        constexpr int square = 8;
        constexpr float halfway = square * 0.75f / detail, haze = 14;
        for (int top8 = 0; top8 < h; top8 += square)
            for (int left8 = 0; left8 < w; left8 += square)
            {
                const float midX = area.getX() + (left8 + square / 2.0f) / detail, midY = area.getY() + (top8 + square / 2.0f) / detail;
                float away[16], least = 1e6f;
                for (int i = 0; i < count; ++i) least = juce::jmin (least, away[i] = bones[i].distance (midX, midY));
                const float palmAway = palm.distance (midX, midY);
                least = juce::jmin (least, palmAway);
                if (least > haze + halfway * 1.2f + blend) continue;
                Bone near8[16];
                int nearby = 0;
                const bool nearPalm = palmAway < least + halfway * 2.4f + blend * 2;
                for (int i = 0; i < count; ++i)
                    if (away[i] < least + halfway * 2.4f + blend * 2) near8[nearby++] = bones[i];

                const auto distance = [&] (float x, float y)
                {
                    float d = nearPalm ? palm.distance (x, y) : 1e6f;
                    for (int i = 0; i < nearby; ++i)
                    {
                        const float other = near8[i].distance (x, y);
                        const float mix = juce::jmax (0.0f, blend - std::abs (d - other)) / blend;
                        d = juce::jmin (d, other) - mix * mix * blend * 0.25f;
                    }
                    return d;
                };

                for (int col = left8; col < juce::jmin (w, left8 + square); ++col)
                {
                    const float x = area.getX() + ((float) col + 0.5f) / detail;
                    float above = distance (x, area.getY() + ((float) top8 - 0.5f) / detail);
                    for (int row = top8; row < juce::jmin (h, top8 + square); ++row)
                    {
                        const float y = area.getY() + ((float) row + 0.5f) / detail, d = distance (x, y);
                        const float slope = juce::jlimit (-1.0f, 1.0f, (above - d) * detail);       // edges facing the notes catch more light
                        above = d;
                        if (d > haze) continue;

                        const float down = juce::jlimit (0.0f, 1.0f, (y - fadeFrom) / fadeLength), fade = 1 - down * down * (3 - 2 * down);
                        const float cover = juce::jlimit (0.0f, 1.0f, 0.5f - d * detail);           // part of the dot that is inside
                        const float inside = juce::jmax (0.0f, -d), outside = juce::jmax (0.0f, d);
                        float light = v.glow ? (1 - cover) * 0.34f * std::exp (-outside / 3.4f) * (1 - outside / haze) : 0.0f;
                        if (cover > 0)
                        {
                            light += cover * (0.12f + (0.46f + 0.34f * slope) * std::exp (-inside / (u * 0.2f)) + 0.17f * std::exp (-inside / (u * 0.75f)));
                            for (int f = 1; f <= 5; ++f)
                                if (t[f].press > 0.02f)
                                {
                                    const float ax = x - t[f].x, ay = y - t[f].y, far2 = (ax * ax + ay * ay) / (u * u * 5);
                                    if (far2 < 6) light += cover * t[f].press * 0.4f * std::exp (-far2);
                                }
                        }

                        // a faint nail near the end of each finger
                        if (cover > 0)
                            for (int f = 1; f <= 5; ++f)
                            {
                                const float nx = x - nail[f].x, ny = y - nail[f].y;
                                if (nx * nx + ny * ny > u * u) continue;
                                const float along = (nx * lie[f].x + ny * lie[f].y) / (u * 0.72f), across = (nx * lie[f].y - ny * lie[f].x) / (u * 0.5f);
                                const float edge = 1 - std::sqrt (along * along + across * across);
                                if (edge > 0) light += juce::jmin (1.0f, edge * 5) * (0.15f + 0.2f * juce::jmax (0.0f, 1 - edge * 3.5f)) * (1 - t[f].shown);
                            }

                        // the body darkens what is behind it, and the light is added on top
                        light = juce::jmin (1.0f, light) * fade;
                        const float body = 0.68f * cover * fade, alpha = body + light * (1 - body);
                        const auto part = [&] (float c) { return (juce::uint8) (255 * juce::jmin (alpha, light * c)); };
                        reinterpret_cast<juce::PixelARGB*> (data.getPixelPointer (col, row))->setARGB ((juce::uint8) (255 * alpha), part (red), part (green), part (blue));
                    }
                }
            }
    }

    void drawTips (juce::Graphics& g, const View& v, juce::Colour colour) const
    {
        const float r = juce::jlimit (7.5f, 11.0f, Size (v).thick * 0.85f);
        g.setFont (juce::FontOptions (r * 1.45f));
        for (int f = 1; f <= 5; ++f)
        {
            const auto& t = pose.tip[f];
            if (t.shown < 0.03f) continue;
            const juce::Point<float> centre (t.x, t.y);
            if (v.glow)
            {
                juce::ColourGradient light (colour.withAlpha (0.55f * t.shown), centre, colour.withAlpha (0.0f), centre.translated (r * 2.4f, 0), true);
                g.setGradientFill (light);
                g.fillEllipse (juce::Rectangle<float> (r * 4.8f, r * 4.8f).withCentre (centre));
            }
            const auto dot = juce::Rectangle<float> (r * 2, r * 2).withCentre (centre);
            g.setColour (colour.interpolatedWith (juce::Colours::white, 0.25f + 0.3f * t.press).withAlpha (t.shown));
            g.fillEllipse (dot);
            g.setColour (juce::Colour (0xff101014).withAlpha (t.shown));
            g.drawText (juce::String (f), dot, juce::Justification::centred, false);
        }
    }

    static constexpr float detail = 1.0f;       // picture dots for each point on the screen
    Pose pose, drawn;                           // now, and in the picture
    juce::Colour lastColour;
    bool lastGlow = false;
    juce::Image image;
    juce::Rectangle<float> area, lastKeyboard;
    float lastWhite = 0;
    double lastDrawn = 0;
};
