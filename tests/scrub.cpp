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
// Moving through a song by hand, correcting the hands of many notes at once, and renaming your own songs.
int main()
{
    ScopedJuceInitialiser_GUI gui;
    const File out (File::getSpecialLocation (File::tempDirectory).getChildFile ("FallingNotesTestOut")); out.createDirectory();
    int bad = 0; auto ok = [&] (const char* n, bool b) { bad += ! b; std::printf ("%s  %s\n", b ? "PASS" : "FAIL", n); std::fflush (stdout); };

    // finding repeats
    {
        std::vector<Note> n; const auto add = [&] (int pitch, double at) { n.push_back ({ pitch, at, 0.5, 0 }); };
        for (double bar : { 0.0, 4.0, 8.0 }) { add (62, bar); add (65, bar + 0.5); add (69, bar + 1.0); add (74, bar + (bar == 4 ? 1.56 : 1.5)); add (62, bar + 3); }      // the second time a little late
        add (62, 12); add (65, 13); add (69, 13.5);           // another rhythm
        const auto count = [&] (std::set<size_t> p, Repeats::Scope s) { return Repeats::find (n, p, s, 4).size(); };
        ok ("four in a row come back three times", count ({ 0, 1, 2, 3 }, Repeats::everywhere) == 12);
        ok ("another rhythm is not the same", Repeats::find (n, { 0, 1, 2 }, Repeats::everywhere, 4).count (15) == 0);
        ok ("one note: here, in this place, everywhere", count ({ 0 }, Repeats::these) == 1 && count ({ 0 }, Repeats::sameBeat) == 4 && count ({ 0 }, Repeats::everywhere) == 7);
        ok ("just before the bar line counts as on it", [&] { auto m = n; m[5].start = 3.95; return Repeats::find (m, { 0 }, Repeats::sameBeat, 4).count (5) == 1; }());
        std::vector<Note> same; for (int i = 0; i < 10; ++i) same.push_back ({ 60, i * 0.5, 0.4, 0 });
        ok ("the same key over and over", Repeats::find (same, { 2, 3, 4 }, Repeats::everywhere, 4).size() == 10);
        std::vector<Note> chord { { 60, 0, 1, 0 }, { 64, 0, 1, 0 }, { 60, 2, 1, 0 }, { 64, 2.01, 1, 0 }, { 60, 4, 1, 0 } };
        ok ("chords", Repeats::find (chord, { 0, 1 }, Repeats::everywhere, 4).size() == 4);
    }
    // renaming files
    {
        const auto dir = File::createTempFile ("lib"); dir.getChildFile ("sub").createDirectory(); const auto a = dir.getChildFile ("a.mid"), b = dir.getChildFile ("sub/b.mid"); a.replaceWithText ("a"); b.replaceWithText ("b"); File now;
        ok ("rename", SongLibrary::rename (a, "  My tune? ", dir, now).isEmpty() && now == dir.getChildFile ("My tune.mid") && now.loadFileAsString() == "a" && ! a.existsAsFile());
        ok ("capitals only", SongLibrary::rename (now, "MY TUNE", dir, now).isEmpty() && dir.findChildFiles (File::findFiles, false)[0].getFileName() == "MY TUNE.mid");
        ok ("a name in use, also in another folder", SongLibrary::rename (now, "B", dir, now).isNotEmpty() && b.loadFileAsString() == "b" && dir.getChildFile ("MY TUNE.mid").existsAsFile());
        ok ("no name left", SongLibrary::rename (b, "??..", dir, now).isNotEmpty() && b.existsAsFile());
        dir.deleteRecursively();
    }

    MainComponent m; m.devices.removeMidiInputDeviceCallback ({}, &m.engine); m.engine.volume = 0;
    m.addToDesktop (ComponentPeer::windowIsTemporary); m.setTopLeftPosition (40, 40); m.setVisible (true);
    auto loop = [] (int ms) { const auto end = GetTickCount64() + ms; MSG g; while (GetTickCount64() < end) { while (GetTickCount64() < end && PeekMessageW (&g, nullptr, 0, 0, PM_REMOVE)) { TranslateMessage (&g); DispatchMessageW (&g); } MsgWaitForMultipleObjects (0, nullptr, FALSE, 1, QS_ALLINPUT); } };
    auto shot = [&] (const String& n, Component& c) { auto i = c.createComponentSnapshot (c.getLocalBounds()); File f = out.getChildFile (n); f.deleteFile(); FileOutputStream o (f); PNGImageFormat().writeImageToStream (i, o); };
    const File folder = m.settingsFile.getFile().getSiblingFile ("progress"); if (! folder.getFullPathName().contains ("Falling Notes Test")) return 9; folder.deleteRecursively(); m.setTheme ("Aurora");
    const auto event = [&] (Point<float> p, Point<float> from, ModifierKeys k = ModifierKeys::leftButtonModifier) { return MouseEvent (Desktop::getInstance().getMainMouseSource(), p, k, 1, 0, 0, 0, 0, &m, &m, Time(), from, Time(), 1, p != from); };
    const auto drag = [&] (Point<float> a, Point<float> b, bool letGo = true) { m.mouseDown (event (a, a)); for (int i = 1; i <= 4; ++i) m.mouseDrag (event (a + (b - a) * (i / 4.0f), a)); if (letGo) m.mouseUp (event (b, a)); };
    const auto click = [&] (Point<float> p, ModifierKeys k = ModifierKeys::leftButtonModifier) { m.mouseDown (event (p, p, k)); m.mouseUp (event (p, p, k)); };
    const auto twice = [&] (Point<float> p) { click (p); m.mouseDown (event (p, p)); m.mouseUp (event (p, p)); m.mouseDoubleClick (MouseEvent (Desktop::getInstance().getMainMouseSource(), p, ModifierKeys::leftButtonModifier, 1, 0, 0, 0, 0, &m, &m, Time(), p, Time(), 2, false)); };
    const auto wheel = [&] (float d) { MouseWheelDetails w { 0, d, false, false, false }; const Point<float> p (500, 400); m.mouseWheelMove (event (p, p, {}), w); };

    // one track: a left hand figure of 4 notes in each bar, close to a melody
    const auto dir = out.getChildFile ("scrub library"); dir.deleteRecursively(); dir.createDirectory();
    const auto mid = dir.getChildFile ("messy name 01.mid");
    { MidiMessageSequence q; const auto add = [&] (int p, double at, double len) { q.addEvent (MidiMessage::noteOn (1, p, 0.7f), at * 480); q.addEvent (MidiMessage::noteOff (1, p), (at + len) * 480 - 1); };
      for (int b = 0; b < 12; ++b) { for (int i = 0; i < 4; ++i) add (std::array { 50, 57, 62, 65 }[(size_t) i], b * 4 + i * 0.5, 0.5); add (74 + b % 3, b * 4 + 2, 2); add (62, b * 4 + 3, 0.5); }
      q.sort(); MidiFile f; f.setTicksPerQuarterNote (480); f.addTrack (q); FileOutputStream o (mid); f.writeTo (o); }
    m.setWaiting (true); ok ("opens", m.loadSong (mid) && m.engine.song.guessedHands); loop (150);
    auto& notes = m.engine.song.notes; std::vector<int> guess; for (auto& n : notes) guess.push_back (n.hand);
    const auto changed = [&] { std::set<size_t> s; for (size_t i = 0; i < notes.size(); ++i) if (notes[i].hand != guess[i]) s.insert (i); return s; };

    // scrubbing
    const auto bar = m.songBar(); const auto at = [&] (double part) { return Point<float> (bar.getX() + bar.getWidth() * (float) part, bar.getCentreY()); };
    click (at (0.51)); ok ("a click goes to the start of the bar", std::abs (m.engine.position - 24) < 0.01 && ! m.scrubbed);
    drag (at (0.1), at (0.3), false); ok ("a drag stops anywhere", std::abs (m.engine.position - 0.3 * 48) < 0.1); loop (120); ok ("and stays there, with Wait for me", std::abs (m.engine.position - 14.4) < 0.1); m.mouseUp (event (at (0.3), at (0.1))); ok ("still there", m.waiting && ! m.run.active && std::abs (m.engine.position - 14.4) < 0.1);
    m.key (90, true, 0); ok ("a key goes to the next note, and a new run", std::abs (m.engine.position - 15) < 0.01 && m.run.active); m.key (90, false, 0);
    { const double p = m.engine.position; wheel (0.47f); loop (60); ok ("wheel: a beat on", std::abs (m.engine.position - p - 1.03) < 0.05); wheel (-0.47f); ok ("and back", std::abs (m.engine.position - p) < 0.01); for (int i = 0; i < 40; ++i) wheel (-0.47f); ok ("not before the start", m.engine.position == 0.0); wheel (0.6f); m.stepNote (1); ok ("arrow key after it", std::abs (m.engine.position - 1.5) < 0.01 && m.run.active); }
    m.setLoop (MainComponent::LoopMode::twoBars); for (int i = 0; i < 40; ++i) wheel (0.47f); ok ("the wheel stays in a loop", m.engine.isLooping() && m.engine.position < m.engine.getLoopEnd()); drag (at (0.1), at (0.8)); ok ("the map leaves it", ! m.engine.isLooping());
    m.setWaiting (false); m.settingsFile.setValue ("startMode", "now"); m.goTo (0); m.togglePlay(); loop (60); ok ("playing", m.engine.playing); drag (at (0.05), at (0.5), false); ok ("quiet while dragging", ! m.engine.playing); m.mouseUp (event (at (0.5), at (0.05))); ok ("then goes on from there", m.engine.playing && m.engine.position > 23.9); m.togglePlay();
    m.goTo (0); m.startListening(); drag (at (0.05), at (0.5), false); loop (80); ok ("Listen survives a drag", m.listening); m.mouseUp (event (at (0.5), at (0.05))); loop (40); ok ("and goes on", m.listening && m.engine.playing && m.engine.position > 23.9); m.stopListening();

    // picking notes
    m.goTo (0); m.setWaiting (true); loop (60); wheel (-1); loop (60);
    const auto spot = [&] (size_t i) { for (auto& [r, k] : m.shown) if (k == i) return r; return Rectangle<float>(); };
    const auto a = spot (0).getUnion (spot (1)).getUnion (spot (2)).getUnion (spot (3));
    drag (a.getBottomRight().translated (6, -2), a.getTopLeft().translated (-6, 4)); ok ("a box picks the four", m.picked == std::set<size_t> { 0, 1, 2, 3 } && m.picker.isVisible()); ok ("nothing has changed yet", changed().empty());
    m.picker.all.onClick(); loop (40); ok ("found in every bar", m.alike.size() == 48); shot ("scrub_1.png", m);
    m.picker.right.onClick(); m.picker.left.onClick(); bool good = true; for (auto i : m.alike) good &= notes[i].hand == 1; ok ("all left", good); for (size_t i = 0; i < notes.size(); ++i) if (m.alike.count (i) == 0) good &= notes[i].hand == guess[i]; ok ("the others are as they were", good);
    m.keyPressed (KeyPress ('z', ModifierKeys::ctrlModifier, 0)); m.undoSwitch(); ok ("undo both", changed().empty() && m.progress.handFixes.empty() && ! m.picker.undo.isEnabled());
    m.keyPressed (KeyPress (KeyPress::escapeKey)); ok ("Escape closes it", ! m.picker.isVisible() && m.alike.empty());
    size_t lone = 0; while (notes[lone].pitch != 62 || std::abs (notes[lone].start - 3) > 0.01) ++lone;
    click (spot (lone).getCentre(), ModifierKeys::rightButtonModifier); ok ("right click picks one", m.picked == std::set<size_t> { lone } && changed().empty()); m.picker.beat.onClick(); ok ("the same place in each bar", m.alike.size() == 12); loop (40); shot ("scrub_2.png", m);
    const int other = 1 - notes[lone].hand; (other == 1 ? m.picker.left : m.picker.right).onClick(); ok ("those twelve changed", [&] { int n = 0; for (auto i : m.alike) n += notes[i].hand == other; return n == 12; }());
    const auto kept = changed(); const auto fixes = m.progress.handFixes.size(); m.openPiece ("built-in:Ode to Joy"); ok ("closed with the song", ! m.picker.isVisible() && m.switches.empty()); drag ({ 300, 300 }, { 700, 500 }); ok ("no hands to choose where they are known", ! m.picker.left.isVisible() && ! m.picker.right.isVisible()); m.closePicker();
    m.loadSong (mid); loop (60); ok ("saved", changed() == kept && fixes == kept.size());
    click (spot (0).getCentre()); ok ("one click does nothing", changed() == kept); twice (spot (0).getCentre()); ok ("a double click switches one", changed().size() == kept.size() + 1 || changed().size() + 1 == kept.size()); twice (spot (0).getCentre()); ok ("and back", changed() == kept);
    m.setSize (860, 560); wheel (-1); loop (60); click (spot (1).getCentre(), ModifierKeys::rightButtonModifier); loop (40); shot ("scrub_3.png", m); ok ("fits in a small window", m.getLocalBounds().contains (m.picker.getBounds())); m.closePicker();

    // progress goes along with a new name
    m.progress.seconds = 77; m.progressChanged = true; m.saveProgress(); ok ("progress moves", m.store.rename ("messy name 01", "Good name", "x", false) && m.store.load ("Good name").seconds == 77 && m.store.load ("Good name").handFixes.size() == fixes && ! m.store.fileFor ("messy name 01").existsAsFile());
    ok ("or is copied if another song needs it", m.store.rename ("Good name", "Better", "x", true) && m.store.load ("Good name").seconds == 77 && m.store.load ("Better").seconds == 77); ok ("without any, nothing to do", m.store.rename ("nobody", "somebody", "x", false) && ! m.store.fileFor ("somebody").existsAsFile());

    // all of it, for the song that is open. The file is not in the library, which is only read
    { m.loadSong (mid); m.progress.seconds = 88; m.progressChanged = true; m.progress.switched (m.engine.song.notes[0]); const auto n = m.progress.handFixes.size(); m.keepFavorites ({ "another", "messy name 01" }); m.renameSong (mid, "Zz scrub test"); ok ("a favorite stays one", m.favoriteSongs() == StringArray ("another", "Zz scrub test")); m.keepFavorites ({}); const auto now = dir.getChildFile ("Zz scrub test.mid");
      ok ("the open song gets its new name", m.engine.song.name == "Zz scrub test" && now.existsAsFile() && ! mid.existsAsFile() && m.progress.path == now.getFullPathName()); m.progress.seconds = 90; m.progressChanged = true; m.saveProgress(); m.openPiece ("built-in:Ode to Joy"); ok ("and is found under it", m.openPiece ("Zz scrub test") && m.progress.seconds == 90 && m.progress.handFixes.size() == n && ! m.store.fileFor ("messy name 01").existsAsFile()); }

    // the list, without the real library
    { String asked; PickList list ("hint", "song", "Open"); list.setSize (640, 400); list.addButton ("Open a file", [] {}); list.addButton ("Add songs", [] {}); list.addButton ("Open folder", [] {}); list.allowRename ([] (const String& id) { return id == "mine"; }, [&] (const String& id, const String&) { asked = id; });
      list.setItems ({ { "built-in:x", "X", {}, "Easy", 1 }, { "mine", "My song", {}, "My songs", 2 } }); ok ("nothing to rename yet", ! list.rename->isEnabled()); list.select ("built-in:x"); ok ("not the app's own", ! list.rename->isEnabled()); list.select ("mine"); ok ("but yours", list.rename->isEnabled()); list.rename->onClick(); ok ("asks", asked == "mine"); shot ("scrub_4.png", list); }

    dir.deleteRecursively(); folder.deleteRecursively(); std::printf ("%d failed\n", bad); std::fflush (stdout); TerminateProcess (GetCurrentProcess(), (UINT) bad);
}
