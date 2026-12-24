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
    m.openPiece ("built-in:Ode to Joy"); is ("to begin with", "Bars 1-8@0 | Bars 9-16@32");
    set (0, "Verse"); is ("rename", "Verse@0 | Bars 9-16@32"); ok ("on its button", m.sectionButtons[0]->getButtonText() == "Verse");
    set (16, "Chorus"); is ("a new one", "Verse@0 | Chorus@16 | Bars 9-16@32"); set (40, "Outro"); is ("the bars in the others' names follow", "Verse@0 | Chorus@16 | Bars 9-10@32 | Outro@40"); ok ("four buttons", m.sectionButtons.size() == 4); loop (40); shot ("sec_1.png");
    ok ("menu", menuTexts (2) == "Rename Bars 9-10|Remove Bars 9-10 (joins the one before)|Keep only the sections with names||Put back the original sections");
    m.openPiece ("built-in:Hot Cross Buns"); ok ("other songs keep theirs", ! names().contains ("Verse")); m.openPiece ("built-in:Ode to Joy"); is ("saved", "Verse@0 | Chorus@16 | Bars 9-10@32 | Outro@40"); ok ("and still not named by you", m.engine.song.sections[2].automatic && ! m.engine.song.sections[1].automatic);
    m.changeSections ([] (Song& s) { s.removeAutomaticSections(); }); is ("only those with names", "Verse@0 | Chorus@16 | Outro@40"); m.changeSections ([] (Song& s) { s.removeSection (1); }); is ("remove one", "Verse@0 | Outro@40"); m.changeSections ([] (Song& s) { s.removeSection (0); }); is ("remove the first", "Outro@0"); m.changeSections ([] (Song& s) { s.removeSection (0); }); is ("one is always left", "Outro@0");
    m.restoreSections(); is ("put back", "Bars 1-8@0 | Bars 9-16@32"); m.openPiece ("built-in:Hot Cross Buns"); m.openPiece ("built-in:Ode to Joy"); is ("also after opening it again", "Bars 1-8@0 | Bars 9-16@32"); ok ("nothing left behind", m.progress.ownSections.empty());

    // levels for learning by heart
    m.choose (3); m.setSectionLevel (0, 5); m.setSectionLevel (1, 3); m.progress.section (0, 3).fading.clean = 2; m.progress.section (32, 3).fading.clean = 1; set (32, "Chorus"); ok ("renaming keeps levels", m.knowsSection (0) && m.sectionLevel (1) == 3 && m.progress.findSection (32, 3)->name == "Chorus" && m.progress.findSection (32, 3)->fading.clean == 1);
    set (16, "Bridge"); ok ("splitting: same level, but not known any more", m.sectionLevel (0) == 5 && ! m.knowsSection (0) && m.sectionLevel (1) == 1 && m.sectionLevel (2) == 3); m.changeSections ([] (Song& s) { s.removeSection (2); }); ok ("a level goes with its section", m.progress.findSection (32, 3) == nullptr && m.progress.sections.size() <= 2);
    m.restoreSections(); m.setByHeart (false);

    // looping, playing and jumping
    m.setWaiting (true); m.goTo (0); m.setLoop (MainComponent::LoopMode::section); set (16, "Chorus"); ok ("a section loop ends", ! m.engine.isLooping() && m.loopMode == MainComponent::LoopMode::off); m.chooseSection (1); ok ("its button goes there", std::abs (m.engine.position - 16) < 0.01); m.setLoop (MainComponent::LoopMode::section); ok ("and it can be looped", std::abs (m.engine.getLoopStart() - 16) < 0.01 && std::abs (m.engine.getLoopEnd() - 32) < 0.01); m.setLoop (MainComponent::LoopMode::off);

    // clicks. A right click on a button must not jump; the menu itself is not opened here
    { bool menu = false, jumped = false; auto* b = m.sectionButtons[2]; b->onMenu = [&] { menu = true; }; b->onClick = [&] { jumped = true; }; auto click = [&] (ModifierKeys k) { const MouseEvent e (Desktop::getInstance().getMainMouseSource(), { 5, 5 }, k, 0, 0, 0, 0, 0, b, b, Time::getCurrentTime(), { 5, 5 }, Time::getCurrentTime(), 1, false); b->mouseDown (e); b->mouseUp (e); }; click (ModifierKeys::rightButtonModifier); loop (30); ok ("right click: menu only", menu && ! jumped); }

    // typing a name
    m.askForName ("Name of the section that starts at bar 5:", "", [&] (String n) { m.changeSections ([=] (Song& s) { s.setSection (16, n); }); }); loop (80); shot ("sec_2.png");
    m.nameBox->save.onClick(); loop (30); ok ("an empty name is not taken", m.nameBox != nullptr); m.nameBox->editor.setText ("  Big finish  "); m.nameBox->editor.onReturnKey(); loop (50); ok ("Enter saves", m.nameBox == nullptr && m.engine.song.sections[1].name == "Big finish");
    m.askForName ("x", "Big finish", [&] (String) { ok ("Escape must not save", false); }); m.nameBox->editor.onEscapeKey(); loop (50); ok ("Escape closes", m.nameBox == nullptr);
    m.askForName ("x", "y", [] (String) {}); m.openPiece ("built-in:Hot Cross Buns"); ok ("another song closes it", m.nameBox == nullptr); m.openPiece ("built-in:Ode to Joy");

    m.openPiece ("scale:C major scale, 1 octave"); { const auto was = names(); set (4, "No"); ok ("not for exercises", names() == was); } m.openPiece ("built-in:Ode to Joy"); m.startTest (false); { const auto was = names(); set (8, "No"); ok ("not during a test", names() == was); } m.endTest();

    // markers of a file, and odd progress files
    { Song s; s.beatsPerBar = 4; s.length = 64; s.sections = { { 0, "Verse" }, { 32, "Chorus" } }; s.prepareSections(); ok ("markers count as names", ! s.sections[0].automatic && ! s.sections[1].automatic); }
    for (auto* x : { "7", "[[1]]", "[[-4,\"a\"],[900,\"b\"]]", "[[0,\"\"],[0,\"twice\"]]" }) { m.progressChanged = false; m.openPiece ("built-in:Hot Cross Buns"); m.progressChanged = false; m.store.fileFor ("built-in:Ode to Joy").replaceWithText (String ("{\"song\":\"built-in:Ode to Joy\",\"ownSections\":") + x + "}"); m.openPiece ("built-in:Ode to Joy"); ok ("odd files do no harm", m.engine.song.sections.size() >= 1 && m.engine.song.sections[0].start >= 0 && m.engine.song.sections[0].name.isNotEmpty()); }
    m.progressChanged = false; folder.deleteRecursively(); std::printf ("%d failed\n", bad); std::fflush (stdout); TerminateProcess (GetCurrentProcess(), (UINT) bad);
}
