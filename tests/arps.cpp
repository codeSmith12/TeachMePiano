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
    Probe m; m.devices.removeMidiInputDeviceCallback ({}, &m.engine); m.engine.volume = 0;
    m.addToDesktop (ComponentPeer::windowIsTemporary); m.setTopLeftPosition (40, 40); m.setVisible (true);
    auto loop = [] (int ms) { const auto end = GetTickCount64() + ms; MSG g; while (GetTickCount64() < end) { while (GetTickCount64() < end && PeekMessageW (&g, nullptr, 0, 0, PM_REMOVE)) { TranslateMessage (&g); DispatchMessageW (&g); } MsgWaitForMultipleObjects (0, nullptr, FALSE, 1, QS_ALLINPUT); } };
    auto save = [&] (const Image& i, const String& n) { File f = out.getChildFile (n); f.deleteFile(); FileOutputStream o (f); PNGImageFormat().writeImageToStream (i, o); };
    auto shot = [&] (const String& n) { save (m.createComponentSnapshot (m.getLocalBounds()), n); };
    int bad = 0; auto ok = [&] (const char* n, bool b) { bad += ! b; std::printf ("%s  %s\n", b ? "PASS" : "FAIL", n); std::fflush (stdout); };
    const File folder = m.settingsFile.getFile().getSiblingFile ("progress"); if (! folder.getFullPathName().contains ("Falling Notes Test")) return 9;
    folder.deleteRecursively(); for (auto* k : { "exercises", "scaleOctaves", "autoLevel" }) m.settingsFile.removeValue (k); m.settingsFile.setValue ("startMode", "now");

    // Two octaves going up. The fingers were typed in from Robert Kelley's chart, with the 5 at the outside where it allows one.
    struct Row { const char *keys, *right, *left; };
    const Row rows[] {
        { "C major,F major,G major,C minor,D minor,E minor,F minor,G minor,A minor,B minor,Eb minor", "1231235", "5421421" },
        { "D major,E major,A major,B major,Gb major", "1231235", "5321321" },
        { "Db major,Eb major,Ab major,C# minor,F# minor,G# minor", "2124124", "2142142" },
        { "Bb major", "2124124", "3213213" }, { "Bb minor", "2312312", "3213213" } };
    int checked = 0; bool fingers = true, notes = true, range = true, kept = true, back = true, thumbs = true, repeats = true, roles = true; std::set<String> names;
    auto find = [] (const String& name) -> const Arpeggio* { for (auto& a : Arpeggio::all()) if (a.name() == name) return &a; return nullptr; };
    for (auto& row : rows)
        for (auto& key : StringArray::fromTokens (row.keys, ",", ""))
        {
            auto* a = find (key + " arpeggio"); if (a == nullptr) { ok (key.toRawUTF8(), false); continue; }
            ++checked;
            for (int o : { 1, 2 }) for (int h : { 0, 1 })
            {
                const auto s = a->song (o); String up; std::vector<Note> v; for (auto& n : s.notes) if (n.hand == h) v.push_back (n);
                for (int i = 0; i <= 3 * o; ++i) up << v[(size_t) i].finger;
                const String full (h == 0 ? row.right : row.left);
                // one octave: the first three, then the finger that ends two octaves
                const bool same = up == (o == 2 ? full : full.substring (0, 3) + full.getLastCharacters (1));
                if (! same) std::printf ("      %s, %d octaves, hand %d: %s\n", key.toRawUTF8(), o, h, up.toRawUTF8());
                fingers &= same;
            }
        }
    ok ("all 24 are in the chart, with its fingers", checked == 24 && Arpeggio::all().size() == 72 && fingers);
    // Two octaves of the ones with a 7th, typed in. The first five rows are Fergus Black's (2 to start the right hand where he allows it);
    // the rest follow his rule: the thumb on the first white key.
    const Row sevenths[] {
        { "C7,D7,E7,F7,G7,A7,B7,Cmaj7,Dmaj7,Emaj7,Fmaj7,Gmaj7,Amaj7,Bmaj7,Cm7,Dm7,Em7,Fm7,Gm7,Am7,Bm7,Ebm7", "123412345", "543214321" },
        { "Gb7", "234123412", "432143214" }, { "Eb7,Ab7", "212341234", "214321432" }, { "Db7", "212341234", "432143214" }, { "Bb7", "212341234", "321432143" },
        { "Dbmaj7,Ebmaj7,Abmaj7,Bbmaj7", "212341234", "432143214" }, { "Gbmaj7", "234123412", "432143214" },
        { "F#m7", "212341234", "432143214" }, { "C#m7", "212341234", "432143214" }, { "G#m7", "212341234", "214321432" }, { "Bbm7", "341234123", "321432143" },
        // diminished: Fergus Black's guide to those, all twelve
        { "Cdim7,Ddim7,Edim7,Fdim7,Gdim7,Adim7,Bdim7", "123412345", "543214321" }, { "C#dim7,F#dim7", "212341234", "321432143" },
        { "A#dim7,D#dim7", "341234123", "432143214" }, { "G#dim7", "212341234", "432143214" } };
    int seen = 0; bool same7 = true;
    for (auto& row : sevenths) for (auto& key : StringArray::fromTokens (row.keys, ",", ""))
    {
        auto* a = find (key + " arpeggio"); if (a == nullptr) { ok (key.toRawUTF8(), false); continue; } ++seen;
        for (int h : { 0, 1 }) { const auto s = a->song (2); String up; for (auto& n : s.notes) if (n.hand == h && up.length() < 9) up << n.finger; if (up != (h == 0 ? row.right : row.left)) { same7 = false; std::printf ("      %s, hand %d: %s\n", key.toRawUTF8(), h, up.toRawUTF8()); } }
    }
    ok ("all 48 with a 7th have the right fingers", seen == 48 && same7);
    for (auto& a : Arpeggio::all())
    {
        names.insert (a.name());
        for (int o : { 1, 2 })
        {
            const auto s = a.song (o); const int size = a.seventh != 0 ? 4 : 3; range &= s.length == 4 * size + 4 && s.notes.size() == size_t (2 * (4 * size * o + 1)) && std::abs (s.notes.back().start + s.notes.back().length - s.length) < 0.001;
            for (int h : { 0, 1 })
            {
                std::vector<Note> v; for (auto& n : s.notes) if (n.hand == h) v.push_back (n);
                bool white = false; for (auto& n : v) white |= ! isBlackKey (n.pitch);
                for (size_t i = 0; i < v.size(); ++i)
                {
                    range &= v[i].pitch >= 36 && v[i].pitch <= 96; kept &= v[i].finger == v[i].printed; roles &= s.noteRoles.count (v[i].pitch % 12) > 0;
                    back &= v[i].pitch == v[v.size() - 1 - i].pitch && v[i].finger == v[v.size() - 1 - i].finger;
                    if (white && v[i].finger == 1 && isBlackKey (v[i].pitch)) thumbs = false;
                    if (i > 0) repeats &= v[i].finger != v[i - 1].finger;
                }
                const int root = v[0].pitch; notes &= v[1].pitch == root + (a.minor ? 3 : 4) && v[2].pitch == root + (a.seventh == 9 ? 6 : 7) && (a.seventh == 0 || v[3].pitch == root + a.seventh) && v[(size_t) size].pitch == root + 12 && v[(size_t) (size * o)].pitch == root + 12 * o;
            }
        }
    }
    ok ("names differ", names.size() == 72); ok ("root, 3rd, 5th, octave", notes); ok ("4 bars, fits 61 keys", range); ok ("the app shows the given fingers", kept); ok ("same way down as up", back);
    ok ("no thumb on a black key, unless there are no white ones", thumbs); ok ("no finger twice in a row", repeats); ok ("every note has its place in the chord", roles);

    // in the window
    m.setTheme ("Aurora"); m.showScales(); m.kindButtons[1]->onClick(); loop (100); ok ("lists arpeggios", m.kindButtons[1]->getToggleState() && m.scaleOctaves->isVisible() && m.scaleList->list.getNumRows() == 72);
    save (m.scaleList->list.createComponentSnapshot (m.scaleList->list.getLocalBounds()), "arp_list.png");
    m.scaleList->list.onChoose ("C minor arpeggio"); ok ("opens in one octave", m.engine.song.name == "C minor arpeggio, 1 octave" && m.isExercise() && m.isArpeggio());
    m.showScales(); m.scaleOctaves->onClick(); m.loadArpeggio ("C minor arpeggio"); loop (60); ok ("and in two", m.engine.song.name == "C minor arpeggio, 2 octaves" && m.badge.isEmpty());
    auto shows = [&] (const char* name, const char* detail) { return m.chordHeld && m.chordPlayed.name == name && m.chordPlayed.detail == detail; };
    auto tap = [&] (int p) { m.key (p, true, 0); const bool lit = m.chordHeld; m.key (p, false, 0); return lit; };
    m.key (60, true, 0); ok ("root", shows ("Cm", "C is the root")); m.key (60, false, 0); ok ("dims after letting go", ! m.chordHeld);
    m.key (63, true, 0); ok ("3rd, with the right name", shows ("Cm", "Eb is the 3rd")); m.key (63, false, 0); m.key (67, true, 0); ok ("5th", shows ("Cm", "G is the 5th")); m.key (67, false, 0);
    ok ("a note outside the chord is not named", ! tap (62) && m.chordPlayed.detail == "G is the 5th");

    m.loadArpeggio ("Cdim7 arpeggio"); m.key (69, true, 0); ok ("diminished 7th, with the key to find it", shows ("Cdim7", "Bbb (A) is the 7th")); loop (500); shot ("arp_dim.png"); m.key (69, false, 0);
    m.loadArpeggio ("Amaj7 arpeggio"); m.key (68, true, 0); ok ("7th", shows ("Amaj7", "G# is the 7th")); m.key (68, false, 0); m.loadArpeggio ("Dbmaj7 arpeggio"); m.engine.seek (3); m.key (72, true, 0); loop (500); shot ("arp_7.png"); m.key (72, false, 0); m.loadArpeggio ("C minor arpeggio");

    // a whole run in Wait for me
    m.hands = 3; m.goTo (0); m.setWaiting (true);
    for (int i = 0; i < 60 && m.card == nullptr; ++i)
    {
        std::set<int> p; for (auto n : m.chord()) p.insert (m.engine.song.notes[n].pitch); for (int k : p) m.key (k, true, 0);
        if (i == 4) { loop (500); shot ("arp_play.png"); }
        for (int k : p) m.key (k, false, 0);
    }
    loop (100); ok ("played through and marked", m.card != nullptr && m.progress.runs.size() == 1 && m.progress.runs[0].percent() == 100 && m.progress.id == "arpeggio:C minor arpeggio, 2 octaves"); shot ("arp_card.png"); m.closeCard(); m.setWaiting (false);

    std::vector<Image> im;
    for (auto* n : { "C major arpeggio", "Eb minor arpeggio" })
    {
        m.loadArpeggio (n); m.setLevel (5); m.engine.seek (3); loop (300); m.fireworks.clear(); m.sparks.clear(); m.smoke.clear(); im.push_back (m.createComponentSnapshot (m.getLocalBounds().withTrimmedTop (m.stripBottom)));
    }
    bool same = true; for (int y = 0; y < im[0].getHeight(); ++y) for (int x = 0; x < im[0].getWidth(); ++x) same &= im[0].getPixelAt (x, y) == im[1].getPixelAt (x, y);
    ok ("level 5 gives nothing away", same);

    bool clear = true; m.settingsFile.setValue ("keys", 61);
    for (auto& a : Arpeggio::all()) { m.loadArpeggio (a.name()); m.chordPlayed = m.engine.song.noteRoles.begin()->second; for (double at = 0; at < 16; at += 1) { m.engine.seek (at); m.createComponentSnapshot (m.getLocalBounds(), true, 0.25f); for (auto& s : m.shown) clear &= ! s.first.expanded (1, 0).intersects (m.badge); } }
    m.settingsFile.removeValue ("keys"); ok ("the badge never covers a note, with 61 keys", clear);
    folder.deleteRecursively(); std::printf ("%d failed\n", bad); std::fflush (stdout); TerminateProcess (GetCurrentProcess(), (UINT) bad);
}
