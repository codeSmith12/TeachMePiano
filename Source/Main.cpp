#include <juce_audio_utils/juce_audio_utils.h>
#include "BinaryData.h"
#include "Engine.h"
#include "Plugins.h"
#include "BuiltInSongs.h"
#include "SongTest.h"
#include "HandOverlay.h"
#include "Theme.h"
#include "Effects.h"
#include <deque>
#include <set>

using namespace juce;

class MainComponent : public Component, private Timer
{
public:
    MainComponent()
    {
        for (auto* b : { &open, &library, &play, &restart, &both, &left, &right, &wait, &mute, &piano, &pianoWindow, &settings, &loopSection, &loopBars, &memory, &timed, &fingers, &showHands, &themes })
        {
            addAndMakeVisible (b);
            b->setWantsKeyboardFocus (false);
        }
        open.onClick     = [this] { chooseSong(); };
        library.onClick  = [this] { showLibrary(); };
        play.onClick     = [this] { togglePlay(); };
        restart.onClick  = [this] { goTo (engine.isLooping() ? engine.getLoopStart() : 0); };
        loopSection.onClick = [this] { setLoop (loopMode == LoopMode::section ? LoopMode::off : LoopMode::section); };
        loopBars.onClick    = [this] { setLoop (loopMode == LoopMode::twoBars ? LoopMode::off : LoopMode::twoBars); };
        memory.onClick   = [this] { startTest (false); };
        timed.onClick    = [this] { startTest (true); };
        fingers.onClick   = [this] { settingsFile.setValue ("fingers", ! settingsFile.getBoolValue ("fingers", true)); refresh(); };
        showHands.onClick = [this] { settingsFile.setValue ("hands", ! settingsFile.getBoolValue ("hands", true)); refresh(); };
        both.onClick     = [this] { choose (3); };
        left.onClick     = [this] { choose (2); };
        right.onClick    = [this] { choose (1); };
        wait.onClick     = [this] { setWaiting (! waiting); };
        mute.onClick     = [this] { muteMine = ! muteMine; refresh(); };
        piano.onClick    = [this] { choosePlugin(); };
        pianoWindow.onClick = [this] { showPluginEditor(); };
        settings.onClick = [this] { showSettings(); };
        themes.onClick   = [this] { showThemes(); };

        addAndMakeVisible (speed);
        speed.setRange (25, 150, 5);
        speed.setValue (100);
        speed.setTextValueSuffix ("%");
        speed.setTextBoxStyle (Slider::TextBoxRight, false, 50, 20);
        speed.setWantsKeyboardFocus (false);
        speed.onValueChange = [this] { engine.speed = speed.getValue() / 100.0; };

        addAndMakeVisible (volume);
        volume.setRange (0, 400, 5);
        volume.setSkewFactorFromMidPoint (100);
        volume.setValue (settingsFile.getDoubleValue ("volume", 100), dontSendNotification);
        engine.volume = (float) volume.getValue() / 100.0f;
        volume.setDoubleClickReturnValue (true, 100);
        volume.setTextValueSuffix ("%");
        volume.setTextBoxStyle (Slider::TextBoxRight, false, 50, 20);
        volume.setWantsKeyboardFocus (false);
        volume.onValueChange = [this]
        {
            engine.volume = (float) volume.getValue() / 100.0f;
            settingsFile.setValue ("volume", volume.getValue());
        };

        addAndMakeVisible (velocity);
        velocity.setTitle ("Key velocity");
        velocity.setRange (1, 127, 1);
        velocity.setMinAndMaxValues (settingsFile.getIntValue ("softest", 1), settingsFile.getIntValue ("hardest", 127), dontSendNotification);
        engine.softest = (int) velocity.getMinValue();
        engine.hardest = (int) velocity.getMaxValue();
        velocity.onValueChange = [this]
        {
            engine.softest = (int) velocity.getMinValue();
            engine.hardest = (int) velocity.getMaxValue();
            settingsFile.setValue ("softest", (int) velocity.getMinValue());
            settingsFile.setValue ("hardest", (int) velocity.getMaxValue());
        };

        // the sliders must not keep the keyboard, or the arrow keys and space stop working
        for (auto* s : { &speed, &volume, &velocity })
        {
            s->setTextBoxIsEditable (false);
            s->setWantsKeyboardFocus (false);
            s->setMouseClickGrabsKeyboardFocus (false);
            s->onDragEnd = [this] { grabKeyboardFocus(); };
        }

        MemoryInputStream demo (BinaryData::OdeToJoy_mid, BinaryData::OdeToJoy_midSize, false);
        engine.song.load (demo, "Ode to Joy");

        makeSectionButtons();

        addDefaultFormatsToManager (formats);
        devices.initialiseWithDefaultDevices (0, 2);
        for (auto& d : MidiInput::getAvailableDevices()) devices.setMidiInputDeviceEnabled (d.identifier, true);
        devices.addMidiInputDeviceCallback ({}, &engine);
        player.setSource (&engine);
        devices.addAudioCallback (&player);

        setTheme (settingsFile.getValue ("theme"));
        setWantsKeyboardFocus (true);
        setSize (1200, 720);
        refresh();
        startTimerHz (60);
    }

    ~MainComponent() override
    {
        savePiano();
        rememberPiano();
        devices.removeAudioCallback (&player);
        devices.removeMidiInputDeviceCallback ({}, &engine);
        player.setSource (nullptr);
        editorWindow.reset();
    }

    // prints the loaded notes and their hands, for testing
    bool check (const File& file)
    {
        FileInputStream in (file);
        Song s;
        if (! in.openedOk() || ! s.load (in, "check")) return false;
        for (auto& n : s.notes) std::printf ("%d %.3f %d\n", n.pitch, n.start, n.hand);
        return true;
    }

    // Loads the piano from last time. It is forgotten until it has loaded and run for a few
    // seconds, so one that crashes the app is not tried again at the next start.
    void reopenPiano()
    {
        const auto file = settingsFile.getValue ("piano");
        if (file.isEmpty()) return;
        settingsFile.removeValue ("piano");
        settingsFile.saveIfNeeded();
        loadPlugin (file, false);
    }

    // used for automated screenshots
    void preview (double beat) { engine.seek (beat); refresh(); }

    void resized() override
    {
        // Buttons sit in named groups. A group that does not fit goes on to the next row.
        captions.clear();
        const int captionHeight = 15, buttonHeight = 28, gap = 12;
        int x = 4, y = 4;
        auto place = [&] (Component& b, int w)
        {
            if (x + w > getWidth() - 4 && x > 4) { x = 4; y += buttonHeight; }
            b.setBounds (Rectangle<int> (x, y + captionHeight, w, buttonHeight).reduced (2));
            x += w;
        };
        auto group = [&] (const String& name, std::initializer_list<std::pair<Component*, int>> items)
        {
            int total = 0;
            for (auto& item : items) total += item.second;
            if (x + total > getWidth() - 4 && x > 4) { x = 4; y += captionHeight + buttonHeight; }
            captions.push_back ({ { x + 4, y, jmax (total, 90), captionHeight }, name });
            for (auto& item : items) place (*item.first, item.second);
            x += gap;
        };

        group ("Song", { { &open, 80 }, { &library, 95 } });
        group ("Playback", { { &play, 60 }, { &restart, 70 } });
        group ("Hand to practice", { { &left, 50 }, { &right, 55 }, { &both, 50 } });
        group ("Practice", { { &wait, 95 }, { &mute, 100 } });
        group ("Piano sound", { { &piano, 90 }, { &pianoWindow, 90 } });
        group ("Setup", { { &settings, 75 }, { &themes, 65 } });
        group ("Speed", { { &speed, jmax (140, getWidth() - 4 - x) } });

        infoTop = y + captionHeight + buttonHeight + 3;
        volume.setBounds (getWidth() - 220, infoTop + 1, 214, 22);
        captions.push_back ({ { getWidth() - 275, infoTop, 55, 24 }, "Volume" });

        x = 4;
        y = infoTop + 26;
        group ("Loop", { { &loopSection, 105 }, { &loopBars, 95 } });
        group ("Tests", { { &memory, 105 }, { &timed, 95 } });
        group ("Display", { { &fingers, 115 }, { &showHands, 95 } });
        velocityCaption = captions.size();
        group ("", { { &velocity, 230 } });
        if (! sectionButtons.isEmpty())
        {
            auto width = [] (TextButton& b) { return jlimit (50, 200, b.getButtonText().length() * 8 + 24); };
            group ("Jump to section", { { sectionButtons[0], width (*sectionButtons[0]) } });
            x -= gap;
            for (int i = 1; i < sectionButtons.size(); ++i) place (*sectionButtons[i], width (*sectionButtons[i]));
        }
        stripBottom = y + captionHeight + buttonHeight + 2;
        if (test != nullptr) test->setBounds (getLocalBounds());
    }

    bool keyPressed (const KeyPress& k) override
    {
        if (test != nullptr)
        {
            if (k == KeyPress::spaceKey && test->isRunning()) test->finish();
            else if (k == KeyPress::escapeKey) endTest();
            return true;
        }
        if (k == KeyPress::spaceKey)     { togglePlay(); return true; }
        if (k == KeyPress::leftKey)      { stepNote (-1); return true; }
        if (k == KeyPress::rightKey)     { stepNote (1); return true; }
        return false;
    }

    void paint (Graphics& g) override
    {
        g.fillAll (theme->back);
        auto area = getLocalBounds().toFloat().withTrimmedTop ((float) infoTop);
        g.setColour (theme->dimText);
        g.setFont (FontOptions (12.5f));
        captions[velocityCaption].second = velocityText();
        for (auto& c : captions) g.drawText (c.second, c.first, Justification::centredLeft);
        g.setColour (theme->text);
        g.setFont (FontOptions (15.0f));
        auto info = area.removeFromTop (24).reduced (8, 0);
        info.removeFromRight (285);     // the volume slider sits here
        const auto& song = engine.song;
        g.drawText (song.name + "   bar " + String ((int) (engine.position / song.beatsPerBar) + 1)
                        + (song.guessedHands ? "   (hands are guessed: click a note to switch it)" : "")
                        + loopText(),
                    info, Justification::centredLeft);
        if (waiting)
            g.drawText ("Wrong keys: " + String (wrong), info, Justification::centredRight);

        area.setTop ((float) stripBottom);
        const float handSpace = showHands.getToggleState() ? HandOverlay::spaceFor (area.getHeight()) : 0.0f;
        area.removeFromBottom (handSpace);
        const auto keys = area.removeFromBottom (jlimit (70.0f, 140.0f, area.getHeight() * 0.2f));
        int lo = 127, hi = 0;
        for (auto& n : song.notes) { lo = jmin (lo, n.pitch); hi = jmax (hi, n.pitch); }
        lo = jmax (21, lo - 2);
        hi = jmin (108, hi + 2);
        while (isBlackKey (lo)) --lo;
        while (isBlackKey (hi)) ++hi;

        int whites = 0;
        for (int p = lo; p <= hi; ++p) if (! isBlackKey (p)) ++whites;
        // with the hands on, show enough keys for a hand to have its real size beside them
        const int least = handSpace > 0 ? (int) std::ceil (keys.getWidth() / HandOverlay::widestKey (handSpace)) : 0;
        for (bool up = true; whites < least && (lo > 21 || hi < 108); up = ! up)
        {
            if (up ? hi >= 108 : lo <= 21) continue;
            do up ? ++hi : --lo; while (isBlackKey (up ? hi : lo));
            ++whites;
        }
        const float w = keys.getWidth() / (float) whites;
        auto& key = keyArea;
        for (auto& k : key) k = {};
        float x = 0;
        for (int p = lo; p <= hi; ++p)
        {
            if (isBlackKey (p)) key[p] = { x - w * 0.3f, keys.getY(), w * 0.6f, keys.getHeight() * 0.62f };
            else           { key[p] = { x, keys.getY(), w, keys.getHeight() }; x += w; }
        }

        const double now = engine.position, ahead = 6.0;
        const float perBeat = area.getHeight() / (float) ahead;
        auto yFor = [&] (double beat) { return keys.getY() - (float) (beat - now) * perBeat; };

        // a line at each C with its name at the top, and one at each bar with its number at the left
        const auto octaveColour = theme->dimText.withAlpha (0.42f);
        g.setFont (FontOptions (11.5f));
        for (int p = lo; p <= hi; ++p)
        {
            if (p % 12 != 0) continue;
            g.setColour (octaveColour);
            if (p > lo) g.fillRect (key[p].getX() - 0.5f, area.getY(), 1.0f, area.getHeight());
            g.setColour (theme->dimText);
            g.drawText ("C" + String (p / 12 - 1), Rectangle<float> (key[p].getX() + 4, area.getY() + 2, 30, 14), Justification::centredLeft, false);
        }
        for (double b = std::ceil (now / song.beatsPerBar) * song.beatsPerBar; b < now + ahead; b += song.beatsPerBar)
        {
            const float y = yFor (b);
            g.setColour (theme->lines);
            g.fillRect (0.0f, y, keys.getWidth(), 1.0f);
            if (y < area.getY() + 32) continue;         // no room under the names of the Cs
            g.setColour (theme->dimText);
            g.drawText ("Bar " + String (roundToInt (b / song.beatsPerBar) + 1), Rectangle<float> (4, y - 15, 60, 14), Justification::centredLeft, false);
        }

        // each hand's colours run from the top of the screen to the keys; black keys are a little darker
        const bool glow = settingsFile.getBoolValue ("glow", true);
        ColourGradient noteFill[2][2];
        for (int h = 0; h < 2; ++h)
            for (int black = 0; black < 2; ++black)
                noteFill[h][black] = ColourGradient::vertical (theme->hand[h][0].withMultipliedBrightness (black ? 0.78f : 1.0f), area.getY(),
                                                               theme->hand[h][1].withMultipliedBrightness (black ? 0.78f : 1.0f), keys.getY());

        Colour lit[128] {};
        shown.clear();
        g.saveState();
        g.reduceClipRegion (area.getSmallestIntegerContainer());
        smoke.draw (g);         // behind the notes, so they stay easy to read
        std::vector<std::pair<Rectangle<float>, size_t>> falling;
        for (size_t i = 0; i < song.notes.size(); ++i)
        {
            const auto& n = song.notes[i];
            if (n.start > now + ahead) break;
            if (n.start + n.length <= now || n.pitch < lo || n.pitch > hi) continue;
            Rectangle<float> r (key[n.pitch].getX() + 1, yFor (n.start + n.length), key[n.pitch].getWidth() - 2, 0);
            r.setBottom (jmin (keys.getY(), yFor (n.start)) - 2);
            if (r.getHeight() < 2) r.setHeight (2);
            falling.push_back ({ r, i });
        }

        // all the light goes behind all the notes. Its colour follows the note's, in 16 steps
        if (glow)
            for (auto& [r, i] : falling)
            {
                const auto& n = song.notes[i];
                const float down = jlimit (0.0f, 1.0f, (r.getCentreY() - area.getY()) / jmax (1.0f, area.getHeight()));
                noteGlow.drawLight (g, r, noteFill[n.hand][isBlackKey (n.pitch) ? 1 : 0].getColourAtPosition (std::round (down * 16) / 16.0));
            }

        for (auto& [r, i] : falling)
        {
            const auto& n = song.notes[i];
            const float corner = jmin (6.0f, r.getWidth() * 0.25f, r.getHeight() * 0.5f);
            g.setGradientFill (noteFill[n.hand][isBlackKey (n.pitch) ? 1 : 0]);
            g.fillRoundedRectangle (r, corner);
            if (glow) noteGlow.drawHighlight (g, r, corner);
            shown.push_back ({ r.getIntersection (area), i });
            if (r.getHeight() > 14)
            {
                g.setColour (Colour (0xff101014));
                const auto name = MidiMessage::getMidiNoteName (n.pitch, true, false, 4);
                const auto label = ! fingers.getToggleState() || n.finger == 0 ? name
                                 : r.getWidth() > 30 ? name + "  " + String (n.finger) : String (n.finger);
                g.setFont (FontOptions (r.getWidth() < 22 ? 11.5f : 15.0f));
                g.drawText (label, r.withTrimmedTop (r.getHeight() - 16).expanded (8, 0), Justification::centred, false);
            }
            if (n.start <= now + 0.001) lit[n.pitch] = theme->hand[n.hand][0].interpolatedWith (theme->hand[n.hand][1], 0.4f).darker (isBlackKey (n.pitch) ? 0.3f : 0.0f);
        }

        drawPedal (g, area, now, perBeat);
        sparks.draw (g, glow);
        g.restoreState();

        g.setFont (FontOptions (15.0f));
        for (auto& [pitch, h] : held) lit[pitch] = heldColour (h);

        for (int black = 0; black < 2; ++black)
            for (int p = lo; p <= hi; ++p)
            {
                if (isBlackKey (p) != (black == 1)) continue;
                const auto plain = black ? theme->blackKey : theme->whiteKey;
                const auto r = key[p].reduced (0.5f, 0);
                if (lit[p] != Colour())
                    g.setGradientFill (ColourGradient::vertical (lit[p].brighter (glow ? 0.25f : 0.0f), r.getY(),
                                                                 lit[p].interpolatedWith (plain, glow ? 0.15f : 0.0f), r.getBottom()));
                else
                    g.setGradientFill (ColourGradient::vertical (black ? plain : plain.darker (0.18f), r.getY(),
                                                                 black ? plain.brighter (0.16f) : plain, r.getBottom()));
                g.fillRect (r);
                if (p % 12 == 0)
                {
                    g.setColour (Colour (0xff50505a));
                    g.drawText ("C" + String (p / 12 - 1), key[p].withTrimmedTop (key[p].getHeight() - 18), Justification::centred);
                }
            }
        // the octave lines carry on between the keys, B to the left and C to the right
        g.setColour (theme->accent);
        for (int p = lo + 1; p <= hi; ++p)
            if (p % 12 == 0) g.fillRect (key[p].getX() - 1, keys.getY(), 2.0f, keys.getHeight());
        g.setColour (theme->bar);
        g.fillRect (0.0f, keys.getY() - 2, keys.getWidth(), 2.0f);
        if (glow)
        {
            g.saveState();
            g.reduceClipRegion (area.withBottom (keys.getBottom()).getSmallestIntegerContainer());
            for (auto& [id, a] : sounding)
                if (! key[a.pitch].isEmpty())
                    drawFlare (g, { key[a.pitch].getCentreX(), keys.getY() - 1 }, jlimit (36.0f, 110.0f, w * 2.0f), a.colour, 0.15f + 0.35f * std::exp (-a.age * 1.2f) + 0.5f * std::exp (-a.age * 5.0f));
            g.restoreState();
        }

        if (showHands.getToggleState())
        {
            for (int h = 0; h < 2; ++h)
                if (hands & (1 << h)) handView[h].draw (g, song, h, { keys, key, w, handSpace, now, song.bpmAt (now) * engine.speed / 60.0, engine.playing, glow }, theme->hand[h][1]);
            g.setColour (theme->dimText);
            g.setFont (FontOptions (12.0f));
            g.drawText ("Hands and fingers are estimates. What works best varies from person to person.",
                        getLocalBounds().removeFromBottom (18).reduced (8, 0), Justification::centredLeft);
        }
    }

    // A strip at the right shows when the song's pedal is held, and falls with the notes. The label
    // above it lights up while the song's pedal is down, and gets a bright edge while yours is.
    // Nothing is shown if the song has no pedal and you have not used one.
    void drawPedal (Graphics& g, Rectangle<float> area, double now, float perBeat)
    {
        const auto& song = engine.song;
        if (song.pedals.empty() && ! engine.pedalUsed) return;
        const auto label = Rectangle<float> (area.getRight() - 58, area.getY() + 4, 52, 18);
        const auto lane = Rectangle<float> (area.getRight() - 15, area.getY(), 9, area.getHeight());
        const bool down = song.isPedalDown (now);
        for (auto& p : song.pedals)
        {
            const float top = area.getBottom() - (float) (p.up - now) * perBeat + 1, bottom = jmin (area.getBottom(), area.getBottom() - (float) (p.down - now) * perBeat) - 1;
            if (top > area.getBottom() || bottom < area.getY()) continue;
            const bool active = p.down <= now;
            g.setColour (theme->bar.withAlpha (active ? 0.95f : 0.5f));
            g.fillRoundedRectangle (lane.withTop (top).withBottom (jmax (top + 2, bottom)), 3.5f);
        }
        g.setColour (down ? theme->bar : theme->back.withAlpha (0.85f));
        g.fillRoundedRectangle (label, 5);
        const bool yours = engine.pedalDown;
        g.setColour (yours ? theme->text : theme->dimText.withAlpha (0.5f));
        g.drawRoundedRectangle (label, 5, yours ? 2.5f : 1.0f);
        g.setColour (down ? Colour (0xff101014) : theme->dimText);
        g.setFont (FontOptions (12.0f));
        g.drawText ("Pedal", label, Justification::centred, false);
    }

    void mouseDown (const MouseEvent& e) override
    {
        grabKeyboardFocus();
        if (! engine.song.guessedHands) return;
        for (auto it = shown.rbegin(); it != shown.rend(); ++it)
            if (it->first.contains (e.position))
            {
                {
                    const ScopedLock sl (engine.lock);
                    auto& n = engine.song.notes[it->second];
                    n.hand = 1 - n.hand;
                    n.printed = 0;                  // it was for the other hand
                }
                engine.song.updateFingering();      // the audio side never reads this
                engine.silence();
                repaint();
                return;
            }
    }

private:
    // on top of everything, in the middle of the falling notes
    void paintOverChildren (Graphics& g) override
    {
        if (loadingPiano.isEmpty()) return;
        const auto box = getLocalBounds().withTrimmedTop (stripBottom).toFloat().withSizeKeepingCentre (jmin (420.0f, (float) getWidth() - 20), 84);
        g.setColour (theme->button);
        g.fillRoundedRectangle (box, 10);
        g.setColour (theme->accent);
        g.drawRoundedRectangle (box.reduced (1), 10, 2);
        auto text = box.reduced (16, 14);
        g.setColour (theme->text);
        g.setFont (FontOptions (21.0f));
        g.drawFittedText ("Loading " + loadingPiano + "...", text.removeFromTop (30).toNearestInt(), Justification::centred, 1);
        g.setColour (theme->dimText);
        g.setFont (FontOptions (14.0f));
        g.drawText ("Large pianos can take a few seconds", text, Justification::centred);
        loadingDrawn = true;
    }

    void timerCallback() override
    {
        std::vector<Engine::Key> messages;
        {
            const ScopedLock sl (engine.inputLock);
            messages.swap (engine.input);
        }
        for (auto& m : messages) key (m.pitch, m.down, m.beat);
        if (test != nullptr) test->setBeat (engine.heardBeat());
        showCurrentSection();
        if (play.getButtonText() != (engine.playing ? "Stop" : "Play")) refresh();
        updateEffects();
        repaint();
        loadWhenShown();
    }

    struct Held { bool good; int hand; };       // good: it was a wanted note

    // a key you hold is a lighter shade of its note's colour, or red if it is wrong in Wait for me
    Colour heldColour (const Held& h) const
    {
        if (waiting && ! h.good) return Colour (0xffee3333);
        return theme->hand[h.hand][0].interpolatedWith (theme->hand[h.hand][1], 0.5f).interpolatedWith (Colours::white, 0.4f);
    }

    // which hand a key you press belongs to: that of the song's note there, or else a guess
    int handFor (int pitch) const
    {
        const double now = engine.position;
        const Note* nearest = nullptr;
        for (auto& n : engine.song.notes)
        {
            if (n.start > now + 0.5) break;
            if (n.pitch == pitch && n.start + n.length > now - 0.5 && (nearest == nullptr || mine (n) || ! mine (*nearest))) nearest = &n;
        }
        return nearest != nullptr ? nearest->hand : hands == 3 ? (pitch < 60 ? 1 : 0) : hands == 2 ? 1 : 0;
    }

    // finds the notes sounding now, from the song and from your keys, and lets sparks fly from them
    void updateEffects()
    {
        const double time = Time::getMillisecondCounterHiRes() * 0.001;
        const float seconds = (float) jlimit (0.0, 0.05, time - lastEffects);
        lastEffects = time;
        if (test != nullptr) { sounding.clear(); sparks.clear(); smoke.clear(); return; }

        std::map<int, Sounding> next;
        auto add = [&] (int id, int pitch, Colour colour)
        {
            const auto old = sounding.find (id);
            next[id] = { pitch, colour, old == sounding.end() ? 0.0f : old->second.age + seconds };
        };
        const double now = engine.position;
        const auto& notes = engine.song.notes;
        if (engine.playing)
            for (int i = 0; i < (int) notes.size() && notes[(size_t) i].start <= now; ++i)
            {
                const auto& n = notes[(size_t) i];
                if (n.start + n.length - 0.02 > now) add (i, n.pitch, theme->hand[n.hand][1]);
            }
        for (auto& [pitch, h] : held)
            if (! waiting || h.good) add (-1 - pitch, pitch, theme->hand[h.hand][1]);
        sounding.swap (next);

        const bool withSparks = settingsFile.getBoolValue ("particles", true), withSmoke = settingsFile.getBoolValue ("smoke", true);
        if (! withSparks) sparks.clear();
        if (! withSmoke) smoke.clear();
        // The more notes the song plays, the less comes from each, so that busy parts stay readable.
        // The total still grows: four times the notes give twice the sparks. Your own keys are not reduced.
        for (auto& [id, a] : sounding) if (id >= 0 && a.age == 0) recentNotes.push_back (time);
        while (! recentNotes.empty() && recentNotes.front() < time - 1.0) recentNotes.pop_front();
        const float songShare = 1.0f / std::sqrt (jmax (1.0f, (float) recentNotes.size() / 2.0f));

        for (auto& [id, a] : sounding)
        {
            const bool song = id >= 0;
            const auto& k = keyArea[a.pitch];
            if (k.isEmpty()) continue;
            // a burst at the start, then a stream that dies away while the note is held
            auto howMany = [&, age = a.age] (float burst, float stream)
            {
                const float wanted = (song ? songShare : 1.0f) * (age == 0 ? burst : age > 3 ? 0.0f : seconds * stream * std::exp (-age * 1.6f));
                return (int) wanted + (random.nextFloat() < wanted - std::floor (wanted) ? 1 : 0);
            };
            if (withSparks) sparks.emit (k.getX(), k.getWidth(), k.getY() - 2, a.colour, howMany (45, 180), song ? Sparks::mostFromSong : Sparks::most);
            if (withSmoke)  smoke.emit (k.getCentreX(), k.getY() - 2, a.colour, howMany (3, 9), song ? Smoke::mostFromSong : Smoke::most);
        }
        sparks.update (seconds);
        smoke.update (seconds);
    }

    void setTheme (const String& name)
    {
        theme = &Theme::find (name);
        theme->applyToControls();
        sendLookAndFeelChange();
        repaint();
    }

    void showThemes()
    {
        PopupMenu menu;
        for (auto& t : Theme::all())
            menu.addItem (t.name, true, &t == theme, [this, name = String (t.name)] { settingsFile.setValue ("theme", name); setTheme (name); });
        menu.addSeparator();
        for (auto [title, setting] : { std::pair<const char*, const char*> { "Glow", "glow" }, { "Particles", "particles" }, { "Smoke", "smoke" } })
        {
            const bool on = settingsFile.getBoolValue (setting, true);
            menu.addItem (title, true, on, [this, on, name = String (setting)] { settingsFile.setValue (name, ! on); });
        }
        menu.showMenuAsync (PopupMenu::Options().withTargetComponent (themes));
    }

    bool mine (const Note& n) const { return (hands & (1 << n.hand)) != 0; }

    // Wait for me: move on only when the whole chord is held, freshly pressed, with no wrong key down.
    void key (int pitch, bool down, double beat)
    {
        if (test != nullptr)            // no lights or hints during a test
        {
            if (down) test->press (pitch, beat);
            return;
        }
        if (! down) held.erase (pitch);
        else
        {
            bool good = false;
            for (auto i : chord()) good = good || engine.song.notes[i].pitch == pitch;
            held[pitch] = { good, handFor (pitch) };
            if (waiting && ! good) ++wrong;
            if (good) fresh.insert (pitch);
        }
        if (! down) fresh.erase (pitch);
        if (! waiting) return;

        const auto wanted = chord();
        if (wanted.empty()) return;
        for (auto i : wanted) if (fresh.count (engine.song.notes[i].pitch) == 0) return;
        for (auto& [p, h] : held) if (! h.good) return;
        stepNote (1);
    }

    // your notes that start at the current position
    std::vector<size_t> chord() const
    {
        std::vector<size_t> out;
        const auto& notes = engine.song.notes;
        for (size_t i = 0; i < notes.size(); ++i)
            if (mine (notes[i]) && std::abs (notes[i].start - engine.position) <= 0.02) out.push_back (i);
        return out;
    }

    void stepNote (int direction)
    {
        const double now = engine.position;
        double target = -1;
        for (auto& n : engine.song.notes)
        {
            if (! mine (n)) continue;
            if (direction > 0 && n.start > now + 0.02) { target = n.start; break; }
            if (direction < 0) { if (n.start >= now - 0.02) break; target = n.start; }
        }
        if (engine.isLooping())
        {
            // stay inside the loop: forward from its last note goes back to its first
            double first = -1;
            for (auto& n : engine.song.notes)
                if (mine (n) && n.start >= engine.getLoopStart() - 0.02 && n.start < engine.getLoopEnd() - 0.02) { first = n.start; break; }
            if (first >= 0 && (target < first || target >= engine.getLoopEnd() - 0.02)) target = first;
        }
        if (target < 0) return;
        engine.playing = false;
        goTo (target);
    }

    void goTo (double beat)
    {
        fresh.clear();
        engine.seek (beat);
        if (waiting && chord().empty())
            for (auto& n : engine.song.notes)
                if (mine (n) && n.start >= beat) { engine.seek (n.start); break; }
        refresh();
    }

    // Tests the hand you are practicing, on the loop if one is on, otherwise the whole song.
    void startTest (bool inTime)
    {
        const auto& song = engine.song;
        const bool looping = engine.isLooping();
        const double loopStart = engine.getLoopStart(), loopEnd = engine.getLoopEnd();
        SongTest::Setup s;
        for (auto& n : song.notes)
            if (mine (n) && (! looping || (n.start >= loopStart - 0.02 && n.start < loopEnd - 0.02))) s.want.push_back (n);
        if (s.want.empty()) return fail ("There are no notes for that hand here.");

        setWaiting (false);
        engine.playing = false;
        engine.silence();
        held.clear();

        const double bar = song.beatsPerBar;
        const double from = looping ? loopStart : std::floor (jmax (0.0, s.want[0].start) / bar) * bar;
        double end = loopEnd;
        if (! looping) for (auto& n : s.want) end = jmax (end, n.start + n.length);
        s.beatsPerBar = song.beatsPerBar;
        s.heading = String (hands == 1 ? "right hand" : hands == 2 ? "left hand" : "both hands") + ", " + (looping ? loopBarNames() : "the whole song");
        s.timed = inTime;
        s.from = from;
        s.to = end + 0.5;
        s.msPerBeat = [this, speedNow = (double) engine.speed] (double beat) { return 60000.0 / (engine.song.bpmAt (beat) * speedNow); };

        s.background = theme->back;
        test = std::make_unique<SongTest> (std::move (s));
        if (inTime)
        {
            const double countIn = song.beatsPerBar < 3 ? song.beatsPerBar * 2 : song.beatsPerBar;
            test->onStart = [this, from, end, countIn]
            {
                if (auto* d = devices.getCurrentAudioDevice())
                    engine.latency = d->getOutputLatencyInSamples() / jmax (1.0, d->getCurrentSampleRate());
                partSilent = true;
                refresh();
                engine.startTimed (from, end, countIn);
            };
            test->onStop = [this, from, loopStart, loopEnd]
            {
                engine.stopTimed();
                engine.setLoop (loopStart, loopEnd);
                engine.seek (from);
                partSilent = false;
                refresh();
            };
        }
        SafePointer<MainComponent> safe (this);
        test->onClose = [safe]
        {
            // later, because this runs inside a click on the test itself
            MessageManager::callAsync ([safe]() mutable { if (safe != nullptr) safe->endTest(); });
        };
        addAndMakeVisible (*test);
        test->setBounds (getLocalBounds());
        test->start();
        refresh();
        grabKeyboardFocus();
    }

    void endTest()
    {
        if (test != nullptr) test->finish();        // puts the song back if a timed test was running
        test.reset();
        held.clear();
        repaint();
    }
    enum class LoopMode { off, section, twoBars };

    // Loops the current section, or two bars from the current bar, and goes to its start.
    void setLoop (LoopMode mode)
    {
        const auto& song = engine.song;
        double start = 0, end = 0;
        if (mode == LoopMode::section)
        {
            const int i = jmax (0, song.sectionAt (engine.position));
            start = song.sections[(size_t) i].start;
            end = song.sectionEnd (i);
        }
        else if (mode == LoopMode::twoBars)
        {
            const double bar = jmin (std::floor (engine.position / song.beatsPerBar + 0.001), jmax (0.0, song.lengthInBars() - 1));
            start = bar * song.beatsPerBar;
            end = start + 2 * song.beatsPerBar;
        }
        loopMode = mode;
        engine.setLoop (start, end);
        if (mode != LoopMode::off) goTo (start);
        refresh();
    }

    // Goes to a section. If a section is looping, the loop moves there; a two-bar loop ends.
    void chooseSection (int i)
    {
        const auto mode = loopMode;
        setLoop (LoopMode::off);
        goTo (engine.song.sections[(size_t) i].start);
        if (mode != LoopMode::section) return;
        engine.seek (engine.song.sections[(size_t) i].start);
        setLoop (LoopMode::section);
    }

    void makeSectionButtons()
    {
        sectionButtons.clear();
        for (int i = 0; i < (int) engine.song.sections.size(); ++i)
        {
            auto* b = sectionButtons.add (new TextButton (engine.song.sections[(size_t) i].name));
            b->setWantsKeyboardFocus (false);
            b->onClick = [this, i] { chooseSection (i); };
            addAndMakeVisible (b);
        }
        resized();
    }

    void showCurrentSection()
    {
        const int now = engine.song.sectionAt (engine.position);
        for (int i = 0; i < sectionButtons.size(); ++i) sectionButtons[i]->setToggleState (i == now, dontSendNotification);
    }

    String velocityText() const
    {
        String text = "Key velocity " + String (engine.softest.load()) + " to " + String (engine.hardest.load());
        if (engine.lastPlayed > 0) text << " (last " << engine.lastPlayed.load() << " > " << engine.lastSent.load() << ")";
        return text;
    }

    String loopText() const { return engine.isLooping() ? "   looping " + loopBarNames() : String(); }

    String loopBarNames() const
    {
        const int first = (int) (engine.getLoopStart() / engine.song.beatsPerBar + 0.001) + 1;
        const int last = jmax (first, (int) std::ceil (engine.getLoopEnd() / engine.song.beatsPerBar - 0.001));
        return "bars " + String (first) + "-" + String (last);
    }

    void togglePlay()
    {
        if (waiting) setWaiting (false);
        if (! engine.playing)
        {
            const double now = engine.position;
            if (engine.isLooping() && (now < engine.getLoopStart() || now >= engine.getLoopEnd())) engine.seek (engine.getLoopStart());
            else if (! engine.isLooping() && now >= engine.song.length) engine.seek (0);
        }
        engine.playing = ! engine.playing;
        if (! engine.playing) engine.silence();
        refresh();
    }

    void setWaiting (bool on)
    {
        waiting = on;
        wrong = 0;
        if (on)
        {
            engine.playing = false;
            goTo (engine.position);
        }
        refresh();
    }

    void choose (int which) { hands = which; fresh.clear(); if (waiting) goTo (engine.position); refresh(); }

    void refresh()
    {
        engine.mutedHands = muteMine || partSilent ? hands : 0;
        play.setButtonText (engine.playing ? "Stop" : "Play");
        right.setToggleState (hands == 1, dontSendNotification);
        left.setToggleState (hands == 2, dontSendNotification);
        both.setToggleState (hands == 3, dontSendNotification);
        wait.setToggleState (waiting, dontSendNotification);
        mute.setToggleState (muteMine, dontSendNotification);
        loopSection.setToggleState (loopMode == LoopMode::section, dontSendNotification);
        loopBars.setToggleState (loopMode == LoopMode::twoBars, dontSendNotification);
        fingers.setToggleState (settingsFile.getBoolValue ("fingers", true), dontSendNotification);
        showHands.setToggleState (settingsFile.getBoolValue ("hands", true), dontSendNotification);
        showCurrentSection();
        pianoWindow.setEnabled (engine.getPlugin() != nullptr && loadingPiano.isEmpty());
        piano.setEnabled (loadingPiano.isEmpty());
        repaint();
    }

    void chooseSong()
    {
        chooser = std::make_unique<FileChooser> ("Open a MIDI file", File(), "*.mid;*.midi");
        chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [this] (const FileChooser& c)
        {
            if (c.getResult() != File()) loadSong (c.getResult());
        });
    }

    bool loadSong (const File& file)
    {
        FileInputStream in (file);
        Song next;
        if (! in.openedOk() || ! next.load (in, file.getFileNameWithoutExtension()))
        {
            fail ("That file could not be read as a MIDI song.");
            return false;
        }
        useSong (std::move (next));
        return true;
    }

    void useSong (Song next)
    {
        endTest();
        engine.playing = false;
        {
            const ScopedLock sl (engine.lock);
            engine.song = std::move (next);
        }
        makeSectionButtons();
        setLoop (LoopMode::off);
        goTo (0);
    }

    void showLibrary()
    {
        if (songList == nullptr)
        {
            auto list = std::make_unique<PickList> ("Type to filter songs", "song", "Open");
            list->onChoose = [this] (const String& id) { loadFromLibrary (id); };
            list->addButton ("Add songs", [this] { addSongs(); });
            list->addButton ("Open folder", []
            {
                SongLibrary::folder().createDirectory();
                SongLibrary::folder().startAsProcess();
            });
            songList = std::make_unique<PickWindow> ("Song library", std::move (list));
        }
        songList->list.setItems (SongLibrary::items (SongLibrary::folder(), builtInItems()));
        songList->open();
    }

    void loadFromLibrary (const String& id)
    {
        if (id.startsWith (SongLibrary::builtIn))
        {
            for (auto& s : builtInSongs())
            {
                if (id != String (SongLibrary::builtIn) + s.name) continue;
                MemoryInputStream in (s.data, (size_t) s.size, false);
                Song next;
                if (next.load (in, s.name)) useSong (std::move (next));
            }
        }
        else if (! loadSong (File (id))) return;
        songList->setVisible (false);
        getTopLevelComponent()->toFront (true);
        grabKeyboardFocus();
    }

    void addSongs()
    {
        chooser = std::make_unique<FileChooser> ("Add MIDI files to your library", File(), "*.mid;*.midi");
        chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles
                                | FileBrowserComponent::canSelectMultipleItems, [this] (const FileChooser& c)
        {
            if (c.getResults().isEmpty()) return;
            const auto failed = SongLibrary::add (c.getResults(), SongLibrary::folder());
            songList->list.setItems (SongLibrary::items (SongLibrary::folder(), builtInItems()));
            if (! failed.isEmpty()) fail ("These could not be added: " + failed.joinIntoString (", "));
        });
    }
    void choosePlugin()
    {
        if (pianoList == nullptr)
        {
            auto list = std::make_unique<PickList> ("Type to filter, for example: piano", "plugin", "Load");
            list->onChoose = [this] (const String& file) { loadPlugin (file, true); };
            pianoList = std::make_unique<PickWindow> ("Load piano", std::move (list));
        }
        pianoList->list.setItems (PluginList::items (formats));
        pianoList->open();
    }
    // keeps the loaded piano's own settings for next time
    void savePiano()
    {
        if (auto* p = engine.getPlugin()) PluginSettings::save (*p, PluginSettings::fileFor (pianoFile));
    }

    void rememberPiano()
    {
        if (engine.getPlugin() == nullptr) return;
        settingsFile.setValue ("piano", pianoFile);
        settingsFile.saveIfNeeded();
    }

    void rememberPianoSoon()
    {
        SafePointer<MainComponent> safe (this);
        Timer::callAfterDelay (3000, [safe]() mutable { if (safe != nullptr) safe->rememberPiano(); });
    }

    // The window cannot be drawn while a plugin loads, so the message goes on the screen first.
    void loadPlugin (const String& file, bool showPanel)
    {
        if (loadingPiano.isNotEmpty()) return;
        if (pianoList != nullptr) pianoList->setVisible (false);
        loadingPiano = PluginList::nameOf (file);
        loadingDrawn = false;
        ticksToLoad = 60;               // at most: a minimised window is never drawn
        startLoading = [this, file, showPanel] { loadNow (file, showPanel); };
        refresh();
    }

    // called on every frame
    void loadWhenShown()
    {
        if (startLoading == nullptr) return;
        if (loadingDrawn) ticksToLoad = jmin (ticksToLoad, 3);      // time for the drawing to reach the screen
        if (--ticksToLoad <= 0) std::exchange (startLoading, nullptr)();
    }

    void doneLoading()
    {
        loadingPiano.clear();
        refresh();
    }

    void loadFailed (const String& message)
    {
        doneLoading();
        fail (message);
    }

    void loadNow (const String& file, bool showPanel)
    {
        savePiano();
        const auto name = PluginList::nameOf (file);
        OwnedArray<PluginDescription> found;
        for (auto* f : formats.getFormats())
            if (f->fileMightContainThisPluginType (file)) f->findAllTypesForFile (found, file);
        if (found.isEmpty()) return loadFailed (name + " could not be opened. Its license may have expired, or it may need the internet.");
        const PluginDescription* instrument = nullptr;
        for (auto* d : found) if (instrument == nullptr && d->isInstrument) instrument = d;
        if (instrument == nullptr) return loadFailed (name + " is an effect, not an instrument.");
        auto* device = devices.getCurrentAudioDevice();
        formats.createPluginInstanceAsync (*instrument, device ? device->getCurrentSampleRate() : 44100.0,
                                           device ? device->getCurrentBufferSizeSamples() : 512,
                                           [this, safe = SafePointer<MainComponent> (this), file, showPanel] (std::unique_ptr<AudioPluginInstance> p, const String& error)
        {
            if (safe == nullptr) return;
            if (p == nullptr) return loadFailed ("The plugin did not load. " + error);
            editorWindow.reset();
            PluginSettings::restore (*p, PluginSettings::fileFor (file));
            engine.setPlugin (std::move (p));
            pianoFile = file;
            PluginList::remember (file);
            if (showPanel) showPluginEditor();
            doneLoading();
            rememberPianoSoon();
        });
    }

    void fail (const String& message)
    {
        AlertWindow::showAsync (MessageBoxOptions::makeOptionsOk (MessageBoxIconType::WarningIcon, "Falling Notes", message), nullptr);
    }

    struct PluginWindow : DocumentWindow
    {
        PluginWindow (AudioPluginInstance& p) : DocumentWindow (p.getName(), Colours::darkgrey, closeButton)
        {
            setUsingNativeTitleBar (true);
            if (auto* e = p.createEditorAndMakeActive()) setContentOwned (e, true);
            else setContentOwned (new GenericAudioProcessorEditor (p), true);
            centreWithSize (getWidth(), getHeight());
            setVisible (true);
        }
        std::function<void()> onClose;
        void closeButtonPressed() override { setVisible (false); if (onClose) onClose(); }
    };

    void showPluginEditor()
    {
        if (editorWindow != nullptr) editorWindow->setVisible (true);
        else if (auto* p = engine.getPlugin())
        {
            editorWindow = std::make_unique<PluginWindow> (*p);
            editorWindow->onClose = [this] { savePiano(); };
        }
    }

    void showSettings()
    {
        DialogWindow::LaunchOptions o;
        auto* panel = new AudioDeviceSelectorComponent (devices, 0, 0, 2, 2, true, false, true, false);
        panel->setSize (500, 450);
        o.content.setOwned (panel);
        o.dialogTitle = "Audio and MIDI";
        o.launchAsync();
    }

    static PropertiesFile::Options settingsOptions()
    {
        PropertiesFile::Options o;
        o.applicationName = "settings";
        o.filenameSuffix = ".xml";
        o.folderName = "Falling Notes";
        o.osxLibrarySubFolder = "Application Support";
        o.millisecondsBeforeSaving = 1000;
        return o;
    }

    PropertiesFile settingsFile { settingsOptions() };
    Engine engine;
    AudioDeviceManager devices;
    AudioSourcePlayer player;
    AudioPluginFormatManager formats;
    std::unique_ptr<FileChooser> chooser;
    std::unique_ptr<PluginWindow> editorWindow;
    String pianoFile;                   // the loaded piano plugin
    String loadingPiano;                // the name of the plugin being loaded, or empty
    bool loadingDrawn = false;          // whether that name has been drawn yet
    int ticksToLoad = 0;
    std::function<void()> startLoading;
    std::unique_ptr<PickWindow> pianoList, songList;
    TextButton open { "Open song" }, library { "Song library" }, play { "Play" }, restart { "Restart" }, both { "Both" }, left { "Left" },
               right { "Right" }, wait { "Wait for me" }, mute { "Mute my part" }, piano { "Load piano" },
               pianoWindow { "Piano panel" }, settings { "Settings" },
               loopSection { "Loop section" }, loopBars { "Loop 2 bars" }, memory { "Memory test" }, timed { "Timed test" },
               fingers { "Finger numbers" }, showHands { "Show hands" }, themes { "Theme" };
    std::unique_ptr<SongTest> test;     // covers the window while it is open
    bool partSilent = false;            // during a timed test
    OwnedArray<TextButton> sectionButtons;
    LoopMode loopMode = LoopMode::off;
    std::vector<std::pair<Rectangle<int>, String>> captions;    // names above the button groups
    size_t velocityCaption = 0;         // which of those shows the velocity numbers
    int infoTop = 50;                   // the line with the song name and volume
    int stripBottom = 100;              // where the falling notes start
    Slider speed { Slider::LinearHorizontal, Slider::TextBoxRight }, volume { Slider::LinearHorizontal, Slider::TextBoxRight },
           velocity { Slider::TwoValueHorizontal, Slider::NoTextBox };
    std::vector<std::pair<Rectangle<float>, size_t>> shown;
    const Theme* theme = &Theme::all().front();
    struct Sounding { int pitch; Colour colour; float age; };
    std::map<int, Sounding> sounding;   // by note number in the song, or below 0 for your own keys
    Rectangle<float> keyArea[128];      // where each key was last drawn; empty if off the screen
    HandOverlay handView[2];            // right, left
    NoteGlow noteGlow;
    Sparks sparks;
    Smoke smoke;
    Random random;
    double lastEffects = 0;
    std::deque<double> recentNotes;     // when the song's notes of the last second started
    std::map<int, Held> held;           // by pitch
    std::set<int> fresh;                // wanted notes pressed for this step
    int hands = 3, wrong = 0;
    bool waiting = false, muteMine = false;
};

class App : public JUCEApplication
{
public:
    const String getApplicationName() override    { return "Falling Notes"; }
    const String getApplicationVersion() override { return "0.1.0"; }

    void initialise (const String& commandLine) override
    {
        window = std::make_unique<Window> (getApplicationName());
        window->getContentComponent()->grabKeyboardFocus();
        if (! commandLine.startsWith ("--")) static_cast<MainComponent*> (window->getContentComponent())->reopenPiano();
        if (commandLine.startsWith ("--check "))
        {
            static_cast<MainComponent*> (window->getContentComponent())->check (File (commandLine.substring (8).unquoted()));
            quit();
        }
        if (commandLine.startsWith ("--shot "))
            Timer::callAfterDelay (500, [this, path = commandLine.substring (7).unquoted()]
            {
                auto* main = static_cast<MainComponent*> (window->getContentComponent());
                main->preview (13.0);
                auto image = main->createComponentSnapshot (main->getLocalBounds());
                File (path).deleteFile();
                FileOutputStream out { File (path) };
                PNGImageFormat().writeImageToStream (image, out);
                quit();
            });
    }
    void shutdown() override { window.reset(); }

private:
    struct Window : DocumentWindow
    {
        Window (const String& name) : DocumentWindow (name, Colours::black, allButtons)
        {
            setUsingNativeTitleBar (true);
            setContentOwned (new MainComponent(), true);
            setResizable (true, false);
            centreWithSize (getWidth(), getHeight());
            setVisible (true);
        }
        void closeButtonPressed() override { JUCEApplication::getInstance()->systemRequestedQuit(); }
    };
    std::unique_ptr<Window> window;
};

START_JUCE_APPLICATION (App)
