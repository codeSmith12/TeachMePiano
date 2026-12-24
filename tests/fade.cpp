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
 const File folder = m.settingsFile.getFile().getSiblingFile ("progress"); if (! folder.getFullPathName().contains ("Falling Notes Test")) return 9; folder.deleteRecursively(); for (auto* k : { "scaleOctaves", "autoLevel" }) m.settingsFile.removeValue (k); m.settingsFile.setValue ("startMode", "now"); m.settingsFile.setValue ("hands", true);
 // the rules alone
 { Random r (5); std::vector<double> s; for (int i = 0; i < 29; ++i) s.push_back (i * 0.5); auto n = [&] (int l) { return Fading::pick (l, s, r).size(); }; std::printf ("hidden of 29: %d %d %d %d %d\n", (int) n (1), (int) n (2), (int) n (3), (int) n (4), (int) n (5));
   ok ("how many are hidden", n (1) == 0 && n (2) == 7 && (n (3) == 14 || n (3) == 15) && n (4) == 28 && n (5) == 29); bool first = true; std::set<std::set<double>> kinds; for (int i = 0; i < 200; ++i) { auto p = Fading::pick (3, s, r); first &= p.count (0) == 0; kinds.insert (p); } ok ("first note always shown below level 5", first); ok ("gaps differ each time", kinds.size() > 195);
   Fading f; ok ("one clean run stays", f.finished (100, 0, 0) == Fading::same && f.level == 1); ok ("two go up", f.finished (96, 0, 0) == Fading::up && f.level == 2 && f.clean == 0); f.finished (100, 0, 5); ok ("a middling run starts the count again", f.finished (90, 0, 5) == Fading::same && f.clean == 0 && f.level == 2); ok ("a hint is not a failure, but not clean", f.finished (100, 1, 7) == Fading::same && f.clean == 0 && f.level == 2); ok ("a rough run goes down", f.finished (60, 0, 5) == Fading::down && f.level == 1); ok ("never below 1", f.finished (10, 0, 0) == Fading::same && f.level == 1); f.level = 5; f.finished (100, 0, 9); ok ("never above 5", f.finished (100, 0, 9) == Fading::same && f.level == 5 && f.clean == 2); ok ("many hints go down", f.finished (100, 5, 9) == Fading::down); }
 ok ("songs: off", m.levelButton.getButtonText() == "Off" && ! m.hintButton.isVisible());
 m.loadScale ("C major"); loop (100); ok ("level buttons for scales", m.levelButton.isVisible() && m.hintButton.isVisible() && m.levelButton.getButtonText() == "Level 1 of 5" && ! m.hintButton.isEnabled()); ok ("both in the Memory panel", m.levelButton.getParentComponent() == &m.memoryPopover && m.hintButton.getParentComponent() == &m.memoryPopover);
 auto midi = [&] (int p, bool on) { auto x = on ? MidiMessage::noteOn (1, p, 0.7f) : MidiMessage::noteOff (1, p); x.setTimeStamp (Time::getMillisecondCounterHiRes() * 0.001); m.engine.handleIncomingMidiMessage (nullptr, x); };
 // plays the whole scale in Wait for me, with some wrong keys first
 auto playWait = [&] (int wrongKeys) { for (int i = 0; i < 200 && m.card == nullptr; ++i) { std::set<int> p; for (auto n : m.chord()) p.insert (m.engine.song.notes[n].pitch); if (i < wrongKeys) { midi (30, true); loop (25); midi (30, false); loop (25); } for (int k : p) midi (k, true); loop (25); for (int k : p) midi (k, false); loop (25); } return m.card != nullptr; };
 m.choose (1); m.setWaiting (true);
 ok ("first clean run", playWait (0) && m.level() == 1 && m.progress.fading[1].clean == 1); loop (60); shot ("fade1.png"); m.playAgain(); ok ("second goes to level 2", playWait (0) && m.level() == 2); loop (60); shot ("fade2.png");
 m.playAgain(); loop (60); { const auto before = m.hidden; bool leak = false; for (auto& s : m.shown) leak |= m.hidden.count (m.engine.song.notes[s.second].start) > 0; ok ("level 2: 4 of 15 hidden, none drawn, in either hand", before.size() == 4 && ! leak); m.playAgain(); auto b2 = m.hidden; m.playAgain(); ok ("new gaps next time", b2 != before || m.hidden != before); }
 ok ("each choice of hands has its own level", (m.choose (3), m.level()) == 1 && m.hidden.empty() && (m.choose (1), m.level()) == 2);
 { const int h0 = (int) m.hidden.size(); m.keyPressed (KeyPress ('h')); loop (40); bool seen = false; for (auto& s : m.shown) seen |= m.hinted.count (m.engine.song.notes[s.second].start) > 0; ok ("H shows the next hidden note", m.hinted.size() == 1 && *m.hinted.begin() == *m.hidden.begin() && h0 == 4); (void) seen; ok ("run with a hint: no level change", playWait (0) && m.level() == 2 && m.progress.fading[1].clean == 0); loop (60); shot ("fade3.png"); }
 m.playAgain(); ok ("hints are gone the next time", m.hinted.empty()); ok ("a rough run goes back", playWait (14) && m.level() == 1);
 { ProgressStore st (folder); auto s = st.load ("scale:C major scale, 1 octave"); ok ("saved", s.runs.size() == 4 && s.runs[0].level == 1 && s.runs[2].level == 2 && s.fading[1].level == 1 && s.fading[3].level == 1); }
 m.setLevel (3); { ProgressStore st (folder); ok ("chosen level is saved", st.load ("scale:C major scale, 1 octave").fading[1].level == 3); } m.settingsFile.setValue ("autoLevel", false); m.playAgain(); playWait (0); m.playAgain(); playWait (0); ok ("stays put when automatic is off", m.level() == 3); m.settingsFile.setValue ("autoLevel", true);
 m.playAgain(); loop (50); shot ("fade4.png");
 // nothing gives a hidden note away: at level 5 two different scales have to look exactly the same
 m.setWaiting (false); m.choose (3);
 for (int h : { 1, 3 }) { m.choose (h); std::vector<Image> im; for (auto* n : { "C major", "Eb major" }) { m.loadScale (n); m.setLevel (5); for (double at : { 0.0, 3.3, 9.0 }) { m.engine.seek (at); m.burstsLeft = 0; loop (400); m.fireworks.clear(); m.sparks.clear(); m.smoke.clear(); im.push_back (m.createComponentSnapshot (m.getLocalBounds().withTrimmedTop (m.stripBottom))); } } bool same = true; for (int i = 0; i < 3; ++i) { auto& a = im[(size_t) i]; auto& b = im[(size_t) i + 3]; for (int y = 0; y < a.getHeight(); ++y) for (int x = 0; x < a.getWidth(); ++x) same &= a.getPixelAt (x, y) == b.getPixelAt (x, y); } ok (h == 1 ? "level 5, right hand: C and Eb look the same" : "level 5, both hands: C and Eb look the same", same); }
 shot ("fade5.png");
 m.engine.seek (0); m.speed.setValue (150); m.togglePlay(); bool quiet = true; for (int i = 0; i < 60; ++i) { loop (25); quiet &= m.sounding.empty(); } ok ("no sparks from hidden notes while playing", quiet && m.engine.playing); m.togglePlay();
 m.setLevel (4); m.engine.seek (0); loop (60); ok ("level 4 draws one moment", m.shown.size() == 2); shot ("fade6.png");
 // looping: new gaps each time around
 m.setLevel (3); m.setLoop (MainComponent::LoopMode::twoBars); auto g = m.hidden; m.togglePlay(); bool changed = false; for (int i = 0; i < 300 && ! changed; ++i) { loop (25); changed = m.hidden != g; } ok ("looping picks new gaps", changed); m.togglePlay(); m.setLoop (MainComponent::LoopMode::off);
 // playing along
 m.choose (1); m.setLevel (2); m.speed.setValue (150); m.engine.seek (0); { auto want = m.wantedNotes (0, 1e9); size_t next = 0; m.togglePlay(); const auto t = GetTickCount64(); while (m.card == nullptr && GetTickCount64() - t < 25000) { if (next < want.size() && m.engine.position >= want[next].start) { midi (want[next].pitch, true); midi (want[next].pitch, false); ++next; } loop (2); } } loop (60); ok ("playing along counts too", m.card != nullptr && m.progress.runs.back().kind == Performance::along && m.progress.runs.back().level == 2 && m.progress.fading[1].clean == 1); shot ("fade7.png");
 m.closeCard(); m.showProgress(); loop (60); shot ("fade8.png"); m.closeProgress();
 for (auto& s : builtInSongs()) if (String (s.name) == "Ode to Joy") m.loadFromLibrary (String (SongLibrary::builtIn) + s.name); loop (60); ok ("songs are not affected", m.level() == 1 && m.hidden.empty() && m.levelButton.getButtonText() == "Off");
 { ProgressStore st (folder); folder.createDirectory(); st.fileFor ("scale:G major scale, 1 octave").replaceWithText ("{\"song\":\"x\",\"seconds\":5,\"runs\":[{\"when\":1,\"kind\":1,\"hands\":3,\"speed\":1,\"total\":4,\"correct\":4,\"wrong\":0}],\"handFixes\":[]}"); m.loadScale ("G major"); ok ("files from before levels still open", m.progress.runs.size() == 1 && m.progress.runs[0].level == 1 && m.level() == 1); for (auto* bad2 : { "[]", "[1,2,3]", "[[9,9],[],[0,-4]]", "7" }) { st.fileFor ("scale:G major scale, 1 octave").replaceWithText (String ("{\"seconds\":5,\"fading\":") + bad2 + "}"); m.progressChanged = false; m.loadScale ("G major"); for (int h = 1; h < 4; ++h) if (m.progress.fading[h].level < 1 || m.progress.fading[h].level > 5) ok ("odd levels", false); } ok ("odd level data does no harm", true); }
 folder.deleteRecursively(); std::printf ("%d failed\n", bad); std::fflush (stdout); TerminateProcess (GetCurrentProcess(), (UINT) bad); }
