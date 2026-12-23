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
    auto ok = [] (const char* w, bool v) { std::printf ("%s  %s\n", v ? "PASS" : "FAIL", w); };
    m.showHands.setToggleState (true, dontSendNotification); loop (300);
    { const ScopedLock sl (m.engine.lock); auto& s = m.engine.song; s.notes.clear(); s.length = 32; s.guessedHands = false; const int r[4] { 72, 76, 79, 77 }, l[4] { 48, 45, 53, 55 }; for (int b = 0; b < 32; ++b) { s.notes.push_back ({ r[b % 4] + (b / 4 % 2) * 2, (double) b, 0.8, 0 }); if (b % 4 == 0) s.notes.push_back ({ l[b / 4 % 4], (double) b, 1.5, 1 }); }
      std::map<int, std::vector<std::pair<double, bool>>> mv; for (int b = 0; b < 32; b += 4) { mv[0].push_back ({ b + 0.2, true }); mv[0].push_back ({ b + 4.0, false }); } s.applyPedal (mv); s.updateFingering(); s.sections.clear(); s.prepareSections(); }
    m.setTheme ("Aurora"); m.engine.seek (0); m.engine.playing = true; m.refresh(); loop (1500); shot ("ped_1.png"); ok ("song's pedal is lit", m.engine.song.isPedalDown (m.engine.position));
    m.engine.playing = false; m.engine.seek (4.1); auto pd = MidiMessage::controllerEvent (1, 64, 127); pd.setTimeStamp (Time::getMillisecondCounterHiRes() * 0.001); m.engine.handleIncomingMidiMessage (nullptr, pd); loop (300); shot ("ped_2.png");
    m.settingsFile.setNeedsToBeSaved (false);
}
