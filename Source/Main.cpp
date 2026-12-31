#include <juce_audio_utils/juce_audio_utils.h>
#include "BinaryData.h"
#include "PianoData.h"
#include "Engine.h"
#include "Plugins.h"
#include "BuiltInSongs.h"
#include "Scales.h"
#include "Chords.h"
#include "Arpeggios.h"
#include "PlanPanel.h"
#include "SectionNames.h"
#include "HandPicker.h"
#include "EditPanel.h"
#include "NotesPanel.h"
#include "EarPanel.h"
#include "ReadPanel.h"
#include "SongTest.h"
#include "ProgressView.h"
#include "Recordings.h"
#include "Drill.h"
#include "PianoSize.h"
#include "PlayedChords.h"
#include "SongParts.h"
#include "PianoPanel.h"
#include "ButtonsPanel.h"
#include "Look.h"
#include "WelcomePanel.h"
#include "AboutPanel.h"
#include "Tour.h"
#include "ComputerKeys.h"
#include "HandOverlay.h"
#include "Theme.h"
#include "Effects.h"
#include <deque>
#include <set>

using namespace juce;

class MainComponent : public Component, private Timer
{
private:
    AppLook look;                       // before everything that is drawn with it
public:
    MainComponent()
    {
        LookAndFeel::setDefaultLookAndFeel (&look);
        for (auto* b : { &library, &scales, &play, &listen, &restart, &both, &left, &right, &mute, &wait, &settings, &loopMenu, &memoryMenu, &soundMenu, &viewMenu, &planButton, &session, &progressButton, &metronome, &notesButton })
        {
            addAndMakeVisible (b);
            b->setWantsKeyboardFocus (false);
        }
        for (auto* b : { &open, &piano, &pianoWindow, &loopSection, &loopBars, &addBefore, &addAfter, &testLoop, &memory, &timed, &fingers, &showHands, &showChords, &themes, &editNotes, &levelButton, &hintButton, &sheetOff, &sheetBoth, &sheetOnly }) b->setWantsKeyboardFocus (false);
        dressButtons();
        makePopovers();
        for (auto* b : { &drillSkip, &drillStop, &startNow, &replayToggle, &replayClose, &replaySave, &seeBoth, &seeMine, &seeSong, &showNotes })
        {
            addChildComponent (b);
            b->setWantsKeyboardFocus (false);
        }
        addChildComponent (notes);
        notes.theme = &theme;
        notes.onChange = [this] { keepNotes(); };
        notes.onDone   = [this] { keepNotes(); saveProgress(); };
        notes.onClose  = [this] { closeNotes(); };
        notesButton.onClick = [this] { notes.isVisible() ? closeNotes() : openNotes(); };
        addChildComponent (tourRing);
        addChildComponent (tour);
        tour.theme = tourRing.theme = &theme;
        tour.onEnd = later ([this] { endTour(); });
        addChildComponent (picker);
        picker.onScope = [this] (Repeats::Scope s) { scope = s; showPicker(); };
        picker.onHand  = [this] (int hand) { giveTo (hand); };
        picker.onSkip  = [this] (bool skip) { skipPicked (skip); };
        picker.onSection = [this]
        {
            if (! picked.empty()) sectionAtNoteMenu (engine.song.notes[*picked.begin()].start).showMenuAsync (PopupMenu::Options().withTargetComponent (picker.section));
        };
        picker.onUndo  = [this] { undoSwitch(); };
        picker.onClose = [this] { closePicker(); };
        addChildComponent (editPanel);
        editPanel.onHand     = [this] (int hand) { giveEdited (hand); };
        editPanel.onRemove   = [this] { removePicked(); };
        editPanel.onRecord   = [this] { recording ? stopRecording() : startRecording(); };
        editPanel.onByKey    = [this] { byKey = ! byKey; stepAt = -1; picked.clear(); stopEditSound(); showEditPanel(); };
        editPanel.onUndo     = [this] { undoEdit (editsBefore, editsAfter); };
        editPanel.onRedo     = [this] { undoEdit (editsAfter, editsBefore); };
        editPanel.onOriginal = [this] { changeNotes ([] (SongProgress& p) { p.edits = {}; }); };
        editPanel.onGrid     = [this] { showGridMenu(); };
        editPanel.onDone     = [this] { stopEditing(); };
        editNotes.onClick    = [this] { closePopovers(); editing ? stopEditing() : askToEdit(); };
        editNotes.setTooltip ("Add, move or remove notes, for when the song has mistakes in it");
        drillSkip.onClick = [this] { skipDrillSpot(); };
        showNotes.onClick = [this] { showAllNotes(); };
        showNotes.setTooltip ("To hide notes again, open Memory at the top");
        drillStop.onClick = [this] { stopDrill (false, true); };
        startNow.onClick  = [this] { if (readyToPlay) { readyToPlay = false; placeStartBanner(); playNow(); } };
        replayToggle.onClick = [this]
        {
            replayWithSong = ! replayWithSong;
            replayToggle.setButtonText (replayWithSong ? "With the song" : "Only me");
            engine.setReplayWithSong (replayWithSong);
            repaint();
        };
        seeBoth.onClick = [this] { see (Seen::both); };
        seeMine.onClick = [this] { see (Seen::mine); };
        seeSong.onClick = [this] { see (Seen::song); };
        seeBoth.setConnectedEdges (Button::ConnectedOnRight);
        seeMine.setConnectedEdges (Button::ConnectedOnLeft | Button::ConnectedOnRight);
        seeSong.setConnectedEdges (Button::ConnectedOnLeft);
        replaySave.onClick = [this]
        {
            if (const auto* r = progress.recording (lastTakeWhen)) saveRecording (progress.id, lastTakeWhen, ! r->saved);
            placeReplayBanner();
        };
        replayClose.onClick = [this]
        {
            const bool back = replayFromProgress;
            stopHearBack();
            if (back) showProgress (ProgressPanel::recordings);
        };
        open.onClick     = [this] { chooseSong(); };
        library.onClick  = [this] { showLibrary(); };
        scales.onClick   = [this] { showScales(); };
        play.onClick     = [this] { if (listening) stopListening(); togglePlay(); };
        listen.onClick   = [this] { if (recording) stopRecording(); else listening ? stopListening() : startListening(); };
        restart.onClick  = [this] { restartSong(); };
        session.onClick  = [this] { showSessionMenu(); };
        metronome.onClick = [this] { settingsFile.setValue ("metronome", ! settingsFile.getBoolValue ("metronome", false)); lastKeyTime = jmax (lastKeyTime, clock() - 5); refresh(); };
        levelButton.onClick = [this] { showLevelMenu(); };
        hintButton.onClick  = [this] { giveHint(); };
        progressButton.onClick = [this] { showProgress(); };
        loopSection.onClick = [this] { setLoop (loopMode == LoopMode::section ? LoopMode::off : LoopMode::section); };
        loopBars.onClick    = [this] { setLoop (loopMode == LoopMode::twoBars ? LoopMode::off : LoopMode::twoBars); };
        addBefore.onClick   = [this] { extendLoopBy (-1); };
        addAfter.onClick    = [this] { extendLoopBy (1); };
        testLoop.onClick    = [this]
        {
            closePopovers();
            if (! engine.isLooping()) setLoop (LoopMode::section);
            startTest (false);
        };
        memory.onClick   = [this] { startTest (false); };
        timed.onClick    = [this] { startTest (true); };
        fingers.onClick   = [this] { settingsFile.setValue ("fingers", ! settingsFile.getBoolValue ("fingers", true)); refresh(); };
        showChords.onClick = [this] { settingsFile.setValue ("chords", ! settingsFile.getBoolValue ("chords", false)); playedChords.clear(); refresh(); };
        showHands.onClick = [this] { settingsFile.setValue ("hands", ! settingsFile.getBoolValue ("hands", true)); refresh(); };
        sheetOff.onClick  = [this] { showSheet (0); };
        sheetBoth.onClick = [this] { showSheet (1); };
        sheetOnly.onClick = [this] { showSheet (2); };
        both.onClick     = [this] { choose (3); };
        left.onClick     = [this] { choose (2); };
        right.onClick    = [this] { choose (1); };
        wait.onClick     = [this] { setWaiting (! waiting); };
        mute.onClick     = [this] { showHearMenu(); };
        piano.onClick    = [this] { choosePlugin(); };
        pianoWindow.onClick = [this] { showPluginEditor(); };
        settings.onClick = [this] { showSettings(); };
        themes.onClick   = [this] { showThemes(); };

        addAndMakeVisible (speed);
        speed.setRange (25, 150, 5);
        speed.setValue (100);
        speed.setTextValueSuffix ("%");
        speed.setTextBoxStyle (Slider::NoTextBox, true, 0, 0);     // the caption above it says it
        speed.setWantsKeyboardFocus (false);
        speed.onValueChange = [this]
        {
            engine.speed = speed.getValue() / 100.0;
            if (run.active) run.speeds.push_back ({ engine.position, engine.speed });
        };

        addAndMakeVisible (volume);
        volume.setRange (0, 400, 5);
        volume.setSkewFactorFromMidPoint (100);
        volume.setValue (settingsFile.getDoubleValue ("volume", 100), dontSendNotification);
        engine.volume = (float) volume.getValue() / 100.0f;
        volume.setDoubleClickReturnValue (true, 100);
        volume.setTextValueSuffix ("%");
        volume.setTextBoxStyle (Slider::NoTextBox, true, 0, 0);
        volume.setTooltip ("Volume of everything. Go above 100% for a quiet piano plugin; double-click for 100%");
        volume.setWantsKeyboardFocus (false);
        volume.onValueChange = [this]
        {
            engine.volume = (float) volume.getValue() / 100.0f;
            settingsFile.setValue ("volume", volume.getValue());
            repaint();                  // its caption
        };

        velocity.setVisible (true);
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
        progress = store.load (String (SongLibrary::builtIn) + "Ode to Joy");

        makeSectionButtons();

        addDefaultFormatsToManager (formats);
        devices.initialiseWithDefaultDevices (0, 2);
        for (auto& d : MidiInput::getAvailableDevices()) devices.setMidiInputDeviceEnabled (d.identifier, true);
        devices.addMidiInputDeviceCallback ({}, &engine);
        midiList = MidiInput::getAvailableDevices();
        midiConnection = MidiDeviceListConnection::make ([safe = SafePointer<MainComponent> (this)] { if (safe != nullptr) safe->midiDevicesChanged(); });
        buttons.fromString (settingsFile.getValue ("midiButtons"));
        buttons.onChange = [this] { settingsFile.setValue ("midiButtons", buttons.toString()); takeButtons(); };
        takeButtons();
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
        midiConnection.reset();
        delete buttonsWindow.getComponent();
        LookAndFeel::setDefaultLookAndFeel (nullptr);
        rememberPlace();
        keepNotes();
        saveProgress();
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
        if (file.isEmpty()) return usePiano (PianoStyle::standard().id, false);
        if (PianoStyle::isBuiltIn (file)) return usePiano (file, false);
        settingsFile.removeValue ("piano");
        settingsFile.saveIfNeeded();
        loadPlugin (file, false);
    }

    // the app starts with Wait for me on
    // The app opens with what you had open last: the song or exercise, the place in it, the hands, speed and loop.
    // Only after reopenPlace, so that an automated check leaves it alone.
    void rememberPlace()
    {
        if (! keepsPlace || progress.id.isEmpty()) return;
        double at = listening ? listenFrom : drill.active ? drill.spotStart : engine.position.load();
        const auto mode = drill.active ? drill.savedLoopMode : loopMode;
        const double from = drill.active ? drill.savedLoopStart : engine.isLooping() ? engine.getLoopStart() : at;
        if (mode == LoopMode::off && wantedNotes (at + 0.05, 1e9).empty()) at = 0;       // you had finished it
        settingsFile.setValue ("lastPiece", progress.id);
        settingsFile.setValue ("lastFiles", progress.path);
        settingsFile.setValue ("lastPlace", String (at) + "|" + String (hands) + "|" + String (drill.active ? drill.savedSpeed : speed.getValue())
                                                + "|" + String ((int) mode) + "|" + String (from) + "|" + String (drill.active ? drill.savedLoopEnd : engine.getLoopEnd()));
    }

    void reopenPlace()
    {
        const auto id = settingsFile.getValue ("lastPiece"), paths = settingsFile.getValue ("lastFiles");
        const auto place = StringArray::fromTokens (settingsFile.getValue ("lastPlace"), "|", "");
        keepsPlace = true;
        const auto asNew = [this] { openPiece (String (SongLibrary::builtIn) + "Clair de Lune (Debussy)"); };       // the first thing people see
        if (id.isEmpty()) return asNew();
        if (paths.isNotEmpty())                                 // your own song. If it is gone, start as if new, without a message
        {
            const auto files = StringArray::fromLines (paths);
            for (auto& f : files) if (! File::isAbsolutePath (f) || ! File (f).existsAsFile()) return asNew();
            if (! (files.size() == 2 ? loadHands (HandFiles (File (files[0]), File (files[1]))) : loadSong (File (files[0])))) return asNew();
        }
        else if (! id.startsWith (SongLibrary::builtIn) && ! isExerciseId (id)) return asNew();
        else if (! openPiece (id)) return asNew();
        if (place.size() != 5 && place.size() != 6) return;        // 5: before several sections could be on a loop
        const auto inSong = [this] (const String& s) { const double b = s.getDoubleValue(); return b >= 0 && b < engine.song.length ? b : 0.0; };
        choose (jlimit (0, 3, place[1].getIntValue()));
        speed.setValue (place[2].getDoubleValue(), sendNotificationSync);
        if (const int mode = place[3].getIntValue(); mode == (int) LoopMode::section || mode == (int) LoopMode::twoBars)
        {
            goTo (inSong (place[4]));
            setLoop ((LoopMode) mode);
            if (const double end = place[5].getDoubleValue(); mode == (int) LoopMode::section && end > engine.getLoopEnd() + 0.05)
                loopSections (loopedSections().first, engine.song.sectionAt (end - 0.05));
        }
        goTo (inSong (place[0]));
    }

    static bool isExerciseId (const String& id) { return id.startsWith ("scale:") || id.startsWith ("chord:") || id.startsWith ("arpeggio:"); }

    void waitAtStart() { setWaiting (settingsFile.getBoolValue ("waitAtStart", true)); }

    // Asked once, at the first start. Settings can ask again.
    void welcomeAtStart() { if (! settingsFile.containsKey ("skill")) showWelcome(); }

    void showWelcome()
    {
        stopEditing();
        if (isGoing()) togglePlay();
        if (drill.active) stopDrill (false, true);
        endTest();
        stopHearBack();
        closeCard();
        closeProgress();
        welcome = std::make_unique<WelcomePanel> (settingsFile.getValue ("skill"), theme);
        welcome->onChoose = [safe = SafePointer<MainComponent> (this)] (const Skill& s) { MessageManager::callAsync ([safe, &s] { if (safe != nullptr) safe->useSkill (s); }); };
        welcome->onSkip = later ([this] { skipWelcome(); });
        addAndMakeVisible (*welcome);
        welcome->setBounds (getLocalBounds());
        grabKeyboardFocus();
    }

    void skipWelcome()
    {
        const bool first = ! settingsFile.containsKey ("skill");
        if (first) settingsFile.setValue ("skill", "none");
        closeProgress();
        if (first) startTour();
    }

    //==============================================================================
    // The tour. Learning a song in the order that works best, then what else there is.
    void startTour()
    {
        stopEditing();
        if (isGoing()) togglePlay();
        if (drill.active) stopDrill (false, true);
        endTest();
        stopHearBack();
        closeCard();
        closeProgress();
        closePopovers();
        closePicker();
        const auto song = progress.id;
        tour.start ({
            { nullptr, "Welcome to TeachMePiano", "Notes fall towards the keys and show you what to play. This short tour shows how to learn a song with it. Try the buttons as we go, and take your time.", {} },
            { &library, "Choose a song", "Songs has 41 pieces, from beginner to expert, and opens your own MIDI files. If you are new to the piano, pick one of the beginner songs.", [this, song] { return progress.id != song; } },
            { &listen, "Listen first", "Click Listen to hear how the song should sound. There is nothing to play yet. Click it again to stop.", [this] { return listening; } },
            { &right, "Start with one hand", "Click Right to learn only the right hand, and play each note when it reaches the keys. If it is too fast, move the speed slider to the left.", [this] { return hands == 1; } },
            { &left, "Then swap", "When the right hand feels easy, click Left and do the same with the left hand.", [this] { return hands == 2; } },
            { &both, "Put them together", "Click Both to play with two hands. Play to the end of the song to see a score for each hand, and to earn stars.", [this] { return hands == 3; } },
            { &wait, "Wait for me", "While this is on, the song waits until you press the right keys. Turn it off when you are ready to keep up with the music.", [this, was = waiting]() mutable { const bool changed = ! listening && was != waiting; return changed; } },
            { &memoryMenu, "Play it from memory", "Under Memory you can hide the notes little by little, or take the memory test and play with nothing to read from.", [this] { return memoryPopover.isVisible() || test != nullptr; } },
            { &scales, "Exercises", "Scales, chords and arpeggios to train your fingers, and ear training to recognize what you hear.", [this] { return isExercise() || earPanel != nullptr || (scaleList != nullptr && scaleList->isVisible()); } },
            { &planButton, "Daily plan", "Not sure what to practice today? The daily plan picks exercises and songs for you, based on what you have played.\n\nThat is all. Have fun! You can see this tour again from Settings.", [this] { return planPanel != nullptr; } } });
        placeTour();
        grabKeyboardFocus();
    }

    void endTour()
    {
        tour.stop();
        tourRing.setVisible (false);
    }

    int belowBanners() const
    {
        return (showNotes.isVisible() ? hiddenBannerBounds().getBottom() : drill.active ? drillBannerBounds().getBottom() : readyToPlay ? startBannerBounds().getBottom() : bannerTop()) + 8;
    }

    // Your own notes about this song. Playing goes on while they are open.
    void openNotes()
    {
        closePopovers();
        notes.show (progress.notes, isExercise());
        if (! notes.moved) notes.setTopLeftPosition (notesButton.getX(), belowBanners());
        notes.setVisible (true);
        notes.keepInside();
        notes.toFront (false);
        notes.editor.moveCaretToEnd();
        notes.editor.grabKeyboardFocus();
    }

    // Read from the text itself, as the message about a change comes a little later.
    void keepNotes()
    {
        const auto text = notes.editor.getText();
        if (text == progress.notes) return;
        progress.notes = text;
        progressChanged = true;
    }

    void closeNotes()
    {
        keepNotes();
        notes.setVisible (false);
        saveProgress();
        grabKeyboardFocus();
    }

    // Under the buttons, below whatever else is there. Away while something covers the screen, and one line while you play.
    void placeTour()
    {
        if (! tour.isOn()) return;
        tour.follow (isGoing() || clock() - lastKeyTime < 4);
        const bool show = ! hasPanel() && test == nullptr && card == nullptr && ! picker.isVisible() && ! replayMode && ! editing;
        auto* target = tour.step().target;
        tourRing.setVisible (show && target != nullptr);
        tour.setVisible (show);
        if (! show) return;
        int y = belowBanners();
        for (auto* p : popovers()) if (p->isVisible()) y = jmax (y, p->getBottom() + 8);
        const int middle = target != nullptr ? target->getBounds().getCentreX() : getWidth() / 2;
        tour.setTopLeftPosition (jlimit (10, jmax (10, getWidth() - tour.getWidth() - 10), middle - tour.getWidth() / 2), y);
        if (target != nullptr) tourRing.setBounds (target->getBounds().expanded (4));
    }

    void useSkill (const Skill& s)
    {
        const bool first = ! settingsFile.containsKey ("skill");
        settingsFile.setValue ("skill", s.id);
        settingsFile.setValue ("fingers", s.fingers);
        settingsFile.setValue ("hands", s.hands);
        settingsFile.setValue ("waitAtStart", s.wait);
        settingsFile.setValue ("scaleOctaves", s.octaves);
        settingsFile.setValue ("planMinutes", s.minutes);
        savePlanOff (std::set<String> (s.off.begin(), s.off.end()));
        closeProgress();
        setWaiting (s.wait);
        refresh();
        if (first) startTour();
    }

    // a built-in piano that is not remembered, for --test
    void tryPiano()
    {
        usePiano (PianoStyle::standard().id, false, false);
        pianoFile.clear();
    }

    // used for automated screenshots
    void preview (double beat) { engine.seek (beat); refresh(); }

    // Three rows that are the same height in every window: where to go, what to do while practicing, and the song as a map.
    // What is needed only now and then is in the popovers. The falling notes get all the rest.
    static constexpr int headerHeight = 50, controlHeight = 46, mapHeight = 34;

    void resized() override
    {
        const int buttonHeight = 32, y1 = (headerHeight - buttonHeight) / 2, y2 = headerHeight + (controlHeight - buttonHeight) / 2;
        const bool narrow = getWidth() < 1000;
        int x = 10;
        const auto put = [&] (Component& b, int y, int w, int gap = 4) { b.setBounds (x, y, w, buttonHeight); x += w + gap; };
        const auto putRight = [&] (Component& b, int y, int w, int gap = 4) { x -= w; b.setBounds (x, y, w, buttonHeight); x -= gap; };

        put (library, y1, narrow ? 58 : 64);
        put (scales, y1, narrow ? 80 : 84);
        put (notesButton, y1, 30, 0);
        titleArea.setBounds (x + (narrow ? 4 : 6), 0, 0, headerHeight);
        x = getWidth() - 10;
        putRight (settings, y1, 34);
        putRight (progressButton, y1, narrow ? 92 : 98);
        putRight (planButton, y1, narrow ? 78 : 84, narrow ? 6 : 18);
        putRight (viewMenu, y1, 62);
        putRight (soundMenu, y1, 72);
        putRight (memoryMenu, y1, 84);
        titleArea.setRight (jmax (titleArea.getX(), x - 8));

        const int gap = narrow ? 8 : 14;
        const bool named = getWidth() >= 1120;          // else the mute button is only its picture
        x = 10;
        put (restart, y2, 34);
        put (play, y2, narrow ? 74 : 84);
        put (listen, y2, narrow ? 60 : 72, gap);
        put (wait, y2, narrow ? 92 : 104, gap);
        put (left, y2, narrow ? 46 : 50, 0);
        put (both, y2, narrow ? 46 : 50, 0);
        put (right, y2, narrow ? 50 : 54);
        mute.getProperties().set ("iconOnly", ! named);
        put (mute, y2, named ? 146 : 34, gap);
        const int afterHands = x;
        x = getWidth() - 10;
        putRight (session, y2, narrow ? 100 : 116);
        putRight (metronome, y2, 34);
        putRight (loopMenu, y2, narrow ? 64 : 70, gap);
        // speed and volume share what is left, each with its caption above it
        const int between = narrow ? 10 : 18, each = jlimit (40, 240, (x - afterHands - between) / 2);
        speedCaption.setBounds (afterHands, y2, each, 15);
        speed.setBounds (afterHands, y2 + 14, each, buttonHeight - 14);
        volumeCaption = speedCaption.translated (each + between, 0);
        volume.setBounds (speed.getBounds().translated (each + between, 0));

        stripBottom = headerHeight + controlHeight + mapHeight;
        placeSections();
        levelButton.setVisible (progress.id.isNotEmpty());
        hintButton.setVisible (isExercise());           // songs have it in the menu
        for (auto* p : popovers()) if (p->isVisible()) p->layOut();
        if (notes.isVisible()) notes.keepInside();
        placeDrillBanner();
        placeStartBanner();
        placeReplayBanner();
        if (welcome) welcome->setBounds (getLocalBounds());
        if (test != nullptr) test->setBounds (getLocalBounds());
        if (panel != nullptr) panel->setBounds (getLocalBounds());
        if (planPanel) planPanel->setBounds (getLocalBounds());
        if (earPanel) earPanel->setBounds (getLocalBounds());
        if (readPanel) readPanel->setBounds (getLocalBounds());
        placeCard();
    }

    // Computer keys are followed here for speed, and on every frame, which also lets go of them when the window loses the keyboard.
    bool keyStateChanged (bool) override
    {
        followComputerKeys();
        return false;
    }

    bool usesComputerKeys() const { return settingsFile.getBoolValue ("computerKeys", false); }

    void followComputerKeys()
    {
        if (! usesComputerKeys() && computerKeys.held.empty()) return;
        const auto mods = ModifierKeys::currentModifiers;
        const bool allowed = usesComputerKeys() && hasFocus() && nameBox == nullptr && ! notes.isTyping() && ! mods.isCtrlDown() && ! mods.isAltDown() && ! mods.isCommandDown();
        computerKeys.follow (allowed, [this] (int note, bool down)
        {
            auto m = down ? MidiMessage::noteOn (1, note, (uint8) 89) : MidiMessage::noteOff (1, note);       // there is no soft or loud
            m.setTimeStamp (clock());
            engine.handleIncomingMidiMessage (nullptr, m);
        });
    }

    bool hasFocus() const { return hasKeyboardFocus (true) && Process::isForegroundProcess(); }

    bool keyPressed (const KeyPress& k) override
    {
        // these play notes instead of being shortcuts, and must not make Windows beep
        const auto letter = CharacterFunctions::toLowerCase ((juce_wchar) k.getKeyCode());
        if (usesComputerKeys() && ! k.getModifiers().isCtrlDown() && ! k.getModifiers().isAltDown() && ! k.getModifiers().isCommandDown() && String ("awsedftgyhujkolp;'zx").containsChar (letter)) return true;
        if (test != nullptr)
        {
            if (k == KeyPress::spaceKey) test->isRunning() ? test->finishIfStarted() : test->replayIfOffered();
            else if (k == KeyPress::escapeKey) endTest();
            return true;
        }
        if (earPanel != nullptr)
        {
            if (k == KeyPress::spaceKey) earPanel->pressMain();
            else if (k == KeyPress::escapeKey) closeProgress();
            return true;
        }
        if (readPanel != nullptr)
        {
            if (k == KeyPress::spaceKey) readPanel->pressMain();
            else if (k == KeyPress::escapeKey) closeProgress();
            return true;
        }
        if (hasPanel())
        {
            if (k == KeyPress::escapeKey) welcome != nullptr ? skipWelcome() : closeProgress();
            else if (k == KeyPress::spaceKey && planPanel) planPanel->pressMain();
            return true;
        }
        if (k == KeyPress::escapeKey) for (auto* p : popovers()) if (p->isVisible()) { closePopovers(); return true; }
        if (editing) return editKey (k);
        if (card != nullptr && k == KeyPress::spaceKey)  { card->pressMain(); return true; }
        if (card != nullptr && k == KeyPress::escapeKey) { closeCard(); return true; }
        if (k == KeyPress::escapeKey && picker.isVisible()) { closePicker(); return true; }
        if (k == KeyPress::escapeKey && notes.isVisible()) { closeNotes(); return true; }
        if (k == KeyPress::escapeKey && tour.isOn()) { endTour(); return true; }
        if (letter == 'z' && k.getModifiers().isCommandDown() && ! k.getModifiers().isShiftDown()) { undoSwitch(); return true; }
        if (k == KeyPress::spaceKey)     { togglePlay(); return true; }
        if (letter == (usesComputerKeys() ? 'n' : 'h')) { giveHint(); return true; }
        if (k == KeyPress::leftKey)      { stepNote (-1); return true; }
        if (k == KeyPress::rightKey)     { stepNote (1); return true; }
        return false;
    }

    void paint (Graphics& g) override
    {
        const double began = clock();
        const ScopeGuard measure { [&] { paintTime += (jmin (0.05, clock() - began) - paintTime) * 0.1; } };
        g.fillAll (theme->back);
        auto area = getLocalBounds().toFloat();
        const auto& song = engine.song;
        drawHeader (g);

        drawSongBar (g);
        area.setTop ((float) stripBottom);
        // The size of the keys and notes does not depend on whether the hands are shown, or on the song.
        const float roomForHands = HandOverlay::spaceFor (area.getHeight());
        const float keyHeight = jlimit (70.0f, 140.0f, (area.getHeight() - roomForHands) * 0.2f);
        const float perBeat = (area.getHeight() - roomForHands - keyHeight) / 6.0f;
        const bool drawsHands = showHands.getToggleState() && ! editing && sheetShown() != 2;       // on their own, they and the keys would give the sheet away
        const float handSpace = drawsHands || editing ? roomForHands : 0.0f;       // while editing, the panel is there
        area.removeFromBottom (handSpace);
        auto keys = area.removeFromBottom (keyHeight);
        const int sheetMode = sheetShown();
        sheetArea = {};
        if (sheetMode == 1) sheetArea = area.removeFromTop (sheetHeight());
        if (sheetMode == 2)
        {
            sheetArea = area.withTrimmedTop (46);       // under the banners
            area.setTop (area.getBottom());
        }
        const auto& size = PianoSize::find (settingsFile.getIntValue ("keys", 88));
        int lo = size.lowest, hi = size.highest();
        PianoSize::fit (song.notes, lo, hi);
        int whites = 0;
        for (int p = lo; p <= hi; ++p) if (! isBlackKey (p)) ++whites;
        // a small piano in a wide window does not fill it, or the hands would be too small for the keys
        keys = keys.withSizeKeepingCentre (jmin (keys.getWidth(), (float) whites * HandOverlay::widestKey (roomForHands)), keyHeight);
        const float w = keys.getWidth() / (float) whites;
        auto& key = keyArea;
        for (auto& k : key) k = {};
        float x = keys.getX();
        for (int p = lo; p <= hi; ++p)
        {
            if (isBlackKey (p)) key[p] = { x - w * 0.3f, keys.getY(), w * 0.6f, keys.getHeight() * 0.62f };
            else           { key[p] = { x, keys.getY(), w, keys.getHeight() }; x += w; }
        }

        const double now = shownBeat(), ahead = area.getHeight() / perBeat;        // in beats
        fallTop = area.getY();
        fallBottom = keys.getY();
        fallPerBeat = perBeat;
        fallNow = now;
        auto yFor = [&] (double beat) { return keys.getY() - (float) (beat - now) * perBeat; };

        // a line at each C with its name at the top, and one at each bar with its number at the left
        const auto octaveColour = theme->dimText.withAlpha (0.42f);
        g.setFont (FontOptions (11.5f));
        for (int p = lo; p <= hi; ++p)
        {
            if (p % 12 != 0 || sheetMode == 2) continue;
            g.setColour (octaveColour);
            if (p > lo) g.fillRect (key[p].getX() - 0.5f, area.getY(), 1.0f, area.getHeight());
            g.setColour (theme->dimText);
            g.drawText ("C" + String (p / 12 - 1), Rectangle<float> (key[p].getX() + 4, area.getY() + 2, 30, 14), Justification::centredLeft, false);
        }
        for (double b = std::ceil (now / song.beatsPerBar) * song.beatsPerBar; b < now + ahead && sheetMode != 2; b += song.beatsPerBar)
        {
            const float y = yFor (b);
            g.setColour (theme->lines);
            g.fillRect (keys.getX(), y, keys.getWidth(), 1.0f);
            if (y < area.getY() + 32) continue;         // no room under the names of the Cs
            g.setColour (theme->dimText);
            g.drawText ("Bar " + String (roundToInt (b / song.beatsPerBar) + 1), Rectangle<float> (keys.getX() + 4, y - 15, 60, 14), Justification::centredLeft, false);
        }

        if (editing) drawGrid (g, { keys.getX(), area.getY(), keys.getWidth(), area.getHeight() }, now, ahead);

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
        // hidden notes leave only a faint dashed line, so that you can see when to play but not what
        g.setColour (theme->dimText.withAlpha (0.4f));
        for (double start : hidden)
        {
            if (start < now || start > now + ahead || hinted.count (start) > 0 || replayMode || editing) continue;
            const float dashes[] { 3, 9 }, y = yFor (start) - 2;
            g.drawDashedLine ({ keys.getX(), y, keys.getRight(), y }, dashes, 2, 1.0f);
        }
        for (size_t i = 0; i < song.notes.size(); ++i)
        {
            const auto n = drawnNote (i);
            if (song.notes[i].start > now + ahead + (dragged != Dragged::nothing ? 64 : 0) || seesOnlyMine()) break;      // those being moved can come from far
            if (n.start > now + ahead || n.start + n.length <= now || n.pitch < lo || n.pitch > hi || isHidden (n)) continue;
            Rectangle<float> r (key[n.pitch].getX() + 1, yFor (n.start + n.length), key[n.pitch].getWidth() - 2, 0);
            r.setBottom (jmin (keys.getY(), yFor (n.start)) - 2);
            if (r.getHeight() < 2) r.setHeight (2);
            falling.push_back ({ r, i });
        }

        const bool hasBoundary = drill.active || engine.isLooping();
        const double boundaryEnd = drill.active ? drill.spotEnd : engine.getLoopEnd();

        // all the light goes behind all the notes. Its colour follows the note's, in 16 steps
        if (glow)
            for (auto& [r, i] : falling)
            {
                const auto n = drawnNote (i);
                if (n.skip || (hasBoundary && n.start >= boundaryEnd - 0.02)) continue;
                const float down = jlimit (0.0f, 1.0f, (r.getCentreY() - area.getY()) / jmax (1.0f, area.getHeight()));
                noteGlow.drawLight (g, r, noteFill[n.hand][isBlackKey (n.pitch) ? 1 : 0].getColourAtPosition (std::round (down * 16) / 16.0));
            }

        for (auto& [r, i] : falling)
        {
            const auto n = drawnNote (i);
            const bool pastEnd = hasBoundary && n.start >= boundaryEnd - 0.02;
            const float corner = jmin (6.0f, r.getWidth() * 0.25f, r.getHeight() * 0.5f);
            if (n.skip)                 // only a faint outline, to find it again
            {
                shown.push_back ({ r.getIntersection (area), i });
                g.setColour (theme->dimText.withAlpha (0.5f));
                g.drawRoundedRectangle (r.reduced (0.75f), corner, 1.2f);
                continue;
            }
            if (pastEnd)
                g.setColour (theme->hand[n.hand][1].withMultipliedBrightness (isBlackKey (n.pitch) ? 0.78f : 1.0f).withAlpha (0.22f));
            else
                g.setGradientFill (noteFill[n.hand][isBlackKey (n.pitch) ? 1 : 0]);
            g.fillRoundedRectangle (r, corner);
            if (glow && ! pastEnd) noteGlow.drawHighlight (g, r, corner);
            shown.push_back ({ r.getIntersection (area), i });
            if (r.getHeight() > 14 && ! pastEnd)
            {
                g.setColour (Colour (0xff101014));
                const auto name = MidiMessage::getMidiNoteName (n.pitch, true, false, 4);
                const auto label = ! fingers.getToggleState() || n.finger == 0 ? name
                                 : r.getWidth() > 30 ? name + "  " + String (n.finger) : String (n.finger);
                g.setFont (FontOptions (r.getWidth() < 22 ? 11.5f : 15.0f));
                g.drawText (label, r.withTrimmedTop (r.getHeight() - 16).expanded (8, 0), Justification::centred, false);
            }
            if (! pastEnd && n.start <= now + 0.001) lit[n.pitch] = theme->hand[n.hand][0].interpolatedWith (theme->hand[n.hand][1], 0.4f).darker (isBlackKey (n.pitch) ? 0.3f : 0.0f);
        }

        // the name of each chord, to the right of its lowest edge. A hidden chord's name is hidden too
        g.setFont (FontOptions (17.0f, Font::bold));
        for (auto& c : song.chordNames)
        {
            float right = 0, bottom = 0;
            for (auto& [r, i] : falling)
                if (std::abs (song.notes[i].start - c.start) < 0.02 && r.getRight() > right) { right = r.getRight(); bottom = r.getBottom(); }
            if (right == 0) continue;
            auto place = Rectangle<float> (right + 10, bottom - 22, 180, 20);
            g.setColour (theme->bar);
            if (c.numeral.isNotEmpty()) g.drawText (c.numeral, place.removeFromLeft (jmax (32.0f, 12.0f * (float) c.numeral.length())), Justification::centredLeft, false);
            g.setColour (theme->text);
            g.drawText (c.name, place, Justification::centredLeft, false);
        }
        if (seesOnlyMine())
            for (size_t i = 0; i < lastTake->notes.size() && i < playedHands.size(); ++i)
            {
                const auto& n = lastTake->notes[i];
                if (n.startBeat > now + ahead || n.endBeat <= now || n.pitch < lo || n.pitch > hi) continue;
                const int h = playedHands[i], black = isBlackKey (n.pitch) ? 1 : 0;
                const auto r = playedBounds (n, keys, yFor);
                g.setGradientFill (noteFill[h][black]);
                g.fillRoundedRectangle (r, jmin (6.0f, r.getWidth() * 0.25f, r.getHeight() * 0.5f));
                if (n.startBeat <= now + 0.001) lit[n.pitch] = theme->hand[h][0].interpolatedWith (theme->hand[h][1], 0.4f).darker (black ? 0.3f : 0.0f);
            }
        drawChordBadge (g, area, keys);
        drawPlayedChords (g, area, keys);

        if (hasBoundary && boundaryEnd >= now && boundaryEnd <= now + ahead)
        {
            const float y = yFor (boundaryEnd);
            g.setColour (theme->bar);
            g.fillRect (keys.getX(), y - 1.5f, keys.getWidth(), 2.5f);
            const auto tag = Rectangle<float> (keys.getX() + 6, jmax (area.getY() + 2, y - 22), 86, 18);
            g.setColour (theme->back.withAlpha (0.9f));
            g.fillRoundedRectangle (tag, 4);
            g.setColour (theme->bar);
            g.drawRoundedRectangle (tag, 4, 1.0f);
            g.setFont (FontOptions (12.0f));
            g.drawText (drill.active ? "End of spot" : "Loop end", tag, Justification::centred);
        }

        if (replayMode && lastTake != nullptr && lastTake->valid && seen != Seen::song)
            drawTakeOverlay (g, area, keys, now, ahead, lo, hi, yFor);

        drawPicked (g);
        if (editing) drawStep (g, { keys.getX(), area.getY(), keys.getWidth(), area.getHeight() });
        drawPedal (g, area, now, perBeat);
        sparks.draw (g, glow);
        g.restoreState();

        g.setFont (FontOptions (15.0f));
        if (sheetMode == 2 && ! listening && ! replayMode) std::fill (std::begin (lit), std::end (lit), Colour());      // you read it from the sheet
        for (auto& [pitch, h] : held) lit[pitch] = heldColour (h);
        if (sheetMode > 0) drawSheet (g, now, sheetMode == 2);

        const bool letters = usesComputerKeys();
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
                if (const auto letter = letters ? computerKeys.letterFor (p) : String(); letter.isNotEmpty())
                {
                    g.setColour (black ? Colours::white : Colour (0xff202028));
                    g.drawText (letter, black ? key[p].withTrimmedTop (key[p].getHeight() * 0.3f).withHeight (16).expanded (4, 0) : key[p].withTrimmedTop (key[p].getHeight() - 33).withHeight (16), Justification::centred, false);
                }
            }
        // a long note you let go of too soon: its key gets a frame until you press it again
        for (int p : letGo())
            if (! key[p].isEmpty())
            {
                const auto r = key[p].reduced (2.5f);
                g.setColour (Colours::black);
                g.drawRoundedRectangle (r, 3, 5.0f);
                g.setColour (Colours::white);
                g.drawRoundedRectangle (r, 3, 2.5f);
            }
        // the octave lines carry on between the keys, B to the left and C to the right
        g.setColour (theme->accent);
        for (int p = lo + 1; p <= hi; ++p)
            if (p % 12 == 0) g.fillRect (key[p].getX() - 1, keys.getY(), 2.0f, keys.getHeight());
        g.setColour (theme->bar);
        g.fillRect (keys.getX(), keys.getY() - 2, keys.getWidth(), 2.0f);
        if (glow)
        {
            g.saveState();
            g.reduceClipRegion (area.withBottom (keys.getBottom()).getSmallestIntegerContainer());
            for (auto& [id, a] : sounding)
                if (! key[a.pitch].isEmpty())
                    drawFlare (g, { key[a.pitch].getCentreX(), keys.getY() - 1 }, jlimit (36.0f, 110.0f, w * 2.0f), a.colour, 0.15f + 0.35f * std::exp (-a.age * 1.2f) + 0.5f * std::exp (-a.age * 5.0f));
            g.restoreState();
        }

        if (drawsHands && ! seesOnlyMine())         // they show how the song is played
        {
            for (int h = 0; h < 2; ++h)
                if ((hands & (1 << h)) && showsHand (h, now)) handView[h].draw (g, song, hidden.empty() ? song.chords[h] : visibleChords[h], h, { keys, key, w, handSpace, now, song.bpmAt (now) * engine.speed / 60.0, engine.playing, glow, refreshTime * everyRefresh < 0.009 && (frameCount + h) % 2 == 1 }, theme->hand[h][1]);
            g.setColour (theme->dimText);
            g.setFont (FontOptions (12.0f));
            g.drawText ("Hands and fingers are estimates. What works best varies from person to person.",
                        getLocalBounds().removeFromBottom (18).reduced (8, 0), Justification::centredLeft);
        }
        if (const auto help = inputHelp(); help.isNotEmpty() && ! editing)
        {
            g.setColour (theme->dimText);
            g.setFont (FontOptions (12.0f));
            g.drawText (help, getLocalBounds().removeFromBottom (18).reduced (8, 0).withTrimmedLeft (drawsHands ? 460 : 0), Justification::centredRight);
        }
        fireworks.draw (g, glow);
        drawDrillBanner (g);
        drawHiddenBanner (g);
        drawStartBanner (g);
        drawNotice (g);
        drawReplayBanner (g);
    }

    //==============================================================================
    // Sheet music: 0 not shown, 1 a line of it above the falling notes, 2 instead of them. Not while editing, which needs the falling notes.
    int sheetShown() const { return editing ? 0 : jlimit (0, 2, settingsFile.getIntValue ("sheet", 0)); }

    void showSheet (int mode)
    {
        settingsFile.setValue ("sheet", mode);
        refresh();
        resized();              // the banners go below it
    }

    // The keys and the falling notes keep their size, so you see a little less far ahead.
    float sheetHeight() const
    {
        const float all = (float) (getHeight() - stripBottom), hands = HandOverlay::spaceFor (all);
        return jlimit (110.0f, 230.0f, (all - hands - jlimit (70.0f, 140.0f, (all - hands) * 0.2f)) * 0.5f);
    }

    int bannerTop() const { return stripBottom + (sheetShown() == 1 ? roundToInt (sheetHeight()) : 0); }

    void drawSheet (Graphics& g, double now, bool alone)
    {
        const auto& song = engine.song;
        const bool going = engine.playing || listening || replayMode;
        std::vector<size_t> notesNow;
        if (! going) notesNow = chord();
        else for (size_t i = 0; i < song.notes.size() && song.notes[i].start <= now; ++i) if (! song.notes[i].skip && song.notes[i].start + song.notes[i].length > now) notesNow.push_back (i);

        // everything that changes its colours
        int64 colours = (int64) (pointer_sized_int) theme * 31 + hands + (replayMode ? 8 : 0);
        for (auto* list : { &hidden, &hinted }) { colours = colours * 1000003 + 7; for (double b : *list) colours = colours * 1000003 + (int64) std::llround (b * 960); }
        for (size_t i = 0; i < song.notes.size(); ++i) if (song.notes[i].skip) colours = colours * 1000003 + (int64) i;

        const SheetView::Look look { theme->dimText, theme->back, theme->text, [&] (size_t i)
        {
            const auto& n = song.notes[i];
            if (isHidden (n)) return Colours::transparentBlack;
            if (n.skip) return theme->dimText.withAlpha (0.4f);
            return theme->hand[n.hand][0].withAlpha ((hands & (1 << n.hand)) != 0 ? 1.0f : 0.45f);
        } };
        g.saveState();
        g.reduceClipRegion (sheetArea.getSmallestIntegerContainer());
        g.setColour (theme->back);
        g.fillRect (sheetArea);
        sheet.draw (g, sheetArea, song, now, alone, notesNow, colours, look);
        if (sheet.tooFree())
        {
            g.setColour (theme->dimText);
            g.setFont (FontOptions (16.0f));
            g.drawFittedText ("This song was played too freely to write it down: its notes do not fall on the beats.", sheetArea.reduced (40, 10).toNearestInt(), Justification::centred, 2);
        }
        if (! alone)
        {
            g.setColour (theme->lines);
            g.fillRect (sheetArea.withTop (sheetArea.getBottom() - 1));
        }
        g.restoreState();
    }

    void jumpOnSheet (Point<float> p)
    {
        if (test != nullptr || hasPanel() || drill.active) return;
        const double beat = sheet.beatAt (p);
        if (beat < 0) return;
        double best = beat, least = 0.2;        // the note itself, as the sheet rounds a little
        for (auto& n : engine.song.notes) if (const double d = std::abs (n.start - beat); d < least) { least = d; best = n.start; }
        jumpTo (best);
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

    // The bars at the top: a little lighter than the stage below. The song, and where you are in it.
    void drawHeader (Graphics& g)
    {
        g.setColour (theme->back.interpolatedWith (theme->button, 0.6f));
        g.fillRect (0, 0, getWidth(), stripBottom);
        g.setColour (theme->dimText.withAlpha (0.14f));
        g.fillRect (0, headerHeight, getWidth(), 1);

        const auto& song = engine.song;
        auto r = titleArea;
        g.setColour (theme->text);
        g.setFont (FontOptions (19.0f, Font::bold));
        g.drawFittedText (song.name, r.removeFromTop (28).withTrimmedTop (5), Justification::centredLeft, 1, 0.8f);
        String info = "Bar " + String ((int) (engine.position / song.beatsPerBar) + 1) + " of " + String (jmax (1, (int) song.lengthInBars())), again;
        if (waiting)
        {
            for (int p : letGo()) again << (again.isEmpty() ? "Press " : " and ") << MidiMessage::getMidiNoteName (p, true, true, 4);
            if (again.isNotEmpty()) info = again + " again";
            info << "   Wrong keys: " << wrong;
        }
        if (! progress.skipped.empty()) info << "   " << (int) progress.skipped.size() << (progress.skipped.size() == 1 ? " note skipped" : " notes skipped");
        if (! progress.edits.empty()) info << "   Notes edited";
        if (! song.guessedHands && ! editing && canSwitch() && song.notes.size() > 0) info << "   Double-click a note to switch its hand";
        info << (! song.guessedHands || editing ? String() : progress.handFixes.empty() ? String ("   Hands are guessed: double-click a note to switch it, drag to pick several")
                    : "   Hands are guessed, " + String (progress.handFixes.size()) + " corrected: double-click a note to switch it, drag to pick several")
             << loopText() << sizeText() << levelText();
        g.setColour (again.isNotEmpty() ? theme->bar : theme->dimText);
        g.setFont (FontOptions (14.5f));
        g.drawText (info, r.removeFromTop (18), Justification::centredLeft);

        g.setColour (theme->text);
        g.setFont (FontOptions (13.0f));
        g.drawText (speedText() + (speedCaption.getWidth() >= 105 ? "  (" + String (roundToInt (speed.getValue())) + "%)" : String()), speedCaption.withTrimmedLeft (2), Justification::centredLeft);
        g.drawFittedText ("Volume " + String (roundToInt (volume.getValue())) + "%", volumeCaption.withTrimmedLeft (2), Justification::centredLeft, 1, 0.8f);
    }

    // The names of the sections, each under its part of the map.
    void placeSections()
    {
        const auto bar = songBar();
        const auto& sections = engine.song.sections;
        for (int i = 0; i < sectionButtons.size() && i < (int) sections.size(); ++i)
        {
            const auto xFor = [&] (double beat) { return bar.getX() + bar.getWidth() * (float) jlimit (0.0, 1.0, beat / songBarEnd()); };
            const float from = i == 0 ? bar.getX() : xFor (sections[(size_t) i].start), to = i + 1 < (int) sections.size() ? xFor (sections[(size_t) i + 1].start) : bar.getRight();
            sectionButtons[i]->setBounds (Rectangle<float> (from, bar.getBottom() + 1, jmax (1.0f, to - from - 2), (float) stripBottom - bar.getBottom() - 2).toNearestInt());
            sectionButtons[i]->setVisible (sections.size() > 1 || ! isExercise());
        }
    }

    void dressButtons()
    {
        for (auto* b : { &library, &scales, &memoryMenu, &soundMenu, &viewMenu, &planButton, &progressButton, &settings, &restart, &metronome, &session, &loopMenu, &notesButton }) b->getProperties().set ("kind", "quiet");
        for (auto* b : { &memoryMenu, &soundMenu, &viewMenu, &loopMenu }) b->getProperties().set ("opens", true);
        const auto icon = [] (TextButton& b, const char* name, const char* tip) { b.getProperties().set ("icon", name); b.getProperties().set ("iconOnly", true); b.setTooltip (tip); };
        icon (settings, "settings", "Settings");
        icon (restart, "restart", "Back to the start");
        icon (metronome, "metronome", "Metronome");
        icon (notesButton, "notes", "Your notes about this song");
        play.getProperties().set ("icon", "play");
        play.setToggleState (true, dontSendNotification);       // the main button
        play.setTooltip ("Space");
        listen.setTooltip ("Hear the song from here. Nothing to play, and nothing is marked");
        mute.getProperties().set ("icon", "sound");
        wait.setTooltip ("The song waits until you play the right notes");
        left.setConnectedEdges (Button::ConnectedOnRight);
        both.setConnectedEdges (Button::ConnectedOnLeft | Button::ConnectedOnRight);
        right.setConnectedEdges (Button::ConnectedOnLeft);
        left.setTooltip ("Practice the left hand");
        both.setTooltip ("Practice both hands");
        right.setTooltip ("Practice the right hand");
        planButton.onClick = [this] { planRun.on ? showPlanMenu() : showPlan(); };
    }

    std::array<Popover*, 4> popovers() { return { &loopPopover, &memoryPopover, &soundPopover, &viewPopover }; }

    void makePopovers()
    {
        const auto named = [] (const char* text) { return [text] { return String (text); }; };
        loopPopover.addRow ([this] { return loopMode == LoopMode::off ? String ("Repeat") : "Repeating " + loopNames(); }, { &loopSection, &loopBars });
        loopPopover.addRow (named ("Loop more, or drag across the names"), { &addBefore, &addAfter });
        loopPopover.addRow ([this] { return String (engine.isLooping() ? "Play the loop from memory" : "Play this section from memory"); }, { &testLoop });
        memoryPopover.addRow (named ("Hide notes, to learn it by heart"), { &levelButton, &hintButton });
        memoryPopover.addRow ([this] { return "Test yourself on " + (engine.isLooping() ? "the loop, " + loopBarNames() : String (isExercise() ? "the whole exercise" : "the whole song")); }, { &memory, &timed });
        soundPopover.addRow ([this] { return pianoText(); }, { &piano, &pianoWindow });
        soundPopover.addRow ([this] { return velocityText(); }, { &velocity });
        viewPopover.addRow (named ("How to see the song"), { &sheetOff, &sheetBoth, &sheetOnly });
        viewPopover.addRow (named ("On the notes and keys"), { &fingers, &showHands });
        viewPopover.addRow (named ("Names the chords you play"), { &showChords });
        viewPopover.addRow (named ("Colours and effects"), { &themes });
        viewPopover.addRow (named ("Correct mistakes in the song"), { &editNotes });
        for (auto* p : popovers())
        {
            addChildComponent (p);
            p->colours = [this] { return std::pair<Colour, Colour> { theme->back.interpolatedWith (theme->button, 0.9f), theme->dimText }; };
        }
        for (auto* b : { &loopSection, &loopBars, &addBefore, &addAfter, &testLoop, &memory, &timed, &fingers, &showHands, &showChords, &themes, &editNotes, &piano, &pianoWindow, &sheetOff, &sheetBoth, &sheetOnly }) b->setVisible (true);
        for (auto [button, popover] : { std::pair<TextButton*, Popover*> { &loopMenu, &loopPopover }, { &memoryMenu, &memoryPopover }, { &soundMenu, &soundPopover }, { &viewMenu, &viewPopover } })
            button->onClick = [this, b = button, p = popover]
            {
                const bool open = ! p->isVisible();
                closePopovers();
                if (open) p->openUnder (*b);
            };
    }

    // the piano you hear now: in the Piano menu, and when you point at its button
    String pianoText()
    {
        if (loadingPiano.isNotEmpty()) return "Loading " + loadingPiano + "...";
        if (builtInPiano != nullptr) return "Your piano: " + String (builtInPiano->name);
        if (auto* p = engine.getPlugin()) return "Your piano: " + p->getName();
        return "No piano loaded";
    }

    void closePopovers() { for (auto* p : popovers()) p->setVisible (false); }

    // How far into the song you are: a bar above the notes, with a gap between sections. Click it to go there.
    Rectangle<float> songBar() const { return { 10, (float) stripBottom - 30, (float) getWidth() - 20, 7 }; }
    double songBarEnd() const { return jmax (engine.song.beatsPerBar, engine.song.lengthInBars() * engine.song.beatsPerBar); }

    void drawSongBar (Graphics& g)
    {
        const auto bar = songBar();
        const double end = songBarEnd();
        const auto xFor = [&] (double beat) { return bar.getX() + bar.getWidth() * (float) jlimit (0.0, 1.0, beat / end); };
        const auto& sections = engine.song.sections;
        const float here = xFor (shownBeat());
        const bool picking = pickFrom >= 0 && pickFrom != pickTo;
        const bool some = picking || drill.active || engine.isLooping();       // then only that part is bright
        const float from = picking ? xFor (sections[(size_t) jmin (pickFrom, pickTo)].start) : some ? xFor (drill.active ? drill.spotStart : engine.getLoopStart()) : bar.getX();
        const float to = picking ? xFor (engine.song.sectionEnd (jmax (pickFrom, pickTo))) : some ? xFor (drill.active ? drill.spotEnd : engine.getLoopEnd()) : bar.getRight();
        for (size_t i = 0; i < jmax ((size_t) 1, sections.size()); ++i)
        {
            const float left = i == 0 ? bar.getX() : xFor (sections[i].start) + 1.5f;
            const float right = i + 1 < sections.size() ? xFor (sections[i + 1].start) - 1.5f : bar.getRight();
            if (right <= left) continue;
            const auto part = bar.withLeft (left).withRight (right);
            const auto fill = [&] (float a, float b, Colour c)
            {
                a = jmax (a, left);
                b = jmin (b, right);
                if (b <= a) return;
                g.saveState();
                g.reduceClipRegion (Rectangle<float> (a, part.getY(), b - a, part.getHeight()).getSmallestIntegerContainer());
                g.setColour (c);
                g.fillRoundedRectangle (part, 3);
                g.restoreState();
            };
            fill (left, right, theme->button.interpolatedWith (theme->dimText, some ? 0.1f : 0.25f));
            if (some) fill (from, to, theme->button.interpolatedWith (theme->dimText, 0.45f));
            fill (from, here, theme->accent);
        }
        g.setColour (theme->bar);           // where the notes that are about to change hands are
        for (auto i : alike) if (i < engine.song.notes.size()) g.fillRect (xFor (engine.song.notes[i].start) - 1, bar.getY() - 4, 2.0f, 3.0f);
        g.setColour (theme->text);
        g.fillEllipse (Rectangle<float> (10, 10).withCentre ({ jlimit (bar.getX() + 5, bar.getRight() - 5, here), bar.getCentreY() }));
    }

    // the start of the bar at that place, in beats
    double barInSongBar (float x) const
    {
        const double size = engine.song.beatsPerBar, wanted = jlimit (0.0, 1.0, (double) (x - songBar().getX()) / songBar().getWidth()) * songBarEnd();
        return jmin (std::floor (wanted / size), jmax (0.0, engine.song.lengthInBars() - 1)) * size;
    }

    //==============================================================================
    // Your own sections, saved with the song's progress. The MIDI file stays as it is.
    bool canEditSections() const
    {
        return progress.id.isNotEmpty() && ! isExercise() && ! editing && test == nullptr && ! hasPanel() && ! drill.active && ! engine.song.sections.empty();
    }

    void changeSections (std::function<void (Song&)> change)
    {
        if (! canEditSections()) return;
        Song before, after;                             // only what counts here
        before.sections = engine.song.sections;
        before.length = engine.song.length;
        before.beatsPerBar = engine.song.beatsPerBar;
        after = before;
        change (after);
        engine.song.sections = after.sections;          // the audio side never reads this
        progress.ownSections = after.sections;
        progress.sectionsChanged (before, after);
        sectionsWereChanged();
    }

    void restoreSections()
    {
        if (! canEditSections()) return;
        changeSections ([this] (Song& s) { s.sections = fileSections; });
        progress.ownSections.clear();
        progressChanged = true;
        saveProgress();
    }

    void sectionsWereChanged()
    {
        if (! progress.edits.empty())                   // the song can be shorter than its file
        {
            const ScopedLock sl (engine.lock);
            engine.song.fitLength (fileLength);
        }
        progressChanged = true;
        saveProgress();
        makeSectionButtons();
        if (loopMode == LoopMode::section)              // its section may be another one now
        {
            loopMode = LoopMode::off;
            engine.setLoop (0, 0);
            if (engine.playing || waiting) beginRun();
        }
        if (fades()) pickGaps();
        refresh();
    }

    void askForName (const String& question, const String& name, std::function<void (String)> onSave, Component* over = nullptr, int longest = 30)
    {
        nameBox = std::make_unique<NameBox> (question, name, theme, longest);
        nameBox->onSave = std::move (onSave);
        nameBox->onClose = later ([this, over] { nameBox.reset(); if (over == nullptr) grabKeyboardFocus(); });
        (over != nullptr ? over : this)->addAndMakeVisible (*nameBox);
        if (over != nullptr) nameBox->setCentrePosition (over->getLocalBounds().getCentre());
        else nameBox->setCentrePosition (getWidth() / 2, stripBottom + 90);
        nameBox->open();
    }

    PopupMenu sectionNamesMenu (std::function<void (String)> use, const String& question, const String& old) const
    {
        PopupMenu names;
        for (auto* n : { "Intro", "Verse", "Pre-chorus", "Chorus", "Bridge", "Solo", "Outro" }) names.addItem (n, [use, n] { use (n); });
        names.addSeparator();
        names.addItem ("Another name...", [this, use, question, old] { const_cast<MainComponent*> (this)->askForName (question, old, use); });
        return names;
    }

    // A section can start at any note, for songs that do not follow the bar lines. Played notes of a chord are never exactly together: the first counts.
    double momentOf (double beat) const
    {
        for (auto& n : engine.song.notes) if (n.start > beat - 0.05) return jmin (beat, n.start);
        return beat;
    }

    bool canStartAt (double beat) const
    {
        if (! canEditSections()) return false;
        const double at = momentOf (beat);
        return std::none_of (engine.song.sections.begin(), engine.song.sections.end(), [at] (auto& s) { return std::abs (s.start - at) < 0.05; });
    }

    String noteText (double beat) const
    {
        const double at = momentOf (beat);
        StringArray names;
        for (auto& n : engine.song.notes) if (n.start > at - 0.001 && n.start < at + 0.05 && names.size() < 4) names.addIfNotAlreadyThere (MidiMessage::getMidiNoteName (n.pitch, true, true, 4));
        return names.joinIntoString (" ") + " in bar " + String (barAt (at + 0.02));
    }

    PopupMenu sectionAtNoteMenu (double beat)
    {
        return sectionNamesMenu ([this, at = momentOf (beat)] (String n)
        {
            changeSections ([=] (Song& x) { x.setSection (at, n); });
            if (picker.isVisible()) showPicker();
        }, "Name of the section that starts at " + noteText (beat) + ":", {});
    }

    // for the bar that starts at this beat, and the section it is in
    void showSectionMenu (double beat)
    {
        if (! canEditSections()) return;
        PopupMenu menu;
        const int i = jmax (0, engine.song.sectionAt (beat));
        const auto& s = engine.song.sections[(size_t) i];
        const String bar = "bar " + String (barAt (beat + 0.02));
        if (beat > s.start + 0.02)
            menu.addSubMenu ("Start a section at " + bar, sectionNamesMenu ([this, beat] (String n) { changeSections ([=] (Song& x) { x.setSection (beat, n); }); }, "Name of the section that starts at " + bar + ":", {}));
        addSectionItems (menu, i);
        menu.showMenuAsync (PopupMenu::Options());
    }

    void showSectionButtonMenu (int i)
    {
        if (! canEditSections() || i >= (int) engine.song.sections.size()) return;
        PopupMenu menu;
        const double here = std::floor (engine.position / engine.song.beatsPerBar + 0.01) * engine.song.beatsPerBar;
        const auto& all = engine.song.sections;
        menu.addItem ("Loop " + all[(size_t) i].name, [this, i] { loopAnchor = i; loopSections (i, i); });
        if (const int other = anchor(); other != i)
        {
            const int a = jmin (i, other), b = jmax (i, other);
            menu.addItem ("Loop from " + all[(size_t) a].name + " to " + all[(size_t) b].name, [this, i] { extendLoopTo (i); });
        }
        menu.addItem ("Memory test of " + all[(size_t) i].name, [this, i] { loopAnchor = i; loopSections (i, i); startTest (false); });
        menu.addSeparator();
        addSectionItems (menu, i);
        const auto& s = engine.song.sections[(size_t) sectionHere()];
        const auto& notes = engine.song.notes;
        const auto next = std::find_if (notes.begin(), notes.end(), [this] (auto& n) { return n.start > engine.position - 0.05; });
        if (next != notes.end() && std::abs (next->start - here) > 0.05 && canStartAt (next->start))
        {
            menu.addSeparator();
            menu.addSubMenu ("Start a section at the note " + noteText (next->start), sectionAtNoteMenu (next->start));
        }
        if (here > s.start + 0.02)
        {
            const String bar = "bar " + String (barAt (here + 0.02));
            menu.addSeparator();
            menu.addSubMenu ("Start a section where you are, at " + bar, sectionNamesMenu ([this, here] (String n) { changeSections ([=] (Song& x) { x.setSection (here, n); }); }, "Name of the section that starts at " + bar + ":", {}));
        }
        menu.showMenuAsync (PopupMenu::Options().withTargetComponent (sectionButtons[i]));
    }

    void addSectionItems (PopupMenu& menu, int i)
    {
        const auto& sections = engine.song.sections;
        const auto& s = sections[(size_t) i];
        const double start = s.start;
        menu.addSubMenu ("Rename " + s.name, sectionNamesMenu ([this, start] (String n) { changeSections ([=] (Song& x) { x.setSection (start, n); }); }, "New name for " + s.name + ":", s.automatic ? String() : s.name));
        menu.addItem ("Remove " + s.name + (i == 0 ? " (joins the next one)" : " (joins the one before)"), sections.size() > 1, false, [this, i] { changeSections ([i] (Song& x) { x.removeSection (i); }); });
        int named = 0, spare = 0;
        for (size_t k = 0; k < sections.size(); ++k) { named += ! sections[k].automatic; spare += k > 0 && sections[k].automatic; }
        if (named > 0 && spare > 0) menu.addItem ("Keep only the sections with names", [this] { changeSections ([] (Song& x) { x.removeAutomaticSections(); }); });
        if (! progress.ownSections.empty())
        {
            menu.addSeparator();
            menu.addItem (suggested ? "Put back the suggested sections" : "Put back the original sections", [this] { restoreSections(); });
        }
        if (suggested && spare == 0)
        {
            if (progress.ownSections.empty()) menu.addSeparator();
            menu.addItem ("Use a section every 8 bars instead", [this] { changeSections ([] (Song& x) { x.sections.clear(); x.prepareSections(); }); });
        }
    }

    void jumpInSongBar (float x)
    {
        if (test != nullptr || hasPanel() || drill.active) return;
        jumpTo (barInSongBar (x));
    }

    void jumpTo (double beat)
    {
        if (replayMode && lastTake != nullptr && lastTake->valid) return engine.seekReplay (lastTake->secondsAtBeat (beat));
        if (engine.isLooping() && (beat < engine.getLoopStart() - 0.01 || beat >= engine.getLoopEnd() - 0.01)) setLoop (LoopMode::off);
        goTo (beat);
    }

    //==============================================================================
    // Moving smoothly through the song, by dragging along the map or with the mouse wheel. Wait for me then stays where you leave it,
    // so that notes do not move away while you correct their hands. It goes to the next note once you play or press a key.
    bool canScrub() const { return test == nullptr && ! hasPanel() && ! drill.active && card == nullptr && ! engine.song.notes.empty(); }

    void scrubTo (double beat)
    {
        if (! canScrub()) return;
        stopRecording();
        beat = jlimit (0.0, engine.song.length, beat);
        if (replayMode && lastTake != nullptr && lastTake->valid) return engine.seekReplay (lastTake->secondsAtBeat (beat));
        run.active = false;
        pass = {};
        stopCountdown();
        fresh.clear();
        justLetGo.clear();
        nextKeys.clear();
        longNotes.clear();
        engine.seek (beat);
        scrubbed = true;
        repaint();
    }

    void settleScrub()
    {
        if (scrubbed) goTo (engine.position);
    }

    void mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& wheel) override
    {
        if (e.originalComponent != this || e.y < stripBottom - mapHeight || mapDrag || ! canScrub() || wheel.deltaY == 0) return;
        if (! replayMode)
        {
            stopListening (false);
            if (engine.playing) { engine.playing = false; refresh(); }
        }
        double beat = engine.position + wheel.deltaY * (e.mods.isShiftDown() ? 9.0 : 2.2);        // up is later, as on the screen. A notch is about a beat
        if (engine.isLooping() && ! editing) beat = jlimit (engine.getLoopStart(), jmax (engine.getLoopStart(), engine.getLoopEnd() - 0.05), beat);
        scrubTo (beat);
    }

    void dragMap (float x)
    {
        if (! mapDrag)
        {
            if (! canScrub()) return;
            mapDrag = true;
            playAfterDrag = engine.playing && ! replayMode;
            if (! replayMode) engine.playing = false;
        }
        const double beat = jlimit (0.0, 1.0, (double) (x - songBar().getX()) / songBar().getWidth()) * songBarEnd();
        if (! replayMode && engine.isLooping() && (beat < engine.getLoopStart() - 0.01 || beat >= engine.getLoopEnd() - 0.01)) setLoop (LoopMode::off);
        scrubTo (beat);
    }

    void mouseMove (const MouseEvent& e) override
    {
        setMouseCursor (songBar().expanded (0, 3).contains (e.position) ? MouseCursor::PointingHandCursor
                        : editing && isOnTopEdge (editedAt (e.position), e.position) ? MouseCursor::UpDownResizeCursor : MouseCursor::NormalCursor);
    }

    int noteAt (Point<float> p) const
    {
        for (auto it = shown.rbegin(); it != shown.rend(); ++it) if (it->first.contains (p)) return (int) it->second;
        return -1;
    }

    void mouseDown (const MouseEvent& e) override
    {
        grabKeyboardFocus();
        closePopovers();
        pressedNote = -1;
        if (e.getNumberOfClicks() < 2) broughtBack = false;
        pressedMap = mapDrag = false;
        box = {};
        if (songBar().expanded (0, 3).contains (e.position)) 
        {
            if (e.mods.isPopupMenu()) return showSectionMenu (barInSongBar (e.position.x));
            pressedMap = true;
            return jumpInSongBar (e.position.x);
        }
        if (editing) return editDown (e);
        if (sheetArea.contains (e.position))
        {
            if (! e.mods.isPopupMenu()) jumpOnSheet (e.position);
            return;
        }
        pressedNote = isExercise() ? -1 : noteAt (e.position);
        if (! e.mods.isPopupMenu()) return;
        if (pressedNote >= 0 && canPick()) pick (picked.count ((size_t) pressedNote) > 0 ? picked : std::set<size_t> { (size_t) pressedNote });
        pressedNote = -1;
    }

    void mouseDrag (const MouseEvent& e) override
    {
        if (e.mods.isPopupMenu() || (box.isEmpty() && ! mapDrag && e.getDistanceFromDragStart() < 5)) return;
        if (pressedMap) return dragMap (e.position.x);
        if (editing) return editDrag (e);
        if (! canPick() || engine.playing || e.mouseDownPosition.y < (float) stripBottom || sheetArea.contains (e.mouseDownPosition)) return;
        if (box.isEmpty()) pickedBefore = e.mods.isShiftDown() || e.mods.isCommandDown() ? picked : std::set<size_t>();
        box = Rectangle<float> (e.mouseDownPosition, e.position).expanded (0.5f);
        picked = pickedBefore;
        for (auto& [r, i] : shown) if (r.intersects (box)) picked.insert (i);
        alike = picked;
        repaint();
    }

    void mouseUp (const MouseEvent& e) override
    {
        if (mapDrag)
        {
            mapDrag = false;
            if (std::exchange (playAfterDrag, false))
            {
                engine.playing = true;
                scrubbed = false;
                goTo (engine.position);
            }
            return refresh();
        }
        if (pressedMap || e.mods.isPopupMenu()) return;
        if (editing) return editUp (e);
        if (! box.isEmpty())
        {
            box = {};
            return pick (picked);
        }
        const int note = std::exchange (pressedNote, -1);
        if (note < 0 || note >= (int) engine.song.notes.size()) return closePicker();
        if ((e.mods.isShiftDown() || e.mods.isCommandDown()) && canPick())
        {
            auto now = picked;
            if (now.erase ((size_t) note) == 0) now.insert ((size_t) note);
            return pick (now);
        }
        closePicker();
        if (! engine.song.notes[(size_t) note].skip) return;
        skipNotes ({ (size_t) note });          // a click brings it back
        broughtBack = true;
    }

    //==============================================================================
    // Correcting guessed hands: a double click switches one note (the owner found a single click too easy to do by accident). Drag a box around notes, or right-click one, to change it wherever it comes back.
    // Notes can be skipped the same way, in any song: they are silent, and not asked for or marked.
    // A double click can switch hands in all of your own songs, also where the file says which hand is which, as it can be wrong. Not in the built-in ones.
    bool canSwitch() const { return engine.song.guessedHands || (! isExercise() && ! progress.id.startsWith (SongLibrary::builtIn)); }
    bool canPick() const { return ! isExercise() && ! editing && canScrub() && ! replayMode; }

    void pick (std::set<size_t> notes)
    {
        if (notes.empty()) return closePicker();
        if (notes != picked || ! picker.isVisible()) scope = Repeats::these;
        picked = std::move (notes);
        showPicker();
    }

    void showPicker()
    {
        const auto& song = engine.song;
        alike = Repeats::find (song.notes, picked, scope, song.beatsPerBar);
        picker.show (song.notes, picked, scope, song.beatsPerBar, ! switches.empty(), theme, canSwitch(), canStartAt (song.notes[*picked.begin()].start));
        placePicker();
        repaint();
    }

    void placePicker()
    {
        if (! picker.isVisible()) return;
        if (! canPick()) return closePicker();
        const int y = (showNotes.isVisible() ? hiddenBannerBounds().getBottom() : readyToPlay ? startBannerBounds().getBottom() : bannerTop()) + 8;
        picker.setTopLeftPosition ((getWidth() - picker.getWidth()) / 2, y);
    }

    void closePicker()
    {
        picked.clear();
        alike.clear();
        box = {};
        picker.setVisible (false);
        repaint();
    }

    // Gives these notes to the other hand.
    void switchHands (const std::vector<size_t>& which, bool canUndo = true)
    {
        if (which.empty()) return;
        {
            const ScopedLock sl (engine.lock);
            for (auto i : which)
            {
                auto& n = engine.song.notes[i];
                n.hand = 1 - n.hand;
                n.printed = 0;                  // it was for the other hand
            }
        }
        for (auto i : which) progress.switched (engine.song.notes[i]);
        if (canUndo) switches.push_back ({ which, false });
        notesChanged();
    }

    // Leaves these notes out, or brings back those that were.
    void skipNotes (const std::vector<size_t>& which, bool canUndo = true)
    {
        if (which.empty()) return;
        {
            const ScopedLock sl (engine.lock);
            for (auto i : which) engine.song.notes[i].skip = ! engine.song.notes[i].skip;
        }
        for (auto i : which)
        {
            progress.skipChanged (engine.song.notes[i]);
            longNotes.erase (i);
        }
        if (canUndo) switches.push_back ({ which, true });
        notesChanged();
    }

    void notesChanged()
    {
        engine.song.updateFingering();          // the audio side never reads this
        if (waiting && chord().empty()) scrubbed = true;        // the next key goes on to a note that is yours, so that nothing moves away now
        if (readyToPlay)                        // it may wait for other keys now
        {
            stopCountdown();
            startPlaying();
        }
        progressChanged = true;
        saveProgress();
        if (fades()) pickGaps();                // the moments you play have changed
        engine.silence();
        repaint();
    }

    void giveTo (int hand)
    {
        std::vector<size_t> which;
        for (auto i : alike) if (engine.song.notes[i].hand != hand) which.push_back (i);
        switchHands (which);
        showPicker();
    }

    void skipPicked (bool skip)
    {
        std::vector<size_t> which;
        for (auto i : alike) if (engine.song.notes[i].skip != skip) which.push_back (i);
        skipNotes (which);
        showPicker();
    }

    void undoSwitch()
    {
        if (switches.empty()) return;
        const auto [last, skips] = switches.back();
        switches.pop_back();
        if (skips) skipNotes (last, false);
        else switchHands (last, false);
        if (picker.isVisible()) showPicker();
    }

    //==============================================================================
    // Editing notes: adding, moving and removing them. It is a mode of its own that you go into, so that nothing changes by accident.
    // The MIDI file stays as it is: your changes are saved with the song's progress (NoteEdits), as switched hands are.
    enum class Dragged { nothing, notes, ends };
    struct EditState { double stepAt; NoteEdits edits; std::vector<HandFix> handFixes; std::vector<SkippedNote> skipped; };

    void askToEdit()
    {
        if (isExercise() || progress.id.isEmpty()) return fail ("Exercises cannot be edited, only songs.");
        if (! progress.edits.empty()) return startEditing();        // you have seen it for this song
        const auto options = MessageBoxOptions::makeOptionsOkCancel (MessageBoxIconType::WarningIcon, "Edit the notes of this song?",
            "You are about to change what this song asks you to play. Your changes count everywhere: when you practice, listen and take tests. Scores you already have stay as they are.\n\n"
            "Your MIDI file is not changed, and you can put the original notes back at any time.", "Edit notes", "Cancel");
        AlertWindow::showAsync (options, [safe = SafePointer<MainComponent> (this), id = progress.id] (int answer)
        {
            if (safe != nullptr && answer == 1 && safe->progress.id == id) safe->startEditing();
        });
    }

    void startEditing()
    {
        if (editing || isExercise() || progress.id.isEmpty() || engine.song.notes.empty()) return;
        stopListening (false);
        if (isGoing() && ! replayMode) togglePlay();
        if (drill.active) stopDrill (false, true);
        endTest();
        stopHearBack();
        closeCard();
        closeProgress();
        closePopovers();
        closePicker();
        setLoop (LoopMode::off);
        waitAfterEdit = waiting;
        setWaiting (false);
        pass = {};
        held.clear();
        switches.clear();           // the numbers of the notes change
        editsBefore.clear();
        editsAfter.clear();
        dragged = Dragged::nothing;
        editing = true;
        showEditing();
        grabKeyboardFocus();
    }

    void stopEditing()
    {
        if (! editing) return;
        stopEditSound();
        closePicker();
        editing = byKey = false;
        dragged = Dragged::nothing;
        editPanel.setVisible (false);
        editsBefore.clear();
        editsAfter.clear();
        held.clear();
        showEditing();
        saveProgress();
        if (waitAfterEdit) setWaiting (true);
        else goTo (engine.position);
    }

    // What has no place in it is out of reach, which also shows that this is not practicing.
    void showEditing()
    {
        for (auto* b : { &library, &scales, &play, &wait, &left, &both, &right, &mute, &loopMenu, &memoryMenu, &planButton, &progressButton, &session, &metronome }) b->setEnabled (! editing);
        if (editing) showEditPanel();
        refresh();
        repaint();
    }

    void showEditPanel()
    {
        EditPanel::State s;
        for (auto i : picked) s.picked.push_back (engine.song.notes[i]);
        alike = picked;
        s.newHand = newHand;
        s.beatsPerBar = engine.song.beatsPerBar;
        s.canUndo = ! editsBefore.empty();
        s.canRedo = ! editsAfter.empty();
        s.changed = ! progress.edits.empty();
        s.recording = recording;
        s.byKey = byKey;
        s.grid = grid().name;
        editPanel.show (s, theme);
        placeEditPanel();
        repaint();
    }

    // Anything that covers the notes, or plays them for a score, ends it.
    void placeEditPanel()
    {
        if (! editing) return;
        if (test != nullptr || hasPanel() || drill.active || replayMode || card != nullptr) return stopEditing();
        const int room = (int) HandOverlay::spaceFor ((float) (getHeight() - stripBottom));       // under the keys, where the hands are otherwise
        editPanel.setTopLeftPosition ((getWidth() - editPanel.getWidth()) / 2, getHeight() - room + (room - editPanel.getHeight()) / 2);
    }

    const EditGrid& grid() const { return EditGrid::find (settingsFile.getValue ("editGrid", "1/16")); }

    void showGridMenu()
    {
        PopupMenu menu;
        for (auto& g : EditGrid::all())
            menu.addItem (g.name, true, &g == &grid(), [this, name = String (g.name)] { settingsFile.setValue ("editGrid", name); if (editing) showEditPanel(); });
        menu.showMenuAsync (PopupMenu::Options().withTargetComponent (editPanel.grid));
    }

    // Every change goes through here: it can be undone, and is saved right away. pickAgain: the notes to pick afterwards.
    void changeNotes (std::function<void (SongProgress&)> change, const std::vector<Note>& pickAgain = {}, bool sameChange = false)
    {
        if (! editing) return;
        stopRecording();
        const EditState before { stepAt, progress.edits, progress.handFixes, progress.skipped };
        change (progress);
        if (progress.edits.apply (fileNotes).empty())
        {
            useEdits (before);
            notice = "A song needs at least one note";
            noticeUntil = clock() + 5;
            return;
        }
        if (! sameChange || editsBefore.empty()) editsBefore.push_back (before);
        editsAfter.clear();
        editsChanged (pickAgain);
    }

    void useEdits (const EditState& s)
    {
        stepAt = s.stepAt;
        progress.edits = s.edits;
        progress.handFixes = s.handFixes;
        progress.skipped = s.skipped;
    }

    void undoEdit (std::vector<EditState>& from, std::vector<EditState>& to)
    {
        if (recording) return stopRecording();
        if (! editing || from.empty()) return;
        dragged = Dragged::nothing;
        to.push_back ({ stepAt, progress.edits, progress.handFixes, progress.skipped });
        useEdits (from.back());
        from.pop_back();
        editsChanged ({});
    }

    void editsChanged (const std::vector<Note>& pickAgain)
    {
        stopEditSound();
        Song next = engine.song;
        const double bars = next.lengthInBars();
        progress.applyEdits (next, fileNotes);
        next.fitLength (fileLength);
        const bool longer = next.lengthInBars() != bars;
        {
            const ScopedLock sl (engine.lock);
            std::swap (engine.song, next);
        }
        engine.silence();
        picked.clear();
        const auto& notes = engine.song.notes;
        for (auto& p : pickAgain)
            for (size_t i = 0; i < notes.size(); ++i)
                if (notes[i].source < 0 && notes[i].pitch == p.pitch && notes[i].hand == p.hand && std::abs (notes[i].start - p.start) < NoteEdits::samePlace) picked.insert (i);
        shown.clear();                      // until they are drawn again
        if (longer) makeSectionButtons();
        progressChanged = true;
        saveProgress();
        pickGaps();
        showEditPanel();
    }

    // Changes the picked notes. What they land on exactly is taken out.
    void changePicked (std::function<Note (Note)> change)
    {
        const auto& notes = engine.song.notes;
        std::vector<std::pair<Note, Note>> changes;
        std::vector<Note> now, under;
        for (auto i : picked)
        {
            const auto to = change (notes[i]);
            changes.push_back ({ notes[i], to });
            now.push_back (to);
        }
        for (size_t i = 0; i < notes.size(); ++i)
            if (picked.count (i) == 0 && std::any_of (now.begin(), now.end(), [&] (auto& n) { return n.pitch == notes[i].pitch && std::abs (n.start - notes[i].start) < 0.02; }))
                under.push_back (notes[i]);
        changeNotes ([&] (SongProgress& p)
        {
            for (auto& [from, to] : changes) if (p.forget (from)) p.skipped.push_back ({ to.start, to.pitch });
            p.edits.replace (fileNotes, changes);
            for (auto& n : under) p.forget (n);
            p.edits.remove (fileNotes, under);
        }, now);
    }

    void removePicked()
    {
        std::vector<Note> gone;
        for (auto i : picked) gone.push_back (engine.song.notes[i]);
        if (gone.empty()) return;
        changeNotes ([&] (SongProgress& p)
        {
            for (auto& n : gone) p.forget (n);
            p.edits.remove (fileNotes, gone);
        });
    }

    void addNoteAt (Point<float> at)
    {
        const int pitch = pitchAt (at.x);
        if (pitch < 0 || at.y < fallTop || at.y >= fallBottom) return;
        Note n { pitch, jmax (0.0, grid().before (beatAt (at.y))), newLength, newHand };
        for (auto& other : engine.song.notes) if (other.pitch == pitch && std::abs (other.start - n.start) < 0.02) return;     // there is one
        changeNotes ([&] (SongProgress& p) { p.edits.add (n); }, { n });
        hearNote (n);
    }

    // With nothing picked, for the notes you put in next.
    void giveEdited (int hand)
    {
        newHand = hand;
        if (std::any_of (picked.begin(), picked.end(), [&] (size_t i) { return engine.song.notes[i].hand != hand; }))
            return changePicked ([hand] (Note n) { n.hand = hand; return n; });
        showEditPanel();
    }

    bool editKey (const KeyPress& k)
    {
        const auto mods = k.getModifiers();
        const auto letter = CharacterFunctions::toLowerCase ((juce_wchar) k.getKeyCode());
        if (dragged != Dragged::nothing || ! box.isEmpty()) return true;        // the mouse is in the middle of something
        if (recording)
        {
            if (k == KeyPress::spaceKey || k == KeyPress::escapeKey) stopRecording();
            return true;
        }
        if (mods.isCommandDown() && (letter == 'z' || letter == 'y'))
            letter == 'y' || mods.isShiftDown() ? undoEdit (editsAfter, editsBefore) : undoEdit (editsBefore, editsAfter);
        else if (k == KeyPress::spaceKey) listenHere();
        else if (k == KeyPress::escapeKey) { if (picked.empty()) stopEditing(); else { picked.clear(); showEditPanel(); } }
        else if (byKey && picked.empty() && k == KeyPress::backspaceKey) undoEdit (editsBefore, editsAfter);      // the last ones you put in
        else if (byKey && picked.empty() && (k == KeyPress::leftKey || k == KeyPress::rightKey)) moveStep (k == KeyPress::leftKey ? -1 : 1);
        else if (k == KeyPress::deleteKey || k == KeyPress::backspaceKey) removePicked();
        else if (picked.empty()) { if (k == KeyPress::leftKey) stepNote (-1); else if (k == KeyPress::rightKey) stepNote (1); }
        else
        {
            const int code = k.getKeyCode();
            const double step = grid().beats > 0 ? grid().beats : 0.05;
            if (code == KeyPress::leftKey) nudge (-1, 0);
            else if (code == KeyPress::rightKey) nudge (1, 0);
            else if (code == KeyPress::upKey) nudge (0, step);
            else if (code == KeyPress::downKey) nudge (0, -step);
        }
        return true;
    }

    void nudge (int keys, double beats)
    {
        moveKeys = keys;
        moveBeats = beats;
        keepOnKeys();
        const int k = moveKeys;
        const double b = moveBeats;
        if (k == 0 && b == 0) return;
        changePicked ([k, b] (Note n) { n.pitch += k; n.start += b; return n; });
        if (k != 0 && ! picked.empty()) hearNote (engine.song.notes[*picked.begin()]);
    }

    // so that nothing goes off the piano or before the start of the song
    void keepOnKeys()
    {
        for (auto i : picked)
        {
            const auto& n = engine.song.notes[i];
            while (moveKeys != 0 && (n.pitch + moveKeys < 0 || n.pitch + moveKeys > 127 || keyArea[n.pitch + moveKeys].isEmpty())) moveKeys -= moveKeys > 0 ? 1 : -1;
            moveBeats = jmax (moveBeats, -n.start);
        }
    }

    double beatAt (float y) const { return fallNow + (fallBottom - y) / fallPerBeat; }

    int pitchAt (float x) const
    {
        for (bool black : { true, false })
            for (int p = 0; p < 128; ++p)
                if (isBlackKey (p) == black && ! keyArea[p].isEmpty() && x >= keyArea[p].getX() && x < keyArea[p].getRight()) return p;
        return -1;
    }

    // where a note is on the screen now
    Rectangle<float> boundsOf (const Note& n) const
    {
        const float top = fallBottom - (float) (n.start + n.length - fallNow) * fallPerBeat, bottom = jmin (fallBottom, fallBottom - (float) (n.start - fallNow) * fallPerBeat);
        if (keyArea[n.pitch].isEmpty() || bottom < fallTop || top > fallBottom) return {};
        return Rectangle<float> (keyArea[n.pitch].getX(), top, keyArea[n.pitch].getWidth(), jmax (2.0f, bottom - top));
    }

    int editedAt (Point<float> p) const
    {
        if (p.y < fallTop || p.y >= fallBottom) return -1;
        int found = -1;
        for (size_t i = 0; i < engine.song.notes.size(); ++i)
        {
            const auto r = boundsOf (engine.song.notes[i]);
            // short notes can be hit a little beside them; black keys are in front
            if (! r.isEmpty() && r.expanded (0, jmax (0.0f, (9 - r.getHeight()) / 2)).contains (p) && (found < 0 || isBlackKey (engine.song.notes[i].pitch))) found = (int) i;
        }
        return found;
    }

    bool isOnTopEdge (int note, Point<float> p) const
    {
        if (note < 0) return false;
        const auto r = boundsOf (engine.song.notes[(size_t) note]);
        return r.getY() > fallTop - 1 && p.y < r.getY() + jmin (8.0f, r.getHeight() * 0.35f);
    }

    void stopEditSound()
    {
        stopRecording();
        if (listening) stopListening (false);
        if (engine.isReplaying() && ! replayMode) engine.stopReplay();
    }

    void hearNote (const Note& n) { if (! listening) playForEar ({ { n.pitch, 0, 0.35 } }); }

    void listenHere()
    {
        if (listening) return stopListening();
        stopEditSound();
        startListening();
    }

    void editDown (const MouseEvent& e)
    {
        if (e.mods.isPopupMenu()) return;
        stopEditSound();
        pressedNote = editedAt (e.position);
        dragged = Dragged::nothing;
        moveKeys = 0;
        moveBeats = 0;
        if (pressedNote < 0) return;
        const auto i = (size_t) pressedNote;
        const auto& n = engine.song.notes[i];
        if (e.mods.isShiftDown() || e.mods.isCommandDown())
        {
            if (picked.erase (i) == 0) picked.insert (i);
            pressedNote = -2;               // not to be moved
        }
        else if (picked.count (i) == 0) picked = { i };
        pressedEnd = isOnTopEdge ((int) i, e.position);
        pressedBeat = beatAt (e.position.y);
        newHand = n.hand;
        newLength = n.length;
        hearNote (n);
        showEditPanel();
    }

    void editDrag (const MouseEvent& e)
    {
        if (e.mouseDownPosition.y < (float) stripBottom || e.mods.isPopupMenu() || pressedNote == -2) return;
        if (pressedNote < 0)
        {
            if (box.isEmpty()) pickedBefore = e.mods.isShiftDown() || e.mods.isCommandDown() ? picked : std::set<size_t>();
            box = Rectangle<float> (e.mouseDownPosition, e.position).expanded (0.5f);
            picked = pickedBefore;
            for (size_t i = 0; i < engine.song.notes.size(); ++i) if (boundsOf (engine.song.notes[i]).intersects (box)) picked.insert (i);
            return showEditPanel();
        }
        const auto& n = engine.song.notes[(size_t) pressedNote];
        const double by = beatAt (e.position.y) - pressedBeat;
        dragged = pressedEnd ? Dragged::ends : Dragged::notes;
        if (pressedEnd) moveBeats = grid().nearest (n.start + n.length + by, n.start + n.length) - n.start - n.length;
        else
        {
            moveBeats = grid().nearest (n.start + by, n.start) - n.start;
            const auto own = keyArea[n.pitch];
            const int before = moveKeys, there = e.position.x >= own.getX() && e.position.x < own.getRight() ? n.pitch : pitchAt (e.position.x);
            if (there >= 0) moveKeys = there - n.pitch;
            keepOnKeys();
            if (moveKeys != before) hearNote (drawnNote ((size_t) pressedNote));
        }
        repaint();
    }

    void editUp (const MouseEvent& e)
    {
        const int note = std::exchange (pressedNote, -1);
        if (! box.isEmpty())
        {
            box = {};
            return showEditPanel();
        }
        if (dragged != Dragged::nothing)
        {
            const bool moved = moveKeys != 0 || std::abs (moveBeats) > 1e-6;
            const auto change = [this, how = dragged, k = moveKeys, b = moveBeats] (Note n) { return movedNote (n, how, k, b); };
            dragged = Dragged::nothing;
            if (moved) changePicked (change);
            if (picked.size() == 1) newLength = engine.song.notes[*picked.begin()].length;
            return repaint();
        }
        if (note == -1 && ! e.mods.isShiftDown() && ! e.mods.isCommandDown())
        {
            picked.clear();
            if (byKey && e.position.y >= fallTop && e.position.y < fallBottom) stepAt = jmax (0.0, grid().before (beatAt (e.position.y)));
        }
        showEditPanel();
    }

    void mouseDoubleClick (const MouseEvent& e) override
    {
        const bool wasSkipped = std::exchange (broughtBack, false);      // by the first of the two clicks, which is enough
        if (e.getNumberOfClicks() != 2 || e.mouseWasDraggedSinceMouseDown() || e.mods.isPopupMenu() || e.mods.isShiftDown() || e.mods.isCommandDown() || e.position.y < (float) stripBottom) return;
        if (! editing)
        {
            const int note = noteAt (e.position);
            if (note >= 0 && note < (int) engine.song.notes.size() && ! wasSkipped && canSwitch() && canPick()) switchHands ({ (size_t) note });
            return;
        }
        const int note = editedAt (e.position);
        if (note < 0) return addNoteAt (e.position);
        if (picked.count ((size_t) note) == 0) picked = { (size_t) note };
        giveEdited (1 - engine.song.notes[(size_t) note].hand);         // with all the picked ones
    }

    //==============================================================================
    // Notes from your piano. Record: the song plays, after a count-in, and what you play is put in when you stop, picked, so that
    // it can be moved, given to a hand or taken out as one.
    void startRecording()
    {
        if (! editing || recording) return;
        stopEditSound();
        picked.clear();
        recorded.clear();
        recordedKeys.clear();
        const double beat = engine.song.pulse();
        recordFrom = std::floor (engine.position / beat + 0.01) * beat;
        engine.seek (recordFrom);
        measureLatency();
        engine.openEnd = true;              // to add to the end of a song
        recording = true;
        refresh();
        engine.startAfter (countInLength() * beat);
        showEditPanel();
    }

    void stopRecording()
    {
        if (! recording) return;
        const double end = engine.heardBeat();
        recording = false;
        engine.cancelCountIn();
        engine.playing = false;
        engine.openEnd = false;
        engine.silence();
        while (! recordedKeys.empty()) recordKey (recordedKeys.begin()->first, false, end, 0);
        engine.seek (recordFrom);
        refresh();

        const double step = grid().beats;
        std::vector<Note> found;
        for (auto n : recorded)
        {
            if (step > 0)
            {
                n.start = std::round (n.start / step) * step;
                n.length = jmax (step, std::round (n.length / step) * step);
            }
            const auto same = [&n] (const Note& x) { return x.pitch == n.pitch && std::abs (x.start - n.start) < 0.02; };
            if (std::none_of (found.begin(), found.end(), same) && std::none_of (engine.song.notes.begin(), engine.song.notes.end(), same)) found.push_back (n);
        }
        recorded.clear();
        if (found.empty()) return showEditPanel();
        changeNotes ([&] (SongProgress& p) { for (auto& n : found) p.edits.add (n); }, found);
    }

    void recordKey (int pitch, bool down, double beat, float velocity)
    {
        if (down)
        {
            if (engine.getCountIn() > 0.35) return;             // warming up; a little before the first beat is on it
            Note n { pitch, jmax (recordFrom, beat), 0, newHand };
            n.velocity = velocity;
            recordedKeys[pitch] = n;
            return;
        }
        const auto k = recordedKeys.find (pitch);
        if (k == recordedKeys.end()) return;
        k->second.length = jmax (NoteEdits::shortest, beat - k->second.start);
        recorded.push_back (k->second);
        recordedKeys.erase (k);
    }

    void followRecording()
    {
        if (! recording) return;
        const bool forgotten = recordedKeys.empty() && engine.position > jmax (engine.song.length, recorded.empty() ? recordFrom : recorded.back().start + recorded.back().length) + 8 * engine.song.beatsPerBar;
        if (forgotten || (! engine.playing && engine.getCountIn() <= 0)) stopRecording();
    }

    // Add by key: keys pressed together go to the line, which moves on when you let go of all of them. The song stands still, so that
    // you can see what you put in, and moves up when the line gets high.
    double stepPlace() const
    {
        const double here = engine.position;
        if (stepAt >= here - 0.01 && stepAt < here + 5.9) return stepAt;
        return grid().beats > 0 ? std::ceil (here / grid().beats - 0.01) * grid().beats : here;
    }

    double stepSize() const { return grid().beats > 0 ? grid().beats : newLength; }

    void stepKey (int pitch, bool down, float velocity)
    {
        if (! down)
        {
            if (held.empty() && stepping) moveStep (1);
            stepping = held.empty() ? false : stepping;
            return;
        }
        if (! stepping) stepAt = stepPlace();
        Note n { pitch, stepAt, stepSize(), newHand };
        n.velocity = velocity;
        const bool together = std::exchange (stepping, true) && stepAdded;
        for (auto& other : engine.song.notes) if (other.pitch == pitch && std::abs (other.start - n.start) < 0.02) { stepAdded = together; return; }       // it is there already
        stepAdded = true;
        const double line = stepAt;
        changeNotes ([&] (SongProgress& p) { p.edits.add (n); }, {}, together);
        stepAt = line;
    }

    void moveStep (int by)
    {
        stepAt = jmax (0.0, stepPlace() + by * stepSize());
        const double here = engine.position;
        if (stepAt > here + 4) engine.seek (stepAt - 1.5);
        else if (stepAt < here) engine.seek (jmax (0.0, stepAt - 1));
        repaint();
    }

    void drawStep (Graphics& g, Rectangle<float> area)
    {
        if (! byKey || recording || listening) return;
        const float y = fallBottom - (float) (stepPlace() - fallNow) * fallPerBeat;
        if (y < fallTop || y > fallBottom + 1) return;
        g.setColour (theme->bar);
        g.fillRect (area.getX(), y - 2, area.getWidth(), 2.5f);
        const auto tag = Rectangle<float> (area.getRight() - 150, y - 23, 84, 19);
        g.fillRoundedRectangle (tag, 4);
        g.setColour (Colour (0xff101014));
        g.setFont (FontOptions (12.5f));
        g.drawText ("Next note", tag, Justification::centred, false);
    }

    static Note movedNote (Note n, Dragged how, int keys, double beats)
    {
        if (how == Dragged::ends) n.length = jmax (NoteEdits::shortest, n.length + beats);
        else if (how == Dragged::notes) { n.pitch += keys; n.start += beats; }
        return n;
    }

    // as it will be when you let go of the mouse
    Note drawnNote (size_t i) const
    {
        const auto& n = engine.song.notes[i];
        return dragged == Dragged::nothing || picked.count (i) == 0 ? n : movedNote (n, dragged, moveKeys, moveBeats);
    }

    void drawGrid (Graphics& g, Rectangle<float> area, double now, double ahead)
    {
        const double step = grid().beats;
        if (step <= 0) return;
        for (double b = std::ceil (now / step) * step; b < now + ahead; b += step)
        {
            const bool beat = std::abs (b - std::round (b)) < 0.001;
            g.setColour (theme->lines.withMultipliedAlpha (beat ? 0.7f : 0.35f));
            g.fillRect (area.getX(), fallBottom - (float) (b - now) * fallPerBeat, area.getWidth(), 1.0f);
        }
    }

    void drawPicked (Graphics& g)
    {
        for (auto& [r, i] : shown)
        {
            if (alike.count (i) == 0) continue;
            g.setColour (picked.count (i) > 0 ? theme->text : theme->bar);
            g.drawRoundedRectangle (r.expanded (1.5f), 5, 2.5f);
        }
        if (box.isEmpty()) return;
        g.setColour (theme->text.withAlpha (0.12f));
        g.fillRect (box);
        g.setColour (theme->text.withAlpha (0.8f));
        g.drawRect (box, 1.0f);
    }

private:
    // on top of everything, in the middle of the falling notes
    void paintOverChildren (Graphics& g) override
    {
        drawCountdown (g);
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
        followComputerKeys();
        engine.teaching = buttonsWindow != nullptr;
        if (test != nullptr || hasPanel()) closePopovers();
        if (test != nullptr || hasPanel() || replayMode) playedChords.clear();      // keys let go meanwhile are not followed
        memoryMenu.setToggleState (! hidden.empty(), dontSendNotification);
        notesButton.setToggleState (progress.notes.trim().isNotEmpty(), dontSendNotification);
        placeHiddenBanner();
        placePicker();
        placeEditPanel();
        followRecording();
        placeTour();
        planButton.setToggleState (planRun.on, dontSendNotification);
        speed.setTooltip ("Speed: " + String (roundToInt (speed.getValue())) + "% of the song's own " + String (roundToInt (engine.song.bpmAt (engine.position))) + " BPM");
        std::vector<Engine::Key> messages;
        std::vector<MidiButton> pressed;
        {
            const ScopedLock sl (engine.inputLock);
            messages.swap (engine.input);
            pressed.swap (engine.pressed);
        }
        std::vector<TakeEvent> captured;
        engine.drainTakeEvents (captured);
        if (run.active && ! replayMode && test == nullptr)
            pendingTake.insert (pendingTake.end(), captured.begin(), captured.end());
        if (test != nullptr && test->isRunning()) testTake.insert (testTake.end(), captured.begin(), captured.end());
        for (auto& m : messages) key (m.pitch, m.down, m.beat, m.velocity);
        for (auto& b : pressed) if (const int action = buttons.feed (b, clock()); action >= 0) pressButton (action);
        followEarlyKeys();
        if (earPanel != nullptr) earPanel->tick();
        if (readPanel != nullptr) readPanel->tick();
        if (test != nullptr) test->setBeat (engine.heardBeat());
        showCurrentSection();
        if (listening && ! engine.playing && ! mapDrag) stopListening();         // the end of the song
        followLoop();
        followRun();
        followDrill();
        followPlan();
        followGaps();
        // Wait for me has no tempo of its own, so there it clicks steadily, until you stop playing for a while
        engine.clickAlone = engine.click && waiting && test == nullptr && card == nullptr && ! hasPanel() && clock() - jmax (lastKeyTime, waitingSince) < 15;
        followSession();
        if (play.getButtonText() != (isGoing() && ! listening && ! editing ? "Stop" : "Play")) refresh();
        if (clock() - lastFrame > 0.1) nextFrame (clock());       // no screen to follow
        loadWhenShown();
        followPianoLoader();
    }

    //==============================================================================
    // Drawing follows the screen, and not the timer, which is uneven and slower than many screens.
    // Called for each refresh of the screen, with the time of it. Draws at a rate that the computer can keep up: each refresh, or every
    // second or third. Frames that are evenly apart look smoother than more of them with gaps, and keys are never kept waiting.
    void screenRefreshed (double at)
    {
        const double between = at - lastRefresh;
        lastRefresh = at;
        // the shortest time between two, as some are missed when the computer is busy
        if (between > 0.002 && between < 0.05) refreshTime += (between - refreshTime) * (between < refreshTime ? 0.2 : 0.0005);
        const double since = at - lastDrawn;
        if (since < refreshTime * (everyRefresh - 0.5)) return;
        lastDrawn = at;

        // Drawing must leave time for the rest, such as the keys. Never below 58 a second, and not back and forth all the time.
        if (paintTime * 1.5 > refreshTime * everyRefresh && (everyRefresh + 1) * refreshTime < 0.0172)
        {
            ++everyRefresh;
            lastSlower = at;
        }
        else if (everyRefresh > 1 && at - lastSlower > 2 && paintTime * 1.9 < refreshTime * (everyRefresh - 1)) --everyRefresh;
        // its clock need not start where ours does
        if (std::abs (at + refreshOffset - clock()) > 0.05) refreshOffset = clock() - at;
        nextFrame (at + refreshOffset);
    }

    void nextFrame (double time)
    {
        followSong (time);
        lastFrame = time;
        ++frameCount;
        updateEffects();
        repaint();
    }

    // The song moves once for each block of sound, which looks jumpy. For drawing it goes on evenly in between: at the
    // speed of the song, and pulled gently to where the sound is.
    void followSong (double time)
    {
        const double passed = time - lastFrame;
        const auto m = engine.lastMoved();
        const bool was = std::exchange (gliding, (engine.playing || engine.isReplaying()) && m.rate > 0 && time - m.time < 0.25);
        if (! gliding) return;
        const double target = m.from + jlimit (0.0, m.seconds * 1.5 + 0.01, time - m.time) * m.rate;
        const double next = glideBeat + passed * m.rate;
        if (! was || passed > 0.1 || std::abs (target - next) > 0.1 * m.rate) glideBeat = target;
        else glideBeat = next + (target - next) * (1 - std::exp (-passed / 0.3));
    }

    // where to draw the song. Anywhere else than close to its place means that it was just moved
    double shownBeat() const
    {
        const double at = engine.position;
        return gliding && (engine.playing || engine.isReplaying()) && std::abs (glideBeat - at) < 0.3 * jmax (0.5, engine.lastMoved().rate) ? glideBeat : at;
    }

    //==============================================================================
    // The buttons of a MIDI controller. They do what the keyboard and the buttons on the screen do.
    void takeButtons()
    {
        for (auto& kind : engine.taken) for (auto& one : kind) one = false;
        for (auto& t : buttons.taught)
        {
            const auto parts = StringArray::fromTokens (t.id, ":", "");
            const int kind = parts[0] == "control" ? 0 : parts[0] == "program" ? 1 : -1, channel = parts[1].getIntValue(), number = parts[2].getIntValue();
            if (kind >= 0 && channel >= 1 && channel <= 16 && number >= 0 && number < 128) engine.taken[kind][(size_t) ((channel - 1) * 128 + number)] = true;
        }
    }

    void pressButton (int action)
    {
        if (buttonsWindow != nullptr || nameBox != nullptr || Component::getCurrentlyModalComponent() != nullptr) return;
        const bool covered = test != nullptr || hasPanel() || (editing && (action == Buttons::wait || action == Buttons::loop));
        switch (action)
        {
            case Buttons::play: keyPressed (KeyPress (KeyPress::spaceKey)); break;
            case Buttons::back: keyPressed (KeyPress (KeyPress::leftKey)); break;
            case Buttons::next: keyPressed (KeyPress (KeyPress::rightKey)); break;
            case Buttons::restart: if (! covered) { if (waiting) closeCard(); restartSong(); } break;
            case Buttons::wait: if (! covered) setWaiting (! waiting); break;
            case Buttons::loop: if (! covered) loopSection.onClick(); break;
            case Buttons::stop:
                if (test != nullptr && test->canFinish()) test->finishIfStarted();
                else if (covered || card != nullptr) keyPressed (KeyPress (KeyPress::escapeKey));
                else if (isGoing()) togglePlay();
                else if (drill.active) stopDrill (false, true);
                else if (replayMode) stopHearBack();
                break;
            default: break;
        }
    }

    void showButtons()
    {
        if (buttonsWindow != nullptr) return buttonsWindow->toFront (true);
        DialogWindow::LaunchOptions o;
        o.content.setOwned (new ButtonsPanel (buttons));
        o.dialogTitle = "MIDI keyboard buttons";
        o.dialogBackgroundColour = theme->window();
        o.resizable = false;
        buttonsWindow = o.launchAsync();
    }

    // A keyboard plugged in while the app is open works right away.
    void midiDevicesChanged()
    {
        const auto now = MidiInput::getAvailableDevices();
        for (auto& d : now) if (! midiList.contains (d)) devices.setMidiInputDeviceEnabled (d.identifier, true);
        midiList = now;
    }

    // Tells how to play without a MIDI keyboard, at the bottom right.
    String inputHelp() const
    {
        if (usesComputerKeys()) return "Computer keys: the letters on the piano. Z and X change the octave.";
        return midiList.isEmpty() ? "No MIDI keyboard found. To play with your computer's keyboard, open Settings." : String();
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
            if (! n.skip && n.pitch == pitch && n.start + n.length > now - 0.5 && (nearest == nullptr || mine (n) || ! mine (*nearest))) nearest = &n;
        }
        return nearest != nullptr ? nearest->hand : hands == 3 ? (pitch < 60 ? 1 : 0) : hands == 2 ? 1 : 0;
    }

    // finds the notes sounding now, from the song and from your keys, and lets sparks fly from them
    void updateEffects()
    {
        const double time = Time::getMillisecondCounterHiRes() * 0.001;
        const float seconds = (float) jlimit (0.0, 0.05, time - lastEffects);
        lastEffects = time;
        updateFireworks (time, seconds);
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
                if (! n.skip && n.start + n.length - 0.02 > now && ! isHidden (n)) add (i, n.pitch, theme->hand[n.hand][1]);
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

    // For chord exercises: shows the chord you pressed last, bright while you hold it. It stays in one place, as in Wait for me
    // the notes move on as soon as you press them.
    void drawChordBadge (Graphics& g, Rectangle<float> area, Rectangle<float> keys)
    {
        badge = {};
        if (chordPlayed.name.isEmpty() || test != nullptr) return;
        badge = Rectangle<float> (150, 104).withPosition (keys.getRight() - 158, area.getBottom() - 116);
        // exercises that go very high on a small piano leave room at the left instead
        for (auto& n : engine.song.notes)
            if (keyArea[n.pitch].getRight() > badge.getX() - 4) { badge.setX (keys.getX() + 8); break; }
        const float flash = (float) jlimit (0.0, 1.0, 1.0 - (clock() - chordPlayedAt) / 0.45);
        g.setColour (theme->window().interpolatedWith (theme->accent, chordHeld ? 0.45f + 0.55f * flash : 0.0f).withAlpha (0.92f));
        g.fillRoundedRectangle (badge, 10);
        g.setColour (theme->bar.withAlpha (chordHeld ? 1.0f : 0.35f));
        g.drawRoundedRectangle (badge, 10, 1.5f);
        const float strength = chordHeld ? 1.0f : 0.65f;
        const bool numbered = chordPlayed.numeral.isNotEmpty();
        auto r = badge.reduced (6, 8);
        g.setColour (theme->bar.withAlpha (strength));
        g.setFont (FontOptions (numbered ? 44.0f : 36.0f, Font::bold));
        g.drawFittedText (numbered ? chordPlayed.numeral : chordPlayed.name, r.removeFromTop (numbered ? 46.0f : 60.0f).toNearestInt(), Justification::centred, 1, 0.5f);       // long names get narrower
        g.setColour (theme->text.withAlpha (strength));
        g.setFont (FontOptions (18.0f, Font::bold));
        if (numbered) g.drawText (chordPlayed.name, r.removeFromTop (22), Justification::centred, false);
        g.setFont (FontOptions (13.0f));
        g.drawText (chordPlayed.detail, r, Justification::centred, false);
    }

    // Show chords, off until turned on: names what you press, never what the song wants, so that it cannot give away hidden notes.
    void followPlayedChords (int pitch, bool down)
    {
        if (! down) return playedChords.release (pitch, clock());
        // a keyboard does not tell which hand it was: that of the nearest note written around here
        const double now = engine.position;
        int hand = pitch < 60 ? 1 : 0;
        double nearest = 13;
        for (auto& n : engine.song.notes)
        {
            if (n.start > now + 2) break;
            if (n.start + n.length < now - 1) continue;
            const double distance = std::abs (n.pitch - pitch) + (n.start > now + 0.3 || n.start + n.length < now - 0.3 ? 0.5 : 0.0);
            if (distance < nearest) { nearest = distance; hand = n.hand; }
        }
        playedChords.press (pitch, hand, clock(), engine.pedalDown, ChordNamer::guessKey (engine.song.notes, now));
    }

    // All in one small place over the lowest keys, where there is seldom a note. Exercises with chords have their badge.
    void drawPlayedChords (Graphics& g, Rectangle<float> area, Rectangle<float> keys)
    {
        if (! showChords.getToggleState() || replayMode || ! engine.song.chordNames.empty() || ! engine.song.noteRoles.empty()) return;
        const double time = clock();
        const float strength[] { playedChords.strength (0, time), playedChords.strength (1, time), playedChords.strength (2, time) };
        const float most = jmax (strength[0], strength[1], strength[2]);
        if (most <= 0) return;
        const auto box = Rectangle<float> (132, 54).withPosition (jmax (8.0f, keys.getX() - 140), area.getBottom() - 64);
        g.setColour (theme->back.withAlpha (0.72f * most));
        g.fillRoundedRectangle (box, 8);
        auto r = box.reduced (10, 5);
        g.setColour (theme->text.withAlpha (0.85f * strength[2]));
        g.setFont (FontOptions (21.0f));
        g.drawFittedText (playedChords.name (2), r.removeFromTop (25).toNearestInt(), Justification::centredLeft, 1, 0.7f);
        g.setFont (FontOptions (13.0f));
        for (int h : { 1, 0 })
        {
            const auto half = h == 1 ? r.withWidth (r.getWidth() / 2) : r.withTrimmedLeft (r.getWidth() / 2);
            g.setColour (theme->hand[h][1].withAlpha (0.8f * strength[h]));
            g.drawFittedText ((h == 1 ? "L  " : "R  ") + playedChords.name (h), half.toNearestInt(), Justification::centredLeft, 1, 0.7f);
        }
    }

    // In an arpeggio, the badge says what the key you pressed last is in the chord.
    void findNoteRole (int pitch, bool down)
    {
        const auto role = engine.song.noteRoles.find (pitch % 12);
        if (down) chordHeld = role != engine.song.noteRoles.end();
        else if (held.empty()) chordHeld = false;
        if (! down || ! chordHeld) return;
        chordPlayed = role->second;
        chordPlayedAt = clock();
    }

    // Is what you hold one of the exercise's chords? Any octave will do; the lowest note tells its positions apart.
    void findChordPlayed()
    {
        chordHeld = false;
        if (engine.song.chordNames.empty() || held.size() < 3) return;
        std::set<int> pressed;
        for (auto& [p, h] : held) pressed.insert (p);
        const auto classes = [] (const std::set<int>& keys) { std::set<int> out; for (int k : keys) out.insert (k % 12); return out; };
        // 2: the two lowest notes are the same, 1: only the lowest. With a 9th, the root is always the lowest.
        const auto alike = [] (const std::set<int>& a, const std::set<int>& b) { return *a.begin() % 12 != *b.begin() % 12 ? 0 : *std::next (a.begin()) % 12 != *std::next (b.begin()) % 12 ? 1 : 2; };
        int best = -1;
        for (bool all : { true, false })                // the whole chord, or what the hand you practice has of it
            for (auto& c : engine.song.chordNames)
            {
                std::set<int> written;
                for (auto& n : engine.song.notes) if (std::abs (n.start - c.start) < 0.02 && (all || mine (n))) written.insert (n.pitch);
                if (written.size() < 3 || classes (written) != classes (pressed) || alike (written, pressed) <= best) continue;
                best = alike (written, pressed);
                chordPlayed = c;
                chordHeld = true;
            }
        if (chordHeld) chordPlayedAt = clock();
    }

    bool mine (const Note& n) const { return ! n.skip && (hands & (1 << n.hand)) != 0; }

    // Wait for me: playing a note you skipped, where it is written, is not a mistake.
    bool isSkippedHere (int pitch) const
    {
        for (auto& n : engine.song.notes)
        {
            if (n.start > engine.position + 0.02) break;
            if (n.skip && n.pitch == pitch && n.start + jmax (0.1, n.length) > engine.position) return true;
        }
        return false;
    }

    // Wait for me does not ask for exact timing. In seconds, except the last, which is in beats.
    static constexpr double earlyGrace = 0.25;      // a note of the next step may come this long before this step is done
    static constexpr double chordGrace = 0.15;      // a note of a chord still counts this long after it is let go
    static constexpr double endGrace = 0.5;         // a long note may be let go when this little of it is left

    // Wait for me: move on only when the whole chord is pressed together, freshly, with no wrong key down.
    void key (int pitch, bool down, double beat, float velocity = 0.7f)
    {
        if (replayMode) return;         // live keys still sound through the engine, without recording or marking
        if (editing)                    // to try things out: nothing is asked for
        {
            if (down) held[pitch] = { true, recording || byKey ? newHand : handFor (pitch) };
            else held.erase (pitch);
            if (recording) recordKey (pitch, down, beat, velocity);
            else if (byKey && ! listening) stepKey (pitch, down, velocity);
            return;
        }
        if (down) lastKeyTime = pressedAt[pitch] = clock();
        if (earPanel != nullptr)
        {
            if (! down) { held.erase (pitch); earPanel->release (pitch); }
            else earPanel->press (pitch);
            return;
        }
        if (readPanel != nullptr)
        {
            if (! down) { held.erase (pitch); readPanel->release (pitch); }
            else readPanel->press (pitch);
            return;
        }
        if (test != nullptr)            // no lights or hints during a test
        {
            if (down) test->press (pitch, beat);
            return;
        }
        if (showChords.getToggleState()) followPlayedChords (pitch, down);     // before the song moves on
        if (down) settleScrub();
        followEarlyKeys();
        if (! down) held.erase (pitch);
        else
        {
            bool good = false;
            for (auto i : chord()) good = good || engine.song.notes[i].pitch == pitch;
            const bool again = ! good && (stillSounding (pitch) || isSkippedHere (pitch));      // let go too soon and pressed again
            const bool soon = waiting && ! good && card == nullptr && ! hasPanel() && letGo().count (pitch) == 0 && isNext (pitch);
            held[pitch] = { good || again || soon, handFor (pitch) };
            if (soon) nextKeys[pitch] = { clock(), again };
            else if (waiting && ! good && ! again && card == nullptr) countWrong (pitch);
            if (good) fresh.insert (pitch);
            countKey (pitch, beat);
        }
        if (! down && fresh.erase (pitch) > 0) justLetGo[pitch] = clock();
        if (engine.song.noteRoles.empty()) findChordPlayed();
        else findNoteRole (pitch, down);
        if (drill.active && drill.waitingToStart && card == nullptr && ! hasPanel())
        {
            if (down && ! drill.firstChord.empty())
            {
                bool allDown = true;
                for (int p : drill.firstChord) allDown = allDown && fresh.count (p) > 0;
                if (allDown) launchDrillPass (true);
            }
            return;
        }
        if (readyToPlay && card == nullptr && ! hasPanel())
        {
            if (down) startIfPressed();
            return;
        }
        if (! waiting || card != nullptr || hasPanel()) return;

        while (stepIfPlayed()) {}       // again if you were early with all of the next step too
    }

    // Wait for me: goes to the next step if you have played this one. Returns true if it did.
    bool stepIfPlayed()
    {
        const auto wanted = chord();
        if (wanted.empty()) return false;
        for (auto i : wanted)
        {
            const int p = engine.song.notes[i].pitch;
            const auto gone = justLetGo.find (p);
            if (fresh.count (p) == 0 && (gone == justLetGo.end() || clock() - gone->second > chordGrace)) return false;
        }
        for (auto& [p, h] : held) if (! h.good) return false;
        if (! letGo().empty()) return false;
        auto keep = longNotes;
        keep.insert (wanted.begin(), wanted.end());
        const auto early = nextKeys;
        const double before = engine.position;
        if (pass.active) for (auto i : wanted) pass.done.insert ({ (float) before, engine.song.notes[i].pitch });
        const bool passDone = pass.active && nextStep (1) <= before + 0.02;
        if (countChord (wanted)) return false;
        stepNote (1);                                       // forgets the long notes and early keys, as any other jump does
        if (engine.position > before) longNotes = notesToHold (keep);

        for (auto& [p, k] : early)                          // now they are on time
        {
            if (held.count (p) > 0) fresh.insert (p);
            else justLetGo[p] = clock();
            for (auto e = pendingTake.rbegin(); e != pendingTake.rend(); ++e)      // and right in Hear it back
                if (e->kind == TakeEvent::noteOn && e->pitch == p) { e->beat = engine.position; break; }
            if (! engine.song.noteRoles.empty()) findNoteRole (p, true);
        }
        if (passDone) markWaitPass();
        return ! early.empty() && card == nullptr;
    }

    // Is it one of your notes in the step after this one?
    bool isNext (int pitch) const
    {
        const double next = nextStep (1);
        if (next < 0) return false;
        for (auto& n : engine.song.notes)
            if (mine (n) && n.pitch == pitch && std::abs (n.start - next) <= 0.02) return true;
        return false;
    }

    // Keys pressed for the next step are wrong after all if this step is not done soon after.
    void followEarlyKeys()
    {
        for (auto it = nextKeys.begin(); it != nextKeys.end();)
        {
            if (clock() - it->second.when <= earlyGrace) { ++it; continue; }
            if (waiting && ! it->second.again && card == nullptr && ! hasPanel())
            {
                countWrong (it->first);
                if (const auto h = held.find (it->first); h != held.end()) h->second.good = false;
            }
            it = nextKeys.erase (it);
        }
    }

    // Of the notes you have played, those that must still be down at the current position. Left out are notes that are
    // about to end, are played again now, or that the hand cannot reach along with what it plays now.
    std::set<size_t> notesToHold (const std::set<size_t>& played) const
    {
        const auto& notes = engine.song.notes;
        std::set<int> now, keys[2];
        for (auto i : chord()) { now.insert (notes[i].pitch); keys[notes[i].hand].insert (notes[i].pitch); }
        std::set<size_t> out;
        for (auto it = played.rbegin(); it != played.rend(); ++it)      // the latest first
        {
            const auto& n = notes[*it];
            if (! mine (n) || n.start + n.length <= engine.position + endGrace + 0.02 || now.count (n.pitch) > 0) continue;
            auto together = keys[n.hand];
            together.insert (n.pitch);
            const bool between = ! keys[n.hand].empty() && n.pitch > *keys[n.hand].begin() && n.pitch < *keys[n.hand].rbegin();
            if (together.size() > 5 || (! between && *together.rbegin() - *together.begin() > 12)) continue;
            keys[n.hand] = together;
            out.insert (*it);
        }
        return out;
    }

    // Wait for me: long notes you let go of too soon, by pitch. Press them again to go on.
    std::set<int> letGo() const
    {
        std::set<int> out;
        if (waiting)
            for (auto i : longNotes)
                if (i < engine.song.notes.size() && held.count (engine.song.notes[i].pitch) == 0) out.insert (engine.song.notes[i].pitch);
        return out;
    }

    // one of your notes started earlier and has not ended yet
    bool stillSounding (int pitch) const
    {
        const double now = engine.position;
        for (auto& n : engine.song.notes)
        {
            if (n.start >= now - 0.02) break;
            if (mine (n) && n.pitch == pitch && n.start + n.length > now + 0.02) return true;
        }
        return false;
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

    // where the next or previous of your notes starts; below 0 if there is none
    double nextStep (int direction) const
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
        return target;
    }

    void stepNote (int direction)
    {
        const double target = nextStep (direction);
        if (target < 0) return;
        const bool again = scrubbed;            // that ended the playthrough
        stopListening (false);
        engine.playing = false;
        moveTo (target);
        if (again && waiting) beginRun();
    }

    // jumping to a place starts a new playthrough there; stepping by a note does not
    void goTo (double beat)
    {
        if (held.empty()) chordPlayed = {};
        pickGaps();
        moveTo (beat);
        if (engine.playing || waiting) beginRun();
    }

    void moveTo (double beat)
    {
        stopRecording();
        stopCountdown();
        closeCard();
        fresh.clear();
        justLetGo.clear();
        nextKeys.clear();
        longNotes.clear();
        scrubbed = false;
        engine.seek (beat);
        if (waiting && chord().empty())
            for (auto& n : engine.song.notes)
                if (mine (n) && n.start >= beat) { engine.seek (n.start); break; }
        refresh();
    }

    // Tests the hand you are practicing, on the loop if one is on, otherwise the whole song.
    void startTest (bool inTime)
    {
        stopEditing();
        const auto& song = engine.song;
        const bool looping = engine.isLooping();
        const double loopStart = engine.getLoopStart(), loopEnd = engine.getLoopEnd();
        SongTest::Setup s;
        s.want = looping ? wantedNotes (loopStart, loopEnd) : wantedNotes (0, 1e9);
        if (s.want.empty()) return fail ("There are no notes for that hand here.");

        setWaiting (false);
        stopHearBack();
        if (drill.active) stopDrill (false, true);
        engine.playing = false;
        engine.silence();
        held.clear();
        run.active = false;
        stopCountdown();
        closeCard();

        const double bar = song.beatsPerBar;
        const double from = looping ? loopStart : std::floor (jmax (0.0, s.want[0].start) / bar) * bar;
        double end = loopEnd;
        if (! looping) for (auto& n : s.want) end = jmax (end, n.start + n.length);
        s.beatsPerBar = song.beatsPerBar;
        s.heading = String (hands == 1 ? "right hand" : hands == 2 ? "left hand" : "both hands") + ", " + (looping ? loopNames() : "the whole song");
        s.timed = inTime;
        s.from = from;
        s.to = end + 0.5;
        s.msPerBeat = [this, speedNow = (double) engine.speed] (double beat) { return 60000.0 / (engine.song.bpmAt (beat) * speedNow); };

        s.background = theme->back;
        const auto want = s.want;
        const auto msPerBeat = s.msPerBeat;
        test = std::make_unique<SongTest> (std::move (s));
        test->onStart = [this] { testTake.clear(); };
        if (inTime)
        {
            const double countIn = song.beatsPerBar < 3 ? song.beatsPerBar * 2 : song.beatsPerBar;
            test->onStart = [this, from, end, countIn]
            {
                testTake.clear();
                measureLatency();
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
        test->onGraded = [this, looping, loopText = loopNames(), inTime, want, msPerBeat, from, end, first = looping ? loopStart : 0.0, seconds = clock()]
        {
            Take take;
            if (inTime)
            {
                // without keys tried out during the count-in
                const double begin = from - 400 / msPerBeat (from);
                testTake.erase (std::remove_if (testTake.begin(), testTake.end(), [begin] (auto& e) { return e.beat < begin; }), testTake.end());
                const double last = testTake.empty() ? from : testTake.back().beat;
                take = Take::build (testTake, false, hands, first, jmin (end, last + 1), want, msPerBeat);
            }
            else take = Take::fromMemoryTest (testTake, hands, first, end, want, test->getKeys(), test->getMemoryResult().noteFor, msPerBeat);
            test->offerReplay = take.valid;
            if (take.valid) lastTake = std::make_shared<Take> (take);

            const auto kind = inTime ? Performance::timed : Performance::memory;
            const bool saved = scoreSections (kind, looping ? from : 0.0, looping ? end : 1e9);
            if (take.valid)
            {
                const int reached = inTime ? barAt (jmax (from, test->getStoppedAt())) : test->getMemoryResult().reachedBar;
                keepRecording (kind, inTime ? test->getTimedResult().notesPercent() : test->getMemoryResult().percent(),
                               (looping ? loopText : String (isExercise() ? "Whole exercise" : "Whole song")) + (test->isComplete() ? String() : ", up to bar " + String (reached)));
            }
            if (looping) return String (saved ? "Saved for each section in My progress. Only the part on the loop was tested."
                                              : "Not saved in your progress, as only the part on the loop was tested. Turn the loop off to test the whole song.");
            if (! test->isComplete()) return String (saved ? "The sections you finished are saved. You did not get to the end of the song."
                                                           : "Not saved in your progress, as you did not get to the end of the song.");
            Performance p;
            p.kind = inTime ? Performance::timed : Performance::memory;
            p.hands = hands;
            p.speed = inTime ? (double) engine.speed : 1.0;
            p.seconds = clock() - seconds;
            if (inTime) p.take (test->getTimedResult());
            else
            {
                const auto& r = test->getMemoryResult();
                p.total = r.total;
                p.correct = r.correct;
                p.wrong = r.extra;
                p.bars = r.barsToPractice;
                for (int h = 0; h < 2; ++h) p.hand[h] = r.hand[h];
            }
            return record (std::move (p));
        };
        SafePointer<MainComponent> safe (this);
        test->onClose = [safe]
        {
            // later, because this runs inside a click on the test itself
            MessageManager::callAsync ([safe]() mutable { if (safe != nullptr) safe->endTest(); });
        };
        test->onReplay = [safe]
        {
            MessageManager::callAsync ([safe]() mutable { if (safe != nullptr) { safe->endTest(); safe->startHearBack(); } });
        };
        addAndMakeVisible (*test);
        test->setBounds (getLocalBounds());
        test->start();
        refresh();
        grabKeyboardFocus();
    }

    // Marks each section that was in a test, shows it there, and keeps the scores of those you finished. Returns whether there were any.
    bool scoreSections (Performance::Kind kind, double from, double to)
    {
        const auto& song = engine.song;
        const auto partOf = [&] (double beat)
        {
            const int i = jmax (0, song.sectionAt (beat + 0.01));
            return song.sections[(size_t) i].start >= from - 0.02 && song.sectionEnd (i) <= to + 0.02 ? i : -1;     // all of it was in the test
        };
        const auto& setup = test->getSetup();
        std::map<int, PartScore> parts;
        if (song.sections.empty()) return false;
        if (kind == Performance::memory) parts = memoryParts (setup.want, test->getMemoryResult(), song.beatsPerBar, partOf);
        else if (! test->getKeys().empty())
        {
            std::map<int, std::vector<Note>> notes;
            std::map<int, std::vector<TimedKey>> keys;
            for (auto& n : setup.want) notes[partOf (n.start)].push_back (n);
            for (auto& k : test->getKeys())
            {
                const int note = nearestWritten (setup.want, k, 400 / setup.msPerBeat (k.beat));
                keys[partOf (note >= 0 ? setup.want[(size_t) note].start : k.beat)].push_back (k);
            }
            for (auto& [i, list] : notes)
            {
                const auto r = gradeTimed (list, keys[i], setup.msPerBeat, test->getStoppedAt(), song.beatsPerBar);
                if (i < 0 || r.total == 0) continue;
                parts[i] = { { r.total, r.correct, r.wrong }, list.back().start <= test->getStoppedAt() && keys[i].size() * 10 >= list.size() };      // or you were listening
            }
        }
        test->sections.clear();
        const auto now = Time::currentTimeMillis();
        bool any = false;
        for (auto& [i, part] : parts)
        {
            const auto& s = song.sections[(size_t) i];
            SectionScore score { s.start, song.sectionEnd (i), hands, kind, now, part.score.percent(), kind == Performance::timed ? (double) engine.speed : 1.0, s.name };
            test->sections.push_back ({ s.name, score.percent, progress.bestOf (score), part.finished });
            if (! part.finished) continue;
            progress.add (std::move (score));
            any = true;
        }
        if (song.sections.size() == 1) test->sections.clear();      // the same as the whole
        if (! any) return false;
        progressChanged = true;
        saveProgress();
        return true;
    }

    void endTest()
    {
        if (test != nullptr)
        {
            test->onGraded = nullptr;               // leaving early is not a result
            test->finish();                         // puts the song back if a timed test was running
        }
        test.reset();
        held.clear();
        repaint();
    }
    enum class LoopMode { off, section, twoBars };

    // The first and last section on the loop, or -1.
    std::pair<int, int> loopedSections() const
    {
        if (loopMode != LoopMode::section || ! engine.isLooping()) return { -1, -1 };
        return { jmax (0, engine.song.sectionAt (engine.getLoopStart() + 0.01)), jmax (0, engine.song.sectionAt (engine.getLoopEnd() - 0.05)) };
    }

    // Loops everything from one section to another, without a stop in between. When the loop only gets longer or
    // shorter around where you are playing, you go on playing.
    void loopSections (int first, int last)
    {
        const int count = (int) engine.song.sections.size();
        if (count == 0 || replayMode) return;
        if (drill.active) stopDrill (false, false);
        first = jlimit (0, count - 1, first);
        last = jlimit (first, count - 1, last);
        const double start = engine.song.sections[(size_t) first].start, end = engine.song.sectionEnd (last);
        const bool goesOn = engine.playing && loopMode == LoopMode::section && engine.position >= start && engine.position < end - 0.05;
        loopMode = LoopMode::section;
        engine.setLoop (start, end);
        if (! goesOn) goTo (start);
        else if (! listening) beginRun();
        refresh();
    }

    // where a loop is made longer from: the section it began with, or where you are
    int anchor() const
    {
        const auto [first, last] = loopedSections();
        return first < 0 ? sectionHere() : loopAnchor >= first && loopAnchor <= last ? loopAnchor : first;
    }

    void extendLoopTo (int i)
    {
        if (editing) return;
        loopAnchor = anchor();
        loopSections (jmin (loopAnchor, i), jmax (loopAnchor, i));
    }

    void extendLoopBy (int step)
    {
        auto [first, last] = loopedSections();
        if (first < 0) first = last = loopAnchor = sectionHere();
        loopSections (step < 0 ? first - 1 : first, step > 0 ? last + 1 : last);
    }

    // Dragging across the names under the map. Nothing changes until you let go.
    void dragSections (int from, float x)
    {
        if (test != nullptr || hasPanel() || replayMode || drill.active || editing) return;
        pickFrom = pickTo = from;
        for (int i = 0; i < sectionButtons.size(); ++i) if (i == 0 || x >= (float) sectionButtons[i]->getX()) pickTo = i;
        showCurrentSection();
        repaint();
    }

    void dropSections()
    {
        const int from = pickFrom, to = pickTo;
        pickFrom = pickTo = -1;
        if (from < 0) return;
        if (from != to)
        {
            loopAnchor = from;
            loopSections (jmin (from, to), jmax (from, to));
        }
        refresh();
    }

    // Loops the current section, or two bars from the current bar, and goes to its start.
    void setLoop (LoopMode mode)
    {
        if (drill.active) stopDrill (false, false);
        const auto& song = engine.song;
        double start = 0, end = 0;
        if (mode == LoopMode::section)
        {
            const int i = loopAnchor = jmax (0, song.sectionAt (engine.position));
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
        else if (engine.playing || waiting) beginRun();
        refresh();
    }

    // Goes to a section. If a section is looping, the loop moves there, unless it is one of several on the loop; a two-bar loop ends.
    void chooseSection (int i)
    {
        if (replayMode && lastTake != nullptr && lastTake->valid)
        {
            engine.seekReplay (lastTake->secondsAtBeat (engine.song.sections[(size_t) i].start));
            return;
        }
        if (const auto [first, last] = loopedSections(); last > first && i >= first && i <= last) return goTo (engine.song.sections[(size_t) i].start);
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
        pickFrom = pickTo = -1;
        const bool several = engine.song.sections.size() > 1;
        for (int i = 0; i < (int) engine.song.sections.size(); ++i)
        {
            auto* b = sectionButtons.add (new SectionButton (engine.song.sections[(size_t) i].name));
            b->setWantsKeyboardFocus (false);
            b->getProperties().set ("kind", "tab");
            b->setTooltip (engine.song.sections[(size_t) i].name + (several ? ". Drag across several to loop them together" : "") + (isExercise() ? "" : ". Right-click for more"));
            b->onClick = [this, i] { chooseSection (i); };
            b->onMenu = [this, i] { showSectionButtonMenu (i); };
            b->onExtend = [this, i] { if (! replayMode) extendLoopTo (i); };
            b->onDrag = [this, i] (const MouseEvent& e) { dragSections (i, e.getEventRelativeTo (this).position.x); };
            b->onDrop = [this] { dropSections(); };
            addAndMakeVisible (b);
        }
        resized();
    }

    void showCurrentSection()
    {
        const int now = engine.song.sectionAt (engine.position);
        const bool picking = pickFrom >= 0 && pickFrom != pickTo;
        const auto [first, last] = picking ? std::pair<int, int> { jmin (pickFrom, pickTo), jmax (pickFrom, pickTo) } : loopedSections();
        for (int i = 0; i < sectionButtons.size(); ++i)
        {
            auto* b = sectionButtons[i];
            b->setToggleState (i == now, dontSendNotification);
            const bool looped = first >= 0 && i >= first && i <= last;
            if ((bool) b->getProperties()["looped"] != looped)
            {
                b->getProperties().set ("looped", looped);
                b->repaint();
            }
        }
        showLevel();
    }

    String speedText() const
    {
        return String (roundToInt (engine.song.bpmAt (engine.position) * engine.speed)) + " BPM";
    }

    String velocityText() const
    {
        String text = "Key velocity " + String (engine.softest.load()) + " to " + String (engine.hardest.load());
        if (engine.lastPlayed > 0) text << " (last " << engine.lastPlayed.load() << " > " << engine.lastSent.load() << ")";
        return text;
    }

    // says so when a song does not fit on your piano
    String sizeText() const
    {
        const auto [low, high] = PianoSize::range (engine.song.notes);
        const auto remark = pianoSize().remark (low, high);
        return remark.isEmpty() ? String() : "   (" + remark + (remark.startsWith ("needs") ? ", yours has " + String (pianoSize().keys) : String()) + ")";
    }

    const PianoSize& pianoSize() const { return PianoSize::find (settingsFile.getIntValue ("keys", 88)); }

    void setPianoSize (int keys)
    {
        settingsFile.setValue ("keys", keys);
        if (songList != nullptr) songList->list.showChoice (keys);
        repaint();
    }

    // The same for a song in the library that is not open. Its file is read once, when its row first comes on the screen.
    String sizeTextFor (const String& id)
    {
        const bool included = id.startsWith (SongLibrary::builtIn);
        const File file (included ? File() : File (id));
        const auto saved = librarySkips.find (included ? id : file.getFileNameWithoutExtension());
        auto key = id;
        if (! included) key << "|" << file.getLastModificationTime().toMilliseconds();
        if (saved != librarySkips.end()) for (auto& s : saved->second) key << "|" << s.pitch << "@" << s.start;
        const auto edited = libraryEdits.find (included ? id : file.getFileNameWithoutExtension());
        if (edited != libraryEdits.end()) key << "|" << String (JSON::toString (edited->second.toVar(), true).hashCode64());
        auto known = songRanges.find (key);
        if (known == songRanges.end())
        {
            Song song;
            if (included)
            {
                for (auto& s : builtInSongs())
                    if (id == String (SongLibrary::builtIn) + s.name) { MemoryInputStream in (s.data, (size_t) s.size, false); song.load (in, s.name, true); }
            }
            else if (FileInputStream in (file); in.openedOk()) song.load (in, {}, true);
            if (edited != libraryEdits.end()) song.notes = edited->second.apply (song.notes);
            if (saved != librarySkips.end())
                for (auto& n : song.notes) for (auto& s : saved->second) if (n.pitch == s.pitch && std::abs (n.start - s.start) < 0.01) n.skip = true;
            known = songRanges.emplace (key, PianoSize::range (song.notes)).first;
        }
        return pianoSize().remark (known->second.first, known->second.second);
    }

    String loopText() const
    {
        if (drill.active && drill.index < drill.spots.size()) return "   practicing " + drill.spots[drill.index].label().toLowerCase();
        return engine.isLooping() ? "   looping " + loopBarNames() : String();
    }

    // with the names of the sections, if they have any
    String loopNames() const
    {
        const auto [first, last] = loopedSections();
        if (first < 0) return loopBarNames();
        const auto& a = engine.song.sections[(size_t) first], & b = engine.song.sections[(size_t) last];
        if (a.automatic && b.automatic) return loopBarNames();
        return a.name + (first == last ? String() : " to " + b.name) + ", " + loopBarNames();
    }

    String loopBarNames() const
    {
        const int first = (int) (engine.getLoopStart() / engine.song.beatsPerBar + 0.001) + 1;
        const int last = jmax (first, (int) std::ceil (engine.getLoopEnd() / engine.song.beatsPerBar - 0.001));
        return "bars " + String (first) + "-" + String (last);
    }

    // Hear the song from here, for when you do not know it yet: both hands, or only yours if you chose that, whatever is waiting. Nothing is marked.
    // Afterwards you are back where you began, with Wait for me as it was.
    void startListening()
    {
        if (drill.active) stopDrill (false, true);
        stopHearBack();
        const bool wasWaiting = waiting;
        scrubbed = false;
        setWaiting (false);
        closeCard();
        closePopovers();
        engine.playing = false;
        engine.silence();
        const double now = engine.position;
        if (engine.isLooping() && (now < engine.getLoopStart() || now >= engine.getLoopEnd())) engine.seek (engine.getLoopStart());
        else if (! engine.isLooping() && now >= engine.song.length) engine.seek (0);
        listening = true;
        listenWait = wasWaiting;
        listenFrom = engine.position;
        pass = {};
        measureLatency();
        engine.playing = true;
        refresh();
    }

    void stopListening (bool goBack = true)
    {
        if (! listening) return;
        listening = false;
        engine.playing = false;
        engine.silence();
        if (goBack) moveTo (listenFrom);
        if (listenWait) setWaiting (true);
        refresh();
    }

    void togglePlay()
    {
        if (recording) return stopRecording();
        if (listening) return stopListening();
        if (replayMode && lastTake != nullptr && lastTake->valid)
        {
            if (engine.isReplaying()) engine.stopReplay();
            else engine.startReplay (lastTake, replayWithSong, engine.getReplaySeconds() >= lastTake->durationSeconds ? 0.0 : engine.getReplaySeconds());
            return refresh();
        }
        scrubbed = false;
        if (waiting) setWaiting (false);
        closeCard();
        if (isGoing())
        {
            stopCountdown();
            engine.playing = false;
            engine.silence();
            return refresh();
        }
        if (drill.active && drill.waitingToStart)
        {
            launchDrillPass (false);
            return;
        }
        const double now = engine.position;
        if (engine.isLooping() && (now < engine.getLoopStart() || now >= engine.getLoopEnd())) engine.seek (engine.getLoopStart());
        else if (! engine.isLooping() && now >= engine.song.length) { engine.seek (0); pickGaps(); }
        startPlaying();
    }

    void restartSong()
    {
        if (replayMode && lastTake != nullptr && lastTake->valid)
        {
            engine.startReplay (lastTake, replayWithSong, 0.0);
            return refresh();
        }
        if (drill.active && drill.index < drill.spots.size()) return prepareDrillPass();       // the start of the spot
        if (listening)                                                                          // goes on from there
        {
            listenFrom = engine.isLooping() ? engine.getLoopStart() : 0;
            engine.seek (listenFrom);
            return refresh();
        }
        const bool again = isGoing();
        engine.playing = false;
        goTo (engine.isLooping() ? engine.getLoopStart() : 0);
        if (again) startPlaying();
    }

    //==============================================================================
    // Playing starts when you press the first keys (default), after a countdown, or right away.
    static double clock()  { return Time::getMillisecondCounterHiRes() * 0.001; }
    bool isGoing() const   { return engine.playing || (engine.isReplaying() && ! editing) || countdownEnd > 0 || readyToPlay; }
    String startMode() const { return settingsFile.getValue ("startMode", "keys"); }

    Rectangle<int> startBannerBounds() const
    {
        const int w = jmin (380, getWidth() - 140);
        return { (getWidth() - w) / 2, bannerTop() + 8, w, 36 };
    }

    void placeStartBanner()
    {
        startNow.setVisible (readyToPlay && ! drill.active);
        if (! startNow.isVisible()) return;
        const auto box = startBannerBounds();
        startNow.setBounds (box.getRight() - 88, box.getY() + 6, 80, 24);
    }

    // Says that notes are hidden, with the way back beside it: each choice of hands has its own level, so picking a hand can hide them.
    bool saysHidden() const { return ! editing && levelHere() > 1 && ! hidden.empty() && ! replayMode && test == nullptr && card == nullptr && ! hasPanel(); }

    Rectangle<int> hiddenBannerBounds() const
    {
        const int y = drill.active ? drillBannerBounds().getBottom() : readyToPlay ? startBannerBounds().getBottom() : bannerTop();
        return { getWidth() - 336 - 66, y + 8, 336, 36 };         // the pedal is at the right
    }

    void placeHiddenBanner()
    {
        const auto box = hiddenBannerBounds();
        const Rectangle<int> button (box.getRight() - 126, box.getY() + 5, 120, 26);
        if (showNotes.isVisible() == saysHidden() && showNotes.getBounds() == button) return;
        showNotes.setBounds (button);
        showNotes.setVisible (saysHidden());
        repaint();
    }

    void drawHiddenBanner (Graphics& g)
    {
        if (! showNotes.isVisible() || ! saysHidden()) return;
        const auto box = hiddenBannerBounds();
        g.setColour (theme->back.interpolatedWith (theme->button, 0.7f).withAlpha (0.93f));
        g.fillRoundedRectangle (box.toFloat(), 9);
        g.setColour (theme->text);
        g.setFont (FontOptions (14.5f));
        g.drawFittedText ("Notes are hidden, level " + String (levelHere()) + " of " + String (Fading::levels), box.reduced (12, 0).withTrimmedRight (118), Justification::centredLeft, 1);
    }

    // A song keeps its levels, for when you turn hiding on again.
    void showAllNotes()
    {
        if (isExercise()) setLevel (1);
        else setByHeart (false);
        placeHiddenBanner();
    }

    void drawStartBanner (Graphics& g)
    {
        if (! readyToPlay || drill.active || test != nullptr || hasPanel()) return;
        const auto box = startBannerBounds().toFloat();
        g.setColour (theme->back.interpolatedWith (theme->button, 0.7f).withAlpha (0.93f));
        g.fillRoundedRectangle (box, 9);
        g.setColour (theme->accent);
        g.drawRoundedRectangle (box.reduced (0.5f), 9, 1.5f);
        auto textArea = box.toNearestInt().reduced (12, 4).withTrimmedRight (90);
        g.setColour (theme->text);
        g.setFont (FontOptions (14.5f));
        g.drawFittedText (readyChord.size() > 1 ? "Play the first keys to start" : "Play the first note to start",
                          textArea, Justification::centredLeft, 1);
    }

    // in beats of the metronome: whole bars, for at least 2.5 seconds, but not much over 8
    int countInLength() const
    {
        const auto& song = engine.song;
        const double seconds = song.pulse() * 60 / (song.bpmAt (engine.position) * engine.speed);
        const int inBar = jmax (1, roundToInt (song.beatsPerBar / song.pulse()));
        int beats = inBar;
        while (beats * seconds < 2.5) beats += inBar;
        while (beats * seconds > 8 && beats > 2) --beats;
        return beats;
    }

    void startPlaying()
    {
        earlyKeys.clear();
        const auto mode = startMode();
        if (mode == "now") playNow();
        else if (mode == "keys")
        {
            const double end = engine.isLooping() ? engine.getLoopEnd() : 1e9;
            const auto want = wantedNotes (engine.position, end);
            if (want.empty()) return playNow();
            readyBeat = want.front().start;
            readyChord.clear();
            for (auto& n : want)
                if (n.start <= readyBeat + 0.05) readyChord.insert (n.pitch);
                else break;
            engine.seek (readyBeat);
            fresh.clear();
            readyToPlay = true;
            placeStartBanner();
        }
        else if (engine.click)
        {
            // Count in with the metronome
            const auto& song = engine.song;
            const double seconds = song.pulse() * 60 / (song.bpmAt (engine.position) * engine.speed);      // for one beat
            countInBeats = countInLength();
            measureLatency();
            countdownEnd = clock() + countInBeats * seconds;
            engine.startAfter (countInBeats * song.pulse());
        }
        else countdownEnd = clock() + 3;
        refresh();
    }

    // Starts if the first keys are down.
    void startIfPressed()
    {
        if (! readyToPlay || readyChord.empty()) return;
        for (int p : readyChord) if (fresh.count (p) == 0) return;
        readyToPlay = false;
        placeStartBanner();
        earlyKeys.clear();
        for (int p : readyChord) earlyKeys.push_back ({ p, readyBeat });
        playNow();
    }

    // Playing on a loop: each time around waits for your first keys, as Play does. Not with the other two ways to start, and not for Listen.
    void followLoop()
    {
        const bool waits = engine.isLooping() && ! listening && ! drill.active && test == nullptr && ! replayMode && startMode() == "keys";
        engine.pauseAtLoop = waits && ! wantedNotes (engine.getLoopStart(), engine.getLoopEnd()).empty();
        if (passDue > 0 && clock() >= passDue) markPausedPass();
        if (! engine.loopPaused.exchange (false) || ! waits || engine.playing || readyToPlay) return;

        const double start = engine.getLoopStart(), end = engine.getLoopEnd();
        if (pass.active)
        {
            pass.toMark = pass.whole;
            pass.base += end - start;
            pass.hints = hinted;
            pass.hiddenThen = hidden;
            passDue = clock() + 0.4;                            // once late keys are in
        }
        if (! hidden.empty() || pass.active) pickGaps();
        if (pass.toMark && atPlanPart() && planLeft() <= 0) markPausedPass();
        if (card != nullptr) return refresh();
        startPlaying();
        lastPosition = engine.position;

        // First keys pressed a little before the end count, unless they were for a last note that is the same.
        const double lately = end - 2000 * earlyGrace / msPerBeatAt (end - 0.01);
        for (int p : readyChord)
        {
            const auto h = held.find (p);
            if (h == held.end() || clock() - pressedAt[p] > earlyGrace) continue;
            bool last = false;
            for (auto& n : engine.song.notes) last = last || (mine (n) && n.pitch == p && n.start > lately && n.start < end - 0.02);
            if (last) continue;
            h->second.good = true;
            fresh.insert (p);
        }
        startIfPressed();
    }

    void markPausedPass()
    {
        passDue = 0;
        if (pass.active && pass.toMark) markPass();
    }

    void stopCountdown()
    {
        countdownEnd = 0;
        countInBeats = 0;
        if (readyToPlay)
        {
            readyToPlay = false;
            placeStartBanner();
        }
        engine.cancelCountIn();
    }

    // until the song starts
    double countdownLeft() const
    {
        if (countInBeats == 0) return countdownEnd - clock();
        return engine.getCountIn() * 60 / (engine.song.bpmAt (engine.position) * engine.speed);
    }

    void playNow()
    {
        countdownEnd = 0;
        countInBeats = 0;
        if (passDue > 0) markPausedPass();
        if (card != nullptr) return refresh();
        measureLatency();
        beginRun();
        if (drill.active)
        {
            drill.keys = earlyKeys;
            drill.lastPos = engine.position;
        }
        else
        {
            run.keys = earlyKeys;
            pass.keys = earlyKeys;
            const double nowSec = clock();
            for (auto& k : earlyKeys)
                pendingTake.push_back ({ TakeEvent::noteOn, k.pitch, 0.7f, k.beat, nowSec });
        }
        engine.playing = true;
        refresh();
    }

    void measureLatency()
    {
        if (auto* d = devices.getCurrentAudioDevice())
            engine.latency = d->getOutputLatencyInSamples() / jmax (1.0, d->getCurrentSampleRate()) + Limiter::delaySeconds;
    }

    void drawCountdown (Graphics& g)
    {
        const bool counting = recording && engine.getCountIn() > 0;
        if (! counting && (countdownEnd <= 0 || countdownLeft() <= 0)) return;
        const double left = counting || countInBeats > 0 ? engine.getCountIn() / engine.song.pulse() : countdownLeft();       // in beats or seconds
        const auto centre = getLocalBounds().withTrimmedTop (stripBottom).toFloat().withTrimmedBottom ((float) (getHeight() - stripBottom) * 0.4f).getCentre();
        const float radius = 74;
        const auto circle = Rectangle<float> (radius * 2, radius * 2).withCentre (centre);
        g.setColour (theme->back.interpolatedWith (theme->button, 0.6f).withAlpha (0.9f));
        g.fillEllipse (circle);
        Path ring;          // runs down once a second
        ring.addCentredArc (centre.x, centre.y, radius, radius, 0, 0, (float) (left - std::floor (left)) * MathConstants<float>::twoPi, true);
        g.setColour (theme->bar);
        g.strokePath (ring, PathStrokeType (5));
        g.setColour (theme->text);
        g.setFont (FontOptions (76.0f));
        g.drawText (String ((int) std::ceil (left)), circle.translated (0, -8), Justification::centred);
        g.setColour (theme->dimText);
        g.setFont (FontOptions (14.0f));
        g.drawText ("Get ready", circle.withTrimmedTop (radius * 1.45f), Justification::centredTop);
    }

    //==============================================================================
    // Follows a playthrough, from where you start to the end of the song, and marks it. Loops are not marked.
    struct Run
    {
        bool active = false, waiting = false, whole = false;
        int hands = 3;
        double from = 0, began = 0;
        std::vector<TimedKey> keys;                         // playing along
        std::vector<std::pair<double, double>> speeds;      // from which beat, how fast
        std::set<std::pair<double, int>> done;              // Wait for me: notes you got, by start and pitch
        std::set<int> bars;
        std::vector<double> wrongAt;
        int wrong = 0, row = 0, streak = 0;
        int wrongBy[2] {};                                  // right, left hand
    };

    // your notes that start between two beats; one both hands share counts once, as it is one key
    std::vector<Note> wantedNotes (double from, double to) const
    {
        std::vector<Note> out;
        for (auto& n : engine.song.notes)
        {
            if (! mine (n) || n.start < from - 0.02 || n.start >= to - 0.02) continue;
            bool twice = false;
            for (size_t i = out.size(); i-- > 0 && n.start - out[i].start < 0.05;) twice = twice || out[i].pitch == n.pitch;
            if (! twice) out.push_back (n);
        }
        return out;
    }

    int barAt (double beat) const { return (int) std::floor (jmax (0.0, beat) / engine.song.beatsPerBar + 0.001) + 1; }

    void beginRun()
    {
        run = {};
        pendingTake.clear();
        if (listening)                  // you went somewhere else in the song
        {
            listenFrom = engine.position;
            pass = {};
            return;
        }
        run.from = engine.position;
        run.waiting = waiting;
        run.hands = hands;
        run.speeds.push_back ({ run.from, engine.speed });
        const auto rest = wantedNotes (run.from, 1e9);
        run.active = ! engine.isLooping() && ! drill.active && ! rest.empty();
        run.whole = rest.size() == wantedNotes (0, 1e9).size();
        run.began = clock();
        beginPass();
    }

    void countKey (int pitch, double beat)
    {
        if (countdownEnd > 0)
        {
            // a first note played just before the countdown ends is only a little early
            const double early = countdownLeft();
            if (early < 0.4) earlyKeys.push_back ({ pitch, engine.position - early * engine.song.bpmAt (engine.position) * engine.speed / 60.0 });
        }
        else if (drill.active && engine.playing) drill.keys.push_back ({ pitch, beat });
        else if (run.active && ! run.waiting && engine.playing) run.keys.push_back ({ pitch, beat });
        if (pass.active && (engine.playing || passDue > 0))
        {
            // a key close to the loop's ends can belong to the time around before or after
            const double at = pass.base + lastPosition, length = engine.getLoopEnd() - engine.getLoopStart();
            double b = pass.base + beat;
            while (b < at - length / 2) b += length;
            while (b > at + length / 2) b -= length;
            pass.keys.push_back ({ pitch, b });
        }
        if (run.active && run.waiting && run.done.empty() && run.wrong == 0) run.began = clock();       // time starts with the first key
    }

    void countWrong (int pitch)
    {
        ++wrong;
        ++run.wrong;
        pass.wrongAt.push_back (engine.position);
        run.wrongAt.push_back (engine.position);
        ++run.wrongBy[handOfWrongKey (wantedNotes (engine.position - 4, engine.position + 4), pitch, engine.position)];
        run.row = 0;
        run.bars.insert (barAt (engine.position));
    }

    // Wait for me: you played these. Returns true if they were the last ones in the song.
    bool countChord (const std::vector<size_t>& played)
    {
        if (! run.active) return false;
        const auto& notes = engine.song.notes;
        std::set<int> pitches;
        for (auto i : played) pitches.insert (notes[i].pitch);
        for (int p : pitches) if (run.done.insert ({ notes[played[0]].start, p }).second) ++run.row;
        run.streak = jmax (run.streak, run.row);
        if (! wantedNotes (engine.position + 0.05, 1e9).empty()) return false;

        run.active = false;
        Performance p;
        p.kind = Performance::wait;
        p.total = (int) wantedNotes (run.from, 1e9).size();
        p.correct = jmin (p.total, (int) run.done.size());
        p.wrong = run.wrong;
        p.streak = run.streak;
        p.bars = run.bars;
        for (auto& n : wantedNotes (run.from, 1e9))
        {
            ++p.hand[n.hand].total;
            for (auto d = run.done.lower_bound ({ n.start - 0.05, 0 }); d != run.done.end() && d->first < n.start + 0.05; ++d)
                if (d->second == n.pitch) { ++p.hand[n.hand].correct; break; }
        }
        for (int h = 0; h < 2; ++h) p.hand[h].wrong = run.wrongBy[h];
        finishRun (std::move (p));
        return true;
    }

    // called on every frame: starts playing after the countdown, and notices when the song has ended
    void followRun()
    {
        if (countdownEnd > 0 && (countInBeats > 0 ? engine.playing.load() : clock() >= countdownEnd)) playNow();
        if (! run.active || run.waiting || engine.playing) return;
        run.active = false;
        if (engine.position < engine.song.length - 0.01) return;     // stopped partway

        const auto want = wantedNotes (run.from, 1e9);
        auto speedAt = [this] (double beat)
        {
            double s = run.speeds.front().second;
            for (auto& [from, now] : run.speeds) if (from <= beat) s = now;
            return s;
        };
        auto msPerBeat = [&] (double beat) { return 60000.0 / (engine.song.bpmAt (beat) * speedAt (beat)); };
        const double last = want.back().start;
        auto after = [&] (const TimedKey& k) { return k.beat > last + 400 / msPerBeat (last); };
        run.keys.erase (std::remove_if (run.keys.begin(), run.keys.end(), after), run.keys.end());
        if (run.keys.size() * 10 < want.size()) return;             // you were listening

        Performance p;
        p.kind = Performance::along;
        for (auto& s : run.speeds) p.speed = &s == &run.speeds.front() ? s.second : jmin (p.speed, s.second);
        p.take (gradeTimed (want, run.keys, msPerBeat, 1e9, engine.song.beatsPerBar));
        finishRun (std::move (p));
    }

    void finishRun (Performance p)
    {
        // Build the take for Hear it back (replaces lastTake only when a run finishes).
        {
            const auto want = wantedNotes (run.from, 1e9);
            auto speedAt = [this] (double beat)
            {
                double s = run.speeds.empty() ? engine.speed.load() : run.speeds.front().second;
                for (auto& [from, now] : run.speeds) if (from <= beat) s = now;
                return s;
            };
            auto msPerBeat = [&] (double beat) { return 60000.0 / (engine.song.bpmAt (beat) * speedAt (beat)); };
            auto built = Take::build (pendingTake, p.kind == Performance::wait, run.hands, run.from, engine.song.length, want, msPerBeat);
            if (built.valid) lastTake = std::make_shared<Take> (std::move (built));
        }
        p.hands = run.hands;
        p.whole = run.whole;
        p.seconds = clock() - run.began;
        p.level = level();
        const int hints = (int) hinted.size(), hiddenHere = (int) hidden.size(), allMoments = countMoments();
        const bool starred = p.whole && ! isExercise();             // songs have stars, exercises have levels
        const int starsBefore = progress.stars();
        auto headline = p.whole ? record (p) : "You started at bar " + String (barAt (run.from)) + ", so this is not saved in your progress.";
        keepRecording (p.kind, p.percent(), p.whole ? String (isExercise() ? "Whole exercise" : "Whole song") : "From bar " + String (barAt (run.from)));

        ResultCard::Content c;
        c.title = p.percent() == 100 ? "Perfect!" : p.whole ? (isChords() ? "Chords complete!" : isArpeggio() ? "Arpeggio complete!" : isExercise() ? "Scale complete!" : "Song complete!") : "You reached the end!";
        c.subtitle = engine.song.name + "  -  " + p.kindName() + ", " + p.handsName() + (p.hasTiming() ? ", " + p.speedText() + " speed" : String());
        c.big = String (p.percent()) + "% accuracy";
        const auto sectionNews = markSections (p.kind);
        if (isExercise() && p.whole)
        {
            auto news = followLevel (p.percent(), hints, hiddenHere);
            if (news.first) std::swap (news.second, headline);         // a new level is the main news
            if (news.second.isNotEmpty()) c.lines.add (news.second);
        }
        if (hiddenHere > 0) c.subtitle << (isExercise() ? ", level " + String (p.level) : hiddenHere == allMoments ? String (", from memory") : String (", some notes hidden"));
        if (sectionNews.isNotEmpty()) c.lines.add (sectionNews);
        if (starred)
        {
            c.stars = progress.stars();
            if (c.stars > starsBefore)
            {
                c.lines.add (headline);
                headline = c.stars == Stars::most ? String ("All 3 stars! You can really play this one.") : c.stars - starsBefore > 1 ? String ("You earned 2 stars!") : String ("You earned a star!");
            }
            if (c.stars < Stars::most) c.lines.add (Stars::next (c.stars));
        }
        c.headline = headline;
        if (p.hasHands())
            for (int h = 0; h < 2; ++h) c.hand[h] = (h == 0 ? "Right hand  " : "Left hand  ") + String (p.hand[h].percent()) + "%";
        c.lines.add ("Right notes: " + String (p.correct) + " of " + String (p.total) + "     Missed: " + String (p.missed()) + "     Wrong keys: " + String (p.wrong));
        if (p.hasTiming())
        {
            c.lines.add ("On time: " + String (p.timingPercent()) + "%     Early: " + String (p.early) + "     Late: " + String (p.late)
                         + (std::abs (p.typicalMs) < 15 ? String() : "     Usually " + String (std::abs (p.typicalMs)) + " ms " + (p.typicalMs < 0 ? "early" : "late")));
            c.lines.add ("Longest streak: " + String (p.streak) + (p.streak == 1 ? " note" : " notes"));
        }
        else c.lines.add ("Longest streak: " + String (p.streak) + (p.streak == 1 ? " note" : " notes") + "     Time: " + durationText (p.seconds));
        if (hiddenHere > 0) c.lines.add ("Hidden: " + String (hiddenHere) + (hiddenHere == 1 ? " moment" : " moments") + "     Hints: " + String (hints));
        std::vector<int> bars (p.bars.begin(), p.bars.end());
        const bool more = bars.size() > 12;
        if (more) bars.resize (12);
        c.lines.add (bars.empty() ? String ("No bars need extra practice.") : "Practice these bars: " + barList (bars) + (more ? " and more" : ""));
        c.buttons = { { "Play again", later ([this] { playAgain(); }) } };
        if (lastTake != nullptr && lastTake->valid) c.buttons.push_back ({ "Hear it back", later ([this] { startHearBack(); }) });
        if (! bars.empty()) c.buttons.push_back ({ "Trouble spots", later ([this] { closeCard(); startDrill(); }) });
        c.buttons.push_back ({ "My progress", later ([this] { closeCard(); showProgress(); }) });
        c.buttons.push_back ({ "Close", later ([this] { closeCard(); }) });
        showCard (std::move (c));
        celebrate (p.percent());
    }

    // adds a whole playthrough to your progress; returns how it compares with the ones before
    String record (Performance p)
    {
        p.when = Time::currentTimeMillis();
        const auto text = progress.compare (p);
        ++sessionRuns;
        sessionAccuracy += p.accuracy();
        progress.runs.push_back (std::move (p));
        progressChanged = true;
        saveProgress();
        return text;
    }

    // over all songs and exercises, since the start
    double totalPractice() const
    {
        double sum = progress.seconds;          // the newest, perhaps not saved yet
        for (auto& s : store.loadAll()) if (s.id != progress.id) sum += s.seconds;
        return sum;
    }

    String practiceText() const
    {
        return "All practice: " + durationText (totalPractice()) + "      Last 7 days: " + durationText (practiceLog.lastDays (7)) + "      Today: " + durationText (practiceLog.lastDays (1));
    }

    void saveProgress()
    {
        if (progressChanged) { store.save (progress); practiceLog.save(); }
        progressChanged = false;
        lastSave = clock();
    }

    //==============================================================================
    bool isChords() const { return progress.id.startsWith ("chord:"); }
    bool isArpeggio() const { return progress.id.startsWith ("arpeggio:"); }

    // Learning a scale or chords by heart. The notes to hide are picked anew for each playthrough, so that you learn
    // what is written and not the gaps. Only what is drawn changes: what you have to play stays the same.
    // Songs do the same once you turn it on, with a level for each section.
    bool isExercise() const { return progress.id.startsWith ("scale:") || isChords() || isArpeggio(); }
    bool fades() const      { return isExercise() || progress.byHeart; }

    // of a whole run: in a song, that of the section with the least hidden
    int level() const
    {
        if (! fades()) return 1;
        if (isExercise()) return progress.fading[hands].level;
        int least = Fading::levels;
        for (int i = 0; i < (int) engine.song.sections.size(); ++i) least = jmin (least, sectionLevel (i));
        return least;
    }

    int sectionHere() const { return jmax (0, engine.song.sectionAt (engine.position)); }
    int sectionLevel (int i) const
    {
        const auto* s = progress.byHeart ? progress.findSection (engine.song.sections[(size_t) i].start, hands) : nullptr;
        return s != nullptr ? s->fading.level : 1;
    }
    bool knowsSection (int i) const
    {
        const auto* s = progress.findSection (engine.song.sections[(size_t) i].start, hands);
        return s != nullptr && s->fading.known();
    }
    int levelHere() const { return isExercise() || engine.song.sections.empty() ? level() : sectionLevel (sectionHere()); }
    std::vector<Note> sectionNotes (int i) const
    {
        const int last = (int) engine.song.sections.size() - 1;
        return wantedNotes (i == 0 ? 0 : engine.song.sections[(size_t) i].start, i == last ? 1e9 : engine.song.sectionEnd (i));
    }

    bool isHidden (const Note& n) const
    {
        if (hidden.empty() || replayMode || editing) return false;        // Hear it back shows what was written
        const auto m = moments.find (n.start);
        return m != moments.end() && hidden.count (m->second) > 0 && hinted.count (m->second) == 0;
    }

    int countMoments() const
    {
        std::set<double> all;
        for (auto& [start, moment] : moments) all.insert (moment);
        return (int) all.size();
    }

    void pickGaps()
    {
        hidden.clear();
        hinted.clear();
        moments.clear();
        if (fades())
        {
            // A moment is what you play together. What the other hand plays until your next one appears and disappears
            // with it, so that it does not give anything away.
            std::vector<double> starts;
            const bool exact = isExercise();
            for (auto& n : engine.song.notes)
                if ((exact || mine (n)) && (starts.empty() || n.start > starts.back() + (exact ? 0 : 0.05))) starts.push_back (n.start);
            if (! starts.empty())
                for (auto& n : engine.song.notes)
                {
                    const auto after = std::upper_bound (starts.begin(), starts.end(), n.start + 1e-9);
                    moments[n.start] = after == starts.begin() ? starts.front() : *(after - 1);
                }
            if (exact) hidden = Fading::pick (level(), starts, random);
            else
            {
                std::map<int, std::vector<double>> bySection;
                for (double s : starts) bySection[jmax (0, engine.song.sectionAt (s))].push_back (s);
                for (auto& [i, list] : bySection) hidden.merge (Fading::pickSong (sectionLevel (i), list, engine.song.beatsPerBar, random));
            }
        }
        gapsChanged();
    }

    void gapsChanged()
    {
        for (int h = 0; h < 2; ++h)
        {
            visibleChords[h].clear();
            for (auto& c : engine.song.chords[h])
                if (std::none_of (c.notes.begin(), c.notes.end(), [this] (auto i) { return isHidden (engine.song.notes[(size_t) i]); })) visibleChords[h].push_back (c);
        }
        showLevel();
        hintButton.setEnabled (hinted.size() < hidden.size());
        repaint();
    }

    // on its button: in a song, that of the section you are in
    void showLevel()
    {
        const String text = ! fades() ? String ("Off") : "Level " + String (levelHere()) + " of " + String (Fading::levels);
        if (levelButton.getButtonText() != text) levelButton.setButtonText (text);
    }

    // With notes hidden, a hand is only drawn while a note it can show is on the screen or being played.
    bool showsHand (int h, double now) const
    {
        if (hidden.empty()) return true;
        const double until = jmin (now + 6, engine.isLooping() ? engine.getLoopEnd() - 0.02 : 1e9);       // the screen shows 6 beats
        for (auto& c : visibleChords[h])
        {
            if (c.start > until) break;
            if (c.end > now + 0.001) return true;
        }
        return false;
    }

    // Shows the next hidden notes until the next playthrough.
    void giveHint()
    {
        if (test != nullptr || hasPanel() || card != nullptr) return;
        for (double start : hidden)
        {
            if (start < engine.position - 0.1 || hinted.count (start) > 0) continue;
            hinted.insert (start);
            return gapsChanged();
        }
    }

    // While looping, each time around has new gaps, and those of a section of a song you learn by heart are marked.
    void followGaps()
    {
        const double now = engine.position, start = engine.getLoopStart(), length = engine.getLoopEnd() - start;
        if (pass.active && engine.playing && test == nullptr && ! replayMode)
        {
            if (now < lastPosition - length / 2)
            {
                pass.toMark = pass.whole;
                pass.whole = true;
                pass.base += length;
                pass.hints = hinted;
                pass.hiddenThen = hidden;
                pickGaps();
                if (pass.toMark && atPlanPart() && planLeft() <= 0) markPass();
            }
            if (pass.toMark && now > start + 400 / msPerBeatAt (start)) markPass();      // once late keys are in
        }
        else if (! hidden.empty() && engine.isLooping() && now < lastPosition - 1.5) pickGaps();      // more than an arrow key step
        lastPosition = now;
    }

    //==============================================================================
    // One time around a loop of one or more sections of a song you are learning by heart. Each section is marked.
    struct Pass
    {
        bool active = false, whole = false, toMark = false;     // toMark: it has just ended
        double base = 0;                                        // added to beats, so that they go on from one time around to the next
        std::vector<TimedKey> keys;                             // playing along
        std::set<std::pair<float, int>> done;                   // Wait for me
        std::vector<double> wrongAt;
        std::set<double> hints, hiddenThen;                     // of the time around that ended
    };

    struct SectionMark { int section, percent, hints, hiddenHere; };

    // the section of a beat on the loop
    int sectionOnLoop (double beat) const
    {
        const auto [first, last] = loopedSections();
        return jlimit (jmax (0, first), jmax (0, last), engine.song.sectionAt (beat));
    }

    std::map<int, std::vector<Note>> bySection (const std::vector<Note>& notes) const
    {
        std::map<int, std::vector<Note>> out;
        for (auto& n : notes) out[sectionOnLoop (n.start + 0.01)].push_back (n);
        return out;
    }

    SectionMark markFor (int i, const Performance& p, const std::set<double>& hints, const std::set<double>& hiddenThen) const
    {
        const double from = engine.song.sections[(size_t) i].start, to = engine.song.sectionEnd (i);
        return { i, p.percent(), hiddenBetween (from, to, hints), hiddenBetween (from, to, hiddenThen) };
    }

    void beginPass()
    {
        pass = {};
        pass.active = ! listening && ! isExercise() && progress.byHeart && loopMode == LoopMode::section && engine.isLooping() && ! drill.active;
        lastPosition = engine.position;
        if (! pass.active) return;
        const auto want = wantedNotes (engine.getLoopStart(), engine.getLoopEnd());
        pass.active = ! want.empty();
        pass.whole = pass.active && engine.position <= want.front().start + 0.02;
    }

    double msPerBeatAt (double beat) const { return 60000.0 / (engine.song.bpmAt (beat) * engine.speed); }
    static int hiddenBetween (double from, double to, const std::set<double>& list)
    {
        return (int) std::distance (list.lower_bound (from - 0.02), list.lower_bound (to - 0.02));
    }

    // playing along: the time around that ended last
    void markPass()
    {
        pass.toMark = false;
        const double start = engine.getLoopStart(), end = engine.getLoopEnd(), length = end - start;
        const auto want = wantedNotes (start, end);
        auto both = want;                                       // and the time around that follows
        for (auto n : want) { n.start += length; both.push_back (n); }
        std::vector<TimedKey> here, later;
        std::map<int, std::vector<TimedKey>> keys;              // by section
        for (auto k : pass.keys)
        {
            const TimedKey local { k.pitch, k.beat - (pass.base - length) };
            const int note = nearestWritten (both, local, 400 / msPerBeatAt (end - 0.01));
            const bool next = note >= 0 ? note >= (int) want.size() : local.beat >= end;
            if (next) later.push_back (k);
            else
            {
                here.push_back (local);
                keys[sectionOnLoop (note >= 0 ? want[(size_t) note].start + 0.01 : local.beat)].push_back (local);
            }
        }
        pass.keys = later;
        if (here.size() * 10 < want.size()) return;             // you were listening
        const auto grade = [this] (const std::vector<Note>& notes, const std::vector<TimedKey>& played)
        {
            Performance p;
            p.take (gradeTimed (notes, played, [this] (double b) { return msPerBeatAt (b); }, 1e9, engine.song.beatsPerBar));
            return p;
        };
        std::vector<SectionMark> marks;
        for (auto& [i, notes] : bySection (want))
            if (keys[i].size() * 10 >= notes.size()) marks.push_back (markFor (i, grade (notes, keys[i]), pass.hints, pass.hiddenThen));
        passMarked (grade (want, here).percent(), marks);
    }

    void markWaitPass()
    {
        const auto want = wantedNotes (engine.getLoopStart(), engine.getLoopEnd());
        std::set<std::pair<float, int>> all;
        for (auto& n : engine.song.notes)
            if (mine (n) && n.start >= engine.getLoopStart() - 0.02 && n.start < engine.getLoopEnd() - 0.02) all.insert ({ (float) n.start, n.pitch });
        int missing = 0;                                        // passed by with the arrow keys
        for (auto& [start, pitch] : all)
        {
            bool got = false;
            for (auto d = pass.done.lower_bound ({ start - 0.05f, 0 }); d != pass.done.end() && d->first < start + 0.05f; ++d) got = got || d->second == pitch;
            missing += ! got;
        }
        Performance p;
        p.total = p.correct = (int) want.size();
        p.wrong = (int) pass.wrongAt.size();
        std::vector<SectionMark> marks;
        for (auto& [i, notes] : bySection (want))
        {
            Performance one;
            one.total = one.correct = (int) notes.size();
            for (double w : pass.wrongAt) one.wrong += sectionOnLoop (w + 0.01) == i;
            marks.push_back (markFor (i, one, hinted, hidden));
        }
        pass.done.clear();
        pass.wrongAt.clear();
        if (missing == 0) passMarked (p.percent(), marks);
        if (card == nullptr) pickGaps();
        lastPosition = engine.position;
    }

    void passMarked (int percent, const std::vector<SectionMark>& marks)
    {
        const int i = jmax (0, loopedSections().first);
        int hints = 0;
        auto change = Fading::same;
        String news;
        StringArray changes;
        for (auto& m : marks)
        {
            hints += m.hints;
            const auto [one, says] = markSection (m.section, m.percent, m.hints, m.hiddenHere);
            if (marks.size() == 1) news = says;
            if (one == Fading::same) continue;
            change = one;
            changes.add (engine.song.sections[(size_t) m.section].name + (one == Fading::up ? " up to level " : " back to level ") + String (sectionLevel (m.section)));
        }
        if (marks.size() > 1 && ! changes.isEmpty())
        {
            const int more = changes.size() - 2;
            if (more > 0) changes.removeRange (2, more);
            news = changes.joinIntoString (", ") + (more > 0 ? " and " + String (more) + " more" : String()) + ".";
        }
        const auto text = String (percent) + "%" + (hints > 0 ? " with " + String (hints) + (hints == 1 ? " hint" : " hints") : String()) + ". "
                              + (news.isNotEmpty() ? news : percent >= 95 && hints == 0 ? String ("Clean!") : String ("Keep going."));
        if (change != Fading::same) pickGaps();
        if (atPlanPart() && planLeft() <= 0)                    // between two times around is a good moment to go on
        {
            if (engine.playing) { engine.playing = false; engine.silence(); }
            ResultCard::Content c;
            c.title = "Time for the next part";
            c.subtitle = engine.song.name + "  -  " + engine.song.sections[(size_t) i].name;
            c.big = "Level " + String (sectionLevel (i)) + " of " + String (Fading::levels);
            c.headline = text;
            c.buttons = { { "Keep practicing", later ([this] { closeCard(); if (! waiting) startPlaying(); }) }, { "Close", later ([this] { closeCard(); }) } };
            return showCard (std::move (c));
        }
        notice = text;
        noticeUntil = clock() + 5;
    }

    // Marks one section of a song. Returns whether its level changed, and what to say about it; nothing if there is no news.
    std::pair<Fading::Change, String> markSection (int i, int percent, int hints, int hiddenHere)
    {
        const auto& s = engine.song.sections[(size_t) i];
        auto& x = progress.section (s.start, hands);
        x.name = s.name;
        x.when = Time::currentTimeMillis();
        progressChanged = true;
        std::pair<Fading::Change, String> out { Fading::same, {} };
        if (settingsFile.getBoolValue ("autoLevel", true))
        {
            const bool knew = x.fading.known();
            out.first = x.fading.finished (percent, hints, hiddenHere);
            const auto& f = x.fading;
            if (out.first == Fading::up)        out.second = s.name + " goes up to level " + String (f.level) + ": " + Fading::describeSong (f.level) + ".";
            else if (out.first == Fading::down) out.second = s.name + " goes back to level " + String (f.level) + ".";
            else if (f.known() && ! knew)       out.second = "You know " + s.name + " by heart! " + nextToLearn();
            else if (f.known())                 out.second = "You know it by heart.";
            else if (f.clean > 0)               out.second = f.level == Fading::levels ? String ("All from memory! Do it once more to be sure.")
                                                                                       : "Clean! One more like this goes to level " + String (f.level + 1) + ".";
        }
        saveProgress();
        return out;
    }

    String nextToLearn() const
    {
        for (int i = 0; i < (int) engine.song.sections.size(); ++i)
            if (! sectionNotes (i).empty() && ! knowsSection (i)) return "Next: " + engine.song.sections[(size_t) i].name + ".";
        return "That is the whole song!";
    }

    // After playing a song to its end: marks each section you played all of. Returns what changed.
    String markSections (Performance::Kind kind)
    {
        if (isExercise() || ! progress.byHeart) return {};
        const auto all = wantedNotes (0, 1e9);
        std::vector<int> sectionOf;                             // for each note
        for (auto& n : all) sectionOf.push_back (jmax (0, engine.song.sectionAt (n.start + 0.01)));
        std::map<int, std::vector<TimedKey>> keys;
        for (auto& k : run.keys)
        {
            const int note = nearestWritten (all, k, 400 / msPerBeatAt (k.beat));
            keys[note >= 0 ? sectionOf[(size_t) note] : jmax (0, engine.song.sectionAt (k.beat))].push_back (k);
        }
        StringArray news;
        const auto hiddenNow = hidden, hintedNow = hinted;
        bool changed = false;
        for (int i = 0; i < (int) engine.song.sections.size(); ++i)
        {
            const auto want = sectionNotes (i);
            if (want.empty() || want.front().start < run.from - 0.02) continue;
            const double from = want.front().start, to = want.back().start + 0.05;
            Performance p;
            if (kind == Performance::wait)
            {
                p.total = (int) want.size();
                for (auto& n : want)
                    for (auto d = run.done.lower_bound ({ n.start - 0.05, 0 }); d != run.done.end() && d->first < n.start + 0.05; ++d)
                        if (d->second == n.pitch) { ++p.correct; break; }
                for (double w : run.wrongAt) p.wrong += jmax (0, engine.song.sectionAt (w)) == i;
            }
            else
            {
                if (keys[i].size() * 10 < want.size()) continue;            // you were listening
                p.take (gradeTimed (want, keys[i], [this] (double b) { return msPerBeatAt (b); }, 1e9, engine.song.beatsPerBar));
            }
            const auto [change, text] = markSection (i, p.percent(), hiddenBetween (from, to, hintedNow), hiddenBetween (from, to, hiddenNow));
            changed = changed || change != Fading::same;
            const auto& name = engine.song.sections[(size_t) i].name;
            if (change != Fading::same) news.add (name + (change == Fading::up ? " up to level " : " back to level ") + String (sectionLevel (i)));
        }
        if (changed) pickGaps();
        bool known = true;
        for (int i = 0; i < (int) engine.song.sections.size(); ++i) known = known && (sectionNotes (i).empty() || knowsSection (i));
        if (known) return "You know the whole song by heart!";
        if (news.isEmpty()) return {};
        const int more = news.size() - 3;
        if (more > 0) news.removeRange (3, more);
        return "From memory: " + news.joinIntoString (", ") + (more > 0 ? " and " + String (more) + " more" : String());
    }

    // i: which section, or -1 for all of them. Turns hiding on.
    void setSectionLevel (int i, int wanted)
    {
        progress.byHeart = true;
        for (int s = 0; s < (int) engine.song.sections.size(); ++s)
        {
            if (i >= 0 && s != i) continue;
            auto& x = progress.section (engine.song.sections[(size_t) s].start, hands);
            x.name = engine.song.sections[(size_t) s].name;
            x.fading = {};
            x.fading.level = wanted;
        }
        byHeartChanged();
    }

    void setByHeart (bool on)
    {
        progress.byHeart = on;
        byHeartChanged();
    }

    void byHeartChanged()
    {
        progressChanged = true;
        saveProgress();
        pickGaps();
        beginPass();
    }

    void showSongLevelMenu()
    {
        PopupMenu menu;
        const auto& sections = engine.song.sections;
        if (sections.empty()) return;
        const int here = sectionHere(), n = (int) sections.size();
        const bool on = progress.byHeart;
        menu.addSectionHeader ("Learn this song by heart");
        menu.addItem ("Off: show all notes", true, ! on, [this] { setByHeart (false); });
        if (! on && std::any_of (progress.sections.begin(), progress.sections.end(), [] (auto& s) { return s.fading.level > 1; }))
            menu.addItem ("On again, with the levels you had", [this] { setByHeart (true); });
        menu.addSectionHeader (sections[(size_t) here].name + " (where you are)");
        for (int l = 1; l <= Fading::levels; ++l)
            menu.addItem ("Level " + String (l) + ": " + Fading::describeSong (l), true, on && sectionLevel (here) == l, [this, here, l] { setSectionLevel (here, l); });
        const bool looping = loopMode == LoopMode::section;
        menu.addItem ("Practice it on a loop", true, looping, [this, looping] { setLoop (looping ? LoopMode::off : LoopMode::section); });
        int known = 0;
        for (int i = 0; i < n; ++i) known += knowsSection (i);
        menu.addSectionHeader ("Whole song (" + String (known) + " of " + String (n) + (n == 1 ? " section" : " sections") + " known by heart)");
        PopupMenu every;
        for (int l = 1; l <= Fading::levels; ++l) every.addItem ("Level " + String (l) + ": " + Fading::describeSong (l), [this, l] { setSectionLevel (-1, l); });
        menu.addSubMenu ("Set every section to", every);
        menu.addSeparator();
        menu.addItem (usesComputerKeys() ? "Show a hint (N)" : "Show a hint (H)", hinted.size() < hidden.size(), false, [this] { giveHint(); });
        const bool automatic = settingsFile.getBoolValue ("autoLevel", true);
        menu.addItem ("Change level as I improve", true, automatic, [this, automatic] { settingsFile.setValue ("autoLevel", ! automatic); });
        menu.showMenuAsync (PopupMenu::Options().withTargetComponent (levelButton));
    }

    // how the last time around went, for a few seconds
    void drawNotice (Graphics& g)
    {
        if (notice.isEmpty() || clock() > noticeUntil || ! pass.active || replayMode || card != nullptr || test != nullptr || hasPanel()) return;
        g.setFont (FontOptions (15.0f));
        const float w = jmin ((float) getWidth() - 20, GlyphArrangement::getStringWidth (g.getCurrentFont(), notice) + 32);
        const auto box = Rectangle<float> (((float) getWidth() - w) / 2, (float) (readyToPlay ? startBannerBounds().getBottom() : bannerTop()) + 8, w, 32);
        g.setColour (theme->back.interpolatedWith (theme->button, 0.7f).withAlpha (0.93f));
        g.fillRoundedRectangle (box, 9);
        g.setColour (theme->accent);
        g.drawRoundedRectangle (box.reduced (0.5f), 9, 1.5f);
        g.setColour (theme->text);
        g.drawFittedText (notice, box.toNearestInt().reduced (12, 4), Justification::centred, 1);
    }

    // After a whole playthrough. Returns whether the level changed, and what to say.
    std::pair<bool, String> followLevel (int percent, int hints, int hiddenHere)
    {
        auto& f = progress.fading[hands];
        if (! settingsFile.getBoolValue ("autoLevel", true)) return { false, {} };
        const auto change = f.finished (percent, hints, hiddenHere);
        progressChanged = true;
        saveProgress();
        if (change != Fading::same)
        {
            pickGaps();
            return { true, (change == Fading::up ? "Level up! Level " : "Back to level ") + String (f.level) + ": " + Fading::describe (f.level) + "." };
        }
        if (f.clean == 0) return { false, {} };
        if (f.level == Fading::levels) return { false, f.clean > 1 ? String ("You know ") + (isChords() ? "these chords" : isArpeggio() ? "this arpeggio" : "this scale") + " by heart!" : String ("All from memory! Do it once more to be sure.") };
        return { false, "Clean! One more like this takes you to level " + String (f.level + 1) + "." };
    }

    void setLevel (int wanted)
    {
        progress.fading[hands].level = wanted;
        progress.fading[hands].clean = 0;
        progressChanged = true;
        saveProgress();
        if (waiting) goTo (engine.isLooping() ? engine.getLoopStart() : 0);
        else
        {
            pickGaps();
            if (engine.playing) beginRun();
        }
    }

    void showLevelMenu()
    {
        if (! isExercise()) return showSongLevelMenu();
        PopupMenu menu;
        menu.addSectionHeader ("How much to hide");
        for (int i = 1; i <= Fading::levels; ++i)
        {
            const auto text = Fading::describe (i);
            menu.addItem ("Level " + String (i) + ": " + text, true, i == level(), [this, i] { setLevel (i); });
        }
        menu.addSeparator();
        const bool automatic = settingsFile.getBoolValue ("autoLevel", true);
        menu.addItem ("Change level as I improve", true, automatic, [this, automatic] { settingsFile.setValue ("autoLevel", ! automatic); });
        menu.showMenuAsync (PopupMenu::Options().withTargetComponent (levelButton));
    }

    String levelText() const
    {
        const int here = levelHere();
        return here == 1 || replayMode ? String() : "   " + (isExercise() ? Fading::describe (here) : Fading::describeSong (here)) + ", press " + (usesComputerKeys() ? "N" : "H") + " for a hint";
    }

    void playAgain()
    {
        goTo (0);
        if (! waiting) startPlaying();
    }

    // for buttons that remove what they are on: does it once the click is over
    std::function<void()> later (std::function<void()> action)
    {
        return [safe = SafePointer<MainComponent> (this), action]
        {
            MessageManager::callAsync ([safe, action] { if (safe != nullptr) { action(); safe->grabKeyboardFocus(); } });
        };
    }

    void showCard (ResultCard::Content c)
    {
        addPlanTo (c);
        card = std::make_unique<ResultCard> (std::move (c), theme);
        addAndMakeVisible (*card);
        placeCard();
    }

    void placeCard()
    {
        if (card != nullptr) card->setCentrePosition (getWidth() / 2, jmax (stripBottom + card->getHeight() / 2 + 8, (stripBottom + getHeight()) / 2 - 40));
    }

    void closeCard() { card.reset(); }

    void showProgress (ProgressPanel::View view = ProgressPanel::automatic)
    {
        if (isGoing()) togglePlay();
        closeCard();
        auto saved = store.loadAll();
        saved.erase (std::remove_if (saved.begin(), saved.end(), [] (auto& s) { return EarTraining::isId (s.id) || Reading::isId (s.id); }), saved.end());       // they have a screen of their own
        auto mine = progress;
        const auto& song = engine.song;             // scores of sections that are still there, under the names they have now
        mine.sectionScores.erase (std::remove_if (mine.sectionScores.begin(), mine.sectionScores.end(), [&song] (SectionScore& s)
        {
            for (int i = 0; i < (int) song.sections.size(); ++i)
                if (s.sameBars (song.sections[(size_t) i].start, song.sectionEnd (i))) { s.name = song.sections[(size_t) i].name; return false; }
            return true;
        }), mine.sectionScores.end());
        panel = std::make_unique<ProgressPanel> (engine.song.name, std::move (mine), theme, std::move (saved), practiceText(), view);
        panel->onRecording = [safe = SafePointer<MainComponent> (this)] (const String& id, int64 when)
        {
            MessageManager::callAsync ([safe, id, when]
            {
                if (safe == nullptr) return;
                safe->openRecording (id, when);
                safe->grabKeyboardFocus();
            });
        };
        panel->onSave = [this] (const String& id, int64 when, bool saved) { saveRecording (id, when, saved); };
        panel->onClose = later ([this] { closeProgress(); });
        panel->onPlan = later ([this] { showPlan(); });
        panel->onDrill = [safe = SafePointer<MainComponent> (this)] (int h)
        {
            MessageManager::callAsync ([safe, h]
            {
                if (safe == nullptr) return;
                safe->closeProgress();
                safe->startDrill (h);
                safe->grabKeyboardFocus();
            });
        };
        addAndMakeVisible (*panel);
        panel->setBounds (getLocalBounds());
        grabKeyboardFocus();
    }

    void closeProgress()
    {
        panel.reset();
        planPanel.reset();
        welcome.reset();
        if (! isTraining()) return;
        earPanel.reset();
        readPanel.reset();
        engine.stopReplay();
        saveEar();
    }
    bool hasPanel() const { return panel != nullptr || planPanel != nullptr || isTraining() || welcome != nullptr; }
    bool isTraining() const { return earPanel != nullptr || readPanel != nullptr; }      // these keep their progress in earProgress

    //==============================================================================
    // Ear training. Its progress is kept like that of a song, under "ear:" names.
    void saveEar()
    {
        if (earProgress.seconds > 0 || ! earProgress.runs.empty() || earProgress.fading[3].level > 1) store.save (earProgress);
        practiceLog.save();
    }

    void openEar (int kind)
    {
        if (isGoing()) togglePlay();
        if (drill.active) stopDrill (false, true);
        endTest();
        stopHearBack();
        closeCard();
        closeProgress();
        saveProgress();
        held.clear();
        std::vector<EarTraining::Tune> tunes;
        if (kind == EarTraining::melodies)
            for (auto& s : builtInSongs())
            {
                Song song;
                MemoryInputStream in (s.data, (size_t) s.size, false);
                if (String (s.level) != "Beginner" || ! song.load (in, s.name)) continue;
                for (auto& t : EarTraining::tunesFrom (song)) tunes.push_back (std::move (t));
            }
        earProgress = store.load (EarTraining::id (kind));
        if (const auto* s = skill(); s != nullptr && earProgress.runs.empty()) earProgress.fading[3].level = jmax (earProgress.fading[3].level, s->earLevel);
        earPanel = std::make_unique<EarPanel> (kind, earProgress, std::move (tunes), theme);
        earPanel->onPlay = [this] (const std::vector<EarNote>& notes) { playForEar (notes); };
        earPanel->onStop = [this] { engine.stopReplay(); };
        earPanel->onSave = [this] { saveEar(); };
        earPanel->onClose = later ([this] { closeProgress(); });
        addAndMakeVisible (*earPanel);
        earPanel->setBounds (getLocalBounds());
        if (atPlanPart()) earPanel->setPlan ({ isLastPart() ? "Finish plan" : "Next part", [this] { return planLeft(); }, later ([this] { nextPlanPart(); }) });
        closeExercises();
        grabKeyboardFocus();
    }

    // Reading sheet music, in the same way, under "read:" names.
    void openReading (int kind)
    {
        if (isGoing()) togglePlay();
        if (drill.active) stopDrill (false, true);
        endTest();
        stopHearBack();
        closeCard();
        closeProgress();
        saveProgress();
        held.clear();
        earProgress = store.load (Reading::id (kind));
        readPanel = std::make_unique<ReadPanel> (kind, earProgress, theme);
        readPanel->onSave = [this] { saveEar(); };
        readPanel->onClose = later ([this] { closeProgress(); });
        addAndMakeVisible (*readPanel);
        readPanel->setBounds (getLocalBounds());
        closeExercises();
        grabKeyboardFocus();
    }

    // Through the piano that is loaded, the way Hear it back does it. The song stays where it is.
    void playForEar (const std::vector<EarNote>& notes)
    {
        auto take = std::make_shared<Take>();
        take->valid = true;
        take->fromBeat = engine.position;
        for (auto& n : notes)
        {
            take->events.push_back ({ TakeEvent::noteOn, n.pitch, 0.65f, 0, n.at });
            take->events.push_back ({ TakeEvent::noteOff, n.pitch, 0, 0, n.at + jmax (0.1, n.length - 0.03) });
            take->durationSeconds = jmax (take->durationSeconds, n.at + n.length);
        }
        std::stable_sort (take->events.begin(), take->events.end(), [] (auto& a, auto& b) { return a.seconds < b.seconds; });
        engine.startReplay (take, false);
    }

    //==============================================================================
    // The daily practice plan: Plan chooses, and this goes through its parts. It moves on only when you say so,
    // from the card after a playthrough or from the Timer button.
    struct PlanRun
    {
        bool on = false, wait = true;       // wait: practice with Wait for me, as you had it before
        Plan plan;
        size_t at = 0;
        double played = 0, total = 0;       // seconds of playing: in this part, and in all
    };

    // What the app comes with, in the order to learn it: each key's scale with its chords, then arpeggios and the rest.
    // first: how many octaves of the scales and arpeggios are suggested. The other ones come last, and only if you have played them.
    static Plan::Catalogue catalogue (int first = 1)
    {
        Plan::Catalogue c;
        const auto& scaleList = Scale::all();
        const auto& chordList = ChordExercise::all();
        const auto addScale = [&] (const Scale& s, int octaves, bool offer)
        {
            const String title = s.name() + " scale, " + (octaves == 1 ? "1 octave" : "2 octaves");
            c.exercises.push_back ({ "scale:" + title, title, {}, offer, s.kind == Scale::major ? "Major scales" : s.kind == Scale::melodicMinor ? "Melodic minor scales" : "Minor scales" });
        };
        const auto addArpeggio = [&] (const Arpeggio& a, int octaves, bool offer)
        {
            const String title = a.name() + (octaves == 1 ? ", 1 octave" : ", 2 octaves");
            c.exercises.push_back ({ "arpeggio:" + title, title, {}, offer, a.seventh != 0 ? "7th chords" : "Arpeggios" });
        };
        const auto addChords = [&] (const ChordExercise& e) 
        {
            c.exercises.push_back ({ "chord:" + e.name(), e.name(), {}, true, e.ninth ? "9th chords" : e.hasSevenths() ? "7th chords" : e.kind == ChordExercise::inversions ? "Chord inversions" : "Chord progressions" });
        };
        for (size_t i = 0; i < 24; ++i)
        {
            addScale (scaleList[i], first, true);
            addChords (chordList[i]);
            addChords (chordList[24 + i]);
        }
        for (auto& a : Arpeggio::all()) if (a.seventh == 0) addArpeggio (a, first, true);
        for (size_t i = 24; i < scaleList.size(); ++i) addScale (scaleList[i], first, true);
        for (size_t i = 48; i < chordList.size(); ++i) if (! chordList[i].ninth) addChords (chordList[i]);        // then the ones with a 7th, and with a 9th
        for (auto& a : Arpeggio::all()) if (a.seventh != 0) addArpeggio (a, first, true);
        for (auto& e : chordList) if (e.ninth) addChords (e);
        for (auto& s : scaleList) addScale (s, 3 - first, false);
        for (auto& a : Arpeggio::all()) addArpeggio (a, 3 - first, false);
        for (auto& s : builtInSongs()) c.songs.push_back ({ String (SongLibrary::builtIn) + s.name, s.name, s.level });
        return c;
    }

    // Where one of your own songs is now: where it was opened from, or else in the library. Empty if it is gone.
    static StringArray filesOf (const String& id, const String& path)
    {
        auto files = StringArray::fromLines (path);
        files.removeEmptyStrings();
        bool there = ! files.isEmpty();
        for (auto& f : files) there = there && File::isAbsolutePath (f) && File (f).existsAsFile();
        if (there) return files;
        for (auto& f : SongLibrary::folder().findChildFiles (File::findFiles, true, "*.mid;*.midi"))
            if (f.getFileNameWithoutExtension() == id) return { f.getFullPathName() };
        return {};
    }

    // Opens anything that progress is kept for.
    bool openPiece (const String& id)
    {
        if (id.startsWith (SongLibrary::builtIn)) return openBuiltIn (id);
        for (int octaves : { 1, 2 })
        {
            if (id.startsWith ("scale:"))
                for (auto& s : Scale::all()) if (id.startsWith ("scale:" + s.name() + " scale")) if (auto next = s.song (octaves); id == "scale:" + next.name) { useSong (std::move (next), id); return true; }
            if (id.startsWith ("arpeggio:"))
                for (auto& a : Arpeggio::all()) if (id.startsWith ("arpeggio:" + a.name())) if (auto next = a.song (octaves); id == "arpeggio:" + next.name) { useSong (std::move (next), id); return true; }
        }
        for (auto& c : ChordExercise::all()) if (id == "chord:" + c.name()) { useSong (c.song(), id); return true; }
        const auto files = filesOf (id, store.load (id).path);
        if (files.size() == 1) return loadSong (File (files[0]));
        if (files.size() == 2) return loadHands (HandFiles (File (files[0]), File (files[1])));
        fail (id + " could not be found. It may have been moved or renamed.");
        return false;
    }

    std::set<String> planOff() const
    {
        std::set<String> off;
        for (auto& t : StringArray::fromTokens (settingsFile.getValue ("planOff"), "|", "")) if (t.isNotEmpty()) off.insert (t);
        return off;
    }

    void savePlanOff (const std::set<String>& off)
    {
        StringArray list;
        for (auto& t : off) list.add (t);
        settingsFile.setValue ("planOff", list.joinIntoString ("|"));
    }

    // what you said when the app asked, or none
    const Skill* skill() const { return Skill::find (settingsFile.getValue ("skill")); }

    Plan makePlan()
    {
        const auto* s = skill();
        auto all = catalogue (s != nullptr ? s->octaves : 1);
        if (s != nullptr) s->fit (all);
        all.canOpen = [] (const SongProgress& s) { return ! filesOf (s.id, s.path).isEmpty(); };
        all.off = planOff();
        return Plan::make (store.loadAll(), all, jlimit (10, 30, settingsFile.getIntValue ("planMinutes", 15)), Time::getCurrentTime(), random);
    }

    void showPlan()
    {
        if (isGoing()) togglePlay();
        if (drill.active) stopDrill (false, true);
        stopHearBack();
        closeCard();
        closeProgress();
        saveProgress();
        planPanel = std::make_unique<PlanPanel> (makePlan(), planOff(), theme);
        planPanel->onTopics = [this] (const std::set<String>& off) { savePlanOff (off); };
        planPanel->newPlan = [this] { return makePlan(); };
        planPanel->onClose = later ([this] { closeProgress(); });
        planPanel->onStart = later ([this] { if (planPanel != nullptr) startPlan (planPanel->getPlan()); });
        planPanel->onMinutes = [this] (int m) { settingsFile.setValue ("planMinutes", m); };
        addAndMakeVisible (*planPanel);
        planPanel->setBounds (getLocalBounds());
        grabKeyboardFocus();
    }

    void startPlan (Plan plan)      // a copy, as the panel closes
    {
        planRun = {};
        planRun.plan = std::move (plan);
        planRun.on = ! planRun.plan.items.empty();
        planRun.wait = waiting;
        sessionEnd = sessionPaused = 0;         // the plan has a clock of its own
        closeProgress();
        if (planRun.on) startPlanPart (0);
    }

    void startPlanPart (size_t index)
    {
        if (! planRun.on || index >= planRun.plan.items.size()) return;
        planRun.at = index;
        planRun.played = 0;
        const auto item = planRun.plan.items[index];
        const auto& c = item.now();
        closeProgress();                                // ear training covers the window
        if (item.kind == Plan::ear)
        {
            for (int k = 0; k < EarTraining::kinds; ++k) if (EarTraining::id (k) == c.id) openEar (k);
            return;
        }
        if (! openPiece (c.id)) return;                 // it has said why; the Timer button goes on to the next part
        choose (c.hands);
        if (c.level > 0 && isExercise() && level() < c.level) setLevel (c.level);
        if (c.section >= 0)                             // one section of a song, on a loop
        {
            goTo (c.section);
            setLoop (LoopMode::section);
        }
        if (item.kind == Plan::trouble) return startDrill (c.hands);
        setWaiting (planRun.wait);
        if (! waiting && startMode() == "keys") startPlaying();
    }

    bool isLastPart() const { return planRun.at + 1 >= planRun.plan.items.size(); }
    double planLeft() const { return planRun.plan.items[planRun.at].minutes * 60 - planRun.played; }        // seconds
    bool atPlanPart() const { return planRun.on && (isTraining() ? earProgress : progress).id == planRun.plan.items[planRun.at].now().id; }

    void nextPlanPart()
    {
        closeCard();
        if (! planRun.on) return;
        if (isLastPart()) finishPlan();
        else startPlanPart (planRun.at + 1);
    }

    void finishPlan()
    {
        if (isGoing()) togglePlay();
        if (drill.active) stopDrill (false, true);
        closeProgress();
        planRun.on = false;
        ResultCard::Content c;
        c.title = "Practice plan done!";
        c.subtitle = "Planned: " + String (planRun.plan.minutes) + " min";
        c.big = durationText (planRun.total) + " of playing";
        c.headline = "That was today's plan. See you tomorrow!";
        for (auto& i : planRun.plan.items) c.lines.add (Plan::kindName (i.kind) + ": " + i.now().title);
        c.lines.add (practiceText());
        c.buttons = { { "Close", later ([this] { closeCard(); }) }, { "My progress", later ([this] { closeCard(); showProgress(); }) } };
        showCard (std::move (c));
        celebrate (90);
    }

    // Between two passes of a trouble spot is a good moment to stop, once the time is up.
    void followPlan()
    {
        if (! atPlanPart() || planLeft() > 0 || ! drill.active || ! drill.waitingToStart || card != nullptr || hasPanel() || clock() - lastKeyTime < 1.5) return;
        const auto& spot = drill.spots[drill.index];
        drill.results.push_back ({ spot, drill.state.bestSpeed, drill.state.passes, true, true });
        progress.recordDrill (spot.firstBar, spot.lastBar, drill.hands, Time::currentTimeMillis(), drill.state.bestSpeed);
        progressChanged = true;
        saveProgress();
        stopDrill (true, true);
    }

    // Cards shown during the plan lead on to its next part; that is the main button once the time is up.
    void addPlanTo (ResultCard::Content& c)
    {
        if (! atPlanPart()) return;
        const auto& items = planRun.plan.items;
        const bool ready = planLeft() <= 0 || items[planRun.at].kind == Plan::trouble;
        c.buttons.erase (std::remove_if (c.buttons.begin(), c.buttons.end(), [] (auto& b) { return b.first == "My progress"; }), c.buttons.end());
        c.buttons.insert (c.buttons.begin() + (ready || c.buttons.empty() ? 0 : 1), { isLastPart() ? "Finish plan" : "Next part", later ([this] { nextPlanPart(); }) });
        if (! ready) c.lines.add ("Practice plan: about " + String (jmax (1, roundToInt (planLeft() / 60))) + " min left for this part.");
        else c.lines.add (isLastPart() ? String ("That was the last part of today's plan.") : "Next in your plan: " + items[planRun.at + 1].now().title);
    }

    void showPlanMenu()
    {
        PopupMenu menu;
        menu.addSectionHeader ("Today's practice plan");
        for (size_t i = 0; i < planRun.plan.items.size(); ++i)
        {
            const auto& item = planRun.plan.items[i];
            menu.addItem (Plan::kindName (item.kind) + ": " + item.now().title + " (" + String (item.minutes) + " min)", true, i == planRun.at, [this, i] { startPlanPart (i); });
        }
        menu.addSeparator();
        menu.addItem (isLastPart() ? "Finish plan" : "Next part", [this] { nextPlanPart(); });
        menu.addItem ("End plan", [this] { planRun.on = false; repaint(); });
        menu.showMenuAsync (PopupMenu::Options().withTargetComponent (session));
    }

    //==============================================================================
    // Hear it back: plays your last playthrough through the current piano and draws your notes over the written ones.
    Rectangle<int> replayBannerBounds() const
    {
        const int w = jmin (620, getWidth() - 140);
        return { (getWidth() - w) / 2, bannerTop() + 8, w, 76 };
    }

    void placeReplayBanner()
    {
        const auto* recording = replayMode ? progress.recording (lastTakeWhen) : nullptr;
        for (auto* b : { &replayToggle, &replayClose, &seeBoth, &seeMine, &seeSong }) b->setVisible (replayMode);
        replaySave.setVisible (recording != nullptr);
        if (! replayMode) return;
        const auto box = replayBannerBounds();
        const int top = box.getY() + 9, below = box.getY() + 43;
        replayClose.setBounds (box.getRight() - 68, top, 60, 24);
        replaySave.setBounds (box.getRight() - 238, top, 164, 24);
        if (recording != nullptr)
        {
            replaySave.setButtonText (recording->saved ? "Saved " + recording->dateText() : String ("Save"));
            replaySave.setToggleState (recording->saved, dontSendNotification);
            replaySave.setTooltip (recording->saved ? "Kept in My progress, under Recordings. Click if you no longer want to keep it"
                                                    : "Keep this one. Others go when there are " + String (Recordings::most) + " newer ones");
        }
        seeBoth.setBounds (box.getX() + 46, below, 70, 24);
        seeMine.setBounds (seeBoth.getRight(), below, 112, 24);
        seeSong.setBounds (seeMine.getRight(), below, 84, 24);
        replayToggle.setBounds (box.getRight() - 128, below, 120, 24);
        seeBoth.setToggleState (seen == Seen::both, dontSendNotification);
        seeMine.setToggleState (seen == Seen::mine, dontSendNotification);
        seeSong.setToggleState (seen == Seen::song, dontSendNotification);
    }

    void drawReplayBanner (Graphics& g)
    {
        if (! replayMode || test != nullptr || hasPanel()) return;
        const auto box = replayBannerBounds().toFloat();
        g.setColour (theme->back.interpolatedWith (theme->button, 0.75f).withAlpha (0.94f));
        g.fillRoundedRectangle (box, 9);
        g.setColour (theme->accent);
        g.drawRoundedRectangle (box.reduced (0.5f), 9, 1.5f);
        const auto text = [&g] (const String& s, Rectangle<int> r) { g.drawFittedText (s, r, Justification::centredLeft, 1); };
        const bool untimed = lastTake != nullptr && lastTake->fromMemory;
        g.setColour (theme->text);
        g.setFont (FontOptions (14.0f));
        text (seen == Seen::song ? String ("The song as it is written")
                : (seen == Seen::mine ? String ("What you played") : "Outline: played   o: missed") + (untimed ? "" : "   ^/v: early/late") + "   x: wrong",
              { (int) box.getX() + 12, replayClose.getY(), (int) box.getWidth() - 262, 24 });
        text ("See", { (int) box.getX() + 12, seeBoth.getY(), 34, 24 });
        text ("Hear", { replayToggle.getX() - 40, seeBoth.getY(), 36, 24 });
    }

    enum class Seen { both, mine, song };
    bool seesOnlyMine() const { return replayMode && seen == Seen::mine && lastTake != nullptr && lastTake->valid; }

    // What you see while hearing it back. The sound has a button of its own.
    void see (Seen what)
    {
        seen = what;
        sounding.clear();
        placeReplayBanner();
        repaint();
    }

    template <typename YFor>
    Rectangle<float> playedBounds (const TakeNote& n, Rectangle<float> keys, YFor&& yFor) const
    {
        const auto& k = keyArea[n.pitch];
        Rectangle<float> r (k.getX() + 1.5f, yFor (n.endBeat), k.getWidth() - 3.0f, 0);
        r.setBottom (jmin (keys.getY(), yFor (n.startBeat)) - 2.0f);
        if (r.getHeight() < 6.0f) r.setTop (r.getBottom() - 6.0f);
        return r;
    }

    template <typename YFor>
    void drawTakeOverlay (Graphics& g, Rectangle<float> area, Rectangle<float> keys, double now, double ahead, int lo, int hi, YFor&& yFor)
    {
        const auto& take = *lastTake;
        // Mark missed written notes with a small hollow circle so they are distinct without colour alone.
        if (seen == Seen::both) for (auto& n : take.missed)
        {
            if (n.start > now + ahead || n.start + n.length <= now || n.pitch < lo || n.pitch > hi) continue;
            const auto& k = keyArea[n.pitch];
            if (k.isEmpty()) continue;
            const float cy = jmin (keys.getY() - 8.0f, yFor (n.start) - 8.0f);
            g.setColour (Colour (0xffffd166).withAlpha (0.9f));
            g.drawEllipse (k.getCentreX() - 4.5f, cy - 4.5f, 9.0f, 9.0f, 1.8f);
        }

        // Draw each played note as an outline over the written notes.
        for (auto& tn : take.notes)
        {
            if (tn.startBeat > now + ahead || tn.endBeat <= now || tn.pitch < lo || tn.pitch > hi) continue;
            const auto& k = keyArea[tn.pitch];
            if (k.isEmpty()) continue;
            const auto r = playedBounds (tn, keys, yFor);
            const float corner = jmin (5.0f, r.getWidth() * 0.25f, r.getHeight() * 0.4f);

            if (tn.status == TakeNote::onTime)
            {
                g.setColour (Colours::white.withAlpha (0.9f));
                g.drawRoundedRectangle (r, corner, 2.0f);
            }
            else if (tn.status == TakeNote::early || tn.status == TakeNote::late)
            {
                g.setColour (Colour (0xffffb74d));
                g.drawRoundedRectangle (r, corner, 2.0f);
                // Directional chevron (^ for early, v for late) so timing is clear without colour alone.
                const float cx = r.getCentreX(), cy = r.getBottom() - jmin (8.0f, r.getHeight() * 0.5f);
                const float dir = tn.status == TakeNote::early ? -1.0f : 1.0f;
                Path chevron;
                chevron.startNewSubPath (cx - 4.0f, cy - dir * 2.5f);
                chevron.lineTo (cx, cy + dir * 2.5f);
                chevron.lineTo (cx + 4.0f, cy - dir * 2.5f);
                g.strokePath (chevron, PathStrokeType (1.8f));
            }
            else
            {
                // Wrong key: dashed red outline + X mark.
                g.setColour (Colour (0xffff5252));
                Path box;
                box.addRoundedRectangle (r, corner);
                const float dashes[] { 4.0f, 3.0f };
                Path dashed;
                PathStrokeType (2.0f).createDashedStroke (dashed, box, dashes, 2);
                g.fillPath (dashed);
                const float cx = r.getCentreX(), cy = r.getBottom() - jmin (8.0f, r.getHeight() * 0.5f);
                g.drawLine (cx - 3.5f, cy - 3.5f, cx + 3.5f, cy + 3.5f, 1.8f);
                g.drawLine (cx + 3.5f, cy - 3.5f, cx - 3.5f, cy + 3.5f, 1.8f);
            }
        }
    }

    void startHearBack()
    {
        if (lastTake == nullptr || ! lastTake->valid) return;
        closeCard();
        closeProgress();
        stopListening (false);
        if (waiting) setWaiting (false);
        if (drill.active) stopDrill (false, true);
        stopCountdown();
        run.active = false;
        held.clear();
        fresh.clear();
        replayMode = true;
        seen = Seen::both;
        playedHands.clear();
        for (auto& n : lastTake->notes) playedHands.push_back (handOfWrongKey (engine.song.notes, n.pitch, n.startBeat));      // the nearest written note
        replayWithSong = false;
        replayToggle.setButtonText ("Only me");
        gapsChanged();
        placeReplayBanner();
        engine.startReplay (lastTake, false, 0.0);
        refresh();
    }

    // Keeps what you just played, to find it again in My progress.
    void keepRecording (Performance::Kind kind, int percent, const String& part)
    {
        lastTakeWhen = 0;
        if (lastTake == nullptr || ! lastTake->valid || progress.id.isEmpty()) return;
        Recording r { Time::currentTimeMillis(), kind, lastTake->hands, percent, lastTake->durationSeconds, part.substring (0, 1).toUpperCase() + part.substring (1) };
        while (recordings.fileFor (r.when).existsAsFile()) ++r.when;
        if (! recordings.save (r.when, *lastTake)) return;
        lastTakeWhen = r.when;
        progress.recordings.push_back (r);
        for (auto when : progress.dropRecordings (Recordings::most)) recordings.remove (when);
        progressChanged = true;
        saveProgress();
    }

    // Saved ones stay when newer ones come. One you no longer want stays too, until its turn comes.
    void saveRecording (const String& id, int64 when, bool saved)
    {
        if (id == progress.id)
        {
            if (auto* r = progress.recording (when)) r->saved = saved;
            progressChanged = true;
            return saveProgress();
        }
        auto other = store.load (id);
        if (auto* r = other.recording (when)) { r->saved = saved; store.save (other); }
    }

    // from My progress; Done goes back there
    void openRecording (const String& id, int64 when)
    {
        closeProgress();
        if (id != progress.id && ! openPiece (id)) return;      // it has said why
        auto take = recordings.load (when);
        if (take == nullptr) return fail ("This recording could not be opened. Its file is gone or damaged.");
        if (hands != take->hands) choose (take->hands);         // With the song leaves out the hand you played
        if (engine.isLooping() && (take->fromBeat < engine.getLoopStart() - 0.05 || take->endBeat > engine.getLoopEnd() + 1.05)) setLoop (LoopMode::off);
        lastTake = std::move (take);
        lastTakeWhen = when;
        startHearBack();
        replayFromProgress = replayMode;
    }

    void stopHearBack()
    {
        if (! replayMode) return;
        engine.stopReplay();
        replayMode = replayFromProgress = false;
        gapsChanged();
        placeReplayBanner();
        refresh();
    }

    //==============================================================================
    // Practice my trouble spots: loops weak bars, starts slow and speeds up as you play them cleanly.
    struct DrillDone
    {
        DrillSpot spot;
        double reachedSpeed = 0;
        int passes = 0;
        bool skipped = false, cut = false;     // cut: the plan's time was up
    };

    struct ActiveDrill
    {
        bool active = false, waitingToStart = false;
        int hands = 3;
        double savedSpeed = 100, savedLoopStart = 0, savedLoopEnd = 0;
        LoopMode savedLoopMode = LoopMode::off;
        std::vector<DrillSpot> spots;
        size_t index = 0;
        double spotStart = 0, spotEnd = 0, readyBeat = 0;
        std::set<int> firstChord;
        Drill::SpotState state;
        std::vector<TimedKey> keys;
        double lastPos = 0;
        String feedback;
        std::vector<DrillDone> results;
    };

    String drillBannerText() const
    {
        if (! drill.active || drill.index >= drill.spots.size()) return {};
        const auto& spot = drill.spots[drill.index];
        return spot.label() + ", spot " + String ((int) drill.index + 1) + " of " + String ((int) drill.spots.size())
               + ", " + String (roundToInt (drill.state.speed * 100)) + "% speed";
    }

    String drillPromptText() const
    {
        if (! drill.waitingToStart) return drill.feedback;
        const String prompt = drill.firstChord.size() > 1 ? "Play the first keys to start." : "Play the first note to start.";
        return drill.feedback.isEmpty() ? prompt : drill.feedback + "  " + prompt;
    }

    Rectangle<int> drillBannerBounds() const
    {
        const int w = jmin (600, getWidth() - 140);
        const int h = drillPromptText().isNotEmpty() ? 54 : 36;
        return { (getWidth() - w) / 2, bannerTop() + 8, w, h };
    }

    void placeDrillBanner()
    {
        drillSkip.setVisible (drill.active);
        drillStop.setVisible (drill.active);
        if (! drill.active) return;
        const auto box = drillBannerBounds();
        const int by = box.getY() + (box.getHeight() - 24) / 2;
        drillStop.setBounds (box.getRight() - 62, by, 54, 24);
        drillSkip.setBounds (box.getRight() - 122, by, 54, 24);
    }

    void drawDrillBanner (Graphics& g)
    {
        if (! drill.active || test != nullptr || hasPanel()) return;
        const auto box = drillBannerBounds().toFloat();
        g.setColour (theme->back.interpolatedWith (theme->button, 0.7f).withAlpha (0.93f));
        g.fillRoundedRectangle (box, 9);
        g.setColour (theme->accent);
        g.drawRoundedRectangle (box.reduced (0.5f), 9, 1.5f);
        auto textArea = box.toNearestInt().reduced (12, 4).withTrimmedRight (124);
        const auto sub = drillPromptText();
        g.setColour (theme->text);
        g.setFont (FontOptions (14.5f));
        if (sub.isEmpty())
            g.drawFittedText (drillBannerText(), textArea, Justification::centredLeft, 1);
        else
        {
            g.drawFittedText (drillBannerText(), textArea.removeFromTop (24), Justification::centredLeft, 1);
            g.setColour (theme->bar);
            g.setFont (FontOptions (12.5f));
            g.drawFittedText (sub, textArea, Justification::centredLeft, 1);
        }
    }

    void startDrill (int forHands = 0)
    {
        closeCard();
        closeProgress();
        stopHearBack();
        if (isGoing()) togglePlay();
        if (waiting) setWaiting (false);
        if (forHands >= 1 && forHands <= 3 && forHands != hands) choose (forHands);

        std::vector<const Performance*> matching;
        for (auto& r : progress.runs) if (r.hands == hands) matching.push_back (&r);
        if (matching.empty())
        {
            ResultCard::Content c;
            c.title = "No playthroughs yet";
            c.subtitle = engine.song.name;
            c.headline = "Play this song from start to end once first.";
            c.lines.add ("Finish one full playthrough with Play or Wait for me, and I will find the bars that need practice.");
            c.buttons = { { "Close", later ([this] { closeCard(); }) } };
            showCard (std::move (c));
            return;
        }

        const auto weak = SongProgress::weakBars (matching);
        const int totalBars = jmax (1, (int) std::ceil (engine.song.lengthInBars() - 0.001));
        auto spots = Drill::chooseSpots (weak, totalBars);
        if (spots.empty())
        {
            ResultCard::Content c;
            c.title = "No trouble spots!";
            c.subtitle = engine.song.name;
            c.headline = "No bars have been going wrong lately.";
            c.lines.add ("You are ready to play the whole song.");
            c.buttons = { { "Play whole song", later ([this] { closeCard(); setLoop (LoopMode::off); playAgain(); }) },
                          { "Close", later ([this] { closeCard(); }) } };
            showCard (std::move (c));
            return;
        }

        drill = {};
        drill.active = true;
        drill.hands = hands;
        drill.savedSpeed = speed.getValue();
        drill.savedLoopMode = loopMode;
        drill.savedLoopStart = engine.getLoopStart();
        drill.savedLoopEnd = engine.getLoopEnd();
        drill.spots = std::move (spots);
        drill.index = 0;
        beginDrillSpot();
    }

    void beginDrillSpot()
    {
        if (! drill.active || drill.index >= drill.spots.size()) return;
        const auto& spot = drill.spots[drill.index];
        drill.state.reset (drill.savedSpeed / 100.0);
        drill.feedback.clear();
        drill.spotStart = spot.startBeat (engine.song.beatsPerBar);
        drill.spotEnd = jmin (engine.song.length + 0.01, spot.endBeat (engine.song.beatsPerBar));
        loopMode = LoopMode::off;
        engine.setLoop (0, 0);
        prepareDrillPass();
    }

    // Parks at the first note of the spot and waits for the player to press it (or Space) before rolling.
    void prepareDrillPass()
    {
        stopCountdown();
        engine.playing = false;
        engine.silence();
        speed.setValue (roundToInt (drill.state.speed * 100), dontSendNotification);
        engine.speed = drill.state.speed;
        drill.keys.clear();
        drill.firstChord.clear();
        const auto want = wantedNotes (drill.spotStart, drill.spotEnd);
        drill.readyBeat = want.empty() ? drill.spotStart : want.front().start;
        for (auto& n : want)
            if (n.start <= drill.readyBeat + 0.05) drill.firstChord.insert (n.pitch);
            else break;
        goTo (drill.readyBeat);
        fresh.clear();
        drill.lastPos = drill.readyBeat;
        drill.waitingToStart = true;
        placeDrillBanner();
        refresh();
    }

    void launchDrillPass (bool fromKeys)
    {
        if (! drill.active || ! drill.waitingToStart) return;
        drill.waitingToStart = false;
        drill.keys.clear();
        if (fromKeys)
            for (int p : drill.firstChord) drill.keys.push_back ({ p, drill.readyBeat });
        drill.lastPos = drill.readyBeat;
        engine.position = drill.readyBeat;
        measureLatency();
        engine.playing = true;
        placeDrillBanner();
        refresh();
    }

    void followDrill()
    {
        if (! drill.active || drill.waitingToStart || drill.index >= drill.spots.size()) return;
        const double now = engine.position;
        if (engine.playing && now >= drill.spotEnd - 0.02)
        {
            engine.playing = false;
            engine.silence();
            const auto want = wantedNotes (drill.spotStart, drill.spotEnd);
            auto msPerBeat = [this] (double beat) { return 60000.0 / (engine.song.bpmAt (beat) * engine.speed); };

            if (! want.empty() && ! drill.keys.empty())
            {
                const auto res = gradeTimed (want, drill.keys, msPerBeat, drill.spotEnd, engine.song.beatsPerBar);
                const int pct = Drill::passPercent (res);
                const auto outcome = drill.state.finishedPass (pct);
                const auto& spot = drill.spots[drill.index];
                progress.recordDrill (spot.firstBar, spot.lastBar, drill.hands, Time::currentTimeMillis(),
                                      drill.state.bestSpeed > 0 ? drill.state.bestSpeed : drill.state.speed);
                progressChanged = true;
                saveProgress();

                if (outcome == Drill::spotDone)
                {
                    advanceDrillSpot (false);
                    return;
                }
                if (outcome == Drill::faster || outcome == Drill::slower)
                    drill.feedback = String (pct) + "% - " + (outcome == Drill::faster ? "speeding up to " : "slowing down to ")
                                     + String (roundToInt (drill.state.speed * 100)) + "%.";
                else if (pct >= Drill::cleanPercent)
                    drill.feedback = String (pct) + "% - clean! One more like that to "
                                     + (drill.state.speed >= drill.state.targetSpeed - 0.001 ? "finish this spot." : "speed up.");
                else
                    drill.feedback = String (pct) + "% - keep going.";
            }
            prepareDrillPass();
            return;
        }
        drill.lastPos = now;
    }

    void skipDrillSpot()
    {
        if (! drill.active) return;
        advanceDrillSpot (true);
    }

    void advanceDrillSpot (bool skipped)
    {
        if (! drill.active || drill.index >= drill.spots.size()) return;
        const auto& spot = drill.spots[drill.index];
        drill.results.push_back ({ spot, drill.state.bestSpeed, drill.state.passes, skipped });
        ++drill.index;
        if (drill.index < drill.spots.size())
        {
            stopCountdown();
            engine.playing = false;
            engine.silence();
            beginDrillSpot();
        }
        else stopDrill (true, true);
    }

    void stopDrill (bool showSummary, bool restoreLoop)
    {
        if (! drill.active) return;
        stopCountdown();
        engine.playing = false;
        engine.silence();
        drill.active = false;
        placeDrillBanner();
        speed.setValue (drill.savedSpeed, dontSendNotification);
        engine.speed = drill.savedSpeed / 100.0;
        if (restoreLoop)
        {
            loopMode = drill.savedLoopMode;
            engine.setLoop (drill.savedLoopStart, drill.savedLoopEnd);
        }
        refresh();
        if (! showSummary) return;

        int completed = 0;
        bool cut = false;       // the practice plan's time for it was up
        ResultCard::Content c;
        c.subtitle = engine.song.name;
        for (auto& r : drill.results)
        {
            if (! r.skipped) ++completed;
            cut |= r.cut;
            String line = r.spot.label() + ": ";
            if (r.cut)
                line << "not finished yet" << (r.reachedSpeed > 0 ? " (reached " + String (roundToInt (r.reachedSpeed * 100)) + "%)" : String());
            else if (r.skipped)
                line << "skipped" << (r.reachedSpeed > 0 ? " (reached " + String (roundToInt (r.reachedSpeed * 100)) + "%)" : String());
            else
                line << "done at " + String (roundToInt (r.reachedSpeed * 100)) + "% (" + String (r.passes) + (r.passes == 1 ? " pass)" : " passes)");
            c.lines.add (line);
        }
        c.title = cut ? "Time for the next part" : "Trouble spots done!";
        c.big = String (completed) + " of " + String ((int) (cut ? drill.spots.size() : drill.results.size())) + " spots";
        c.headline = cut ? "Good practice. The rest can wait for another day." : completed == (int) drill.results.size() ? "Nice work! Ready to try the whole song?" : "Good practice. Try the whole song when you are ready.";
        c.buttons = { { "Play whole song", later ([this] { closeCard(); setLoop (LoopMode::off); playAgain(); }) },
                      { "Close", later ([this] { closeCard(); }) } };
        showCard (std::move (c));
        if (completed > 0) celebrate (completed == (int) drill.results.size() ? 100 : 85);
    }

    //==============================================================================
    void celebrate (int percent)
    {
        if (! settingsFile.getBoolValue ("particles", true)) return;
        burstsLeft = 5 + percent / 10 + (percent == 100 ? 8 : 0);
        nextBurst = 0;
    }

    void updateFireworks (double time, float seconds)
    {
        if (burstsLeft > 0 && time >= nextBurst)
        {
            --burstsLeft;
            nextBurst = time + 0.12 + 0.22 * random.nextFloat();
            const Colour colours[] { theme->hand[0][0], theme->hand[0][1], theme->hand[1][0], theme->hand[1][1], theme->bar };
            Point<float> p;
            for (int i = 0; i < 8; ++i)         // mostly beside the card, where it can be seen
            {
                p = { (float) getWidth() * (0.04f + 0.92f * random.nextFloat()), (float) stripBottom + (float) (getHeight() - stripBottom) * (0.08f + 0.5f * random.nextFloat()) };
                if (card == nullptr || ! card->getBounds().toFloat().contains (p)) break;
            }
            fireworks.burst (p.x, p.y, colours[random.nextInt (5)], 90);
        }
        fireworks.update (seconds);
    }

    //==============================================================================
    // A practice session: counts down, then says how it went once you stop playing.
    void showSessionMenu()
    {
        if (planRun.on) return showPlanMenu();
        PopupMenu menu;
        const bool on = sessionEnd > 0 || sessionPaused > 0;
        menu.addItem (practiceText(), false, false, [] {});
        menu.addSeparator();
        menu.addItem ("Daily practice plan...", [this] { showPlan(); });
        menu.addSeparator();
        menu.addSectionHeader ("Practice session");
        for (int minutes : { 10, 15, 20, 25, 30, 45, 60 })
            menu.addItem (String (minutes) + " minutes", true, on && sessionMinutes == minutes, [this, minutes] { startSession (minutes); });
        if (on)
        {
            menu.addSeparator();
            menu.addItem (sessionPaused > 0 ? "Resume timer" : "Pause timer", [this] { pauseSession(); });
            menu.addItem ("End session now", [this] { endSession(); });
        }
        menu.addSeparator();
        menu.addSectionHeader ("Before playing");
        const auto mode = startMode();
        menu.addItem ("Start when I press the first keys", true, mode == "keys", [this] { settingsFile.setValue ("startMode", "keys"); });
        menu.addItem ("3 second countdown", true, mode == "countdown", [this] { settingsFile.setValue ("startMode", "countdown"); });
        menu.addItem ("Start right away", true, mode == "now", [this] { settingsFile.setValue ("startMode", "now"); });
        menu.showMenuAsync (PopupMenu::Options().withTargetComponent (session));
    }

    void startSession (int minutes)
    {
        sessionMinutes = minutes;
        sessionEnd = clock() + minutes * 60;
        sessionPaused = sessionPlayed = sessionAccuracy = 0;
        sessionRuns = 0;
    }

    void pauseSession()
    {
        if (sessionPaused > 0) { sessionEnd = clock() + sessionPaused; sessionPaused = 0; }
        else { sessionPaused = jmax (0.001, sessionEnd - clock()); sessionEnd = 0; }
    }

    void endSession()
    {
        const double left = sessionPaused > 0 ? sessionPaused : jmax (0.0, sessionEnd - clock());
        sessionEnd = sessionPaused = 0;
        if (isGoing()) togglePlay();
        ResultCard::Content c;
        c.title = "Practice session done";
        c.subtitle = "Timer: " + durationText (sessionMinutes * 60 - left);
        c.big = durationText (sessionPlayed) + " of playing";
        c.lines.add (practiceText());
        c.headline = sessionPlayed < 1 ? "Your next session is a fresh start." : "Nice work. Regular practice adds up.";
        c.lines.add (sessionRuns == 0 ? String ("No songs finished this time.")
                                      : "Songs finished: " + String (sessionRuns) + "     Average accuracy: " + String (roundToInt (100 * sessionAccuracy / sessionRuns)) + "%");
        c.buttons = { { "Close", later ([this] { closeCard(); }) }, { "My progress", later ([this] { closeCard(); showProgress(); }) } };
        showCard (std::move (c));
        if (sessionPlayed >= 1) celebrate (50);
    }

    // called on every frame: adds up practice time, and runs the session's clock
    void followSession()
    {
        const double now = clock(), passed = jlimit (0.0, 1.0, now - lastTick);
        lastTick = now;
        if (! replayMode && now - lastKeyTime < 10)             // time counts while you are playing keys
        {
            (isTraining() ? earProgress : progress).seconds += passed;
            practiceLog.add (passed);
            if (atPlanPart()) { planRun.played += passed; planRun.total += passed; }
            if (! isTraining()) progressChanged = true;
            if (sessionEnd > 0) sessionPlayed += passed;
        }
        if (progressChanged && now - lastSave > 30) saveProgress();

        String text = "Timer";
        if (sessionEnd > 0 || sessionPaused > 0)
        {
            const int left = (int) std::ceil (sessionPaused > 0 ? sessionPaused : sessionEnd - now);
            text = left <= 0 ? String ("Time's up") : String (left / 60) + ":" + String (left % 60).paddedLeft ('0', 2) + (sessionPaused > 0 ? " paused" : "");
        }
        if (planRun.on)
        {
            const int left = (int) std::ceil (planLeft());
            text = "Plan " + String ((int) planRun.at + 1) + "/" + String ((int) planRun.plan.items.size()) + (left <= 0 ? String (" done") : " " + String (left / 60) + ":" + String (left % 60).paddedLeft ('0', 2));
        }
        if (session.getButtonText() != text) session.setButtonText (text);
        session.setToggleState (sessionEnd > 0 || planRun.on, dontSendNotification);
        // never cuts in while you are playing
        if (sessionEnd > 0 && now >= sessionEnd && ! isGoing() && test == nullptr && card == nullptr && ! hasPanel() && now - lastKeyTime > 3) endSession();
    }

    void setWaiting (bool on)
    {
        listening = false;
        if (on && drill.active) stopDrill (false, true);
        if (on && replayMode) stopHearBack();
        waiting = on;
        wrong = 0;
        run.active = false;
        stopCountdown();
        waitingSince = clock();
        if (on)
        {
            engine.playing = false;
            goTo (engine.position);
        }
        refresh();
    }

    void choose (int which)
    {
        if (drill.active && which != drill.hands) stopDrill (false, true);
        hands = which;
        fresh.clear();
        pickGaps();                 // each choice of hands has its own level
        if (waiting) goTo (engine.position);
        else if (engine.playing) beginRun();
        refresh();
    }

    // Which hands the song itself sounds. Kept as "yours" and "the other", so that it follows you when you change hands.
    void hear (bool mine, bool other)
    {
        muteMine = ! mine;
        muteOther = ! other;
        refresh();
    }

    int silentHands() const
    {
        if (editing) return 0;
        if (listening) return muteOther && ! muteMine ? 3 - hands : 0;          // Listen always has something to hear
        return (muteMine || partSilent ? hands : 0) | (muteOther ? 3 - hands : 0);
    }

    void showHearMenu()
    {
        PopupMenu menu;
        menu.addSectionHeader ("When the song plays, hear");
        menu.addItem ("Both hands", true, ! muteMine && (! muteOther || hands == 3), [this] { hear (true, true); });
        if (hands != 3)
        {
            const String mine = hands == 1 ? "right" : "left", other = hands == 1 ? "left" : "right";
            menu.addItem ("Only the " + mine + " hand, the one you practice", true, ! muteMine && muteOther, [this] { hear (true, false); });
            menu.addItem ("Only the " + other + " hand, and you play the " + mine, true, muteMine && ! muteOther, [this] { hear (false, true); });
        }
        menu.addItem ("Only what you play", true, muteMine && (muteOther || hands == 3), [this] { hands == 3 ? hear (false, ! muteOther) : hear (false, false); });
        menu.showMenuAsync (PopupMenu::Options().withTargetComponent (mute));
    }

    void refresh()
    {
        engine.click = recording || settingsFile.getBoolValue ("metronome", false);
        metronome.setToggleState (engine.click, dontSendNotification);
        engine.mutedHands = silentHands();
        const bool playing = isGoing() && ! listening;
        play.setButtonText (playing ? "Stop" : "Play");
        play.getProperties().set ("icon", playing ? "stop" : "play");
        listen.setButtonText (listening ? "Stop" : "Listen");
        listen.setToggleState (listening, dontSendNotification);
        loopMenu.setToggleState (loopMode != LoopMode::off, dontSendNotification);
        hintButton.setButtonText (usesComputerKeys() ? "Hint (N)" : "Hint (H)");
        right.setToggleState (hands == 1, dontSendNotification);
        left.setToggleState (hands == 2, dontSendNotification);
        both.setToggleState (hands == 3, dontSendNotification);
        wait.setToggleState (waiting || (listening && listenWait), dontSendNotification);
        const bool other = muteOther && hands != 3;
        const String heard = muteMine ? (other || hands == 3 ? "Hear only me" : hands == 1 ? "Hear left only" : "Hear right only")
                                      : (! other ? "Hear both hands" : hands == 1 ? "Hear right only" : "Hear left only");
        mute.setButtonText (heard);
        mute.getProperties().set ("icon", muteMine ? "muted" : "sound");
        mute.setToggleState (muteMine || other, dontSendNotification);
        mute.setTooltip (heard + " when the song plays. Click to choose which hand sounds");
        loopSection.setToggleState (loopMode == LoopMode::section, dontSendNotification);
        loopBars.setToggleState (loopMode == LoopMode::twoBars, dontSendNotification);
        const auto [firstLooped, lastLooped] = loopedSections();
        addBefore.setEnabled ((firstLooped < 0 ? sectionHere() : firstLooped) > 0);
        addAfter.setEnabled ((lastLooped < 0 ? sectionHere() : lastLooped) + 1 < (int) engine.song.sections.size());
        fingers.setToggleState (settingsFile.getBoolValue ("fingers", true), dontSendNotification);
        showHands.setToggleState (settingsFile.getBoolValue ("hands", true), dontSendNotification);
        showChords.setToggleState (settingsFile.getBoolValue ("chords", false), dontSendNotification);
        for (auto [b, mode] : { std::pair<TextButton*, int> { &sheetOff, 0 }, { &sheetBoth, 1 }, { &sheetOnly, 2 } }) b->setToggleState (settingsFile.getIntValue ("sheet", 0) == mode, dontSendNotification);
        editNotes.setButtonText (editing ? "Stop editing" : "Edit notes");
        editNotes.setEnabled (! isExercise());
        showCurrentSection();
        pianoWindow.setEnabled ((engine.getPlugin() != nullptr || builtInPiano != nullptr) && loadingPiano.isEmpty());
        piano.setEnabled (loadingPiano.isEmpty());
        soundMenu.setTooltip (pianoText());
        repaint();
    }

    void chooseSong()
    {
        chooser = std::make_unique<FileChooser> ("Open a MIDI file, or select both the left and right hand files", File(), "*.mid;*.midi");
        chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles
                                | FileBrowserComponent::canSelectMultipleItems, [this] (const FileChooser& c)
        {
            openFiles (c.getResults());
        });
    }

    // one song, or a file for each hand
    void openFiles (const Array<File>& files)
    {
        if (files.size() == 1) loadSong (files[0]);
        else if (files.size() == 2) loadHands ({ files[0], files[1] });
        else if (files.size() > 2) fail ("Choose one MIDI file, or two: one for the left hand and one for the right.");
    }

    bool loadHands (const HandFiles& pair)
    {
        MemoryOutputStream joined;
        Song next;
        if (pair.join (joined))
        {
            MemoryInputStream in (joined.getData(), joined.getDataSize(), false);
            if (next.load (in, pair.title()))
            {
                useSong (std::move (next), pair.title(), pair.paths());
                return true;
            }
        }
        fail ("Those two files could not be joined. Each one needs to be a MIDI file with notes in it.");
        return false;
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
        useSong (std::move (next), file.getFileNameWithoutExtension(), file.getFullPathName());
        return true;
    }

    // id is what your progress is kept under
    void useSong (Song next, const String& id, const String& path = {})
    {
        stopEditing();
        endTest();
        stopListening (false);
        stopHearBack();
        lastTake.reset();
        lastTakeWhen = 0;
        pendingTake.clear();
        chordPlayed = {};
        chordHeld = false;
        if (drill.active) stopDrill (false, false);
        closeProgress();
        closeCard();
        run.active = false;
        keepNotes();
        saveProgress();
        progress = store.load (id);
        if (path.isNotEmpty() && progress.path != path)         // for the practice plan, to find it again
        {
            progressChanged = progress.seconds > 0 || ! progress.runs.empty() || progress.notes.isNotEmpty();
            progress.path = path;
        }
        notes.show (progress.notes, isExercise());
        nameBox.reset();
        closePicker();
        switches.clear();
        pressedNote = -1;
        scrubbed = false;
        suggestSections (next);         // before anything of yours is put in, so that it finds the same every time
        for (size_t i = 0; i < next.notes.size(); ++i) next.notes[i].source = (int) i;       // edits need to know which is which
        fileNotes = next.notes;
        fileLength = next.length;
        if (progress.edits.empty())
        {
            progress.applyHandFixes (next);
            progress.applySkips (next);
        }
        else progress.applyEdits (next, fileNotes);
        fileSections = next.sections;
        progress.applySections (next);
        if (! progress.edits.empty()) next.fitLength (fileLength);
        engine.playing = false;
        {
            const ScopedLock sl (engine.lock);
            engine.song = std::move (next);
        }
        makeSectionButtons();
        setLoop (LoopMode::off);
        goTo (0);
        rememberPlace();
    }

    // For your own songs without named sections: Part A, Part B, Part A again
    void suggestSections (Song& song)
    {
        suggested = false;
        if (isExercise() || progress.id.startsWith (SongLibrary::builtIn)) return;
        for (auto& s : song.sections) if (! s.automatic) return;
        auto found = SongParts::suggest (song);
        if (found.empty()) return;
        if (progress.ownSections.empty()) for (auto& level : progress.sections)     // what you know by heart from before must keep its place
            if (std::none_of (found.begin(), found.end(), [&] (auto& s) { return std::abs (s.start - level.start) < 0.02; })) return;
        song.sections = std::move (found);
        suggested = true;
    }

    void showLibrary()
    {
        if (songList == nullptr)
        {
            auto list = std::make_unique<PickList> ("Type to filter songs", "song", "Open");
            list->setSize (640, 520);
            list->onChoose = [this] (const String& id) { loadFromLibrary (id); };
            list->remarkFor = [this] (const String& id) { return sizeTextFor (id); };
            std::vector<int> sizes;
            for (auto& s : PianoSize::all()) sizes.push_back (s.keys);
            list->addChoice ("Your piano:", "keys", sizes, [this] (int keys) { setPianoSize (keys); });
            list->addButton ("Open a file", [this] { chooseSong(); });
            list->addButton ("Add songs", [this] { addSongs(); });
            list->addButton ("Open folder", []
            {
                SongLibrary::folder().createDirectory();
                SongLibrary::folder().startAsProcess();
            });
            list->allowRename ([] (const String& id) { return ! id.startsWith (SongLibrary::builtIn); }, [this] (const String& id, const String& name)
            {
                askForName ("New name for " + name + ":", name, [this, id] (String now) { renameSong (File (id), now); }, &songList->list, 80);
            });
            list->allowFavorites ([this] (const String& id, bool favorite)
            {
                for (auto& i : songList->list.items())
                {
                    if (i.id != id) continue;
                    auto keys = favoriteSongs();
                    keys.removeString (SongLibrary::keyOf (i));
                    if (favorite) keys.add (SongLibrary::keyOf (i));
                    keepFavorites (keys);
                    break;
                }
                listSongs();
            });
            songList = std::make_unique<PickWindow> ("Song library", std::move (list));
            songList->onHidden = [this] { if (nameBox != nullptr && nameBox->getParentComponent() == &songList->list) nameBox.reset(); };
        }
        listSongs();
        songList->open();
    }

    // Songs with a heart, by the name progress is kept under
    StringArray favoriteSongs() const { return StringArray::fromLines (settingsFile.getValue ("favorites")); }
    void keepFavorites (const StringArray& keys) { settingsFile.setValue ("favorites", keys.joinIntoString ("\n")); }

    // Renames the file in your library, and takes what is saved for the song along.
    void renameSong (const File& file, const String& name)
    {
        const auto old = file.getFileNameWithoutExtension();
        const bool isOpen = progress.id == old;
        if (isOpen) saveProgress();
        const auto wanted = File::createLegalFileName (name.trim()).trimCharactersAtEnd (". ").trim();
        if (wanted != old && store.fileFor (wanted).existsAsFile()) return fail ("Progress is already kept for a song called " + wanted + ". Please choose another name.");
        File now;
        if (const auto problem = SongLibrary::rename (file, name, SongLibrary::folder(), now); problem.isNotEmpty()) return fail (problem);
        const auto id = now.getFileNameWithoutExtension();
        bool shared = false;            // another song of that name, in a folder of its own
        for (auto& f : SongLibrary::folder().findChildFiles (File::findFiles, true, "*.mid;*.midi")) shared = shared || f.getFileNameWithoutExtension() == old;
        if (! store.rename (old, id, now.getFullPathName(), shared))
        {
            now.moveFileTo (file);
            return fail ("The song was not renamed, as its progress could not be saved under the new name.");
        }
        if (auto keys = favoriteSongs(); id != old && keys.contains (old))
        {
            if (! shared) keys.removeString (old);
            keys.addIfNotAlreadyThere (id);
            keepFavorites (keys);
        }
        if (isOpen && (! shared || progress.path == file.getFullPathName()))
        {
            progress.id = id;
            progress.path = now.getFullPathName();
            engine.song.name = id;          // the audio side never reads this
            repaint();
        }
        for (auto& i : planRun.plan.items) for (auto& c : i.choices) if (c.id == old) c.id = c.title = id;
        if (songList == nullptr) return;
        listSongs();
        songList->list.select (now.getFullPathName());
    }

    void listSongs()
    {
        std::map<String, int> stars;
        librarySkips.clear();
        libraryEdits.clear();
        for (auto& s : store.loadAll())
        {
            stars[s.id] = s.stars();
            if (! s.skipped.empty()) librarySkips[s.id] = s.skipped;
            if (! s.edits.empty()) libraryEdits[s.id] = s.edits;
        }
        songList->list.showChoice (pianoSize().keys);
        auto items = SongLibrary::items (SongLibrary::folder(), builtInItems());
        for (auto& i : items) i.stars = stars[SongLibrary::keyOf (i)];     // as in useSong
        SongLibrary::favoritesFirst (items, favoriteSongs());
        songList->list.setItems (std::move (items));
    }

    bool openBuiltIn (const String& id)
    {
        for (auto& s : builtInSongs())
        {
            if (id != String (SongLibrary::builtIn) + s.name) continue;
            MemoryInputStream in (s.data, (size_t) s.size, false);
            Song next;
            if (! next.load (in, s.name)) return false;
            useSong (std::move (next), id);
            return true;
        }
        return false;
    }

    void loadFromLibrary (const String& id)
    {
        if (id.startsWith (SongLibrary::builtIn)) openBuiltIn (id);
        else if (! loadSong (File (id))) return;
        if (songList != nullptr) songList->setVisible (false);
        getTopLevelComponent()->toFront (true);
        grabKeyboardFocus();
    }

    void showScales()
    {
        if (scaleList == nullptr)
        {
            auto list = std::make_unique<PickList> ("Type to filter, for example: C major", "exercise", "Open");
            list->setSize (850, 520);
            list->onChoose = [this] (const String& name)
            {
                if (exerciseKind() == "chords") loadChords (name);
                else if (exerciseKind() == "arpeggios") loadArpeggio (name);
                else if (exerciseKind() == "ear training") openEar (name.getIntValue());
                else if (exerciseKind() == "reading") openReading (name.getIntValue());
                else loadScale (name);
            };
            for (auto* kind : { "Scales", "Arpeggios", "Chords", "Ear training", "Reading" })
                kindButtons.push_back (&list->addButton (kind, [this, name = String (kind).toLowerCase()]
                {
                    settingsFile.setValue ("exercises", name);
                    listScales();
                }));
            scaleOctaves = &list->addButton ({}, [this]
            {
                settingsFile.setValue ("scaleOctaves", octaves() == 1 ? 2 : 1);
                listScales();
            });
            scaleList = std::make_unique<PickWindow> ("Exercises", std::move (list));
        }
        listScales();
        scaleList->open();
    }

    String exerciseKind() const { return settingsFile.getValue ("exercises", "scales"); }     // or arpeggios, chords, ear training or reading
    int octaves() const { return jlimit (1, 2, settingsFile.getIntValue ("scaleOctaves", 1)); }

    void listScales()
    {
        std::vector<PickItem> items;
        const auto kind = exerciseKind();
        const String size = octaves() == 1 ? ", 1 octave" : ", 2 octaves";
        if (kind == "chords") for (auto& c : ChordExercise::all()) items.push_back ({ c.name(), c.name(), c.signature });
        else if (kind == "arpeggios") for (auto& a : Arpeggio::all()) items.push_back ({ a.name(), a.name() + size, a.signature });
        else if (kind == "ear training")
            for (int i = 0; i < EarTraining::kinds; ++i)
            {
                const auto saved = store.load (EarTraining::id (i));
                items.push_back ({ String (i), EarTraining::kindName (i), saved.runs.empty() ? String ("not tried yet") : "level " + String (saved.fading[3].level) + " of " + String (EarTraining::levels) });
            }
        else if (kind == "reading")
            for (int i = 0; i < Reading::kinds; ++i)
            {
                const auto saved = store.load (Reading::id (i));
                items.push_back ({ String (i), Reading::kindName (i), saved.runs.empty() ? String ("not tried yet") : "level " + String (saved.fading[3].level) + " of " + String (Reading::levels) });
            }
        else for (auto& s : Scale::all()) items.push_back ({ s.name(), s.name() + size, s.signature() });
        for (auto* b : kindButtons) b->setToggleState (b->getButtonText().equalsIgnoreCase (kind), dontSendNotification);
        scaleOctaves->setVisible (kind == "scales" || kind == "arpeggios");
        scaleList->list.setItems (std::move (items));
        scaleOctaves->setButtonText (octaves() == 1 ? "Use 2 octaves" : "Use 1 octave");
    }

    void loadScale (const String& name)
    {
        for (auto& s : Scale::all())
        {
            if (s.name() != name) continue;
            auto next = s.song (octaves());
            const String id = "scale:" + next.name;
            useSong (std::move (next), id);
        }
        closeExercises();
    }

    void loadChords (const String& name)
    {
        for (auto& c : ChordExercise::all())
            if (c.name() == name) useSong (c.song(), "chord:" + name);
        closeExercises();
    }

    void loadArpeggio (const String& name)
    {
        for (auto& a : Arpeggio::all())
        {
            if (a.name() != name) continue;
            auto next = a.song (octaves());
            const String id = "arpeggio:" + next.name;
            useSong (std::move (next), id);
        }
        closeExercises();
    }

    void closeExercises()
    {
        if (scaleList != nullptr) scaleList->setVisible (false);
        getTopLevelComponent()->toFront (true);
        grabKeyboardFocus();
    }

    void addSongs()
    {
        chooser = std::make_unique<FileChooser> ("Add MIDI files to your library (left and right hand files become one song)", File(), "*.mid;*.midi");
        chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles
                                | FileBrowserComponent::canSelectMultipleItems, [this] (const FileChooser& c)
        {
            if (c.getResults().isEmpty()) return;
            const auto failed = SongLibrary::add (c.getResults(), SongLibrary::folder());
            listSongs();
            if (! failed.isEmpty()) fail ("These could not be added: " + failed.joinIntoString (", "));
        });
    }
    void choosePlugin()
    {
        if (pianoList == nullptr)
        {
            auto list = std::make_unique<PickList> ("Type to filter, for example: piano", "sound", "Load");
            list->onChoose = [this] (const String& file)
            {
                if (PianoStyle::isBuiltIn (file)) usePiano (file, true);
                else loadPlugin (file, true);
            };
            pianoList = std::make_unique<PickWindow> ("Load piano", std::move (list));
        }
        auto items = PluginList::items (formats);
        for (size_t i = 0; i < PianoStyle::all().size(); ++i)
            items.insert (items.begin() + (std::ptrdiff_t) i, { PianoStyle::all()[i].id, PianoStyle::all()[i].name, "built in" });
        pianoList->list.setItems (std::move (items));
        pianoList->open();
    }

    // Switches to one of the built-in pianos. The first time, its recordings are unpacked in the background.
    void usePiano (const String& id, bool showPanel, bool remember = true)
    {
        if (loadingPiano.isNotEmpty()) return;
        if (pianoList != nullptr) pianoList->setVisible (false);
        savePiano();
        editorWindow.reset();
        engine.setPlugin (nullptr);
        builtInPiano = &PianoStyle::find (id);
        pianoFile = builtInPiano->id;
        if (remember) rememberPiano();
        engine.setReverb (reverbOf (*builtInPiano));
        if (engine.hasPiano()) engine.setPiano (samples.lock(), *builtInPiano);
        else if (pianoLoader == nullptr)
            pianoLoader = std::make_unique<PianoLoader> ([] (const String& name, int& size) { return PianoData::getNamedResource (name.toRawUTF8(), size); });
        if (showPanel) showPianoPanel();
        else if (pianoPanel != nullptr) pianoPanel->panel.select (*builtInPiano, reverbOf (*builtInPiano));
        refresh();
    }

    // called on every frame
    void followPianoLoader()
    {
        if (pianoLoader == nullptr || ! pianoLoader->isDone()) return;
        if (auto s = pianoLoader->getResult(); s != nullptr && builtInPiano != nullptr)
        {
            samples = s;
            engine.setPiano (std::move (s), *builtInPiano);
        }
        pianoLoader.reset();
    }

    static String reverbKey (const PianoStyle& p) { return "reverb-" + String (p.id).fromLastOccurrenceOf (":", false, false); }
    float reverbOf (const PianoStyle& p) const    { return (float) settingsFile.getDoubleValue (reverbKey (p), p.reverb); }

    void showPianoPanel()
    {
        if (pianoPanel == nullptr)
        {
            pianoPanel = std::make_unique<PianoWindow>();
            pianoPanel->panel.onChoose = [this] (const PianoStyle& p) { usePiano (p.id, false); };
            pianoPanel->panel.onReverb = [this] (float amount)
            {
                if (builtInPiano == nullptr) return;
                settingsFile.setValue (reverbKey (*builtInPiano), amount);
                engine.setReverb (amount);
            };
        }
        pianoPanel->panel.select (*builtInPiano, reverbOf (*builtInPiano));
        pianoPanel->setVisible (true);
        pianoPanel->toFront (true);
    }

    // keeps the loaded piano's own settings for next time
    void savePiano()
    {
        if (auto* p = engine.getPlugin()) PluginSettings::save (*p, PluginSettings::fileFor (pianoFile));
    }

    void rememberPiano()
    {
        if (pianoFile.isEmpty()) return;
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
        if (engine.getPlugin() == nullptr && builtInPiano == nullptr) usePiano (PianoStyle::standard().id, false);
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
            builtInPiano = nullptr;
            if (pianoPanel != nullptr) pianoPanel->setVisible (false);
            pianoFile = file;
            PluginList::remember (file);
            if (showPanel) showPluginEditor();
            doneLoading();
            rememberPianoSoon();
        });
    }

    void fail (const String& message)
    {
        AlertWindow::showAsync (MessageBoxOptions::makeOptionsOk (MessageBoxIconType::WarningIcon, "TeachMePiano", message), nullptr);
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
        if (builtInPiano != nullptr) return showPianoPanel();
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
        const SafePointer<MainComponent> safe (this);
        auto* panel = new SettingsPanel (devices, settingsFile.getIntValue ("keys", 88), [safe] (int keys)
        {
            if (safe != nullptr) safe->setPianoSize (keys);
        });
        panel->addInput (usesComputerKeys(), [safe] (bool on)
        {
            if (safe == nullptr) return;
            safe->settingsFile.setValue ("computerKeys", on);
            safe->refresh();
        }, [safe] { if (safe != nullptr) safe->showButtons(); },
        [safe, box = Component::SafePointer<Component> (panel)]
        {
            if (box != nullptr) if (auto* window = box->findParentComponentOfClass<DialogWindow>()) window->exitModalState (0);
            if (safe != nullptr) safe->showWelcome();
        }, [safe]
        {
            DialogWindow::LaunchOptions about;
            about.content.setOwned (new AboutPanel());
            about.dialogTitle = "About TeachMePiano";
            if (safe != nullptr) about.dialogBackgroundColour = safe->theme->window();
            about.resizable = false;
            about.launchAsync();
        }, [safe, box = Component::SafePointer<Component> (panel)]
        {
            if (box != nullptr) if (auto* window = box->findParentComponentOfClass<DialogWindow>()) window->exitModalState (0);
            if (safe != nullptr) safe->startTour();
        });
        o.content.setOwned (panel);
        o.dialogTitle = "Settings";
        o.dialogBackgroundColour = theme->window();
        o.launchAsync();
    }

    static PropertiesFile::Options settingsOptions()
    {
        PropertiesFile::Options o;
        o.applicationName = "settings";
        o.filenameSuffix = ".xml";
#ifndef FALLING_NOTES_SETTINGS_FOLDER
#define FALLING_NOTES_SETTINGS_FOLDER Folders::data()
#endif
        o.folderName = FALLING_NOTES_SETTINGS_FOLDER;
        o.osxLibrarySubFolder = "Application Support";
#ifdef FALLING_NOTES_TEST
        o.millisecondsBeforeSaving = -1;
#else
        o.millisecondsBeforeSaving = 1000;
#endif
        return o;
    }

#ifdef FALLING_NOTES_TEST
    PropertiesFile settingsFile { File::getSpecialLocation (File::tempDirectory).getChildFile (FALLING_NOTES_SETTINGS_FOLDER).getChildFile ("settings.xml"), settingsOptions() };
#else
    PropertiesFile settingsFile { settingsOptions() };
#endif
    Engine engine;
    AudioDeviceManager devices;
    AudioSourcePlayer player;
    AudioPluginFormatManager formats;
    std::unique_ptr<FileChooser> chooser;
    std::unique_ptr<PluginWindow> editorWindow;
    String pianoFile;                   // the loaded piano plugin, or the id of a built-in piano
    const PianoStyle* builtInPiano = nullptr;                   // if one is in use instead of a plugin
    std::weak_ptr<const PianoSamples> samples;                  // the engine keeps them
    std::unique_ptr<PianoLoader> pianoLoader;
    std::unique_ptr<PianoWindow> pianoPanel;
    String loadingPiano;                // the name of the plugin being loaded, or empty
    bool loadingDrawn = false;          // whether that name has been drawn yet
    int ticksToLoad = 0;
    std::function<void()> startLoading;
    std::map<String, std::pair<int, int>> songRanges;               // lowest and highest note of the songs seen in the library
    std::map<String, std::vector<SkippedNote>> librarySkips;        // by the name progress is kept under
    std::map<String, NoteEdits> libraryEdits;                       // the same
    std::unique_ptr<PickWindow> pianoList, songList, scaleList;
    TextButton* scaleOctaves = nullptr;         // in scaleList
    std::vector<TextButton*> kindButtons;       // in scaleList: scales, arpeggios, chords
    TextButton open { "Open" }, library { "Songs" }, scales { "Exercises" }, play { "Play" }, restart { "Restart" }, both { "Both" }, left { "Left" },
               right { "Right" }, wait { "Wait for me" }, mute { "Hear both hands" }, listen { "Listen" }, piano { "Load piano" },
               pianoWindow { "Piano panel" }, settings { "Settings" },
               loopSection { "Loop section" }, loopBars { "Loop 2 bars" }, addBefore { "Section before" }, addAfter { "Section after" }, testLoop { "Memory test" }, memory { "Memory test" }, timed { "Timed test" },
               fingers { "Finger numbers" }, showHands { "Show hands" }, showChords { "Show chords" }, themes { "Theme" }, editNotes { "Edit notes" },
               sheetOff { "Falling notes" }, sheetBoth { "Both" }, sheetOnly { "Sheet music" };
    std::unique_ptr<SongTest> test;     // covers the window while it is open
    TextButton loopMenu { "Loop" }, memoryMenu { "Memory" }, soundMenu { "Piano" }, viewMenu { "View" }, planButton { "Daily plan" };
    Popover loopPopover, memoryPopover, soundPopover, viewPopover;
    TooltipWindow tips { this };
    TextButton session { "Timer" }, progressButton { "My progress" }, metronome { "Metronome" }, notesButton { "Notes" };
    NotesPanel notes;
    TextButton levelButton { "Level 1 of 5" }, hintButton { "Hint (H)" };    // only shown for exercises
    TextButton showNotes { "Show the notes" };                                // only shown while notes are hidden
    TextButton drillSkip { "Skip" }, drillStop { "Stop" };                     // only shown while drilling trouble spots
    TextButton startNow { "Start now" };                                       // shown while waiting for first keys to start Play
    TextButton replayToggle { "Only me" }, replayClose { "Done" }, replaySave { "Save" },         // shown while hearing a take back
               seeBoth { "Both" }, seeMine { "What I played" }, seeSong { "The song" };
    Seen seen = Seen::both;
    std::vector<int> playedHands;           // for each note of the take: 0 right, 1 left
    int64 lastTakeWhen = 0;                 // its recording, or 0
    bool readyToPlay = false, replayMode = false, replayWithSong = false;
    double readyBeat = 0;
    std::set<int> readyChord;
    std::vector<TakeEvent> pendingTake;
    std::vector<TakeEvent> testTake;    // of the test that is running
    bool replayFromProgress = false;
    std::shared_ptr<const Take> lastTake;
    ActiveDrill drill;
    std::map<double, double> moments;   // for each start of a note, the moment it belongs to
    Pass pass;
    TourRing tourRing;
    TourCard tour;
    String notice;
    double noticeUntil = 0;
    std::set<double> hidden, hinted;    // when hidden notes start, and those you asked to see
    std::vector<Chord> visibleChords[2];
    double lastPosition = 0;
    ProgressStore store { settingsFile.getFile().getSiblingFile ("progress") };
    Recordings recordings { settingsFile.getFile().getSiblingFile ("progress").getChildFile ("recordings") };
    PracticeLog practiceLog { settingsFile.getFile().getSiblingFile ("practice-days.json") };
    SongProgress progress;              // of the song that is open
    bool progressChanged = false;       // and not saved yet
    double lastSave = 0, lastKeyTime = -1e9, lastTick = 0;
    Run run;
    bool keepsPlace = false;            // see rememberPlace
    double lastRefresh = 0, refreshTime = 1.0 / 60, refreshOffset = 0, paintTime = 0;       // in seconds; how long a refresh and drawing take are averages
    double lastDrawn = 0, lastSlower = 0;
    int everyRefresh = 1, frameCount = 0;
    double lastFrame = 0, glideBeat = 0;        // when the last frame was, and the place of the song in it if gliding
    bool gliding = false;
    double passDue = 0;                 // when to mark the time around that ended as the loop paused, or 0
    std::map<int, double> pressedAt;    // when each key was last pressed
    std::vector<TimedKey> earlyKeys;    // played at the end of the countdown
    double countdownEnd = 0;            // when playing starts, or 0
    int countInBeats = 0;               // if the metronome counts in: how many beats; then the audio side starts the song
    double waitingSince = 0;            // when Wait for me was turned on
    double sessionEnd = 0, sessionPaused = 0;                   // when the timer ends, or the seconds left while paused; 0 if off
    double sessionPlayed = 0, sessionAccuracy = 0;              // seconds, and the sum over finished songs
    int sessionMinutes = 0, sessionRuns = 0;
    std::unique_ptr<ResultCard> card;
    std::unique_ptr<ProgressPanel> panel;
    std::unique_ptr<PlanPanel> planPanel;
    PlanRun planRun;
    Sparks fireworks;
    int burstsLeft = 0;
    double nextBurst = 0;
    bool partSilent = false;            // during a timed test
    OwnedArray<SectionButton> sectionButtons;
    std::vector<Section> fileSections;  // as they came with the song, before your own
    bool suggested = false;             // those were found by the app (SongParts.h)
    std::unique_ptr<NameBox> nameBox;
    Buttons buttons;                    // of a MIDI controller
    Component::SafePointer<DialogWindow> buttonsWindow;         // where they are taught
    ComputerKeys computerKeys;
    Array<MidiDeviceInfo> midiList;
    MidiDeviceListConnection midiConnection;
    SongProgress earProgress;           // before the panel, which uses it
    std::unique_ptr<EarPanel> earPanel;
    std::unique_ptr<ReadPanel> readPanel;
    SongSheet sheet;
    Rectangle<float> sheetArea;         // where it is on the screen, empty if it is not shown
    std::unique_ptr<WelcomePanel> welcome;
    LoopMode loopMode = LoopMode::off;
    int loopAnchor = 0;                 // the section a loop of several began with
    int pickFrom = -1, pickTo = -1;     // while dragging across the names of sections
    Rectangle<int> titleArea, speedCaption, volumeCaption;     // the song's name, and the captions above the two sliders
    int stripBottom = 100;              // where the falling notes start
    Slider speed { Slider::LinearHorizontal, Slider::TextBoxRight }, volume { Slider::LinearHorizontal, Slider::TextBoxRight },
           velocity { Slider::TwoValueHorizontal, Slider::NoTextBox };
    std::vector<std::pair<Rectangle<float>, size_t>> shown;
    bool scrubbed = false;              // moved by hand, and Wait for me has not gone to a note yet
    bool pressedMap = false, mapDrag = false, playAfterDrag = false;
    int pressedNote = -1;               // the mouse went down on it
    bool broughtBack = false;           // the last click was on a skipped note
    HandPicker picker;
    Repeats::Scope scope = Repeats::these;
    std::set<size_t> picked, alike, pickedBefore;     // by index in the song: those you picked, with the ones that would change too, and those before this box
    Rectangle<float> box;               // being dragged around notes
    std::vector<std::pair<std::vector<size_t>, bool>> switches;     // for Undo: the notes, and whether they were skipped or brought back instead of switched
    EditPanel editPanel;
    bool editing = false, waitAfterEdit = false;
    std::vector<Note> fileNotes;        // as they came with the song, before your own changes
    double fileLength = 0;
    std::vector<EditState> editsBefore, editsAfter;     // for Undo and Redo
    Dragged dragged = Dragged::nothing;
    int moveKeys = 0;                   // how far the picked notes are being moved, or their ends
    double moveBeats = 0, pressedBeat = 0, newLength = 0.5;     // newLength: of the notes you put in, as the one you touched last
    int newHand = 0;
    bool recording = false;             // what you play is being written down
    double recordFrom = 0;
    std::vector<Note> recorded;
    std::map<int, Note> recordedKeys;   // those you still hold
    bool byKey = false;                 // the keys you press are put in at the line
    double stepAt = -1;                 // where the line is, or below 0 for where the song is
    bool stepping = false, stepAdded = false;   // keys are down for this step, and one of them was put in
    bool pressedEnd = false;            // the mouse went down on the top edge of a note
    float fallTop = 0, fallBottom = 1, fallPerBeat = 1;         // where the notes were last drawn
    double fallNow = 0;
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
    PlayedChords playedChords;          // for Show chords
    std::set<int> fresh;                // wanted notes pressed for this step
    std::map<int, double> justLetGo;    // those let go again, and when
    struct NextKey { double when; bool again; };        // again: it still sounded, so it is never a wrong key
    std::map<int, NextKey> nextKeys;    // Wait for me: notes of the next step pressed a little early
    ChordName chordPlayed {};           // the chord you pressed last, in chord exercises; no name if none
    bool chordHeld = false;             // and whether you are still holding it
    double chordPlayedAt = 0;
    Rectangle<float> badge;             // where it is shown
    std::set<size_t> longNotes;         // Wait for me: notes you played that must stay down, by index in the song
    int hands = 3, wrong = 0;
    bool waiting = false, muteMine = false, muteOther = false;     // what the song leaves out: the hand you practice, and the other one
    bool listening = false, listenWait = false;     // the Listen button is on, and Wait for me was before it
    double listenFrom = 0;
    VBlankAttachment screen { this, [this] (double at) { screenRefreshed (at); } };     // last, so that it stops first
};

class App : public JUCEApplication
{
public:
    const String getApplicationName() override    { return "TeachMePiano"; }
    const String getApplicationVersion() override { return AboutPanel::version; }

    void initialise (const String& commandLine) override
    {
        window = std::make_unique<Window> (getApplicationName());
        window->getContentComponent()->grabKeyboardFocus();
        if (! commandLine.startsWith ("--")) static_cast<MainComponent*> (window->getContentComponent())->reopenPlace();
        static_cast<MainComponent*> (window->getContentComponent())->waitAtStart();
        if (! commandLine.startsWith ("--")) static_cast<MainComponent*> (window->getContentComponent())->reopenPiano();
        if (! commandLine.startsWith ("--")) static_cast<MainComponent*> (window->getContentComponent())->welcomeAtStart();
        if (commandLine.startsWith ("--test")) static_cast<MainComponent*> (window->getContentComponent())->tryPiano();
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
            setResizeLimits (860, 560, 10000, 10000);
            centreWithSize (getWidth(), getHeight());
            setVisible (true);
        }
        void closeButtonPressed() override { JUCEApplication::getInstance()->systemRequestedQuit(); }
    };
    std::unique_ptr<Window> window;
};

START_JUCE_APPLICATION (App)
