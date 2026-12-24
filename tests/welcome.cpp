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
// "What kind of pianist are you?": what each answer sets, and the daily plans that follow.
int main()
{
    ScopedJuceInitialiser_GUI gui;
    const File out (File::getSpecialLocation (File::tempDirectory).getChildFile ("FallingNotesTestOut")); out.createDirectory();
    MainComponent m; m.devices.removeMidiInputDeviceCallback ({}, &m.engine); m.engine.volume = 0;
    m.addToDesktop (ComponentPeer::windowIsTemporary); m.setTopLeftPosition (40, 40); m.setVisible (true);
    auto loop = [] (int ms) { const auto end = GetTickCount64() + ms; MSG g; while (GetTickCount64() < end) { while (GetTickCount64() < end && PeekMessageW (&g, nullptr, 0, 0, PM_REMOVE)) { TranslateMessage (&g); DispatchMessageW (&g); } MsgWaitForMultipleObjects (0, nullptr, FALSE, 1, QS_ALLINPUT); } };
    auto shot = [&] (const String& n) { auto i = m.createComponentSnapshot (m.getLocalBounds()); File f = out.getChildFile (n); f.deleteFile(); FileOutputStream o (f); PNGImageFormat().writeImageToStream (i, o); };
    int bad = 0; auto ok = [&] (const String& n, bool b) { bad += ! b; std::printf ("%s  %s\n", b ? "PASS" : "FAIL", n.toRawUTF8()); std::fflush (stdout); };
    const File folder = m.settingsFile.getFile().getSiblingFile ("progress"); if (! folder.getFullPathName().contains ("Falling Notes Test")) return 9;
    folder.deleteRecursively(); m.settingsFile.clear(); m.setTheme ("Aurora");

    ok ("not shown by itself in tests", m.welcome == nullptr);
    m.waitAtStart(); ok ("Wait for me is on without an answer", m.waiting);
    m.welcomeAtStart(); loop (60); ok ("asked the first time", m.welcome != nullptr && m.hasPanel()); shot ("welcome.png");
    for (auto [w, h] : { std::pair<int, int> { 820, 560 }, { 1200, 720 } }) { m.setSize (w, h); loop (40); auto& p = *m.welcome; bool fits = p.getLocalBounds().contains (p.skip.getBounds()) && p.heading.getY() >= 0; for (int i = 0; i < p.choices.size(); ++i) fits &= p.getLocalBounds().contains (p.choices[i]->getBounds()) && (i == 0 || p.choices[i]->getY() >= p.choices[i - 1]->getBottom()) && p.choices[i]->getBottom() <= p.skip.getY(); ok ("fits at " + String (w), fits); if (w == 820) shot ("welcome_small.png"); }
    m.keyPressed (KeyPress (KeyPress::spaceKey)); ok ("Space does not start the song behind it", m.welcome != nullptr && ! m.isGoing());
    m.settingsFile.setValue ("planMinutes", 30); m.keyPressed (KeyPress (KeyPress::escapeKey)); ok ("Escape keeps everything", m.welcome == nullptr && m.settingsFile.getIntValue ("planMinutes") == 30 && m.planOff().empty() && m.skill() == nullptr);
    m.welcomeAtStart(); ok ("and it does not ask again", m.welcome == nullptr);
    m.settingsFile.clear();

    { bool known = true; std::set<String> topics; for (auto& t : Plan::topics()) topics.insert (t.id); for (auto& s : Skill::all()) for (auto& t : s.off) { known &= topics.count (t) == 1; if (topics.count (t) == 0) std::printf ("      unknown: %s\n", t.toRawUTF8()); } ok ("every topic turned off exists", known); }

    std::map<String, String> topics; for (auto& e : MainComponent::catalogue().exercises) topics[e.id] = e.topic;
    auto topicOf = [&] (const Plan::Choice& p) { return topics.count (p.id) ? topics[p.id] : p.id; };
    const char* level[] = { "Beginner", "Beginner", "Medium", "Hard" };
    for (int i = 0; i < 4; ++i)
    {
        const auto& s = Skill::all()[(size_t) i];
        folder.deleteRecursively();
        m.showWelcome(); m.welcome->choices[i]->onClick(); loop (60);
        ok (String (s.name) + ": settings", m.welcome == nullptr && ! m.hasPanel() && m.skill() == &s && m.waiting == s.wait && m.showHands.getToggleState() == s.hands && m.fingers.getToggleState() == s.fingers
            && m.settingsFile.getIntValue ("planMinutes") == s.minutes && m.planOff().size() == s.off.size());
        m.waitAtStart(); ok ("  Wait for me the same at the next start", m.waiting == s.wait);
        const auto plan = m.makePlan();
        bool allowed = true, octaves = true, song = false, right = true;
        for (auto& item : plan.items) for (auto& p : item.choices)
        {
            std::printf ("      %s | %s\n", p.title.toRawUTF8(), p.reason.toRawUTF8());
            allowed &= m.planOff().count (topicOf (p)) == 0;
            if (p.id.startsWith ("scale:") || p.id.startsWith ("arpeggio:")) octaves &= p.id.contains (s.octaves == 2 ? "2 octaves" : "1 octave");
            if (item.kind == Plan::newSong) { for (auto& b : builtInSongs()) if (p.id == "built-in:" + String (b.name)) song |= String (b.level) == level[i]; right &= (p.hands == 1) == s.rightHandFirst; }
        }
        ok ("  nothing in the plan it should leave out", allowed && plan.items.size() >= 3);
        ok ("  scales over the right number of octaves", octaves);
        ok ("  the new song is " + String (level[i]) + (s.rightHandFirst ? ", right hand first" : ""), song && right);
        if (s.richFirst) { bool rich = false; for (auto& item : plan.items) for (auto& p : item.choices) { const auto t = topicOf (p); rich |= t == "Melodic minor scales" || t == "7th chords" || t == "9th chords"; }; ok ("  7ths, 9ths or melodic minor to begin with", rich); }
        m.openEar (0); ok ("  ear training starts at level " + String (s.earLevel), m.earProgress.fading[3].level == s.earLevel); m.closeProgress();
        m.showPlan(); loop (50); shot ("welcome_plan_" + String (s.id) + ".png"); m.closeProgress();
    }

    // what you have shown you can play counts for more than the answer
    { folder.deleteRecursively(); m.useSkill (*Skill::find ("new")); SongProgress s; for (auto& b : builtInSongs()) if (String (b.level) == "Hard") { s.id = "built-in:" + String (b.name); break; } Performance p; p.when = Time::currentTimeMillis(); p.total = 100; p.correct = 95; s.runs = { p }; s.seconds = 100; m.store.save (s); String at; for (auto& item : m.makePlan().items) if (item.kind == Plan::newSong) for (auto& b : builtInSongs()) if (item.now().id == "built-in:" + String (b.name)) at = b.level; ok ("a new player who plays a Hard song well gets harder songs (" + at + ")", at == "Hard" || at == "Expert"); }
    { m.showWelcome(); loop (40); shot ("welcome_again.png"); ok ("asked again: the answer from before is marked", m.welcome->choices[0]->now && ! m.welcome->choices[1]->now); m.keyPressed (KeyPress (KeyPress::escapeKey)); ok ("leaving it keeps the answer", m.skill() == &Skill::all()[0]); }
    m.progressChanged = false; folder.deleteRecursively(); m.settingsFile.clear();
    std::printf ("%d failed\n", bad); std::fflush (stdout); TerminateProcess (GetCurrentProcess(), (UINT) (bad != 0));
}
