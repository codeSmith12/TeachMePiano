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
#undef private
// Naming the sections of a song yourself.
int main()
{
    ScopedJuceInitialiser_GUI gui;
    const File out (File::getSpecialLocation (File::tempDirectory).getChildFile ("FallingNotesTestOut")); out.createDirectory();
    MainComponent m; m.devices.removeMidiInputDeviceCallback ({}, &m.engine); m.engine.volume = 0;
    m.addToDesktop (ComponentPeer::windowIsTemporary); m.setTopLeftPosition (40, 40); m.setVisible (true);
    auto loop = [] (int ms) { const auto end = GetTickCount64() + ms; MSG g; while (GetTickCount64() < end) { while (GetTickCount64() < end && PeekMessageW (&g, nullptr, 0, 0, PM_REMOVE)) { TranslateMessage (&g); DispatchMessageW (&g); } MsgWaitForMultipleObjects (0, nullptr, FALSE, 1, QS_ALLINPUT); } };
    auto shot = [&] (const String& n) { auto i = m.createComponentSnapshot (m.getLocalBounds()); File f = out.getChildFile (n); f.deleteFile(); FileOutputStream o (f); PNGImageFormat().writeImageToStream (i, o); };
    int bad = 0; auto ok = [&] (const char* n, bool b) { bad += ! b; std::printf ("%s  %s\n", b ? "PASS" : "FAIL", n); std::fflush (stdout); };
    const File folder = m.settingsFile.getFile().getSiblingFile ("progress"); if (! folder.getFullPathName().contains ("Falling Notes Test")) return 9; folder.deleteRecursively(); m.setTheme ("Aurora");
    auto names = [&] { StringArray a; for (auto& s : m.engine.song.sections) a.add (s.name + "@" + String (s.start)); return a.joinIntoString (" | "); };
    auto is = [&] (const char* what, const String& want) { ok (what, names() == want); if (names() != want) std::printf ("      %s\n", names().toRawUTF8()); };
    auto set = [&] (double at, const char* n) { m.changeSections ([=] (Song& s) { s.setSection (at, n); }); };
    auto menuTexts = [&] (int i) { PopupMenu p; m.addSectionItems (p, i); StringArray a; for (PopupMenu::MenuItemIterator it (p); it.next();) a.add (it.getItem().text); return a.joinIntoString ("|"); };

    m.openPiece ("built-in:Amazing Grace"); const auto original = names(); std::printf ("      %s\n", original.toRawUTF8());
    const String own ("Part A@0 | Part A again@16 | Part B@32 | Part A, last time@48"); auto two = [&] { m.changeSections ([] (Song& s) { s.sections.clear(); s.prepareSections(); }); };
    m.openPiece ("built-in:Ode to Joy"); is ("to begin with", own); two(); is ("two, named after their bars", "Bars 1-8@0 | Bars 9-16@32");
    set (0, "Verse"); is ("rename", "Verse@0 | Bars 9-16@32"); ok ("on its button", m.sectionButtons[0]->getButtonText() == "Verse");
    set (16, "Chorus"); is ("a new one", "Verse@0 | Chorus@16 | Bars 9-16@32"); set (40, "Outro"); is ("the bars in the others' names follow", "Verse@0 | Chorus@16 | Bars 9-10@32 | Outro@40"); ok ("four buttons", m.sectionButtons.size() == 4); loop (40); shot ("sec_1.png");
    ok ("menu", menuTexts (2) == "Rename Bars 9-10|Remove Bars 9-10 (joins the one before)|Keep only the sections with names||Put back the original sections");
    m.openPiece ("built-in:Hot Cross Buns"); ok ("other songs keep theirs", ! names().contains ("Verse")); m.openPiece ("built-in:Ode to Joy"); is ("saved", "Verse@0 | Chorus@16 | Bars 9-10@32 | Outro@40"); ok ("and still not named by you", m.engine.song.sections[2].automatic && ! m.engine.song.sections[1].automatic);
    m.changeSections ([] (Song& s) { s.removeAutomaticSections(); }); is ("only those with names", "Verse@0 | Chorus@16 | Outro@40"); m.changeSections ([] (Song& s) { s.removeSection (1); }); is ("remove one", "Verse@0 | Outro@40"); m.changeSections ([] (Song& s) { s.removeSection (0); }); is ("remove the first", "Outro@0"); m.changeSections ([] (Song& s) { s.removeSection (0); }); is ("one is always left", "Outro@0");
    m.restoreSections(); is ("put back", own); m.openPiece ("built-in:Hot Cross Buns"); m.openPiece ("built-in:Ode to Joy"); is ("also after opening it again", own); ok ("nothing left behind", m.progress.ownSections.empty());

    // levels for learning by heart
    two(); m.choose (3); m.setSectionLevel (0, 5); m.setSectionLevel (1, 3); m.progress.section (0, 3).fading.clean = 2; m.progress.section (32, 3).fading.clean = 1; set (32, "Chorus"); ok ("renaming keeps levels", m.knowsSection (0) && m.sectionLevel (1) == 3 && m.progress.findSection (32, 3)->name == "Chorus" && m.progress.findSection (32, 3)->fading.clean == 1);
    set (16, "Bridge"); ok ("splitting: same level, but not known any more", m.sectionLevel (0) == 5 && ! m.knowsSection (0) && m.sectionLevel (1) == 1 && m.sectionLevel (2) == 3); m.changeSections ([] (Song& s) { s.removeSection (2); }); ok ("a level goes with its section", m.progress.findSection (32, 3) == nullptr && m.progress.sections.size() <= 2);
    m.restoreSections(); m.setByHeart (false);

    // looping, playing and jumping
    m.setWaiting (true); m.goTo (0); m.setLoop (MainComponent::LoopMode::section); set (16, "Chorus"); ok ("a section loop ends", ! m.engine.isLooping() && m.loopMode == MainComponent::LoopMode::off); m.chooseSection (1); ok ("its button goes there", std::abs (m.engine.position - 16) < 0.01); m.setLoop (MainComponent::LoopMode::section); ok ("and it can be looped", std::abs (m.engine.getLoopStart() - 16) < 0.01 && std::abs (m.engine.getLoopEnd() - 32) < 0.01); m.setLoop (MainComponent::LoopMode::off);

    // at a note in the middle of a bar
    { m.restoreSections(); m.setWaiting (false); m.goTo (16); loop (60); auto& notes = m.engine.song.notes; size_t k = 0; while (notes[k].start < 17.9) ++k; const double at = notes[k].start; m.pick ({ k }); loop (40); ok ("offered for a note inside a bar", m.picker.section.isVisible() && std::fmod (at, 4.0) > 0.5); shot ("sec_note.png");
      PopupMenu menu = m.sectionAtNoteMenu (at); for (PopupMenu::MenuItemIterator it (menu); it.next();) if (it.getItem().text == "Verse") { it.getItem().action(); break; }
      const int i = m.engine.song.sectionAt (at); ok ("starts at that note", m.engine.song.sections[(size_t) i].name == "Verse" && m.engine.song.sections[(size_t) i].start == at && ! m.picker.section.isVisible()); m.closePicker();
      m.goTo (at); m.setLoop (MainComponent::LoopMode::section); ok ("its loop starts there", std::abs (m.engine.getLoopStart() - at) < 1e-9); m.setLoop (MainComponent::LoopMode::off); m.goTo (16); m.setLoop (MainComponent::LoopMode::section); ok ("and the one before ends there", std::abs (m.engine.getLoopEnd() - at) < 1e-9); m.setLoop (MainComponent::LoopMode::off);
      const auto now = names(); m.openPiece ("built-in:Hot Cross Buns"); m.openPiece ("built-in:Ode to Joy"); ok ("saved with the song", names() == now); m.setWaiting (true); m.restoreSections();
      Song uneven = m.engine.song; { const ScopedLock sl (m.engine.lock); m.engine.song.notes = { { 60, 1.47, 1, 0 }, { 64, 1.5, 1, 0 }, { 67, 3, 1, 0 } }; } ok ("a chord that is not quite together starts with its first note", m.momentOf (1.5) == 1.47 && m.momentOf (3) == 3 && m.noteText (1.5) == "C4 E4 in bar 1"); { const ScopedLock sl (m.engine.lock); m.engine.song = uneven; } set (16, "Chorus"); }

    // clicks. A right click on a button must not jump; the menu itself is not opened here
    { bool menu = false, jumped = false; auto* b = m.sectionButtons[2]; b->onMenu = [&] { menu = true; }; b->onClick = [&] { jumped = true; }; auto click = [&] (ModifierKeys k) { const MouseEvent e (Desktop::getInstance().getMainMouseSource(), { 5, 5 }, k, 0, 0, 0, 0, 0, b, b, Time::getCurrentTime(), { 5, 5 }, Time::getCurrentTime(), 1, false); b->mouseDown (e); b->mouseUp (e); }; click (ModifierKeys::rightButtonModifier); loop (30); ok ("right click: menu only", menu && ! jumped); }

    // typing a name
    m.askForName ("Name of the section that starts at bar 5:", "", [&] (String n) { m.changeSections ([=] (Song& s) { s.setSection (16, n); }); }); loop (80); shot ("sec_2.png");
    m.nameBox->save.onClick(); loop (30); ok ("an empty name is not taken", m.nameBox != nullptr); m.nameBox->editor.setText ("  Big finish  "); m.nameBox->editor.onReturnKey(); loop (50); ok ("Enter saves", m.nameBox == nullptr && m.engine.song.sections[1].name == "Big finish");
    m.askForName ("x", "Big finish", [&] (String) { ok ("Escape must not save", false); }); m.nameBox->editor.onEscapeKey(); loop (50); ok ("Escape closes", m.nameBox == nullptr);
    m.askForName ("x", "y", [] (String) {}); m.openPiece ("built-in:Hot Cross Buns"); ok ("another song closes it", m.nameBox == nullptr); m.openPiece ("built-in:Ode to Joy");

    m.openPiece ("scale:C major scale, 1 octave"); { const auto was = names(); set (4, "No"); ok ("not for exercises", names() == was); } m.openPiece ("built-in:Ode to Joy"); m.startTest (false); { const auto was = names(); set (8, "No"); ok ("not during a test", names() == was); } m.endTest();

    // your own song: sections found by the app, unless the file has names
    {
        const File dir = File::createTempFile ("own"); dir.createDirectory(); const File plain = dir.getChildFile ("Plain march.mid"), named = dir.getChildFile ("Named march.mid");
        for (auto& b : builtInSongs()) if (String (b.name).startsWith ("Turkish")) { named.replaceWithData (b.data, (size_t) b.size); MemoryInputStream i (b.data, (size_t) b.size, false); MidiFile in, f; in.readFrom (i); f.setTicksPerQuarterNote (in.getTimeFormat());
            for (int t = 0; t < in.getNumTracks(); ++t) { MidiMessageSequence q; for (auto* e : *in.getTrack (t)) if (! (e->message.isMetaEvent() && e->message.getMetaEventType() == 6)) q.addEvent (e->message); f.addTrack (q); } FileOutputStream o (plain); f.writeTo (o); }
        m.loadSong (named); ok ("names in the file are used", ! m.suggested && names().startsWith ("Theme@0"));
        m.loadSong (plain); const auto found = names(); std::printf ("      %s\n", found.toRawUTF8()); ok ("without names: parts", m.suggested && found.startsWith ("Part A@0 | ") && m.progress.ownSections.empty() && ! found.contains ("Bars")); loop (40); shot ("sec_found.png");
        ok ("the menu offers 8 bars", menuTexts (0).contains ("Use a section every 8 bars instead") && ! menuTexts (0).contains ("Put back"));
        m.changeSections ([] (Song& s) { s.sections.clear(); s.prepareSections(); }); ok ("8 bars", names().startsWith ("Bars 1-8@0") && menuTexts (0).contains ("Put back the suggested sections") && ! menuTexts (0).contains ("every 8 bars"));
        m.openPiece ("built-in:Hot Cross Buns"); ok ("not for built-in songs", ! m.suggested); m.loadSong (plain); ok ("8 bars are kept", names().startsWith ("Bars 1-8@0")); m.restoreSections(); ok ("and back", names() == found);
        m.setLoop (MainComponent::LoopMode::section); ok ("they can be looped", m.engine.isLooping() && std::abs (m.engine.getLoopEnd() - m.engine.song.sections[1].start) < 0.01); m.setLoop (MainComponent::LoopMode::off);
        m.openPiece ("built-in:Hot Cross Buns"); { auto p = m.store.load ("Plain march"); p.byHeart = true; p.section (16, 3).fading.level = 4; m.store.save (p); } m.loadSong (plain); { bool there = false; for (auto& s : m.engine.song.sections) there |= std::abs (s.start - 16) < 0.02; ok ("what you know by heart keeps its section", there); }
        m.openPiece ("built-in:Ode to Joy"); m.store.fileFor ("Plain march").deleteFile(); m.store.fileFor ("Named march").deleteFile(); dir.deleteRecursively();
    }

    // markers of a file, and odd progress files
    { Song s; s.beatsPerBar = 4; s.length = 64; s.sections = { { 0, "Verse" }, { 32, "Chorus" } }; s.prepareSections(); ok ("markers count as names", ! s.sections[0].automatic && ! s.sections[1].automatic); }
    for (auto* x : { "7", "[[1]]", "[[-4,\"a\"],[900,\"b\"]]", "[[0,\"\"],[0,\"twice\"]]" }) { m.progressChanged = false; m.openPiece ("built-in:Hot Cross Buns"); m.progressChanged = false; m.store.fileFor ("built-in:Ode to Joy").replaceWithText (String ("{\"song\":\"built-in:Ode to Joy\",\"ownSections\":") + x + "}"); m.openPiece ("built-in:Ode to Joy"); ok ("odd files do no harm", m.engine.song.sections.size() >= 1 && m.engine.song.sections[0].start >= 0 && m.engine.song.sections[0].name.isNotEmpty()); }
    m.progressChanged = false; folder.deleteRecursively(); std::printf ("%d failed\n", bad); std::fflush (stdout); TerminateProcess (GetCurrentProcess(), (UINT) bad);
}
