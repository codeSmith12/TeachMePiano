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
// The top of the window: everything fits and nothing overlaps, in every size, and the small panels open and close.
int main()
{
    ScopedJuceInitialiser_GUI gui;
    const File out (File::getSpecialLocation (File::tempDirectory).getChildFile ("FallingNotesTestOut")); out.createDirectory();
    MainComponent m; m.devices.removeMidiInputDeviceCallback ({}, &m.engine); m.engine.volume = 0;
    m.addToDesktop (ComponentPeer::windowIsTemporary); m.setTopLeftPosition (40, 40); m.setVisible (true);
    auto loop = [] (int ms) { const auto end = GetTickCount64() + ms; MSG g; while (GetTickCount64() < end) { while (GetTickCount64() < end && PeekMessageW (&g, nullptr, 0, 0, PM_REMOVE)) { TranslateMessage (&g); DispatchMessageW (&g); } MsgWaitForMultipleObjects (0, nullptr, FALSE, 1, QS_ALLINPUT); } };
    auto shot = [&] (const String& n) { auto i = m.createComponentSnapshot (m.getLocalBounds()); File f = out.getChildFile (n); f.deleteFile(); FileOutputStream o (f); PNGImageFormat().writeImageToStream (i, o); };
    int bad = 0; auto ok = [&] (const char* n, bool b) { bad += ! b; std::printf ("%s  %s\n", b ? "PASS" : "FAIL", n); std::fflush (stdout); };
    const File folder = m.settingsFile.getFile().getSiblingFile ("progress"); if (! folder.getFullPathName().contains ("Falling Notes Test")) return 9;
    folder.deleteRecursively(); m.settingsFile.clear(); m.settingsFile.setValue ("startMode", "now"); m.setTheme ("Aurora"); m.refresh();

    const std::vector<TextButton*> top { &m.library, &m.scales, &m.notesButton, &m.memoryMenu, &m.soundMenu, &m.viewMenu, &m.planButton, &m.progressButton, &m.settings, &m.restart, &m.play, &m.listen, &m.mute, &m.wait, &m.left, &m.both, &m.right, &m.loopMenu, &m.metronome, &m.session };
    // a name is cut off when its button has less room than the text needs
    auto cut = [&] (TextButton& b)
    {
        if (b.getProperties()["iconOnly"]) return false;
        const float w = GlyphArrangement::getStringWidth (m.look.getTextButtonFont (b, b.getHeight()), b.getButtonText());
        const bool no = w + (b.getProperties()["icon"].toString().isNotEmpty() ? 22 : b.getProperties()["opens"] ? 15 : 0) > (float) b.getWidth() - 4;
        if (no) std::printf ("      cut off: %s (%d px)\n", b.getButtonText().toRawUTF8(), b.getWidth());
        return no;
    };
    for (auto [w, h] : { std::pair<int, int> { 860, 560 }, { 1000, 600 }, { 1120, 700 }, { 1200, 720 }, { 1920, 1000 } })
    {
        m.setSize (w, h);
        bool in = true, apart = true, whole = true;
        for (const char* timer : { "Timer", "Plan 5/5 20:00" })
        {
            m.session.setButtonText (timer);
            m.play.setButtonText ("Play");
            std::vector<Component*> all (top.begin(), top.end());
            all.push_back (&m.speed);
            for (auto* a : all) { in &= m.getLocalBounds().contains (a->getBounds()) && a->getBottom() <= m.stripBottom; for (auto* b : all) if (a != b && a->getBounds().intersects (b->getBounds())) { apart = false; std::printf ("      %s over %s\n", a->getName().toRawUTF8(), b->getName().toRawUTF8()); } }
            for (auto* b : top) whole &= ! cut (*b);
        }
        for (auto* a : top) apart &= ! a->getBounds().intersects (m.titleArea) && ! a->getBounds().intersects (m.speedCaption);
        ok (("all in the window at " + String (w)).toRawUTF8(), in);
        ok ("  nothing overlaps", apart);
        ok ("  no name is cut off", whole);
        ok ("  room for the song's name, a slider you can use, and the same height", m.titleArea.getWidth() >= 180 && m.speed.getWidth() >= 70 && m.stripBottom == 130);
    }

    // the small panels
    auto openPanels = [&] { int n = 0; for (auto* p : m.popovers()) n += p->isVisible(); return n; };
    for (auto [w, h] : { std::pair<int, int> { 860, 560 }, { 1200, 720 } })
    {
        m.setSize (w, h);
        int i = 0;
        for (auto [b, p] : { std::pair<TextButton*, Popover*> { &m.memoryMenu, &m.memoryPopover }, { &m.soundMenu, &m.soundPopover }, { &m.viewMenu, &m.viewPopover }, { &m.loopMenu, &m.loopPopover } })
        {
            b->onClick(); loop (40);
            bool inside = m.getLocalBounds().contains (p->getBounds()) && p->getHeight() > 60;
            for (auto* c : p->getChildren()) if (c->isVisible()) { inside &= p->getLocalBounds().contains (c->getBounds()) && c->getWidth() > 60; if (auto* t = dynamic_cast<TextButton*> (c)) inside &= ! cut (*t); }
            ok ((b->getButtonText() + " opens alone, all of it in the window").toRawUTF8(), p->isVisible() && openPanels() == 1 && inside);
            shot ("lay_" + String (w) + "_" + String (++i) + ".png");
        }
    }
    m.loopMenu.onClick(); ok ("its button closes it", openPanels() == 0);
    m.soundMenu.onClick(); m.keyPressed (KeyPress (KeyPress::escapeKey)); ok ("Escape closes it", openPanels() == 0);
    m.soundMenu.onClick();
    { const Point<float> p (600, 400); m.mouseDown (MouseEvent (Desktop::getInstance().getMainMouseSource(), p, ModifierKeys::leftButtonModifier, 1, 0, 0, 0, 0, &m, &m, Time(), p, Time(), 1, false)); ok ("so does a click on the notes", openPanels() == 0); }
    m.setWaiting (false); m.togglePlay(); m.soundMenu.onClick(); loop (150); ok ("the song goes on with a panel open", m.engine.playing && openPanels() == 1);
    m.play.onClick(); loop (40); ok ("Stop still works, and shows Play again", ! m.engine.playing && m.play.getButtonText() == "Play" && m.play.getProperties()["icon"].toString() == "play");
    m.showPlan(); loop (60); ok ("the plan closes the panel", openPanels() == 0 && m.hasPanel()); m.closeProgress();

    // what is on inside a panel shows on its button
    m.openPiece ("built-in:Amazing Grace"); loop (40);
    ok ("nothing on", ! m.loopMenu.getToggleState() && ! m.memoryMenu.getToggleState() && ! m.mute.getToggleState());
    m.loopSection.onClick(); m.hear (false, true); m.setSectionLevel (-1, 3); loop (60);
    ok ("looping, muted and hiding notes light their buttons", m.loopMenu.getToggleState() && m.memoryMenu.getToggleState() && m.mute.getToggleState()); shot ("lay_on.png");
    m.setLoop (MainComponent::LoopMode::off); m.hear (true, true); m.setSectionLevel (-1, 1); loop (60); ok ("and go out again", ! m.loopMenu.getToggleState() && ! m.memoryMenu.getToggleState() && ! m.mute.getToggleState());

    // the mute button says which hand
    const auto hears = [&] (const char* text, int silent) { return m.mute.getButtonText() == text && m.engine.mutedHands == silent; };
    m.choose (1); ok ("both hands sound", hears ("Hear both hands", 0)); m.hear (false, true); ok ("yours can be left out", hears ("Hear left only", 1) && m.mute.getProperties()["icon"].toString() == "muted");
    m.choose (2); ok ("then the left hand", hears ("Hear right only", 2)); shot ("lay_mute.png");
    m.hear (true, false); ok ("only the hand you practice", hears ("Hear left only", 1) && m.mute.getToggleState()); loop (60); shot ("lay_solo.png"); m.choose (1); ok ("which follows you to the other hand", hears ("Hear right only", 2));
    m.choose (3); ok ("with both there is no other hand", hears ("Hear both hands", 0) && ! m.mute.getToggleState()); m.choose (1); ok ("and it is back with one", hears ("Hear right only", 2));
    m.listen.onClick(); loop (60); ok ("Listen has only that hand too", m.listening && m.engine.mutedHands == 2); m.listen.onClick(); m.hear (false, false); ok ("nothing but you", hears ("Hear only me", 3)); m.listen.onClick(); ok ("but Listen is never silent", m.engine.mutedHands == 0); m.listen.onClick();
    m.showHearMenu(); loop (100); ok ("the menu opens", PopupMenu::dismissAllActiveMenus()); loop (60); m.choose (2); m.hear (false, true);

    // Listen: both hands from here, whatever is on, and then everything as it was
    m.settingsFile.setValue ("startMode", "keys"); m.openPiece ("built-in:Ode to Joy"); m.setWaiting (true); m.goTo (8); const auto runs = m.progress.runs.size();
    m.listen.onClick(); loop (400); ok ("Listen plays at once, with nothing muted or waiting", m.engine.playing && ! m.waiting && m.engine.mutedHands == 0 && m.engine.position > 8.05 && ! m.run.active && ! m.readyToPlay);
    ok ("it is the button that says Stop", m.listen.getButtonText() == "Stop" && m.play.getButtonText() == "Play" && m.wait.getToggleState()); shot ("lay_listen.png");
    m.listen.onClick(); loop (40); ok ("stopping: back where you were, waiting, muted as before", ! m.engine.playing && m.waiting && std::abs (m.engine.position - 8) < 0.01 && m.engine.mutedHands == 2 && m.listen.getButtonText() == "Listen");
    m.listen.onClick(); loop (60); m.keyPressed (KeyPress (KeyPress::spaceKey)); ok ("Space stops it too", ! m.engine.playing && ! m.listening && m.waiting);
    m.listen.onClick(); loop (60); m.jumpInSongBar (m.songBar().getCentreX() + 20); loop (60); ok ("a click on the map goes on from there", m.listening && m.engine.playing && m.engine.position > 30 && ! m.run.active); m.listen.onClick(); ok ("and that is where you are afterwards", m.engine.position > 30 && m.engine.position < 36);
    m.goTo (m.engine.song.length - 0.5); { const double from = m.engine.position; m.listen.onClick(); for (int i = 0; i < 40 && m.listening; ++i) loop (100); ok ("at the end: back, with no card and nothing saved", ! m.listening && ! m.engine.playing && m.waiting && m.card == nullptr && m.progress.runs.size() == runs && m.engine.position <= from + 0.01); }
    m.setWaiting (false); m.goTo (0); m.listen.onClick(); loop (60); m.play.onClick(); ok ("Play takes over", ! m.listening && m.readyToPlay && m.play.getButtonText() == "Stop"); m.togglePlay();
    m.setWaiting (true); m.listen.onClick(); loop (60); m.openPiece ("built-in:Amazing Grace"); ok ("another song ends it, and still waits", ! m.listening && ! m.engine.playing && m.waiting);
    m.listen.onClick(); loop (60); m.stepNote (1); ok ("so does an arrow key", ! m.listening && ! m.engine.playing && m.waiting);
    m.listen.onClick(); loop (60); m.showPlan(); loop (40); ok ("and the plan", ! m.listening && ! m.engine.playing); m.closeProgress();
    m.setWaiting (false); m.loopSection.onClick(); m.listen.onClick(); m.engine.seek (m.engine.getLoopEnd() - 0.2); loop (500); ok ("on a loop it goes round", m.listening && m.engine.playing && m.engine.position < m.engine.getLoopEnd() - 1); m.listen.onClick(); m.setLoop (MainComponent::LoopMode::off);
    m.hear (true, true); m.choose (3); m.settingsFile.setValue ("startMode", "now");

    // notes hidden for one hand only: picking it says so, and one click brings them back
    m.openPiece ("built-in:Ode to Joy"); m.choose (1); m.setSectionLevel (-1, 5); m.choose (3); loop (60); ok ("both hands: shown, nothing said", m.hidden.empty() && ! m.showNotes.isVisible());
    m.choose (1); loop (60); ok ("right hand: hidden, and it says so", ! m.hidden.empty() && m.showNotes.isVisible()); shot ("lay_hidden.png");
    m.setSize (860, 560); loop (60); ok ("also in a small window", m.showNotes.isVisible() && m.getLocalBounds().contains (m.hiddenBannerBounds()) && ! cut (m.showNotes)); shot ("lay_hidden_small.png"); m.setSize (1200, 720);
    m.showPlan(); loop (60); ok ("not over the plan", ! m.showNotes.isVisible()); m.closeProgress(); loop (60);
    m.showNotes.onClick(); loop (60); ok ("one click shows every note", m.hidden.empty() && ! m.showNotes.isVisible() && m.levelButton.getButtonText() == "Off");
    m.setByHeart (true); loop (60); ok ("and the level was kept", m.levelHere() == 5 && m.showNotes.isVisible()); m.setByHeart (false);
    m.loadScale ("C major"); m.choose (1); m.setLevel (3); loop (60); ok ("scales too", m.showNotes.isVisible()); m.showNotes.onClick(); loop (60); ok ("back to level 1", m.level() == 1 && m.hidden.empty() && ! m.showNotes.isVisible()); m.choose (3);

    // the map: every section's name starts where its part of the bar does
    { bool lined = true, clicks = true; for (auto& b : builtInSongs()) { m.openPiece ("built-in:" + String (b.name)); const auto& s = m.engine.song.sections; const auto bar = m.songBar(); for (int i = 0; i < m.sectionButtons.size(); ++i) { const double from = i == 0 ? 0 : s[(size_t) i].start; lined &= std::abs (m.sectionButtons[i]->getX() - (bar.getX() + bar.getWidth() * from / m.songBarEnd())) <= 1.5 && m.sectionButtons[i]->getBottom() <= m.stripBottom && m.sectionButtons[i]->getY() >= (int) bar.getBottom(); if (i > 0) lined &= m.sectionButtons[i]->getX() >= m.sectionButtons[i - 1]->getRight() - 1; }
        if (m.sectionButtons.size() > 1) { m.sectionButtons[1]->onClick(); clicks &= std::abs (m.engine.position - s[1].start) < 0.01; } } ok ("section names line up with the map, in every song", lined); ok ("and a click goes there", clicks); }
    for (auto& b : builtInSongs()) for (auto* part : { "Appassionata", "Clair", "Ode" }) if (String (b.name).contains (part)) for (int w : { 1200, 860 }) { m.setSize (w, w == 860 ? 560 : 720); m.openPiece ("built-in:" + String (b.name)); loop (60); shot ("lay_sections_" + String (part) + "_" + String (w) + ".png"); }
    m.setSize (1200, 720);

    // About, and the button for it in Settings
    { AboutPanel p; p.setVisible (true); ok ("the button for a new version, only if the page is known", p.newest.isVisible() && p.getLocalBounds().contains (p.newest.getBounds()) && ! cut (p.newest) && p.newest.getTooltip() == "https://name.itch.io/teachmepiano" && AboutPanel (String()).newest.getParentComponent() == nullptr && String (AboutPanel::version) == "0.1.0.3"); bool fits = p.text.getTextHeight() <= p.text.getHeight(); for (auto* b : { &p.source, &p.license, &p.songs }) fits &= p.getLocalBounds().contains (b->getBounds()) && ! cut (*b); ok ("About fits its window", fits);
      auto save = [&] (Component& c, const String& n) { auto i = c.createComponentSnapshot (c.getLocalBounds()); File f = out.getChildFile (n); f.deleteFile(); FileOutputStream o (f); PNGImageFormat().writeImageToStream (i, o); }; save (p, "lay_about.png");
      AudioDeviceManager none; SettingsPanel s (none, 88, [] (int) {}); bool opened = false; s.addInput (false, [] (bool) {}, [] {}, [] {}, [&] { opened = true; }); s.setVisible (true); s.about.onClick(); ok ("Settings opens it", opened && s.about.isVisible() && ! s.about.getBounds().intersects (s.size.getBounds()) && ! s.about.getBounds().intersects (s.keys.getBounds()) && ! cut (s.about)); save (s, "lay_settings.png"); }

    // colours
    m.openPiece ("built-in:Fur Elise (Beethoven)"); m.setWaiting (true);
    for (auto& t : Theme::all()) { m.setTheme (t.name); loop (40); shot ("lay_theme_" + String (t.name).replaceCharacter (' ', '_') + ".png"); }
    m.setSize (860, 560); loop (40); shot ("lay_small.png");
    m.progressChanged = false; folder.deleteRecursively(); m.settingsFile.clear();
    std::printf ("%d failed\n", bad); std::fflush (stdout); TerminateProcess (GetCurrentProcess(), (UINT) (bad != 0));
}
