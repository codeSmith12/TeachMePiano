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
// Your own notes about each song.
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
    m.settingsFile.clear(); m.setSize (1100, 700);
    auto type = [&] (const String& s) { for (auto c : s) { auto* f = Component::getCurrentlyFocusedComponent(); if (f == nullptr) f = &m.notes.editor; m.getPeer()->handleKeyPress (c == ' ' ? KeyPress::spaceKey : (int) c, c); } };
    auto lit = [&] { loop (60); return m.notesButton.getToggleState(); };

    m.openPiece ("built-in:Ode to Joy"); ok ("nothing yet", m.progress.notes.isEmpty() && ! lit() && ! m.notes.isVisible());
    m.notesButton.onClick(); loop (60); shot ("notes_empty.png"); ok ("opens, ready to type", m.notes.isVisible() && m.notes.isTyping());
    const double at = m.engine.position; const int hands = m.hands; const bool was = m.engine.playing;
    type ("Watch the left hand here"); loop (30); ok ("typing goes into the notes only", m.progress.notes == "Watch the left hand here" && m.engine.position == at && m.hands == hands && m.engine.playing == was && lit());
    m.getPeer()->handleKeyPress (KeyPress (KeyPress::leftKey)); ok ("arrows stay in the text", m.engine.position == at);
    ok ("shortcuts do not get through", m.notes.keyPressed (KeyPress ('z', ModifierKeys::commandModifier, 0)) && m.notes.keyPressed (KeyPress (KeyPress::spaceKey)) && ! m.notes.keyPressed (KeyPress (KeyPress::F4Key, ModifierKeys::altModifier, 0)));
    const String text = String::fromUTF8 ("Bar 5: thumb under\n\n\"slowly\" \\ caf\xc3\xa9"); m.notes.editor.setText (text); loop (20);
    m.grabKeyboardFocus(); loop (30); ok ("saved when you leave the text, still open", m.store.load ("built-in:Ode to Joy").notes == text && m.notes.isVisible() && ! m.notes.isTyping());

    { MouseWheelDetails w {}; w.deltaY = 0.5f; m.notes.mouseWheelMove (MouseEvent (Desktop::getInstance().getMainMouseSource(), {}, {}, 0, 0, 0, 0, 0, &m.notes, &m.notes, {}, {}, {}, 1, false), w); ok ("the wheel does not move the song", m.engine.position == at); }
    m.setWaiting (false); m.settingsFile.setValue ("startMode", "now"); m.keyPressed (KeyPress (KeyPress::spaceKey)); loop (100); ok ("plays while they are open", m.engine.playing && m.notes.isVisible()); shot ("notes_text.png"); m.togglePlay();

    m.openPiece ("built-in:Hot Cross Buns"); ok ("another song has its own", m.notes.isVisible() && m.notes.editor.getText().isEmpty() && m.progress.notes.isEmpty() && ! lit());
    m.notes.editor.undo(); ok ("undo does not bring back the other song's", m.notes.editor.getText().isEmpty());
    m.notes.editor.setText ("Bun"); loop (20); m.notes.editor.moveCaretToEnd(); m.notes.editor.insertTextAtCaret ("s"); m.openPiece ("built-in:Ode to Joy"); ok ("and they come back", m.notes.editor.getText() == text && m.store.load ("built-in:Hot Cross Buns").notes == "Buns" && lit());
    ok ("a renamed song keeps them", m.store.rename ("built-in:Hot Cross Buns", "Buns two", {}, false) && m.store.load ("Buns two").notes == "Buns");
    m.loadScale ("C major"); ok ("exercises too", m.notes.editor.getText().isEmpty()); m.openPiece ("built-in:Ode to Joy");

    m.notes.setTopLeftPosition (740, 440); m.setSize (860, 560); loop (30); ok ("stays inside a smaller window", m.getLocalBounds().contains (m.notes.getBounds())); m.closeNotes(); m.openNotes(); loop (60); shot ("notes_small.png");
    { const auto r = m.notes.getBounds().translated (120, 0); m.notes.setBounds (r); m.notes.moved = true; m.closeNotes(); m.openNotes(); ok ("opens again where you put it", m.notes.getBounds() == r); }
    m.setTheme ("Sakura"); loop (60); shot ("notes_theme.png");
    m.getPeer()->handleKeyPress (KeyPress (KeyPress::escapeKey)); loop (20); ok ("Escape closes", ! m.notes.isVisible() && m.progress.notes == text);
    m.notesButton.onClick(); m.notes.editor.setText ({}); loop (20); m.notesButton.onClick(); ok ("emptied: gone, and the button is plain", ! m.notes.isVisible() && m.store.load ("built-in:Ode to Joy").notes.isEmpty() && ! lit());
    m.progressChanged = false; folder.deleteRecursively(); std::printf ("%d failed\n", bad); std::fflush (stdout); TerminateProcess (GetCurrentProcess(), (UINT) bad);
}
