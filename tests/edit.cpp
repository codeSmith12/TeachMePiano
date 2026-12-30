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
// Changing the notes of a song: adding, moving and removing them.
int main()
{
    ScopedJuceInitialiser_GUI gui;
    const File out (File::getSpecialLocation (File::tempDirectory).getChildFile ("FallingNotesTestOut")); out.createDirectory();
    MainComponent m; m.devices.removeMidiInputDeviceCallback ({}, &m.engine); m.engine.volume = 0;
    m.addToDesktop (ComponentPeer::windowIsTemporary); m.setTopLeftPosition (40, 40); m.setVisible (true);
    auto loop = [] (int ms) { const auto end = GetTickCount64() + ms; MSG g; while (GetTickCount64() < end) { while (GetTickCount64() < end && PeekMessageW (&g, nullptr, 0, 0, PM_REMOVE)) { TranslateMessage (&g); DispatchMessageW (&g); } MsgWaitForMultipleObjects (0, nullptr, FALSE, 1, QS_ALLINPUT); } };
    auto shot = [&] (const String& n) { auto i = m.createComponentSnapshot (m.getLocalBounds()); File f = out.getChildFile (n); f.deleteFile(); FileOutputStream o (f); PNGImageFormat().writeImageToStream (i, o); };
    int bad = 0; auto ok = [&] (const char* n, bool b) { bad += ! b; std::printf ("%s  %s\n", b ? "PASS" : "FAIL", n); std::fflush (stdout); };
    const File folder = m.settingsFile.getFile().getSiblingFile ("progress"); if (! folder.getFullPathName().contains ("Falling Notes Test")) return 9; folder.deleteRecursively();
    const auto event = [&] (Point<float> p, Point<float> from, ModifierKeys k = ModifierKeys::leftButtonModifier) { return MouseEvent (Desktop::getInstance().getMainMouseSource(), p, k, 1, 0, 0, 0, 0, &m, &m, Time(), from, Time(), 1, p != from); };
    const auto drag = [&] (Point<float> a, Point<float> b, bool letGo = true) { m.mouseDown (event (a, a)); for (int i = 1; i <= 4; ++i) m.mouseDrag (event (a + (b - a) * (i / 4.0f), a)); if (letGo) m.mouseUp (event (b, a)); };
    const auto click = [&] (Point<float> p, ModifierKeys k = ModifierKeys::leftButtonModifier) { m.mouseDown (event (p, p, k)); m.mouseUp (event (p, p, k)); };
    m.settingsFile.clear(); m.settingsFile.setValue ("startMode", "keys"); m.setSize (1100, 700);
    const auto twice = [&] (Point<float> p) { click (p); click (p); m.mouseDoubleClick (MouseEvent (Desktop::getInstance().getMainMouseSource(), p, ModifierKeys::leftButtonModifier, 1, 0, 0, 0, 0, &m, &m, Time(), p, Time(), 2, false)); };
    const auto press = [&] (int code, ModifierKeys k = {}) { m.keyPressed (KeyPress (code, k, 0)); };
    m.settingsFile.clear(); m.settingsFile.setValue ("startMode", "keys"); m.setSize (1100, 700);

    // the changes by themselves
    {
        std::vector<Note> file; for (int i = 0; i < 4; ++i) file.push_back ({ 60 + i, (double) i, 0.9, 0 }); file.push_back ({ 60, 0, 0.9, 1 });
        NoteEdits e; auto now = e.apply (file); ok ("nothing changed", now.size() == 5 && e.empty());
        e.remove (file, { now[1] }); now = e.apply (file); ok ("the same key in both hands: the right one goes", now.size() == 4 && now[0].pitch == 60 && now[0].hand == 0);
        Note moved = now[1]; moved.start = 5; moved.pitch = 70; e.replace (file, { { now[1], moved } }); now = e.apply (file); ok ("moved", now.size() == 4 && now.back().pitch == 70 && now.back().source == -1);
        moved.start = 6; e.replace (file, { { now.back(), moved } }); ok ("moved again is still one change", e.added.size() == 1 && e.removed.size() == 2);
        const auto back = NoteEdits::from (JSON::parse (JSON::toString (e.toVar()))); const auto a = back.apply (file), b = e.apply (file); bool same = a.size() == b.size(); for (size_t i = 0; same && i < a.size(); ++i) same = a[i].pitch == b[i].pitch && a[i].start == b[i].start && a[i].length == b[i].length && a[i].hand == b[i].hand && a[i].velocity == b[i].velocity; ok ("saved and read", same);
        ok ("another file: what is not there is skipped", back.apply ({ { 80, 0, 1, 0 } }).size() == 2 && NoteEdits::from (JSON::parse ("{}")).empty());
        NoteEdits o; o.add ({ 60, 0.5, 1, 0 }); std::vector<Note> one { { 60, 0, 2, 0 } }; ok ("a key is let go before it is pressed again", std::abs (o.apply (one)[0].length - 0.5) < 1e-9);
        ok ("the grid keeps notes that are not on it", EditGrid::find ("1/16").nearest (1.09, 1.07) == 1.07 && EditGrid::find ("1/16").nearest (1.23, 1.07) == 1.25 && EditGrid::find ("Off").nearest (1.23, 1) == 1.23);
    }

    const auto find = [&] (int pitch, double start) { for (size_t i = 0; i < m.engine.song.notes.size(); ++i) if (m.engine.song.notes[i].pitch == pitch && std::abs (m.engine.song.notes[i].start - start) < 0.01) return (int) i; return -1; };
    const auto notes = [&]() -> std::vector<Note>& { return m.engine.song.notes; };
    const auto centre = [&] (int i) { return m.boundsOf (notes()[(size_t) i]).getCentre(); };
    const auto at = [&] (int pitch, double beat) { return Point<float> (m.keyArea[pitch].getCentreX(), m.fallBottom - (float) (beat - m.fallNow) * m.fallPerBeat); };
    const auto listOf = [&] { String s; for (auto& n : notes()) s << n.pitch << "@" << n.start << "+" << n.length << "h" << n.hand << (n.skip ? "s " : " "); return s; };

    m.openPiece ("built-in:Ode to Joy"); m.choose (3); m.setWaiting (true); m.goTo (0); loop (60);
    const auto original = listOf(); const auto count = notes().size(); const double length = m.engine.song.length;

    // getting in
    { twice (at (72, 3.1)); ok ("nothing happens without the mode", notes().size() == count && ! m.editing);
      m.editNotes.onClick(); loop (80); auto* box = Component::getCurrentlyModalComponent(); ok ("asks first", box != nullptr && ! m.editing); if (box) { auto i = box->createComponentSnapshot (box->getLocalBounds()); File f = out.getChildFile ("edit_0.png"); f.deleteFile(); FileOutputStream o (f); PNGImageFormat().writeImageToStream (i, o); box->exitModalState (0); } loop (60); ok ("Cancel changes nothing", ! m.editing);
      m.editNotes.onClick(); loop (60); if (auto* b = Component::getCurrentlyModalComponent()) b->exitModalState (1); loop (80); ok ("then it is on", m.editing && m.editPanel.isVisible() && ! m.waiting && ! m.play.isEnabled() && ! m.library.isEnabled() && m.listen.isEnabled()); shot ("edit_1.png"); }

    // the first change to a song, before anything else: the right note goes, and only that one
    { const auto k = find (notes().back().pitch, notes().back().start); const auto was = notes()[(size_t) k]; m.picked = { (size_t) k }; m.giveEdited (1 - was.hand); int here = 0; for (auto& n : notes()) here += n.pitch == was.pitch && std::abs (n.start - was.start) < 0.01;
      ok ("the first change is to the note you picked", here == 1 && notes().size() == count && notes()[(size_t) find (was.pitch, was.start)].hand == 1 - was.hand && std::abs (m.progress.edits.removed[0].start - was.start) < 0.01); m.editPanel.undo.onClick(); ok ("and back", listOf() == original); m.editsAfter.clear();
      loop (60); click (m.boundsOf (notes()[0]).getCentre(), ModifierKeys::rightButtonModifier); ok ("a right click does nothing", listOf() == original); twice (m.boundsOf (notes()[0]).getCentre()); ok ("a double click switches a hand", notes().size() == count && listOf() != original && m.picked.size() == 1); loop (60); twice (m.boundsOf (notes()[*m.picked.begin()]).getCentre()); ok ("and again", listOf() == original); m.editPanel.original.onClick(); m.editsBefore.clear(); m.picked.clear(); m.newHand = 0; m.newLength = 0.5; loop (60); }

    // adding
    twice (at (73, 3.1)); loop (60); int i = find (73, 3.0); ok ("a double click adds a note on the grid", i >= 0 && notes().size() == count + 1 && notes()[(size_t) i].length == 0.5 && m.picked == std::set<size_t> { (size_t) i }); shot ("edit_2.png");
    ok ("saved right away", m.store.load (m.progress.id).edits.added.size() == 1);
    ok ("your piano does not go on", [&] { const double p = m.engine.position; m.key (notes()[0].pitch, true, 0); m.key (notes()[0].pitch, false, 0); return m.engine.position == p && m.progress.runs.empty(); }());

    // moving
    { const auto from = centre (i); drag (from, { m.keyArea[76].getCentreX(), from.y - m.fallPerBeat }, false); loop (40); shot ("edit_3.png"); ok ("not changed until you let go", find (73, 3) == i); m.mouseUp (event ({ m.keyArea[76].getCentreX(), from.y - m.fallPerBeat }, from)); }
    loop (40); i = find (76, 4.0); ok ("dragged to another key and beat", i >= 0 && find (73, 3) < 0 && notes().size() <= count + 1);
    { const auto r = m.boundsOf (notes()[(size_t) i]); const Point<float> top (r.getCentreX(), r.getY() + 2); drag (top, top.translated (0, -m.fallPerBeat * 0.5f)); } loop (40); i = find (76, 4.0); ok ("its top edge makes it longer", i >= 0 && std::abs (notes()[(size_t) i].length - 1.0) < 0.01);
    press (KeyPress::rightKey); press (KeyPress::upKey); ok ("arrow keys", find (77, 4.25) >= 0 && find (76, 4.0) != i); press (KeyPress::leftKey); press (KeyPress::downKey);
    { const auto now = listOf(); m.editPanel.left.onClick(); i = find (76, 4.0); ok ("the other hand", i >= 0 && notes()[(size_t) i].hand == 1); press ('z', ModifierKeys::ctrlModifier); ok ("undo", listOf() == now); press ('y', ModifierKeys::ctrlModifier); ok ("redo", notes()[(size_t) find (76, 4.0)].hand == 1); }

    // removing
    const int first = notes()[0].pitch; const double firstAt = notes()[0].start; const auto n1 = notes().size();
    loop (60); click (m.boundsOf (notes()[0]).getCentre()); m.editPanel.remove.onClick(); ok ("Remove takes one out", notes().size() == n1 - 1 && find (first, firstAt) < 0);
    loop (60); drag (at (108, 1.8).translated (4, 0), at (21, 0.2)); const auto boxed = m.picked.size(); ok ("a box picks several", boxed > 1); press (KeyPress::deleteKey); ok ("Delete", notes().size() == n1 - 1 - boxed); loop (60); shot ("edit_4.png");
    { m.keyPressed (KeyPress (KeyPress::spaceKey)); loop (200); ok ("Space listens", m.listening && m.engine.playing); m.keyPressed (KeyPress (KeyPress::spaceKey)); ok ("and comes back", ! m.listening && m.engine.position < 0.01 && m.editing && ! m.waiting); }

    // leaving, and opening again
    const auto edited = listOf(); press (KeyPress::escapeKey); ok ("Escape leaves it", ! m.editing && ! m.editPanel.isVisible() && m.waiting && m.play.isEnabled()); const auto want = m.wantedNotes (0, 1e9).size(); ok ("you play the new notes", want == notes().size());
    m.openPiece ("built-in:Twinkle Twinkle Little Star"); ok ("other songs are as they were", m.progress.edits.empty()); m.openPiece ("built-in:Ode to Joy"); ok ("the same after opening it again", listOf() == edited);
    const auto giveUp = GetTickCount64() + 20000;
    m.setWaiting (true); m.goTo (0); while (m.card == nullptr) { const auto c = m.chord(); if (c.empty()) break; std::vector<int> p; for (auto k : c) p.push_back (notes()[k].pitch); for (int k : m.letGo()) p.push_back (k); for (int k : p) m.key (k, true, 0); std::vector<int> up; for (auto& h : m.held) { bool on = false; for (auto& n : notes()) on = on || (n.pitch == h.first && n.start < m.engine.position - 0.01 && n.start + n.length > m.engine.position + 0.01); if (! on) up.push_back (h.first); } for (int k : up) m.key (k, false, 0); loop (2); if (GetTickCount64() > giveUp) { ok ("stuck", false); break; } } loop (60);
    ok ("a whole playthrough of it", m.card != nullptr && ! m.progress.runs.empty() && m.progress.runs.back().total == (int) want && m.progress.runs.back().percent() == 100); m.closeCard(); m.goTo (0); loop (60);

    // no warning the second time, and the original
    m.editNotes.onClick(); ok ("in at once for a song you have edited", m.editing); m.editPanel.original.onClick(); ok ("the original is back", listOf() == original && m.progress.edits.empty() && std::abs (m.engine.song.length - length) < 1e-9 && ! m.editPanel.original.isEnabled()); m.editPanel.undo.onClick(); ok ("which can be undone", listOf() == edited); m.editPanel.original.onClick();

    // past the end, and most of it gone
    { const auto bars = m.engine.song.lengthInBars(); m.scrubTo (length - 1); loop (60); twice (at (60, length + 2)); ok ("a note after the end makes the song longer", m.engine.song.lengthInBars() > bars); m.editPanel.undo.onClick(); ok ("and back", m.engine.song.lengthInBars() == bars && listOf() == original); }
    for (size_t k = 1; k < notes().size(); ++k) m.picked.insert (k); press (KeyPress::deleteKey); ok ("one note left", notes().size() == 1); loop (60); m.picked = { 0 }; press (KeyPress::deleteKey); ok ("the last one stays", notes().size() == 1); loop (60); { bool good = true; const auto& s = m.engine.song.sections; for (int k = 0; k < (int) s.size(); ++k) good = good && m.engine.song.sectionEnd (k) > s[(size_t) k].start; ok ("sections still have bars", good); }
    m.stopEditing(); m.openPiece ("built-in:Ode to Joy"); ok ("opens with one note", notes().size() == 1); loop (60); m.startEditing(); m.changeNotes ([] (SongProgress& p) { p.edits = {}; }); ok ("all back", listOf() == original); m.stopEditing();

    // hands you corrected and notes you skipped go along
    { const auto mid = out.getChildFile ("edit song.mid"); { MidiMessageSequence q; for (int b = 0; b < 32; ++b) { const int p = b % 2 ? 67 : 52; q.addEvent (MidiMessage::noteOn (1, p, 0.7f), b * 480); q.addEvent (MidiMessage::noteOff (1, p), b * 480 + 400); } MidiFile f; f.setTicksPerQuarterNote (480); f.addTrack (q); mid.deleteFile(); FileOutputStream o (mid); f.writeTo (o); }
      const auto bytes = mid.loadFileAsString(); m.loadSong (mid); m.goTo (0); loop (60); m.switchHands ({ 1 }); m.skipNotes ({ 1 }); const int hand = notes()[1].hand; m.startEditing(); m.picked = { 1 }; press (KeyPress::upKey); const int k = find (67, 1.25);
      ok ("moved with its hand, still skipped", k >= 0 && notes()[(size_t) k].hand == hand && notes()[(size_t) k].skip && m.progress.handFixes.empty() && m.progress.skipped.size() == 1); const auto now = listOf(); m.loadSong (mid); ok ("opening a song leaves the mode", ! m.editing && listOf() == now); ok ("the file is as it was", mid.loadFileAsString() == bytes);
      m.startEditing(); m.undoEdit (m.editsBefore, m.editsAfter); ok ("nothing to undo from before", listOf() == now); m.stopEditing(); m.goTo (0); loop (60); twice (m.boundsOf (notes()[0]).getCentre()); ok ("a double click switches hands again", m.progress.handFixes.size() == 1); m.skipNotes ({ 0 }); loop (60); { const int h = notes()[0].hand; const auto p = m.boundsOf (notes()[0]).getCentre(); const MouseEvent second (Desktop::getInstance().getMainMouseSource(), p, ModifierKeys::leftButtonModifier, 1, 0, 0, 0, 0, &m, &m, Time(), p, Time(), 2, false); click (p); loop (40); m.mouseDown (second); m.mouseUp (second); m.mouseDoubleClick (second); ok ("on a skipped note it only brings it back", ! notes()[0].skip && notes()[0].hand == h); } mid.deleteFile(); }

    // one step after another from your piano
    m.openPiece ("built-in:Ode to Joy"); m.startEditing(); m.goTo (0); loop (60); m.editPanel.byKey.onClick(); m.settingsFile.setValue ("editGrid", "1/8"); m.editPanel.left.onClick(); const auto undos = m.editsBefore.size();
    for (int p : { 85, 88 }) m.key (p, true, 0, 0.5f); m.key (85, false, 0); ok ("a chord goes in together", find (85, 0) >= 0 && find (88, 0) >= 0 && notes()[(size_t) find (88, 0)].hand == 1 && notes()[(size_t) find (88, 0)].velocity == 0.5f && m.editsBefore.size() == undos + 1 && m.stepPlace() == 0); m.key (88, false, 0); ok ("then the line moves on, and the song does not", m.stepPlace() == 0.5 && m.engine.position == 0.0);
    m.key (90, true, 0); m.key (90, false, 0); press (KeyPress::rightKey); m.key (91, true, 0); m.key (91, false, 0); ok ("a rest with the arrow key", find (90, 0.5) >= 0 && find (91, 1.5) >= 0 && notes()[(size_t) find (91, 1.5)].length == 0.5); loop (60); shot ("edit_7.png");
    press (KeyPress::backspaceKey); ok ("Backspace takes the last one back", find (91, 1.5) < 0 && find (90, 0.5) >= 0 && m.stepPlace() == 1.5); click (at (100, 3.2)); ok ("a click moves the line", m.stepPlace() == 3.0);
    for (int k = 0; k < 6; ++k) { m.key (95, true, 0); m.key (95, false, 0); } loop (40); ok ("the song follows the line", find (95, 5.5) >= 0 && m.engine.position > 0 && m.stepPlace() == 6.0); m.editPanel.original.onClick(); ok ("all back again", listOf() == original); m.editPanel.byKey.onClick();

    // recording, as the piano sends it
    { m.goTo (4); m.engine.speed = 1.5; m.settingsFile.setValue ("editGrid", "1/16"); loop (60); m.editPanel.right.onClick(); m.editPanel.record.onClick(); ok ("counts in", m.recording && m.engine.getCountIn() > 0 && ! m.engine.playing); m.key (30, true, 4); m.key (30, false, 4); loop (300); shot ("edit_8.png");
      const auto until = [&] (double b) { const auto stop = GetTickCount64() + 15000; while (m.engine.position < b && GetTickCount64() < stop) loop (3); };
      const auto real = [&] (int p, bool down) { auto msg = down ? MidiMessage::noteOn (1, p, 0.8f) : MidiMessage::noteOff (1, p); msg.setTimeStamp (m.clock()); m.engine.handleIncomingMidiMessage (nullptr, msg); };
      until (5.0); ok ("plays", m.engine.playing); const double pressed = m.engine.heardBeat(); real (97, true); until (6.0); const double let = m.engine.heardBeat(); real (97, false); until (6.5); real (99, true); until (7.0); loop (40); m.keyPressed (KeyPress (KeyPress::spaceKey));
      const auto noteOf = [&] (int p) { for (auto& n : notes()) if (n.pitch == p) return n; return Note { 0, -1, 0, 0 }; }; const auto a = noteOf (97), b = noteOf (99);
      ok ("what you played is in, on the grid", ! m.recording && a.start >= 0 && std::abs (a.start - pressed) < 0.2 && std::abs (a.length - (let - pressed)) < 0.3 && std::abs (std::remainder (a.start, 0.25)) < 1e-6 && std::abs (a.velocity - 0.8f) < 0.02f);
      ok ("a key still down ends there", b.start >= 0 && b.length >= 0.25 && b.length < 1); ok ("not what came in the count-in", noteOf (30).start < 0); ok ("picked, and back at the start", m.picked.size() == 2 && std::abs (m.engine.position - 4) < 0.01 && ! m.engine.playing); loop (60); shot ("edit_9.png");
      real (99, false); loop (40); m.editPanel.undo.onClick(); ok ("one undo", listOf() == original);
      m.editPanel.record.onClick(); m.editPanel.record.onClick(); ok ("nothing played, nothing changed", ! m.recording && listOf() == original && m.engine.getCountIn() == 0);
      m.editPanel.record.onClick(); loop (30); m.stopEditing(); loop (60); ok ("leaving stops it", ! m.recording && ! m.editing && ! m.engine.openEnd && m.engine.getCountIn() == 0); m.engine.speed = 1; }

    // your own song with a track for each hand: a click switches there too
    { const auto mid = out.getChildFile ("edit hands.mid"); { MidiFile f; f.setTicksPerQuarterNote (480); for (int h = 0; h < 2; ++h) { MidiMessageSequence q; q.addEvent (MidiMessage::textMetaEvent (3, h ? "Left hand" : "Right hand")); for (int b = 0; b < 16; ++b) { q.addEvent (MidiMessage::noteOn (1, h ? 48 : 72, 0.7f), b * 480); q.addEvent (MidiMessage::noteOff (1, h ? 48 : 72), b * 480 + 400); } f.addTrack (q); } mid.deleteFile(); FileOutputStream o (mid); f.writeTo (o); }
      m.loadSong (mid); m.setWaiting (false); m.goTo (0); loop (60); const int k = find (48, 1); ok ("hands are from the file", ! m.engine.song.guessedHands && notes()[(size_t) k].hand == 1); click (centre (k)); ok ("one click does not", notes()[(size_t) k].hand == 1); twice (centre (k)); ok ("a double click switches", notes()[(size_t) k].hand == 0); m.loadSong (mid); ok ("and is kept", notes()[(size_t) k].hand == 0 && m.progress.handFixes.size() == 1); m.goTo (0); loop (60); twice (centre (k)); ok ("and back", notes()[(size_t) k].hand == 1 && m.progress.handFixes.empty()); mid.deleteFile(); }

    // other things end it, and it fits
    m.openPiece ("built-in:Ode to Joy"); m.startEditing(); m.setSize (860, 560); loop (80); shot ("edit_5.png"); ok ("fits in a small window", m.getLocalBounds().contains (m.editPanel.getBounds()) && (float) m.editPanel.getY() >= m.keyArea[60].getBottom()); m.startTest (false); ok ("a test ends it", ! m.editing && m.test != nullptr); m.endTest();
    m.setByHeart (true); m.setLevel (5); loop (60); m.startEditing(); loop (60); { bool all = true; for (auto& n : notes()) all = all && ! m.isHidden (n); ok ("nothing is hidden while editing", all && ! m.showNotes.isVisible()); } m.showPlan(); loop (60); ok ("the plan ends it", ! m.editing); m.closeProgress();
    m.loadScale ("C major"); m.startEditing(); ok ("not in exercises", ! m.editing); m.viewMenu.onClick(); loop (40); shot ("edit_6.png");
    folder.deleteRecursively(); std::printf ("%d failed\n", bad); std::fflush (stdout); TerminateProcess (GetCurrentProcess(), (UINT) bad);
}
