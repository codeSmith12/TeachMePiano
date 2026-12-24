#define NOGDI
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#undef small
#include <juce_audio_utils/juce_audio_utils.h>
#include <set>
#include <map>
#include <cstdio>
#define private public
#undef START_JUCE_APPLICATION
#define START_JUCE_APPLICATION(x)
#include "Main.cpp"
// Not a test: draws the app's icon, and the cover and screenshots for itch.io.
// cmake --build build --config Release --target itch_pictures, then run it from the project's folder.
static void note (Graphics& g, Rectangle<float> r, Colour top, Colour bottom)
{
    for (int i = 12; i > 0; --i) { g.setColour (bottom.withAlpha (0.035f)); g.fillRoundedRectangle (r.expanded (r.getWidth() * 0.035f * (float) i), r.getWidth() * 0.3f); }
    g.setGradientFill (ColourGradient (top, 0, r.getY(), bottom, 0, r.getBottom(), false));
    g.fillRoundedRectangle (r, r.getWidth() * 0.22f);
}

// white: how many white keys fill the width, from a C. lit: white keys in the colour of their note.
static void piano (Graphics& g, Rectangle<float> r, int white, std::map<int, Colour> lit)
{
    const float w = r.getWidth() / (float) white;
    for (int i = 0; i < white; ++i)
    {
        const auto k = Rectangle<float> (r.getX() + (float) i * w, r.getY(), w, r.getHeight()).reduced (w * 0.025f, 0);
        g.setColour (lit.count (i) ? lit[i] : Colour (0xffe6ecee));
        g.fillRect (k);
    }
    for (int i = 0; i + 1 < white; ++i)
        if (i % 7 != 2 && i % 7 != 6) { g.setColour (Colour (0xff0a0d0e)); g.fillRect (Rectangle<float> (r.getX() + ((float) i + 0.7f) * w, r.getY(), w * 0.6f, r.getHeight() * 0.6f)); }
}

int main()
{
    ScopedJuceInitialiser_GUI gui;
    const File out (File::getCurrentWorkingDirectory().getChildFile ("itch")); if (! out.isDirectory()) return 9;
    auto write = [] (const Image& i, const File& f) { f.deleteFile(); FileOutputStream o (f); PNGImageFormat().writeImageToStream (i, o); };
    MainComponent m; m.devices.removeMidiInputDeviceCallback ({}, &m.engine); m.engine.volume = 0;
    const Colour green (0xff36d67a), mint (0xff3dffe0), indigo (0xff6a6cff), sky (0xff62b4ff);
    {
        Image i (Image::ARGB, 1024, 1024, true); { Graphics g (i);
        const Rectangle<float> r (72, 72, 880, 880); Path p; p.addRoundedRectangle (r, 196); g.reduceClipRegion (p);
        g.setGradientFill (ColourGradient (Colour (0xff12302b), 0, 72, Colour (0xff050b0a), 0, 700, false)); g.fillRect (r);
        note (g, { 160, 250, 150, 380 }, indigo, sky); note (g, { 437, 130, 150, 250 }, green, mint); note (g, { 714, 330, 150, 300 }, green, mint);
        piano (g, { 72, 660, 880, 292 }, 3, { { 0, sky }, { 2, mint } });
        g.setColour (Colour (0xffa8fff0)); g.fillRect (72.0f, 650.0f, 880.0f, 12.0f); }
        write (i, out.getChildFile ("icon.png"));
    }
    {
        Image i (Image::RGB, 1260, 1000, true); { Graphics g (i); g.fillAll (Colour (0xff040908));
        g.setGradientFill (ColourGradient (Colour (0xff12302b), 0, 0, Colour (0x0012302b), 0, 620, false)); g.fillRect (0, 0, 1260, 620);
        const float w = 1260.0f / 14; auto at = [&] (int key, float y, float h, bool right) { note (g, { (float) key * w + 10, y, w - 20, h }, right ? green : indigo, right ? mint : sky); };
        at (1, 470, 290, false); at (3, 400, 160, false); at (5, 560, 130, false); at (8, 600, 160, true); at (9, 440, 120, true); at (10, 520, 170, true); at (12, 420, 200, true);
        piano (g, { 0, 770, 1260, 230 }, 14, { { 1, sky }, { 8, mint } });
        g.setColour (Colour (0xffa8fff0)); g.fillRect (0, 762, 1260, 8);
        g.setColour (Colours::white); g.setFont (FontOptions (150.0f, Font::bold)); g.drawText ("TeachMePiano", 0, 90, 1260, 170, Justification::centred);
        g.setColour (Colour (0xffc4ddd6)); g.setFont (FontOptions (62.0f)); g.drawText ("Learn piano with falling notes", 0, 265, 1260, 80, Justification::centred); }
        write (i.rescaled (630, 500, Graphics::highResamplingQuality), out.getChildFile ("cover.png"));
    }

    m.addToDesktop (ComponentPeer::windowIsTemporary); m.setTopLeftPosition (20, 20); m.setVisible (true);
    auto loop = [] (int ms) { const auto end = GetTickCount64() + ms; MSG g; while (GetTickCount64() < end) { while (GetTickCount64() < end && PeekMessageW (&g, nullptr, 0, 0, PM_REMOVE)) { TranslateMessage (&g); DispatchMessageW (&g); } MsgWaitForMultipleObjects (0, nullptr, FALSE, 1, QS_ALLINPUT); } };
    auto shot = [&] (const String& n) { write (m.createComponentSnapshot (m.getLocalBounds(), true, 1.5f), out.getChildFile (n)); };
    const File folder = m.settingsFile.getFile().getSiblingFile ("progress"); if (! folder.getFullPathName().contains ("Falling Notes Test")) return 9;
    folder.deleteRecursively(); m.settingsFile.clear(); m.settingsFile.setValue ("startMode", "now"); m.setSize (1280, 720); m.midiList = { MidiDeviceInfo ("a", "a") };
    auto play = [&] (const char* theme, const char* id, double beat) { m.setTheme (theme); m.openPiece (id); m.setWaiting (false); m.goTo (beat); m.togglePlay(); loop (2500); };
    play ("Aurora", "built-in:Clair de Lune (Debussy)", 60); shot ("screenshot-1-playing.png"); m.togglePlay();
    m.setTheme ("Sunset"); m.openPiece ("built-in:Ode to Joy"); m.choose (1); m.setWaiting (true); m.goTo (8); loop (1200); m.sparks.clear(); m.smoke.clear(); loop (50); shot ("screenshot-2-wait-for-me.png"); m.choose (3);
    m.setTheme ("Aurora"); m.showWelcome(); loop (100); shot ("screenshot-3-levels.png"); m.useSkill (*Skill::find ("beginner")); loop (50);
    { auto save = [&] (const char* id, int days, int percent, double seconds, std::set<int> bars) { SongProgress s; s.id = id; s.seconds = seconds; Performance p; p.when = (Time::getCurrentTime() - RelativeTime::days (days)).toMilliseconds(); p.total = 100; p.correct = percent; p.bars = bars; s.runs = { p }; m.store.save (s); };
      save ("scale:C major scale, 1 octave", 4, 96, 300, {}); save ("built-in:Ode to Joy", 1, 82, 900, { 6, 7 }); save ("built-in:Hot Cross Buns", 3, 98, 900, {}); m.showPlan(); loop (100); shot ("screenshot-4-daily-plan.png"); m.closeProgress(); }
    play ("Neon", "chord:C major chords, I-V-vi-IV", 0); shot ("screenshot-5-chords.png"); m.togglePlay();
    play ("Sakura", "built-in:Fur Elise (Beethoven)", 24); shot ("screenshot-6-themes.png"); m.togglePlay();
    m.progressChanged = false; folder.deleteRecursively(); m.settingsFile.clear();
    std::fflush (stdout); TerminateProcess (GetCurrentProcess(), 0);
}
