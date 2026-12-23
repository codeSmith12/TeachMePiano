#include <juce_audio_utils/juce_audio_utils.h>
#include "BinaryData.h"
#include "Engine.h"
#include <set>

using namespace juce;

static const Colour handColour[2] { Colour (0xff5cb8ff), Colour (0xffff8cd8) };
static bool isBlack (int p) { const int c = p % 12; return c == 1 || c == 3 || c == 6 || c == 8 || c == 10; }

class MainComponent : public Component, private Timer
{
public:
    MainComponent()
    {
        for (auto* b : { &open, &play, &restart, &both, &left, &right, &wait, &mute, &piano, &pianoWindow, &settings })
        {
            addAndMakeVisible (b);
            b->setWantsKeyboardFocus (false);
            b->setColour (TextButton::buttonOnColourId, Colour (0xff4f8cf2));
        }
        open.onClick     = [this] { chooseSong(); };
        play.onClick     = [this] { togglePlay(); };
        restart.onClick  = [this] { goTo (0); };
        both.onClick     = [this] { choose (3); };
        left.onClick     = [this] { choose (2); };
        right.onClick    = [this] { choose (1); };
        wait.onClick     = [this] { setWaiting (! waiting); };
        mute.onClick     = [this] { muteMine = ! muteMine; refresh(); };
        piano.onClick    = [this] { choosePlugin(); };
        pianoWindow.onClick = [this] { showPluginEditor(); };
        settings.onClick = [this] { showSettings(); };

        addAndMakeVisible (speed);
        speed.setRange (25, 150, 5);
        speed.setValue (100);
        speed.setTextValueSuffix ("% speed");
        speed.setWantsKeyboardFocus (false);
        speed.onValueChange = [this] { engine.speed = speed.getValue() / 100.0; };

        MemoryInputStream demo (BinaryData::OdeToJoy_mid, BinaryData::OdeToJoy_midSize, false);
        engine.song.load (demo, "Ode to Joy");

        addDefaultFormatsToManager (formats);
        devices.initialiseWithDefaultDevices (0, 2);
        for (auto& d : MidiInput::getAvailableDevices()) devices.setMidiInputDeviceEnabled (d.identifier, true);
        devices.addMidiInputDeviceCallback ({}, &engine);
        player.setSource (&engine);
        devices.addAudioCallback (&player);

        setWantsKeyboardFocus (true);
        setSize (1200, 720);
        refresh();
        startTimerHz (60);
    }

    ~MainComponent() override
    {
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

    // used for automated screenshots
    void preview (double beat) { engine.seek (beat); refresh(); }

    void resized() override
    {
        auto row = getLocalBounds().removeFromTop (40).reduced (4);
        for (auto [b, w] : std::initializer_list<std::pair<Component*, int>> {
                 { &open, 80 }, { &play, 60 }, { &restart, 70 }, { &right, 60 }, { &left, 50 }, { &both, 50 },
                 { &wait, 100 }, { &mute, 100 }, { &piano, 90 }, { &pianoWindow, 90 }, { &settings, 90 } })
            b->setBounds (row.removeFromLeft (w).reduced (2));
        speed.setBounds (row.reduced (2));
    }

    bool keyPressed (const KeyPress& k) override
    {
        if (k == KeyPress::spaceKey)     { togglePlay(); return true; }
        if (k == KeyPress::leftKey)      { stepNote (-1); return true; }
        if (k == KeyPress::rightKey)     { stepNote (1); return true; }
        return false;
    }

    void paint (Graphics& g) override
    {
        g.fillAll (Colour (0xff141418));
        auto area = getLocalBounds().toFloat().withTrimmedTop (44);
        g.setColour (Colours::white);
        g.setFont (FontOptions (15.0f));
        auto info = area.removeFromTop (24).reduced (8, 0);
        const auto& song = engine.song;
        g.drawText (song.name + "   bar " + String ((int) (engine.position / song.beatsPerBar) + 1)
                        + (song.guessedHands ? "   (hands are guessed: click a note to switch it)" : ""),
                    info, Justification::centredLeft);
        if (waiting)
            g.drawText ("Wrong keys: " + String (wrong), info, Justification::centredRight);

        const auto keys = area.removeFromBottom (jlimit (70.0f, 140.0f, area.getHeight() * 0.2f));
        int lo = 127, hi = 0;
        for (auto& n : song.notes) { lo = jmin (lo, n.pitch); hi = jmax (hi, n.pitch); }
        lo = jmax (21, lo - 2);
        hi = jmin (108, hi + 2);
        while (isBlack (lo)) --lo;
        while (isBlack (hi)) ++hi;

        int whites = 0;
        for (int p = lo; p <= hi; ++p) if (! isBlack (p)) ++whites;
        const float w = keys.getWidth() / (float) whites;
        Rectangle<float> key[128];
        float x = 0;
        for (int p = lo; p <= hi; ++p)
        {
            if (isBlack (p)) key[p] = { x - w * 0.3f, keys.getY(), w * 0.6f, keys.getHeight() * 0.62f };
            else           { key[p] = { x, keys.getY(), w, keys.getHeight() }; x += w; }
        }

        const double now = engine.position, ahead = 6.0;
        const float perBeat = area.getHeight() / (float) ahead;
        auto yFor = [&] (double beat) { return keys.getY() - (float) (beat - now) * perBeat; };

        g.setColour (Colour (0xff3a3a46));
        for (double b = std::ceil (now / song.beatsPerBar) * song.beatsPerBar; b < now + ahead; b += song.beatsPerBar)
            g.fillRect (0.0f, yFor (b), keys.getWidth(), 1.0f);

        Colour lit[128] {};
        shown.clear();
        for (size_t i = 0; i < song.notes.size(); ++i)
        {
            const auto& n = song.notes[i];
            if (n.start > now + ahead) break;
            if (n.start + n.length <= now || n.pitch < lo || n.pitch > hi) continue;
            Rectangle<float> r (key[n.pitch].getX() + 1, jmax (area.getY(), yFor (n.start + n.length)), key[n.pitch].getWidth() - 2, 0);
            r.setBottom (jmin (keys.getY(), yFor (n.start)) - 2);
            if (r.getHeight() < 2) r.setHeight (2);
            const auto colour = handColour[n.hand].darker (isBlack (n.pitch) ? 0.4f : 0.0f);
            g.setColour (colour);
            g.fillRoundedRectangle (r, 3.0f);
            shown.push_back ({ r, i });
            if (r.getHeight() > 14)
            {
                g.setColour (Colour (0xff101014));
                g.drawText (MidiMessage::getMidiNoteName (n.pitch, true, false, 4), r.withTrimmedTop (r.getHeight() - 16), Justification::centred);
            }
            if (n.start <= now + 0.001) lit[n.pitch] = colour;
        }

        for (auto& [pitch, good] : held)
            lit[pitch] = ! waiting ? Colour (0xffffd966) : good ? Colour (0xff3fd873) : Colour (0xffee3333);

        for (int black = 0; black < 2; ++black)
            for (int p = lo; p <= hi; ++p)
            {
                if (isBlack (p) != (black == 1)) continue;
                g.setColour (lit[p] != Colour() ? lit[p] : black ? Colour (0xff0d0d10) : Colour (0xfff0f0ea));
                g.fillRect (key[p].reduced (0.5f, 0));
                if (p % 12 == 0)
                {
                    g.setColour (Colours::grey);
                    g.drawText ("C" + String (p / 12 - 1), key[p].withTrimmedTop (key[p].getHeight() - 18), Justification::centred);
                }
            }
        g.setColour (Colour (0xffffcc4d));
        g.fillRect (0.0f, keys.getY() - 2, keys.getWidth(), 2.0f);
    }

    void mouseDown (const MouseEvent& e) override
    {
        grabKeyboardFocus();
        if (! engine.song.guessedHands) return;
        for (auto it = shown.rbegin(); it != shown.rend(); ++it)
            if (it->first.contains (e.position))
            {
                const ScopedLock sl (engine.lock);
                auto& n = engine.song.notes[it->second];
                n.hand = 1 - n.hand;
                engine.silence();
                repaint();
                return;
            }
    }

private:
    void timerCallback() override
    {
        std::vector<MidiMessage> messages;
        {
            const ScopedLock sl (engine.inputLock);
            messages.swap (engine.input);
        }
        for (auto& m : messages) key (m.getNoteNumber(), m.isNoteOn());
        if (play.getButtonText() != (engine.playing ? "Stop" : "Play")) refresh();
        repaint();
    }

    bool mine (const Note& n) const { return (hands & (1 << n.hand)) != 0; }

    // Wait for me: move on only when the whole chord is held, freshly pressed, with no wrong key down.
    void key (int pitch, bool down)
    {
        if (! down) held.erase (pitch);
        else
        {
            bool good = false;
            for (auto i : chord()) good = good || engine.song.notes[i].pitch == pitch;
            held[pitch] = good;
            if (waiting && ! good) ++wrong;
            if (good) fresh.insert (pitch);
        }
        if (! down) fresh.erase (pitch);
        if (! waiting) return;

        const auto wanted = chord();
        if (wanted.empty()) return;
        for (auto i : wanted) if (fresh.count (engine.song.notes[i].pitch) == 0) return;
        for (auto& [p, ok] : held) if (! ok) return;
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

    void togglePlay()
    {
        if (waiting) setWaiting (false);
        if (! engine.playing && engine.position >= engine.song.length) engine.seek (0);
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
        engine.mutedHands = muteMine ? hands : 0;
        play.setButtonText (engine.playing ? "Stop" : "Play");
        right.setToggleState (hands == 1, dontSendNotification);
        left.setToggleState (hands == 2, dontSendNotification);
        both.setToggleState (hands == 3, dontSendNotification);
        wait.setToggleState (waiting, dontSendNotification);
        mute.setToggleState (muteMine, dontSendNotification);
        pianoWindow.setEnabled (engine.getPlugin() != nullptr);
        repaint();
    }

    void chooseSong()
    {
        chooser = std::make_unique<FileChooser> ("Open a MIDI file", File(), "*.mid;*.midi");
        chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [this] (const FileChooser& c)
        {
            const auto file = c.getResult();
            if (file == File()) return;
            FileInputStream in (file);
            Song next;
            if (! in.openedOk() || ! next.load (in, file.getFileNameWithoutExtension()))
            {
                AlertWindow::showAsync (MessageBoxOptions::makeOptionsOk (MessageBoxIconType::WarningIcon, "Falling Notes", "That file could not be read as a MIDI song."), nullptr);
                return;
            }
            engine.playing = false;
            {
                const ScopedLock sl (engine.lock);
                engine.song = std::move (next);
            }
            goTo (0);
        });
    }

    void choosePlugin()
    {
        chooser = std::make_unique<FileChooser> ("Choose a piano plugin", File(), "*.vst3;*.component");
        // Windows turns the dialog into a folder picker if folders are allowed
       #if JUCE_WINDOWS
        const int flags = FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles;
       #else
        const int flags = FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles
                            | FileBrowserComponent::canSelectDirectories;
       #endif
        chooser->launchAsync (flags, [this] (const FileChooser& c)
        {
            const auto file = c.getResult();
            if (file == File()) return;
            OwnedArray<PluginDescription> found;
            for (auto* f : formats.getFormats())
                if (f->fileMightContainThisPluginType (file.getFullPathName()))
                    f->findAllTypesForFile (found, file.getFullPathName());
            if (found.isEmpty()) return fail ("No plugin was found in that file.");
            auto* device = devices.getCurrentAudioDevice();
            formats.createPluginInstanceAsync (*found[0], device ? device->getCurrentSampleRate() : 44100.0,
                                               device ? device->getCurrentBufferSizeSamples() : 512,
                                               [this] (std::unique_ptr<AudioPluginInstance> p, const String& error)
            {
                if (p == nullptr) return fail ("The plugin did not load. " + error);
                editorWindow.reset();
                engine.setPlugin (std::move (p));
                refresh();
                showPluginEditor();
            });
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
        void closeButtonPressed() override { setVisible (false); }
    };

    void showPluginEditor()
    {
        if (editorWindow != nullptr) editorWindow->setVisible (true);
        else if (auto* p = engine.getPlugin()) editorWindow = std::make_unique<PluginWindow> (*p);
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

    Engine engine;
    AudioDeviceManager devices;
    AudioSourcePlayer player;
    AudioPluginFormatManager formats;
    std::unique_ptr<FileChooser> chooser;
    std::unique_ptr<PluginWindow> editorWindow;
    TextButton open { "Open song" }, play { "Play" }, restart { "Restart" }, both { "Both" }, left { "Left" },
               right { "Right" }, wait { "Wait for me" }, mute { "Mute my part" }, piano { "Load piano" },
               pianoWindow { "Piano panel" }, settings { "Settings" };
    Slider speed { Slider::LinearHorizontal, Slider::TextBoxRight };
    std::vector<std::pair<Rectangle<float>, size_t>> shown;
    std::map<int, bool> held;           // pitch -> was it a wanted note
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
