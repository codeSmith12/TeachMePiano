#include "Engine.h"
#include <cstdio>
using namespace juce;
int bad = 0;
int main()
{
    ScopedJuceInitialiser_GUI gui;
    Slider s { Slider::TwoValueHorizontal, Slider::NoTextBox };
    s.setBounds (0, 0, 226, 24); s.setRange (1, 127, 1); s.setMinAndMaxValues (1, 127, dontSendNotification);
    s.setTextBoxIsEditable (false); s.setWantsKeyboardFocus (false); s.setMouseClickGrabsKeyboardFocus (false);
    Component& c = s;
    auto drag = [&] (const char* what, int from, int to, int lo, int hi)
    {
        const float a = s.getPositionOfValue (from), b = s.getPositionOfValue (to);
        auto ev = [&] (float x, bool moved) { return MouseEvent (Desktop::getInstance().getMainMouseSource(), { x, 12 }, ModifierKeys::leftButtonModifier, 0, 0, 0, 0, 0, &c, &c, Time::getCurrentTime(), { a, 12 }, Time::getCurrentTime(), 1, moved); };
        c.mouseDown (ev (a, false)); for (int i = 1; i <= 5; ++i) c.mouseDrag (ev (a + (b - a) * i / 5, true)); c.mouseUp (ev (b, true));
        const bool ok = std::abs (s.getMinValue() - lo) <= 1 && std::abs (s.getMaxValue() - hi) <= 1; bad += ! ok;
        std::printf ("%s  %-40s %d to %d\n", ok ? "PASS" : "FAIL", what, (int) s.getMinValue(), (int) s.getMaxValue());
    };
    drag ("left handle up to 50", 1, 50, 50, 127);
    drag ("right handle down to 110", 127, 110, 50, 110);
    drag ("left handle back down to 30", 50, 30, 30, 110);
    drag ("left handle pushed all the way up", 30, 127, 127, 127);
    drag ("both at the top: drag back down", 127, 60, 60, 60);
    drag ("then the right one up again", 60, 127, 60, 127);
    std::printf ("%d failed\n", bad); return bad;
}
