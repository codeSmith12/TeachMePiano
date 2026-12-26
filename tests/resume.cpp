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
// The app opens where it was closed.
int main()
{
    ScopedJuceInitialiser_GUI gui;
    int bad = 0; auto ok = [&] (const char* n, bool b) { bad += ! b; std::printf ("%s  %s\n", b ? "PASS" : "FAIL", n); std::fflush (stdout); };
    using Loop = MainComponent::LoopMode;
    // one time the app is open: started as the app does, then closed
    auto open = [] (auto&& what, bool normal = true)
    {
        auto m = std::make_unique<MainComponent>(); m->devices.removeMidiInputDeviceCallback ({}, &m->engine); m->engine.volume = 0;
        if (! m->settingsFile.getFile().getFullPathName().contains ("Falling Notes Test")) TerminateProcess (GetCurrentProcess(), 9);
        if (normal) m->reopenPlace();
        m->waitAtStart(); what (*m);
    };
    const File dir = File::getSpecialLocation (File::tempDirectory).getChildFile ("FallingNotesResume"); dir.deleteRecursively(); dir.createDirectory();
    const File mine = dir.getChildFile ("My song.mid"), left = dir.getChildFile ("Two left.mid"), right = dir.getChildFile ("Two right.mid");
    for (auto& f : { mine, left, right }) f.replaceWithData (BinaryData::OdeToJoy_mid, (size_t) BinaryData::OdeToJoy_midSize);
    const String fur = "built-in:Fur Elise (Beethoven)"; File folder;

    open ([&] (MainComponent& m) { m.settingsFile.clear(); folder = m.settingsFile.getFile().getSiblingFile ("progress"); folder.deleteRecursively(); }, false);
    open ([&] (MainComponent& m) { ok ("Clair de Lune the first time", m.progress.id == "built-in:Clair de Lune (Debussy)" && std::abs (m.engine.position - m.wantedNotes (0, 1e9).front().start) < 0.01 && m.waiting); m.openPiece (fur); m.choose (1); m.speed.setValue (70); m.goTo (30); });
    double at = 0;
    open ([&] (MainComponent& m) { at = m.engine.position; ok ("the same song, place, hand and speed", m.progress.id == fur && m.hands == 1 && at >= 30 && at < 33 && m.speed.getValue() == 70 && std::abs (m.engine.speed - 0.7) < 0.001 && m.waiting && ! m.engine.playing); m.setLoop (Loop::section); m.stepNote (1); at = m.engine.position; });
    open ([&] (MainComponent& m) { ok ("a section on a loop, and the place in it", m.loopMode == Loop::section && m.engine.isLooping() && std::abs (m.engine.position - at) < 0.03 && m.engine.getLoopStart() <= at && m.engine.getLoopEnd() > at); m.setWaiting (false); m.setLoop (Loop::twoBars); at = m.engine.getLoopStart(); m.goTo (at + 2); });
    open ([&] (MainComponent& m) { ok ("two bars, from the second one", m.loopMode == Loop::twoBars && std::abs (m.engine.getLoopStart() - at) < 0.03 && m.engine.position >= at + 1.9); m.setLoop (Loop::off); m.setWaiting (false); m.goTo (20); m.startListening(); m.engine.position = 50; });
    open ([&] (MainComponent& m) { ok ("closed while listening: where you began", m.engine.position >= 20 && m.engine.position < 23 && m.waiting && ! m.listening); m.setWaiting (false); m.goTo (m.engine.song.length); });
    open ([&] (MainComponent& m) { const double first = m.wantedNotes (0, 1e9).front().start; ok ("finished: from the first note", m.progress.id == fur && std::abs (m.engine.position - first) < 0.01); std::printf ("      at %.2f, first note %.2f\n", m.engine.position.load(), first); m.openPiece ("scale:C major scale, 1 octave"); });
    open ([&] (MainComponent& m) { ok ("an exercise", m.progress.id == "scale:C major scale, 1 octave"); m.loadSong (mine); m.goTo (8); });
    open ([&] (MainComponent& m) { ok ("your own song, never played", m.progress.id == "My song" && m.engine.position >= 8 && m.engine.position < 10 && m.progress.path == mine.getFullPathName()); m.loadHands (HandFiles (left, right)); });
    String two; open ([&] (MainComponent& m) { two = m.progress.path; ok ("one in two files", two.contains ("left") && two.contains ("right")); m.loadSong (mine); });
    open ([&] (MainComponent& m) { m.openPiece (fur); }, false);
    open ([&] (MainComponent& m) { ok ("an automated check leaves it alone", m.progress.id == "My song"); });
    mine.deleteFile();
    open ([&] (MainComponent& m) { ok ("a song that is gone: as if new, without a message", m.progress.id == "built-in:Clair de Lune (Debussy)" && std::abs (m.engine.position - m.wantedNotes (0, 1e9).front().start) < 0.01 && ModalComponentManager::getInstance()->getNumModalComponents() == 0); m.settingsFile.setValue ("lastPiece", "scale:C major scale, 1 octave"); m.settingsFile.setValue ("lastFiles", ""); m.settingsFile.setValue ("lastPlace", "x|99|-5|7|-3"); m.keepsPlace = false; });
    open ([&] (MainComponent& m) { ok ("odd settings do no harm", m.hands >= 0 && m.hands <= 3 && m.speed.getValue() >= 25 && m.loopMode == Loop::off && m.engine.position < 1); m.settingsFile.clear(); m.keepsPlace = false; });
    dir.deleteRecursively(); folder.deleteRecursively(); std::printf ("%d failed\n", bad); std::fflush (stdout); TerminateProcess (GetCurrentProcess(), (UINT) bad);
}
