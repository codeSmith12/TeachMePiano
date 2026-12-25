// Draws see-through hands over the keyboard that glide to the next notes, with numbered fingertips.
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "Song.h"

class HandOverlay
{
public:
    // room the hands need below the keys, given the height for notes, keys and hands together
    static float spaceFor (float height) { return juce::jlimit (56.0f, 160.0f, height * 0.265f); }

    // Wider keys than this would need a bigger hand than there is room for.
    static float widestKey (float space) { return space * 0.27f; }

    struct View
    {
        juce::Rectangle<float> keyboard;
        const juce::Rectangle<float>* key;      // where each of the 128 pitches is; empty if not shown
        float white, space;                     // width of a white key, room below the keys
        double now, beatsPerSecond;
        bool playing, glow;
        bool mayWait = false;                   // on a fast screen, each hand gets a new picture every second frame
    };

    // chords: the ones to show the hand at, normally song.chords[hand]
    void draw (juce::Graphics& g, const Song& song, const std::vector<Chord>& chords, int hand, const View& v, juce::Colour colour)
    {
        const double clock = juce::Time::getMillisecondCounterHiRes() * 0.001;
        const float seconds = (float) (clock - lastDrawn);
        lastDrawn = clock;

        double travel = 1;
        const int index = chordFor (chords, v, travel);
        if (index < 0) return;
        const auto& chord = chords[(size_t) index];

        const bool moved = v.white != lastWhite || v.keyboard != lastKeyboard;
        Pose target;
        if (! findPose (target, song, chord, hand, v, moved || seconds > 0.3f)) return;

        // Glide there. Fast passages move faster, so that the hand still arrives in time. After a
        // change of song or window size, or if it was not being drawn, it starts in place.
        const bool jump = seconds > 0.3f || moved;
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

        if (jump) { pose.palm = target.palm; pose.shape = target.shape; }
        else
        {
            glide (pose.palm.x, pose.palm.speedX, target.palm.x, time, seconds);
            glide (pose.palm.y, pose.palm.speedY, target.palm.y, time, seconds);
            glide (pose.shape.x, pose.shape.speedX, target.shape.x, time, seconds);
            glide (pose.shape.y, pose.shape.speedY, target.shape.y, time, seconds);
        }

        bool same = ! jump && colour == lastColour && v.glow == lastGlow;
        same = same && std::abs (pose.palm.x - drawn.palm.x) < 0.05f && std::abs (pose.palm.y - drawn.palm.y) < 0.05f && std::abs (pose.shape.x - drawn.shape.x) < 0.0005f && std::abs (pose.shape.y - drawn.shape.y) < 0.02f;
        for (int f = 1; f <= 5; ++f)
            same = same && std::abs (pose.tip[f].x - drawn.tip[f].x) < 0.05f && std::abs (pose.tip[f].y - drawn.tip[f].y) < 0.05f
                        && std::abs (pose.tip[f].press - drawn.tip[f].press) < 0.01f;
        if (! same && ! jump && v.mayWait && ! waited && image.isValid()) waited = true;     // never twice in a row
        else if (! same)
        {
            waited = false;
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

    // for testing: how much of its length a finger is using, and how far its end is from where it should be
    std::pair<float, float> getReach (int finger, int hand, const View& v) const
    {
        const Frame h (pose, Size (v), hand);
        const auto root = h.root (finger), end = h.end (finger, getTip (finger));
        return { end.getDistanceFrom (root) / h.size.finger (finger), end.getDistanceFrom (getTip (finger)) };
    }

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
    struct Pose { Tip tip[6], palm, shape; };       // tip 1 is the thumb; palm: the middle of the knuckles; shape: x is the turn of the wrist, y the space between knuckles

    // The hand's measurements, in the proportions of a real one. The lengths never change.
    struct Size
    {
        float thick;                // half the width of a finger
        explicit Size (const View& v) : thick (juce::jmax (4.0f, juce::jmin (v.white * 0.33f, v.space * 0.09f))) {}
        float finger (int f) const   { static constexpr float part[6] { 0, 8.6f, 10.2f, 11.2f, 10.4f, 8.5f }; return thick * part[f]; }
        float knuckle (int f) const  { static constexpr float part[6] { 0, 4.6f, 0.5f, 0, 0.4f, 1.5f }; return thick * part[f]; }       // how far below the middle one
        static float fan (int f)     { static constexpr float angle[6] { 0, -0.9f, -0.14f, -0.02f, 0.11f, 0.27f }; return angle[f]; }  // which way each points at rest
    };

    // Turns the hand's own directions into places on the screen.
    struct Frame
    {
        Size size;
        juce::Point<float> palm, side, up;      // side: towards the little finger; up: towards the fingertips
        float spread;
        Frame (const Pose& p, const Size& s, int hand) : Frame (s, hand, p.palm.x, p.palm.y, p.shape.x, p.shape.y) {}
        Frame (const Size& s, int hand, float x, float y, float turn, float knuckles) : size (s), palm (x, y), spread (knuckles)
        {
            const float c = std::cos (turn), n = std::sin (turn), dir = hand == 0 ? 1.0f : -1.0f;
            side = { dir * c, dir * n };
            up = { n, -c };
        }
        juce::Point<float> at (float across, float below) const { return palm + side * across - up * below; }
        juce::Point<float> root (int f) const
        {
            return f == 1 ? at (-1.5f * spread - size.thick * 0.1f, size.knuckle (1)) : at (((float) f - 3.5f) * spread, size.knuckle (f));
        }
        float angle (int f, juce::Point<float> tip) const       // 0 is straight ahead, more is towards the little finger
        {
            const auto v = tip - root (f);
            return std::atan2 (v.x * side.x + v.y * side.y, v.x * up.x + v.y * up.y);
        }
        juce::Point<float> along (int f, float direction, float length) const
        {
            return root (f) + side * (std::sin (direction) * length) + up * (std::cos (direction) * length);
        }
        // where the finger ends if it reaches for this: never further than its length
        juce::Point<float> end (int f, juce::Point<float> tip) const
        {
            const auto from = root (f);
            const float away = tip.getDistanceFrom (from), most = size.finger (f);
            return away <= most ? tip : from + (tip - from) * (most / away);
        }
    };

    // How awkward it is to play these keys with the hand like this. Out of reach costs by far the most.
    static float strain (const Pose& p, const Frame& h, float turn, const View& v)
    {
        const float u = h.size.thick, bottom = v.keyboard.getBottom();
        float cost = 1.6f * turn * turn + 0.5f * juce::square (h.spread / u - 2.4f);
        // the hand moves further in to play black keys
        float inwards = 0;
        for (int f = 1; f <= 5; ++f)
            if (p.tip[f].used) inwards = juce::jmax (inwards, v.keyboard.getY() + v.keyboard.getHeight() * (f == 1 ? 0.88f : 0.7f) - p.tip[f].y);
        const float high = (bottom + u * 1.5f - inwards - h.palm.y) / u, low = (h.palm.y - bottom - v.space * 0.62f) / u;
        cost += 0.25f * juce::square (juce::jmax (0.0f, high)) + 6 * juce::square (juce::jmax (0.0f, high - 1.2f)) + 0.25f * juce::square (juce::jmax (0.0f, low));
        for (int f = 1; f <= 5; ++f)
        {
            if (! p.tip[f].used) continue;
            const juce::Point<float> tip (p.tip[f].x, p.tip[f].y);
            const float reach = tip.getDistanceFrom (h.root (f)) / h.size.finger (f);
            const float bend = std::abs (h.angle (f, tip) - Size::fan (f)), free = f == 1 ? 0.5f : 0.3f;
            // a key that is a little too far is worth a stretch, but the hand is not bent out of shape for a hopeless one
            const float missing = juce::jmax (0.0f, reach - 0.985f);
            cost += (reach < 0.8f ? 0.8f : 1.5f) * juce::square (juce::jmin (1.0f, reach) - 0.8f) + (missing < 0.1f ? 900 * missing * missing : 9 + 35 * (missing - 0.1f)) + 12 * juce::square (juce::jmax (0.0f, 0.4f - reach))
                  + 0.8f * bend * bend + 8 * juce::square (juce::jmax (0.0f, bend - free)) + 60 * juce::square (juce::jmax (0.0f, bend - 0.75f));
        }
        return cost;
    }

    // Where the hand goes for a chord. The places of the keys are given; this looks for the palm position,
    // turn of the wrist and spread of the knuckles that reach them most comfortably.
    bool findPose (Pose& p, const Song& song, const Chord& chord, int hand, const View& v, bool fresh)
    {
        const float top = v.keyboard.getY(), height = v.keyboard.getHeight();
        const bool now = chord.start <= v.now + 0.02 && v.now < chord.end;
        const Size s (v);
        juce::uint64 keys = 0;
        // with black and white keys together, the white ones are played further in and the black ones nearer their front
        bool black = false, white = false;
        for (auto i : chord.notes) (isBlackKey (song.notes[i].pitch) ? black : white) = true;
        const bool mixed = black && white;
        for (auto i : chord.notes)
        {
            const auto& n = song.notes[i];
            const auto& k = v.key[n.pitch];
            if (n.finger < 1 || n.finger > 5 || k.isEmpty()) continue;
            auto& t = p.tip[n.finger];
            t.x = k.getCentreX();
            t.y = top + height * (isBlackKey (n.pitch) ? (mixed ? 0.52f : 0.44f) : n.finger == 1 ? (mixed ? 0.8f : 0.88f) : mixed ? 0.66f : 0.7f);
            t.shown = 1;
            t.used = true;
            keys |= (juce::uint64) (n.pitch + 1) << (8 * (n.finger - 1));
        }
        if (keys == 0) return false;

        if (fresh || keys != solvedKeys)
        {
            float at[4] {}, count = 0;      // palm x and y, turn, spread
            at[3] = s.thick * 2.4f;
            for (int f = 1; f <= 5; ++f)
                if (p.tip[f].used)
                {
                    const Frame h (s, hand, 0, 0, 0, at[3]);
                    const auto rest = h.along (f, Size::fan (f), s.finger (f) * 0.8f);
                    at[0] += p.tip[f].x - rest.x;
                    at[1] += p.tip[f].y - rest.y;
                    ++count;
                }
            at[0] /= count;
            at[1] /= count;
            const float before = solved.palm.x;
            const auto cost = [&]
            {
                // staying where it was is a little easier, so that the fingers do the small moves
                const float moved = fresh ? 0.0f : juce::jmin (3.0f, std::abs (at[0] - before) / v.white);
                return strain (p, Frame (s, hand, at[0], at[1], at[2], at[3]), at[2], v) + 0.02f * moved * moved;
            };
            // try from three turns of the wrist and keep the best, as one alone can get stuck
            const float startX = at[0], startY = at[1];
            float found[4] {}, least = 1e12f;
            for (float turn : { 0.0f, -0.25f, 0.25f })
            {
                at[0] = startX; at[1] = startY; at[2] = turn; at[3] = s.thick * 2.4f;
                float step[4] { v.white, v.white, 0.2f, s.thick * 0.3f }, best = cost();
                for (int round = 0; round < 60; ++round)
                {
                    bool better = false;
                    for (int i = 0; i < 4; ++i)
                        for (float way : { 1.0f, -1.0f })
                        {
                            const float was = at[i];
                            at[i] += way * step[i];
                            at[2] = juce::jlimit (-0.45f, 0.45f, at[2]);
                            at[3] = juce::jlimit (s.thick * 2.2f, s.thick * 3.0f, at[3]);
                            const float c = cost();
                            if (c < best) { best = c; better = true; break; }
                            at[i] = was;
                        }
                    if (! better) for (auto& d : step) d *= 0.5f;
                    if (step[0] < 0.1f) break;
                }
                if (best < least) { least = best; std::copy (at, at + 4, found); }
            }
            solved.palm.x = found[0];
            solved.palm.y = found[1];
            solved.shape.x = found[2];
            solved.shape.y = found[3];
            solvedKeys = keys;
        }
        p.palm = solved.palm;
        p.shape = solved.shape;

        // The fingers not in use curl a little, and lean the same way as those beside them.
        const Frame h (p, s, hand);
        float lean[6] {};
        for (int f = 1; f <= 5; ++f)
            if (p.tip[f].used) lean[f] = h.angle (f, { p.tip[f].x, p.tip[f].y }) - Size::fan (f);
        for (int f = 1; f <= 5; ++f)
        {
            auto& t = p.tip[f];
            if (t.used)
            {
                t.press = now ? 1.0f : 0.0f;
                if (! now) t.y -= height * 0.02f;
                continue;
            }
            float angle = Size::fan (f);
            if (f > 1)
            {
                int below = f - 1, above = f + 1;
                while (below > 1 && ! p.tip[below].used) --below;
                while (above < 6 && ! p.tip[above].used) ++above;
                const bool a = below > 1, b = above < 6;
                angle += a && b ? lean[below] + (lean[above] - lean[below]) * (float) (f - below) / (float) (above - below)
                       : a ? lean[below] * 0.5f : b ? lean[above] * 0.5f : 0.0f;
            }
            float length = s.finger (f) * (f == 1 ? 0.88f : 0.8f);
            auto tip = h.along (f, angle, length);
            const float highest = top + height * 0.14f;
            if (tip.y < highest && f > 1)
            {
                const auto from = h.root (f);
                tip = from + (tip - from) * juce::jlimit (0.45f, 1.0f, (from.y - highest) / juce::jmax (1.0f, from.y - tip.y));
            }
            t.x = tip.x;
            t.y = tip.y;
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
        const Frame frame (pose, Size (v), hand);
        const float u = frame.size.thick, bottom = v.keyboard.getBottom();
        const auto spot = [&] (float across, float below) { return frame.at (across * u, below * u); };
        P end[6];
        for (int f = 1; f <= 5; ++f) end[f] = frame.end (f, { t[f].x, t[f].y });
        const float half = 1.5f * frame.spread / u;
        const Palm palm { { spot (-half - 0.05f, 1.05f), spot (half + 0.02f, 2.05f), spot (2.75f, 9.4f), spot (2.6f, 24), spot (-2.4f, 24), spot (-2.4f, 9.8f) }, u * 0.95f };

        Bone bones[16];
        int count = 0;
        static constexpr float size[6] { 0, 1.1f, 1.0f, 1.04f, 1.0f, 0.86f };
        for (int f = 2; f <= 5; ++f)
        {
            const auto root = frame.root (f) - frame.up * (u * 0.4f);
            // one smooth taper from knuckle to tip
            bones[count++] = { root, end[f], u * size[f] * 1.1f, u * size[f] * 0.88f };
        }
        const P base = frame.root (1);
        bones[count++] = { spot (-0.8f, 7.2f), base, u * 1.8f, u * 1.45f };
        bones[count++] = { base, end[1], u * 1.45f, u * 0.95f };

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
        left = juce::jmin (left, pose.palm.x - u * 9);
        right = juce::jmax (right, pose.palm.x + u * 9);
        area = { std::floor (left - margin), std::floor (top - margin), std::ceil (right - left + margin * 2), 0 };
        area.setBottom (bottom + v.space);
        const int w = juce::jlimit (1, 1600, (int) (area.getWidth() * detail)), h = juce::jlimit (1, 600, (int) (area.getHeight() * detail));
        if (image.getWidth() < w || image.getHeight() < h || image.getWidth() > w + 200)
            image = juce::Image (juce::Image::ARGB, w + 60, h + 20, true, juce::SoftwareImageType());
        else
            image.clear (image.getBounds());

        const float red = colour.getFloatRed(), green = colour.getFloatGreen(), blue = colour.getFloatBlue();
        const float blend = u * 0.8f, fadeFrom = pose.palm.y + u * 4.0f, fadeLength = juce::jmax (10.0f, juce::jmin (u * 9, bottom + v.space - fadeFrom));
        juce::Image::BitmapData data (image, 0, 0, w, h, juce::Image::BitmapData::writeOnly);

        P nail[6], lie[6];                      // the middle of each nail, and the way the finger points
        for (int f = 1; f <= 5; ++f)
        {
            const P tip = end[f];
            const P from = frame.root (f);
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
    Pose solved;                                // the palm for the latest chord
    juce::uint64 solvedKeys = 0;                // that chord: a pitch for each finger
    Pose pose, drawn;                           // now, and in the picture
    juce::Colour lastColour;
    bool lastGlow = false, waited = false;
    juce::Image image;
    juce::Rectangle<float> area, lastKeyboard;
    float lastWhite = 0;
    double lastDrawn = 0;
};
