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
 int bad = 0; auto ok = [&] (const char* n, bool b) { bad += ! b; std::printf ("%s  %s\n", b ? "PASS" : "FAIL", n); std::fflush (stdout); };
 if (! m.settingsFile.getFile().getFullPathName().contains ("Falling Notes Test")) return 9; for (auto* k : { "piano", "reverb-bright", "reverb-dark", "reverb-felt" }) m.settingsFile.removeValue (k);
 ok ("plain tone before a piano is chosen", ! m.engine.hasPiano() && ! m.pianoWindow.isEnabled());
 m.tryPiano(); ok ("--test does not remember it", m.pianoFile.isEmpty() && ! m.settingsFile.containsKey ("piano"));
 const auto t0 = GetTickCount64(); while (! m.engine.hasPiano() && GetTickCount64() - t0 < 8000) loop (5); std::printf ("ready after %d ms\n", (int) (GetTickCount64() - t0)); ok ("recordings load", m.engine.hasPiano());
 m.reopenPiano(); ok ("first start uses the bright grand", String (m.builtInPiano->id) == "built-in:bright" && m.settingsFile.getValue ("piano") == "built-in:bright" && m.pianoWindow.isEnabled());
 m.choosePlugin(); loop (200); { auto& l = m.pianoList->list; ok ("listed first", l.all.size() >= 3 && l.all[0].name == "Bright grand" && l.all[1].name == "Dark grand" && l.all[2].name == "Soft felt"); l.onChoose ("built-in:dark"); } loop (200);
 ok ("choosing one opens its panel", m.pianoPanel != nullptr && m.pianoPanel->isVisible() && ! m.pianoList->isVisible() && String (m.builtInPiano->id) == "built-in:dark" && std::abs (m.pianoPanel->panel.reverb.getValue() - 35) < 0.1);
 { auto& p = m.pianoPanel->panel; auto i = p.createComponentSnapshot (p.getLocalBounds()); File f = out.getChildFile ("grand.png"); f.deleteFile(); FileOutputStream o (f); PNGImageFormat().writeImageToStream (i, o);
   p.reverb.setValue (80, sendNotificationSync); ok ("reverb is saved", std::abs (m.reverbOf (*m.builtInPiano) - 0.8f) < 0.001f); p.buttons[2]->onClick(); ok ("each has its own reverb", std::abs (p.reverb.getValue() - 45) < 0.1 && String (m.builtInPiano->id) == "built-in:felt"); p.buttons[1]->onClick(); ok ("and it comes back", std::abs (p.reverb.getValue() - 80) < 0.1); }
 m.pianoPanel->closeButtonPressed(); ok ("closes", ! m.pianoPanel->isVisible()); m.showPluginEditor(); ok ("Piano panel opens it", m.pianoPanel->isVisible()); m.pianoPanel->setVisible (false);
 m.reopenPiano(); ok ("the last one is reopened", String (m.builtInPiano->id) == "built-in:dark");
 m.settingsFile.setValue ("piano", "C:/no such folder/Gone.vst3"); m.builtInPiano = nullptr; m.reopenPiano(); { const auto t = GetTickCount64(); while (m.loadingPiano.isNotEmpty() && GetTickCount64() - t < 5000) loop (20); } loop (50); ok ("a plugin that is gone gives a built-in piano instead", m.builtInPiano != nullptr && m.loadingPiano.isEmpty()); for (int i = ModalComponentManager::getInstance()->getNumModalComponents(); --i >= 0;) ModalComponentManager::getInstance()->getModalComponent (i)->exitModalState (0);
 // the sound itself, on an engine of its own
 auto samples = m.samples.lock(); ok ("samples are shared", samples != nullptr);
 for (double rate : { 44100.0, 48000.0, 96000.0 }) for (int ch : { 1, 2 }) { Engine e; e.setPiano (samples, PianoStyle::all()[1]); e.setReverb (0); e.prepareToPlay (333, rate); auto run = [&] (double sec) { float top = 0; bool fine = true; for (int left = (int) (sec * rate); left > 0; left -= 333) { AudioBuffer<float> b (ch, 333); b.clear(); e.getNextAudioBlock (AudioSourceChannelInfo (b)); for (int c = 0; c < ch; ++c) for (int i = 0; i < 333; ++i) fine &= std::isfinite (b.getSample (c, i)); top = b.getMagnitude (0, 333); } return fine ? top : -1.0f; };
   auto send = [&] (MidiMessage x) { x.setTimeStamp (Time::getMillisecondCounterHiRes() * 0.001); e.handleIncomingMidiMessage (nullptr, x); };
   send (MidiMessage::noteOn (1, 60, 0.7f)); loop (15); run (0.1); const float on = run (0.4); send (MidiMessage::noteOff (1, 60)); loop (15); const float off = run (0.7); send (MidiMessage::controllerEvent (1, 64, 127)); send (MidiMessage::noteOn (1, 60, 0.7f)); loop (15); run (0.3); send (MidiMessage::noteOff (1, 60)); loop (15); const float held2 = run (0.5); send (MidiMessage::controllerEvent (1, 64, 0)); loop (15); const float up = run (0.7);
   ok ((String (rate) + " Hz, " + String (ch) + " ch: sounds " + String (on, 3) + ", stops " + String (off, 5) + ", pedal holds " + String (held2, 3) + ", lets go " + String (up, 5)).toRawUTF8(), on > 0.01f && off >= 0 && off < 0.001f && held2 > 0.01f && up >= 0 && up < 0.001f); }
 // pitch: count the waves of A4 at two rates
 for (double rate : { 44100.0, 96000.0 }) for (int note : { 57, 58, 59 }) { BuiltInPiano p; p.prepare (rate); p.use (samples, PianoStyle::all()[2]); const int n = (int) rate; AudioBuffer<float> b (2, n); b.clear(); MidiBuffer q; q.addEvent (MidiMessage::noteOn (1, note, 0.7f), 0); p.render (b, q, n); // strongest period by autocorrelation
   const double hz = MidiMessage::getMidiNoteInHertz (note); double best = -1e9, at = 0; auto* x = b.getReadPointer (0) + n / 4; for (int lag = (int) (rate / hz * 0.94); lag <= (int) (rate / hz * 1.06) + 1; ++lag) { double s = 0; for (int i = 0; i < n / 4; ++i) s += (double) x[i] * x[i + lag]; if (s > best) { best = s; at = lag; } } const double cents = 1200 * std::log2 (rate / at / hz); ok (("in tune: note " + String (note) + " at " + String (rate) + " Hz, " + String (cents, 0) + " cents").toRawUTF8(), std::abs (cents) < 12); }
 std::printf ("%d failed\n", bad); std::fflush (stdout); TerminateProcess (GetCurrentProcess(), (UINT) bad); }
