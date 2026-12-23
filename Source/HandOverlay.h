// Draws a simple hand over the keyboard, with numbered fingertips on the notes to play.
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "Song.h"

struct HandOverlay
{
    static constexpr int space = 56;                    // room it needs below the keys

    juce::Rectangle<float> keyboard;
    const juce::Rectangle<float>* key = nullptr;        // where each of the 128 pitches is; empty if not shown
    float white = 0;                                    // width of a white key

    // the chord being played now, or else the next one coming
    static const Chord* chordAt (const std::vector<Chord>& chords, double now)
    {
        const Chord* last = nullptr;
        for (auto& c : chords)
        {
            if (c.start > now + 0.02) return last != nullptr && now < last->end ? last : &c;
            last = &c;
        }
        return last;
    }

    void draw (juce::Graphics& g, const Song& song, int hand, double now, juce::Colour colour) const
    {
        const auto* chord = chordAt (song.chords[hand], now);
        if (chord == nullptr) return;

        struct Tip { float x = 0, y = 0; bool used = false; } tip[6];
        for (auto i : chord->notes)
        {
            const auto& n = song.notes[i];
            const auto& k = key[n.pitch];
            if (n.finger > 0 && ! k.isEmpty())
                tip[n.finger] = { k.getCentreX(), keyboard.getY() + keyboard.getHeight() * (isBlackKey (n.pitch) ? 0.45f : 0.78f), true };
        }

        // place the resting fingers around the ones in use
        const float dir = hand == 0 ? 1.0f : -1.0f;
        const auto inUse = [&] (int from, int step) { int f = from; while (f >= 1 && f <= 5 && ! tip[f].used) f += step; return f >= 1 && f <= 5 ? f : 0; };
        bool any = false;
        for (int f = 1; f <= 5; ++f) any = any || tip[f].used;
        if (! any) return;
        for (int f = 1; f <= 5; ++f)
        {
            if (tip[f].used) continue;
            const int below = inUse (f, -1), above = inUse (f, 1);
            tip[f].x = below && above ? tip[below].x + (tip[above].x - tip[below].x) * (float) (f - below) / (float) (above - below)
                     : below ? tip[below].x + dir * white * (float) (f - below)
                             : tip[above].x - dir * white * (float) (above - f);
            tip[f].y = keyboard.getY() + keyboard.getHeight() * 0.9f;
        }

        const float middle = (tip[2].x + tip[3].x + tip[4].x) / 3, palm = keyboard.getBottom() + 28;
        const float wide = juce::jmax (white * 2.6f, std::abs (tip[5].x - tip[2].x) * 0.8f), thick = juce::jlimit (6.0f, 16.0f, white * 0.55f);
        const auto skin = colour.withMultipliedSaturation (0.55f).withMultipliedBrightness (0.9f);

        juce::Path fingers, shape;
        for (int f = 1; f <= 5; ++f)
        {
            fingers.clear();
            fingers.startNewSubPath (f == 1 ? middle - dir * wide * 0.55f : middle + ((float) f - 3.5f) * dir * wide / 3.2f, f == 1 ? palm + 8 : palm);
            fingers.lineTo (tip[f].x, tip[f].y);
            juce::Path outline;
            juce::PathStrokeType (f == 1 ? thick * 1.2f : thick, juce::PathStrokeType::curved, juce::PathStrokeType::rounded).createStrokedPath (outline, fingers);
            shape.addPath (outline);
        }
        shape.addRoundedRectangle (middle - wide / 2, palm - 5, wide, 26, 10);
        shape.setUsingNonZeroWinding (true);
        g.setColour (skin.withAlpha (0.8f));
        g.fillPath (shape);

        const float r = juce::jmax (8.0f, thick * 0.75f);
        g.setFont (juce::FontOptions (13.0f));
        for (int f = 1; f <= 5; ++f)
        {
            if (! tip[f].used) continue;
            const juce::Rectangle<float> dot (tip[f].x - r, tip[f].y - r, r * 2, r * 2);
            g.setColour (colour);
            g.fillEllipse (dot);
            g.setColour (juce::Colour (0xff101014));
            g.drawEllipse (dot, 1);
            g.drawText (juce::String (f), dot, juce::Justification::centred);
        }
    }
};
