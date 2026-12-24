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
// Playing with the computer's keyboard, and the buttons of a MIDI controller.
int main()
{
    ScopedJuceInitialiser_GUI gui;
    const File out (File::getSpecialLocation (File::tempDirectory).getChildFile ("FallingNotesTestOut")); out.createDirectory();
    MainComponent m; m.devices.removeMidiInputDeviceCallback ({}, &m.engine); m.engine.volume = 0;
    m.addToDesktop (ComponentPeer::windowIsTemporary); m.setTopLeftPosition (40, 40); m.setVisible (true);
    auto loop = [] (int ms) { const auto end = GetTickCount64() + ms; MSG g; while (GetTickCount64() < end) { while (GetTickCount64() < end && PeekMessageW (&g, nullptr, 0, 0, PM_REMOVE)) { TranslateMessage (&g); DispatchMessageW (&g); } MsgWaitForMultipleObjects (0, nullptr, FALSE, 1, QS_ALLINPUT); } };
    auto save = [&] (Component& c, const String& n) { auto i = c.createComponentSnapshot (c.getLocalBounds()); File f = out.getChildFile (n); f.deleteFile(); FileOutputStream o (f); PNGImageFormat().writeImageToStream (i, o); };
    int bad = 0; auto ok = [&] (const char* n, bool b) { bad += ! b; std::printf ("%s  %s\n", b ? "PASS" : "FAIL", n); std::fflush (stdout); };
    const File folder = m.settingsFile.getFile().getSiblingFile ("progress"); if (! folder.getFullPathName().contains ("Falling Notes Test")) return 9;
    folder.deleteRecursively(); for (auto* k : { "computerKeys", "midiButtons", "planOff" }) m.settingsFile.removeValue (k); m.settingsFile.setValue ("startMode", "now"); m.setTheme ("Aurora"); m.buttons.taught = {}; m.takeButtons();

    // what counts as a press
    auto cc = [] (int number, int value, int channel = 1) { return MidiButton { MidiButton::control, channel, number, value }; };
    { Buttons b; b.learning = Buttons::play; int saved = 0; b.onChange = [&] { ++saved; };
      ok ("a knob is not taken for a button", b.feed (cc (20, 63), 1) == -1 && b.learning == Buttons::play); ok ("teaching does nothing else", b.feed (cc (21, 127), 2) == -1 && b.learning == -1 && b.taught[0].id == "control:1:21" && saved == 1);
      ok ("letting go is noticed", b.feed (cc (21, 0), 2.2) == -1 && b.taught[0].releases && saved == 2); ok ("then only pressing counts, however long it is held", b.feed (cc (21, 127), 5) == Buttons::play && b.feed (cc (21, 0), 9) == -1 && b.feed (cc (21, 127), 9.1) == Buttons::play);
      b.learning = Buttons::stop; ok ("letting go of the last one is not the next one", b.feed (cc (21, 0), 9.3) == -1 && b.learning == Buttons::stop); b.feed (cc (22, 127), 10); 
      ok ("a button that takes turns: every press counts", b.feed (cc (22, 0), 14) == Buttons::stop && b.feed (cc (22, 127), 14.3) == Buttons::stop && b.feed (cc (22, 0), 14.6) == Buttons::stop && ! b.taught[1].releases);
      ok ("the same number on another channel is another button", b.feed (cc (22, 127, 2), 20) == -1); b.learning = Buttons::next; b.feed (cc (21, 127), 21); ok ("a button does one thing", b.taught[0].id.isEmpty() && b.taught[Buttons::next].id == "control:1:21");
      Buttons c; c.fromString (b.toString()); bool same = true; for (int i = 0; i < Buttons::actions; ++i) same &= c.taught[(size_t) i].id == b.taught[(size_t) i].id && c.taught[(size_t) i].releases == b.taught[(size_t) i].releases; ok ("saved and read again", same); c.fromString ("rubbish"); c.fromString ({}); ok ("nothing saved", c.taught[0].id.isEmpty()); }
    // the low numbers of a Nektar Impact GX, which wheels and volume use too
    { auto cc = [] (int n, int v) { return *MidiButton::from (MidiMessage::controllerEvent (1, n, v)); };
      bool all = true; for (int n : { 1, 2, 4, 5, 6, 7, 10, 11 }) { Buttons b; b.learning = Buttons::stop; b.feed (cc (n, 127), 1); all &= b.learning == -1 && b.lastSeen == "control:1:" + String (n); b.feed (cc (n, 0), 1.1); all &= b.taught[Buttons::stop].releases && b.feed (cc (n, 127), 5) == Buttons::stop && b.feed (cc (n, 0), 5.2) == -1; } ok ("buttons with the number of a wheel or volume can be taught", all);
      Buttons b; b.learning = Buttons::stop; double t = 1; for (int v : { 40, 90, 126, 127, 127 }) b.feed (cc (7, v), t += 0.02); for (int v : { 80, 10, 0 }) b.feed (cc (7, v), t += 0.02); ok ("a slider moved to its ends is not taught", b.learning == Buttons::stop && b.lastSeen.isEmpty());
      b.feed (cc (7, 127), 5); bool quiet = b.learning == -1; t = 9; for (int v : { 60, 100, 127, 90, 0 }) quiet &= b.feed (cc (7, v), t += 0.02) == -1; ok ("and does nothing when a button has its number", quiet && b.feed (cc (7, 127), 20) == Buttons::stop); }

    { bool none = true; for (int n : { 0, 32, 64, 67, 120, 123 }) none &= ! MidiButton::from (MidiMessage::controllerEvent (1, n, 127)); ok ("pedals are never buttons, nor are keys and the pitch wheel", none && ! MidiButton::from (MidiMessage::noteOn (1, 60, 0.5f)) && ! MidiButton::from (MidiMessage::pitchWheel (1, 9000)));
      Buttons b; auto does = [&] (const MidiMessage& x) { const auto p = MidiButton::from (x); return p ? b.feed (*p, 1) : -1; }; using M = MidiMessage;
      ok ("standard messages need no teaching", does (M::midiMachineControlCommand (M::mmc_play)) == Buttons::play && does (M::midiMachineControlCommand (M::mmc_stop)) == Buttons::stop && does (M::midiMachineControlCommand (M::mmc_rewind)) == Buttons::back && does (M::midiMachineControlCommand (M::mmc_fastforward)) == Buttons::next && does (M::midiMachineControlCommand (M::mmc_recordStart)) == -1 && does (M::midiStart()) == Buttons::play && does (M::midiStop()) == Buttons::stop);
      b.learning = Buttons::wait; does (M::midiMachineControlCommand (M::mmc_recordStart)); ok ("others can be taught, programs too", does (M::midiMachineControlCommand (M::mmc_recordStart)) == Buttons::wait); b.learning = Buttons::loop; does (M::programChange (1, 5)); ok ("a program button", does (M::programChange (1, 5)) == Buttons::loop && does (M::programChange (1, 6)) == -1); }

    // through the engine, in the window
    using M = MidiMessage; auto send = [&] (M x) { x.setTimeStamp (MainComponent::clock()); m.engine.handleIncomingMidiMessage (nullptr, x); loop (60); };
    auto play = [&] { send (M::midiMachineControlCommand (M::mmc_play)); }; auto stop = [&] { send (M::midiMachineControlCommand (M::mmc_stop)); }; auto next = [&] { send (M::midiMachineControlCommand (M::mmc_fastforward)); }; auto back = [&] { send (M::midiMachineControlCommand (M::mmc_rewind)); };
    m.openPiece ("built-in:Ode to Joy"); m.setWaiting (true); m.goTo (0); next(); next(); ok ("forward goes one note", m.engine.position == 2); back(); ok ("back too", m.engine.position == 1 && m.waiting);
    play(); ok ("play", m.engine.playing); stop(); ok ("stop", ! m.engine.playing); stop(); ok ("stop again does nothing", ! m.engine.playing && ! m.isGoing()); play(); play(); ok ("play twice stops, as Space does", ! m.engine.playing);
    m.showPlan(); loop (30); stop(); ok ("stop closes a panel", ! m.hasPanel()); m.showPlan(); play(); ok ("play starts the plan", m.planRun.on && ! m.hasPanel()); m.planRun.on = false; stop(); m.setWaiting (false);
    m.openEar (0); play(); ok ("play starts ear training", m.earPanel->state == EarPanel::asking); next(); ok ("forward leaves it alone", m.earPanel != nullptr && m.earPanel->state == EarPanel::asking); stop(); ok ("stop closes it", m.earPanel == nullptr);
    m.startTest (false); loop (40); { const bool open = m.test != nullptr && m.test->isRunning(); stop(); ok ("stop cancels a test you have not begun", open && m.test == nullptr); } m.startTest (false); loop (40); m.key (64, true, 0); m.key (64, false, 0); stop(); ok ("and marks one you have", m.test != nullptr && ! m.test->isRunning()); stop(); ok ("then closes it", m.test == nullptr);
    m.buttons.learning = Buttons::wait; send (M::controllerEvent (1, 30, 127)); ok ("taught, saved, and kept from the piano", m.settingsFile.getValue ("midiButtons").contains ("control:1:30") && m.engine.taken[0][30] && ! m.engine.taken[0][31]); send (M::controllerEvent (1, 30, 0)); { const bool was = m.waiting; send (M::controllerEvent (1, 30, 127)); send (M::controllerEvent (1, 30, 0)); ok ("one press is one change", m.waiting != was); }
    { m.setWaiting (false); AudioBuffer<float> b (2, 480); m.engine.pedalDown = false; send (M::controllerEvent (1, 64, 127)); ok ("the pedal still works", m.engine.pedalDown); send (M::controllerEvent (1, 64, 0)); }

    // the window for teaching
    { ButtonsPanel p (m.buttons); p.setVisible (true); p.teach[0]->onClick(); save (p, "buttons.png"); ok ("click Teach", m.buttons.learning == 0 && p.teach[0]->getButtonText() == "Cancel"); p.teach[0]->onClick(); ok ("and Cancel", m.buttons.learning == -1); p.forget[Buttons::wait]->onClick(); ok ("Forget", m.buttons.taught[Buttons::wait].id.isEmpty() && ! m.engine.taken[0][30]); p.teach[1]->onClick(); } ok ("closing it stops teaching", m.buttons.learning == -1);
    { SettingsPanel p (m.devices, 88, [] (int) {}); bool on = false; p.addInput (false, [&] (bool x) { on = x; }, [] {}); p.setVisible (true); p.keys.setToggleState (true, dontSendNotification); p.keys.onClick(); save (p, "settings_input.png"); ok ("the switch in Settings", on); }

    // computer keys
    std::set<char> down; m.computerKeys.isDown = [&] (int, char c) { return down.count (c) > 0; };
    std::vector<std::pair<int, bool>> sent; auto follow = [&] (bool allowed = true) { sent.clear(); m.computerKeys.follow (allowed, [&] (int n, bool d) { sent.push_back ({ n, d }); }); return sent; }; using V = std::vector<std::pair<int, bool>>;
    down = { 'A' }; ok ("A is middle C", follow() == V { { 60, true } }); ok ("held is not pressed again", follow().empty()); down = { 'A', 'X' }; follow(); ok ("X goes up an octave, once", m.computerKeys.lowest == 72 && follow().empty() && m.computerKeys.lowest == 72);
    down = {}; ok ("a key ends the note it began", follow() == V { { 60, false } }); down = { 'W' }; ok ("W is the black key", follow() == V { { 73, true } }); ok ("losing the window lets go", follow (false) == V { { 73, false } }); down = { 'Z' }; follow(); down = {}; follow(); down = { '\'' }; ok ("the last key", follow() == V { { 77, true } }); down = {}; follow();
    { std::set<int> notes, scans; for (auto& k : ComputerKeys::all()) { notes.insert (k.step); scans.insert (k.scan); } ok ("18 keys, no gaps", notes.size() == 18 && *notes.rbegin() == 17 && scans.size() == 18); bool whites = true; for (auto& k : ComputerKeys::all()) whites &= isBlackKey (60 + k.step) == (String ("WETYUOP").containsChar (k.letter)); ok ("the row of A is white, the row above black", whites);
      HKL here = GetKeyboardLayout (0); if (LOWORD (here) == 0x0409) { bool right = true; for (auto& k : ComputerKeys::all()) right &= MapVirtualKeyW (MapVirtualKeyW ((UINT) k.scan, 1), 2) == (UINT) k.letter; ok ("each place has its letter on a US keyboard", right); } }
    ok ("off at first: H is the hint", ! m.usesComputerKeys() && m.hintButton.getButtonText() == "Hint (H)" && ! m.keyPressed (KeyPress ('a')));
    m.settingsFile.setValue ("computerKeys", true); m.refresh(); ok ("on: N is, and letters are not shortcuts", m.hintButton.getButtonText() == "Hint (N)" && m.keyPressed (KeyPress ('a')) && m.keyPressed (KeyPress ('h')));
    m.openPiece ("built-in:Ode to Joy"); m.setWaiting (true); m.goTo (0); loop (400); save (m, "computer_keys.png");
    { m.hands = 1; m.goTo (0); const int first = m.engine.song.notes[*m.chord().begin()].pitch; auto x = M::noteOn (1, first, (uint8) 89); send (x); ok ("a note through the engine moves Wait for me on", m.engine.position > 0); send (M::noteOff (1, first)); ok ("and is let go", m.held.empty()); m.hands = 3; }
    m.setSize (820, 560); loop (60); save (m, "computer_keys_small.png");
    folder.deleteRecursively(); std::printf ("%d failed\n", bad); std::fflush (stdout); TerminateProcess (GetCurrentProcess(), (UINT) bad);
}
