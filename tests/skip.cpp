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
// Leaving notes out of a song.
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
    m.openPiece ("built-in:Ode to Joy"); m.choose (3); m.setWaiting (true); m.goTo (0); loop (60);
    auto& notes = m.engine.song.notes;
    auto spot = [&] (size_t i) { for (auto& [r, k] : m.shown) if (k == i) return r; return Rectangle<float>(); };
    auto right = [&] (size_t i) { click (spot (i).getCentre(), ModifierKeys::rightButtonModifier); };
    auto press = [&] (int p) { m.key (p, true, 0); }; auto release = [&] (int p) { m.key (p, false, 0); };
    size_t low = 0, high = 0; for (size_t i = 0; i < notes.size() && notes[i].start < 0.02; ++i) { if (notes[i].hand == 1) low = i; else high = i; }
    const auto all = m.wantedNotes (0, 1e9).size(); const int lowKey = notes[low].pitch, highKey = notes[high].pitch;
    ok ("both hands start together", low != high && m.chord().size() >= 2);

    right (low); loop (40); ok ("the panel opens in a built-in song, without hands", m.picker.isVisible() && ! m.picker.left.isVisible()); shot ("skip_1.png");
    m.picker.skip.onClick(); loop (60); ok ("skipped, saved and offered back", notes[low].skip && m.progress.skipped.size() == 1 && m.picker.skip.getButtonText().startsWith ("Bring back")); shot ("skip_2.png");
    ok ("no longer asked for", m.wantedNotes (0, 1e9).size() == all - 1); m.closePicker();
    press (highKey); ok ("Wait for me goes on without it", m.engine.position > 0.5); release (highKey);
    m.goTo (0); const int wrong = m.wrong; press (lowKey); ok ("playing it anyway is not wrong", m.wrong == wrong); press (highKey); ok ("and does not hold you up", m.engine.position > 0.5); release (lowKey); release (highKey);

    // Listen: silent
    m.goTo (0); m.startListening(); loop (250); ok ("silent", m.engine.playing && m.engine.songSounding[lowKey] == 0 && m.engine.songSounding[highKey] != 0); m.stopListening();
    m.openPiece ("built-in:Twinkle Twinkle Little Star"); m.openPiece ("built-in:Ode to Joy"); m.setWaiting (true); m.goTo (0); loop (60); ok ("kept when opened again", notes[low].skip && m.progress.skipped.size() == 1 && ! spot (low).isEmpty());
    click (spot (low).getCentre()); ok ("a click brings it back", ! notes[low].skip && m.progress.skipped.empty() && m.wantedNotes (0, 1e9).size() == all); loop (40);
    click (spot (low).getCentre()); ok ("a click on another does nothing here", ! notes[low].skip && notes[low].hand == 1);

    // everywhere, undo
    right (high); m.picker.all.onClick(); const auto many = m.alike.size(); m.picker.skip.onClick(); ok ("every one of that key", many > 3 && m.progress.skipped.size() == many); m.undoSwitch(); ok ("undo", m.progress.skipped.empty() && m.wantedNotes (0, 1e9).size() == all); m.closePicker();

    // all that you wait for: goes on with the next key instead of getting stuck
    m.choose (1); m.goTo (0); loop (60); const auto want = m.wantedNotes (0, 1e9); right (high); m.picker.skip.onClick(); m.closePicker(); ok ("nothing moves yet", m.engine.position < 0.01);
    press (want[1].pitch); release (want[1].pitch); press (want[1].pitch); release (want[1].pitch); ok ("the next key goes on", m.engine.position > want[1].start - 0.01);

    // Play waits for the first key that is left
    m.setWaiting (false); m.goTo (0); m.undoSwitch(); m.togglePlay(); ok ("Play waits for the first note", m.readyToPlay && m.readyBeat < 0.01); loop (60); right (high); m.picker.skip.onClick(); ok ("then for the one after it", m.readyToPlay && std::abs (m.readyBeat - want[1].start) < 0.01); m.closePicker();
    m.togglePlay(); m.setWaiting (true); m.goTo (0); while (m.card == nullptr) { const auto c = m.chord(); if (c.empty()) break; std::vector<int> p; for (auto i : c) p.push_back (notes[i].pitch); for (int k : p) press (k); for (int k : p) release (k); loop (2); }
    loop (60); ok ("a whole playthrough counts as whole", m.card != nullptr && ! m.progress.runs.empty() && m.progress.runs.back().total == (int) want.size() - 1 && m.progress.runs.back().wrong == 0 && m.progress.runs.back().percent() == 100); m.closeCard();
    m.loadScale ("C major"); loop (60); right (0); ok ("not in exercises", ! m.picker.isVisible());
    folder.deleteRecursively(); std::printf ("%d failed\n", bad); std::fflush (stdout); TerminateProcess (GetCurrentProcess(), (UINT) bad);
}
