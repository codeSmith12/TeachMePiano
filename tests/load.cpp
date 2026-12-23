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
struct Probe : MainComponent { int frames = 0; double spent = 0, worst = 0;
  void paint (Graphics& g) override { auto t = Time::getMillisecondCounterHiRes(); MainComponent::paint (g); t = Time::getMillisecondCounterHiRes() - t; ++frames; spent += t; worst = jmax (worst, t); } };
int main()
{
    ScopedJuceInitialiser_GUI gui;
    const File out (File::getSpecialLocation (File::tempDirectory).getChildFile ("FallingNotesTestOut")); out.createDirectory();
    Probe m; m.devices.removeMidiInputDeviceCallback ({}, &m.engine); m.settingsFile.setValue ("volume", 100); m.engine.volume = 0;
    MemoryInputStream in (BinaryData::AmazingGrace_mid, BinaryData::AmazingGrace_midSize, false); m.engine.song.load (in, "Amazing Grace"); m.makeSectionButtons();
    m.showHands.setToggleState (false, dontSendNotification);
    m.addToDesktop (ComponentPeer::windowIsTemporary); m.setTopLeftPosition (40, 40); m.setVisible (true);
    auto loop = [] (int ms) { const auto end = GetTickCount64() + ms; MSG g; while (GetTickCount64() < end) { while (GetTickCount64() < end && PeekMessageW (&g, nullptr, 0, 0, PM_REMOVE)) { TranslateMessage (&g); DispatchMessageW (&g); } MsgWaitForMultipleObjects (0, nullptr, FALSE, 1, QS_ALLINPUT); } };
    auto shot = [&] (const String& n) { auto i = m.createComponentSnapshot (m.getLocalBounds()); File f = out.getChildFile (n); f.deleteFile(); FileOutputStream o (f); PNGImageFormat().writeImageToStream (i, o); };
    loop (500);
 int bad = 0; auto ok = [&] (const char* n, bool b) { bad += ! b; std::printf ("%s  %s\n", b ? "PASS" : "FAIL", n); };
 auto screen = [&] (const String& n) { auto i = createSnapshotOfNativeWindow (m.getPeer()->getNativeHandle()); File f = out.getChildFile (n); f.deleteFile(); FileOutputStream o (f); PNGImageFormat().writeImageToStream (i, o); };
 bool ran = false, drawn = false; m.loadPlugin ("C:/none/Kontakt 8.vst3", false);
 ok ("message is up before any loading", m.loadingPiano == "Kontakt 8" && ! m.loadingDrawn); ok ("load button is off meanwhile", ! m.piano.isEnabled());
 m.startLoading = [&] { drawn = m.loadingDrawn; ran = true; screen ("load.png"); Sleep (1500); }; const auto t0 = GetTickCount64(); while (! ran && GetTickCount64() - t0 < 3000) loop (5);
 std::printf ("started after %d ms\n", (int) (GetTickCount64() - t0 - 1500)); ok ("loading starts after the message is drawn", ran && drawn);
 m.doneLoading(); loop (100); ok ("message goes away", m.loadingPiano.isEmpty() && m.piano.isEnabled());
 m.loadPlugin ("C:/none/Not There.vst3", false); loop (1500); ok ("a plugin that fails clears the message", m.loadingPiano.isEmpty() && m.piano.isEnabled() && m.startLoading == nullptr);
 m.setVisible (false); ran = false; m.loadPlugin ("C:/none/Hidden.vst3", false); m.startLoading = [&] { ran = true; }; loop (2500); ok ("still loads when the window is not drawn", ran);
 std::printf ("%d failed\n", bad); std::fflush (stdout); TerminateProcess (GetCurrentProcess(), (UINT) bad); }
