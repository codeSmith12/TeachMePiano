// How buttons, sliders and icons are drawn. The colours come from the theme.
// A button's kind is a property: "quiet" (only its text until you point at it), "tab" (a name under the song's map, "looped" if it is on the loop), or none.
// "icon" gives it a picture, "iconOnly" hides its text, and "opens" shows that it opens a small panel.
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

class AppLook : public juce::LookAndFeel_V4
{
public:
    AppLook()
    {
       #if JUCE_WINDOWS
        setDefaultSansSerifTypefaceName ("Segoe UI");
       #elif JUCE_MAC
        setDefaultSansSerifTypefaceName ("Helvetica Neue");         // about as wide, so names fit their buttons there too
       #endif
    }

    static juce::Path icon (const juce::String& name, juce::Rectangle<float> r)
    {
        juce::Path p;
        if (name == "play") p.addTriangle (0.18f, 0.08f, 0.18f, 0.92f, 0.92f, 0.5f);
        else if (name == "record") p.addEllipse (0.12f, 0.12f, 0.76f, 0.76f);
        else if (name == "stop") p.addRoundedRectangle (0.14f, 0.14f, 0.72f, 0.72f, 0.1f);
        else if (name == "restart")
        {
            p.addRoundedRectangle (0.08f, 0.12f, 0.14f, 0.76f, 0.04f);
            p.addTriangle (0.92f, 0.1f, 0.92f, 0.9f, 0.3f, 0.5f);
        }
        else if (name == "sound" || name == "muted")
        {
            p.startNewSubPath (0.0f, 0.34f); p.lineTo (0.2f, 0.34f); p.lineTo (0.48f, 0.08f); p.lineTo (0.48f, 0.92f); p.lineTo (0.2f, 0.66f); p.lineTo (0.0f, 0.66f); p.closeSubPath();
            juce::Path lines, thick;
            if (name == "muted")
            {
                lines.startNewSubPath (0.64f, 0.34f); lines.lineTo (0.98f, 0.68f);
                lines.startNewSubPath (0.98f, 0.34f); lines.lineTo (0.64f, 0.68f);
            }
            else
            {
                lines.addCentredArc (0.5f, 0.5f, 0.2f, 0.2f, 0, 0.7f, 2.44f, true);
                lines.addCentredArc (0.5f, 0.5f, 0.42f, 0.42f, 0, 0.7f, 2.44f, true);
            }
            juce::PathStrokeType (0.1f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded).createStrokedPath (thick, lines);
            p.addPath (thick);
        }
        else if (name == "notes")       // a page with lines
        {
            p.addRoundedRectangle (0.12f, 0.04f, 0.76f, 0.92f, 0.1f);
            for (float y : { 0.25f, 0.46f, 0.67f }) p.addRectangle (0.28f, y, y > 0.6f ? 0.26f : 0.44f, 0.09f);
            p.setUsingNonZeroWinding (false);
        }
        else if (name == "metronome")
        {
            p.startNewSubPath (0.36f, 0.06f); p.lineTo (0.64f, 0.06f); p.lineTo (0.86f, 0.94f); p.lineTo (0.14f, 0.94f); p.closeSubPath();
            juce::Path inside;
            inside.startNewSubPath (0.43f, 0.18f); inside.lineTo (0.57f, 0.18f); inside.lineTo (0.69f, 0.66f); inside.lineTo (0.31f, 0.66f); inside.closeSubPath();
            p.addPath (inside);
            p.setUsingNonZeroWinding (false);
            juce::Path arm;
            arm.addLineSegment ({ 0.5f, 0.68f, 0.92f, 0.16f }, 0.08f);
            p.addPath (arm);
        }
        else if (name == "settings")
        {
            juce::Path ring, outline;
            ring.addEllipse (0.225f, 0.225f, 0.55f, 0.55f);
            juce::PathStrokeType (0.13f).createStrokedPath (outline, ring);
            for (int i = 0; i < 8; ++i)
            {
                juce::Path tooth;
                tooth.addRoundedRectangle (0.42f, 0.03f, 0.16f, 0.17f, 0.03f);
                p.addPath (tooth, juce::AffineTransform::rotation ((float) i * juce::MathConstants<float>::pi / 4, 0.5f, 0.5f));
            }
            p.addPath (outline);
        }
        p.applyTransform (juce::AffineTransform::scale (r.getWidth(), r.getHeight()).translated (r.getX(), r.getY()));
        return p;
    }

    void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour& colour, bool over, bool down) override
    {
        const auto kind = b.getProperties()["kind"].toString();
        const auto text = b.findColour (juce::TextButton::textColourOffId);
        const bool on = b.getToggleState();
        auto fill = colour;
        if (kind == "tab") fill = text.withAlpha ((over ? 0.08f : 0.0f) + (b.getProperties()["looped"] ? 0.09f : 0.0f));
        else if (kind == "quiet") fill = on ? colour.withMultipliedAlpha (0.55f) : text.withAlpha (down ? 0.16f : over ? 0.09f : 0.0f);
        else
        {
            if (! on) fill = colour.interpolatedWith (text, 0.075f);
            if (over || down) fill = fill.interpolatedWith (text, down ? 0.16f : 0.07f);
        }
        if (! b.isEnabled()) fill = fill.withMultipliedAlpha (0.45f);
        const auto r = b.getLocalBounds().toFloat().reduced (0.5f);
        const bool left = b.isConnectedOnLeft(), right = b.isConnectedOnRight();
        juce::Path p;
        const float corner = kind == "tab" ? 3.0f : 7.0f;
        p.addRoundedRectangle (r.getX() - (left ? 0.5f : 0), r.getY(), r.getWidth() + (left ? 0.5f : 0), r.getHeight(), corner, corner, ! left, ! right, ! left, ! right);
        g.setColour (fill);
        g.fillPath (p);
    }

    juce::Font getTextButtonFont (juce::TextButton& b, int height) override
    {
        if (b.getProperties()["kind"].toString() == "tab") return juce::FontOptions (14.0f);
        return juce::FontOptions (juce::jmin (16.5f, (float) height * 0.62f));
    }

    void drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool) override
    {
        const auto& props = b.getProperties();
        const auto kind = props["kind"].toString();
        auto colour = b.findColour (b.getToggleState() ? juce::TextButton::textColourOnId : juce::TextButton::textColourOffId);
        if (kind == "tab" && ! b.getToggleState()) colour = b.findColour (juce::ToggleButton::tickDisabledColourId);
        g.setColour (colour.withMultipliedAlpha (b.isEnabled() ? 1.0f : 0.45f));
        const auto font = getTextButtonFont (b, b.getHeight());
        g.setFont (font);
        auto r = b.getLocalBounds().toFloat();
        const auto name = props["icon"].toString();
        const float size = juce::jmin (15.0f, r.getHeight() * 0.5f);
        if (props["iconOnly"]) return g.fillPath (icon (name, juce::Rectangle<float> (size + 1, size + 1).withCentre (r.getCentre())));
        if (kind == "tab")
        {
            // a part of the song with little room shows only as a gap in the map; its name is in the tooltip
            auto label = b.getButtonText();
            if (juce::GlyphArrangement::getStringWidth (font, label) > r.getWidth() - 6 && label.startsWith ("Bars ")) label = label.substring (5);
            if (r.getWidth() >= 30) g.drawFittedText (label, r.reduced (3, 0).toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);
            return;
        }
        const float width = juce::GlyphArrangement::getStringWidth (font, b.getButtonText());
        if (name.isNotEmpty())
        {
            const float all = size + 7 + width;
            r = r.withSizeKeepingCentre (juce::jmin (all, r.getWidth()), r.getHeight());
            g.fillPath (icon (name, r.removeFromLeft (size).withSizeKeepingCentre (size, size)));
            r.removeFromLeft (7);
            return g.drawText (b.getButtonText(), r.expanded (2, 0), juce::Justification::centredLeft, false);
        }
        if (props["opens"])
        {
            r = r.withSizeKeepingCentre (juce::jmin (width + 15, r.getWidth()), r.getHeight());
            juce::Path arrow;
            const auto c = r.removeFromRight (9).getCentre();
            arrow.startNewSubPath (c.x - 4, c.y - 1.5f); arrow.lineTo (c.x, c.y + 2.5f); arrow.lineTo (c.x + 4, c.y - 1.5f);
            g.strokePath (arrow, juce::PathStrokeType (1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            return g.drawText (b.getButtonText(), r.expanded (1, 0), juce::Justification::centredLeft, false);
        }
        g.drawFittedText (b.getButtonText(), r.reduced (6, 0).toNearestInt(), juce::Justification::centred, 1, 0.75f);
    }

    // only the number, without a box around it
    juce::Label* createSliderTextBox (juce::Slider& s) override
    {
        auto* l = LookAndFeel_V4::createSliderTextBox (s);
        l->setColour (juce::Label::outlineColourId, juce::Colours::transparentBlack);
        l->setColour (juce::Label::backgroundColourId, juce::Colours::transparentBlack);
        l->setFont (juce::FontOptions (15.0f));
        return l;
    }

    int getSliderThumbRadius (juce::Slider&) override { return 7; }

    void drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float at, float low, float high, juce::Slider::SliderStyle style, juce::Slider& s) override
    {
        if (! s.isHorizontal() || s.isBar()) return LookAndFeel_V4::drawLinearSlider (g, x, y, w, h, at, low, high, style, s);
        const bool two = style == juce::Slider::TwoValueHorizontal;
        const float mid = (float) y + (float) h * 0.5f, from = two ? low : (float) x, to = two ? high : at;
        g.setColour (s.findColour (juce::Slider::backgroundColourId).interpolatedWith (s.findColour (juce::Slider::textBoxTextColourId), 0.14f));
        g.fillRoundedRectangle ((float) x, mid - 2, (float) w, 4, 2);
        g.setColour (s.findColour (juce::Slider::trackColourId));
        g.fillRoundedRectangle (from, mid - 2, juce::jmax (0.0f, to - from), 4, 2);
        g.setColour (s.findColour (juce::Slider::textBoxTextColourId));
        if (two) g.fillEllipse (juce::Rectangle<float> (13, 13).withCentre ({ from, mid }));
        g.fillEllipse (juce::Rectangle<float> (13, 13).withCentre ({ to, mid }));
    }
};

// A small panel under a button, for what you need now and then. It never stops you from playing.
class Popover : public juce::Component
{
public:
    struct Row { std::function<juce::String()> caption; std::vector<juce::Component*> items; };

    // theme: the panel's colour and the colour of the captions
    std::function<std::pair<juce::Colour, juce::Colour>()> colours;

    void addRow (std::function<juce::String()> caption, std::vector<juce::Component*> items)
    {
        for (auto* i : items) addChildComponent (i);
        rows.push_back ({ std::move (caption), std::move (items) });
    }

    // Under its button, or as far left as it takes to fit the window.
    void openUnder (const juce::Component& button)
    {
        layOut();
        const auto at = button.getBounds();
        setTopLeftPosition (juce::jlimit (8, juce::jmax (8, getParentWidth() - getWidth() - 8), at.getX()), at.getBottom() + 6);
        setVisible (true);
        toFront (false);
    }

    void layOut()
    {
        int y = 12;
        for (auto& row : rows)
        {
            std::vector<juce::Component*> used;
            for (auto* i : row.items) if (i->isVisible()) used.push_back (i);
            if (used.empty()) continue;
            y += 20;
            const int gap = 8, w = (width - 28 - gap * ((int) used.size() - 1)) / (int) used.size();
            for (size_t i = 0; i < used.size(); ++i) used[i]->setBounds (14 + (int) i * (w + gap), y, w, 30);
            y += 30 + 12;
        }
        setSize (width, y);
    }

    void paint (juce::Graphics& g) override
    {
        const auto [back, dim] = colours();
        const auto r = getLocalBounds().toFloat().reduced (0.5f);
        g.setColour (back);
        g.fillRoundedRectangle (r, 10);
        g.setColour (dim.withAlpha (0.35f));
        g.drawRoundedRectangle (r, 10, 1);
        g.setColour (dim);
        g.setFont (juce::FontOptions (14.0f));
        for (auto& row : rows)
            for (auto* i : row.items)
                if (i->isVisible())
                {
                    g.drawText (row.caption(), 14, i->getY() - 21, width - 28, 18, juce::Justification::centredLeft);
                    break;
                }
    }

private:
    static constexpr int width = 320;
    std::vector<Row> rows;
};
