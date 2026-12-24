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

    // written out by hand, not worked out by the code
    auto text = [] (const String& name)
    {
        String r;
        for (auto& c : ChordExercise::all()) if (c.name() == name) for (auto& t : c.chords())
        {
            r << (r.isEmpty() ? "" : " | ") << t.name() << " =";
            for (int p : t.notes) r << " " << MidiMessage::getMidiNoteName (p, true, true, 4);
        }
        return r;
    };
    auto want = [&] (const char* name, const char* notes) { const auto got = text (name); ok (name, got == notes); if (got != notes) std::printf ("      %s\n", got.toRawUTF8()); };
    want ("C major chord, inversions", "C = C4 E4 G4 | C/E = E4 G4 C5 | C/G = G4 C5 E5 | C = C5 E5 G5 | C/G = G4 C5 E5 | C/E = E4 G4 C5 | C = C4 E4 G4");
    want ("A minor chord, inversions", "Am = A3 C4 E4 | Am/C = C4 E4 A4 | Am/E = E4 A4 C5 | Am = A4 C5 E5 | Am/E = E4 A4 C5 | Am/C = C4 E4 A4 | Am = A3 C4 E4");
    want ("C major chords, I-IV-V-I", "C = C4 E4 G4 | F/C = C4 F4 A4 | G/B = B3 D4 G4 | C = C4 E4 G4");
    want ("A minor chords, i-iv-V-i", "Am = A3 C4 E4 | Dm/A = A3 D4 F4 | E/G# = G#3 B3 E4 | Am = A3 C4 E4");
    want ("G major chords, I-V-vi-IV", "G = G3 B3 D4 | D/F# = F#3 A3 D4 | Em = E3 G3 B3 | C/E = E3 G3 C4 | G = G3 B3 D4");
    want ("Eb major chords, I-IV-V-I", "Eb = D#4 G4 A#4 | Ab/Eb = D#4 G#4 C5 | Bb/D = D4 F4 A#4 | Eb = D#4 G4 A#4");
    want ("Gb major chords, I-IV-V-I", "Gb = F#4 A#4 C#5 | Cb/Gb = F#4 B4 D#5 | Db/F = F4 G#4 C#5 | Gb = F#4 A#4 C#5");
    want ("G# minor chords, i-iv-V-i", "G#m = G#3 B3 D#4 | C#m/G# = G#3 C#4 E4 | D#/F## = G3 A#3 D#4 | G#m = G#3 B3 D#4");

    want ("C7 chord, inversions", "C7 = C4 E4 G4 A#4 | C7/E = E4 G4 A#4 C5 | C7/G = G4 A#4 C5 E5 | C7/Bb = A#4 C5 E5 G5 | C7 = C5 E5 G5 A#5 | C7/Bb = A#4 C5 E5 G5 | C7/G = G4 A#4 C5 E5 | C7/E = E4 G4 A#4 C5 | C7 = C4 E4 G4 A#4");
    want ("C major chords, ii7-V7-Imaj7", "Dm7 = D4 F4 A4 C5 | G7/D = D4 F4 G4 B4 | Cmaj7 = C4 E4 G4 B4");
    want ("Ab major chords, ii7-V7-Imaj7", "Bbm7 = A#3 C#4 F4 G#4 | Eb7/Bb = A#3 C#4 D#4 G4 | Abmaj7 = G#3 C4 D#4 G4");
    want ("Bdim7 chord, inversions", "Bdim7 = B3 D4 F4 G#4 | Bdim7/D = D4 F4 G#4 B4 | Bdim7/F = F4 G#4 B4 D5 | Bdim7/Ab = G#4 B4 D5 F5 | Bdim7 = B4 D5 F5 G#5 | Bdim7/Ab = G#4 B4 D5 F5 | Bdim7/F = F4 G#4 B4 D5 | Bdim7/D = D4 F4 G#4 B4 | Bdim7 = B3 D4 F4 G#4");
    want ("C9 chord, root in the left hand", "C9 = E4 G4 A#4 D5 | C9 = G4 A#4 D5 E5 | C9 = A#4 D5 E5 G5 | C9 = D5 E5 G5 A#5 | C9 = E5 G5 A#5 D6 | C9 = D5 E5 G5 A#5 | C9 = A#4 D5 E5 G5 | C9 = G4 A#4 D5 E5 | C9 = E4 G4 A#4 D5");
    want ("C major chords, ii9-V9-Imaj9", "Dm9 = F4 A4 C5 E5 | G9 = F4 A4 B4 D5 | Cmaj9 = E4 G4 B4 D5");
    { auto left = [] (const char* name) { String r; for (auto& c : ChordExercise::all()) if (c.name() == name) for (auto& n : c.song().notes) if (n.hand == 1) r << MidiMessage::getMidiNoteName (n.pitch, true, true, 4) << ":" << n.finger << " "; return r.trim(); };
      ok ("9ths: the left hand has the roots", left ("C major chords, ii9-V9-Imaj9") == "D3:1 G2:5 C3:2" && left ("Am9 chord, root in the left hand") == "A2:5 A2:5 A2:5 A2:5 A2:5 A2:5 A2:5 A2:5 A2:5"); }
    ok ("7ths are spelled right", text ("Amaj7 chord, inversions").contains ("Amaj7/G#") && text ("Gb7 chord, inversions").contains ("Gb7/Fb") && text ("F#m7 chord, inversions").contains ("F#m7/E") && text ("Dbmaj7 chord, inversions").contains ("Dbmaj7/C"));

    std::set<String> names; bool range = true, kept = true, fits = true, inKey = true, hugs = true, spelled = true;
    for (auto& c : ChordExercise::all())
    {
        names.insert (c.name());
        const auto s = c.song(); const auto ts = c.chords();
        fits &= s.length == (c.kind == ChordExercise::pop || c.seventh != 0 ? 20 : 16) && s.notes.size() == ts.size() * (c.ninth ? 5 : 2 * (c.seventh != 0 || c.kind == ChordExercise::jazz ? 4 : 3)) && s.chordNames.size() == ts.size() && ! s.guessedHands;
        std::set<int> scale; for (int d : { 0, 2, 4, 5, 7, 9, 11 }) scale.insert ((((d + 7 * (c.fifths - (c.minor ? 3 : 0))) % 12) + 12) % 12);
        for (auto& n : s.notes) { range &= n.pitch >= 36 && n.pitch <= 96; kept &= n.finger == n.printed && n.finger > 0; }
        for (size_t i = 0; i < ts.size(); ++i)
        {
            spelled &= ((ts[i].fifths * 7 - ts[i].root) % 12) == 0;
            for (int p : ts[i].notes) inKey &= c.seventh == 9 || scale.count (p % 12) > 0 || (c.seventh == 10 && ! c.minor && (p - c.pitch + 24) % 12 == 10) || (c.minor && (p - c.pitch + 24) % 12 == 11);     // the raised 7th
            if (i > 0 && c.kind != ChordExercise::inversions) for (size_t k = 0; k < ts[i].notes.size(); ++k) hugs &= std::abs (ts[i].notes[k] - ts[i - 1].notes[k]) <= 4;
        }
    }
    ok ("168 exercises, all with different names", names.size() == 168 && ChordExercise::all().size() == 168);
    { bool apart = true; for (auto& c : ChordExercise::all()) if (c.ninth) { const auto s = c.song(); for (auto& n : s.notes) if (n.hand == 0) for (auto& l : s.notes) if (l.hand == 1 && std::abs (l.start - n.start) < 0.01) apart &= l.pitch < n.pitch; for (auto& t : c.chords()) apart &= t.notes.back() - t.notes.front() <= 11; } ok ("9ths: the hands stay apart, and the right hand never has more than a 7th to reach", apart); }
    ok ("right length, every chord has a name", fits); ok ("fits 61 keys", range); ok ("the app shows the given fingers", kept);
    ok ("only notes of the key", inKey); ok ("names match the notes", spelled); ok ("progressions hardly move the hand", hugs);

    // in the window
    m.setTheme ("Aurora"); m.showScales(); loop (100); ok ("opens with scales", m.kindButtons[0]->getToggleState() && m.scaleOctaves->isVisible() && m.scaleList->list.getNumRows() == 48);
    m.kindButtons[2]->onClick(); loop (100); ok ("switches to chords", m.kindButtons[2]->getToggleState() && ! m.scaleOctaves->isVisible() && m.scaleList->list.getNumRows() == 168);
    save (m.scaleList->list.createComponentSnapshot (m.scaleList->list.getLocalBounds()), "ch_list.png");
    ok ("three rows at the top, in any window", m.stripBottom == 130 && m.scales.getBottom() < m.speed.getY() && m.speed.getBottom() < m.songBar().getY());
    m.scaleList->list.onChoose ("C major chord, inversions"); loop (150); ok ("opens", m.engine.song.name == "C major chord, inversions" && ! m.scaleList->isVisible() && m.isExercise()); shot ("ch_inv.png");
    m.scaleList->list.onChoose ("Ab major chords, I-V-vi-IV"); loop (150); shot ("ch_pop.png");

    // a whole run in Wait for me
    m.loadChords ("C major chords, I-IV-V-I"); m.hands = 3; m.setWaiting (true);
    for (int i = 0; i < 20 && m.card == nullptr; ++i) { std::set<int> p; for (auto n : m.chord()) p.insert (m.engine.song.notes[n].pitch); for (int k : p) m.key (k, true, 0); for (int k : p) m.key (k, false, 0); }
    loop (100); ok ("played through and marked", m.card != nullptr && m.progress.runs.size() == 1 && m.progress.runs[0].percent() == 100 && m.progress.id == "chord:C major chords, I-IV-V-I"); shot ("ch_card.png"); m.closeCard();
    m.setWaiting (false);

    // the number of the chord you press
    auto press = [&] (std::vector<int> ps) { while (! m.held.empty()) m.key (m.held.begin()->first, false, 0); for (int p : ps) m.key (p, true, 0); };
    auto shows = [&] (const char* numeral, const char* name, const char* detail) { return m.chordHeld && m.chordPlayed.numeral == numeral && m.chordPlayed.name == name && m.chordPlayed.detail == detail; };
    m.loadChords ("C major chords, I-V-vi-IV"); loop (40); ok ("no badge until you play", m.badge.isEmpty());
    { String all; for (auto& c : m.engine.song.chordNames) all << c.numeral << " "; ok ("numerals of I-V-vi-IV", all == "I V vi IV I "); }
    press ({ 60, 64, 67 }); ok ("I", shows ("I", "C", "1st chord of C major"));
    press ({ 59, 62, 67 }); ok ("V", shows ("V", "G/B", "5th chord of C major"));
    press ({ 57, 60, 64 }); ok ("vi", shows ("vi", "Am", "6th chord of C major")); loop (500); shot ("ch_badge.png");
    press ({ 45, 48, 53, 57, 60, 65 }); ok ("IV with both hands", shows ("IV", "F/A", "4th chord of C major"));
    m.key (65, false, 0); ok ("stays lit while the chord is still whole", m.chordHeld); press ({}); loop (40); ok ("stays, dimmed, after letting go", ! m.chordHeld && m.chordPlayed.numeral == "IV" && ! m.badge.isEmpty());
    press ({ 60, 63, 67 }); ok ("another chord is not named", ! m.chordHeld && m.chordPlayed.numeral == "IV");
    press ({}); m.loadChords ("A minor chords, i-iv-V-i"); { String all; for (auto& c : m.engine.song.chordNames) all << c.numeral << " "; ok ("numerals of i-iv-V-i", all == "i iv V i "); }
    m.loadChords ("C major chord, inversions"); press ({ 64, 67, 72 }); ok ("inversions are told apart", shows ("", "C/E", "1st inversion")); press ({ 67, 72, 76 }); ok ("2nd inversion", shows ("", "C/G", "2nd inversion")); press ({});
    m.loadChords ("C major chords, I-IV-V-I"); m.setWaiting (true); press ({ 48, 52, 55, 60, 64, 67 }); ok ("Wait for me: moves on and still shows the I you hit", m.engine.position == 4 && shows ("I", "C", "1st chord of C major")); loop (500); shot ("ch_badge_wait.png"); press ({}); m.setWaiting (false);
    m.settingsFile.setValue ("startMode", "keys"); m.loadChords ("C major chords, I-IV-V-I"); m.startPlaying(); press ({ 48, 52, 55, 60, 64, 67 }); ok ("Play: the first chord shows too", m.engine.playing && m.chordHeld); m.togglePlay(); press ({}); m.settingsFile.setValue ("startMode", "now");
    { bool clear = true; for (int keys : { 88, 61 }) { m.settingsFile.setValue ("keys", keys); for (auto& c : ChordExercise::all()) { m.loadChords (c.name()); m.chordPlayed = m.engine.song.chordNames[0]; for (auto& n : m.engine.song.chordNames) { m.engine.seek (n.start); m.createComponentSnapshot (m.getLocalBounds(), true, 0.25f); for (auto& s : m.shown) clear &= ! s.first.expanded (1, 0).intersects (m.badge); } } if (keys == 61) { m.loadChords ("Gb major chord, inversions"); m.engine.seek (6); press ({ 78, 82, 85 }); loop (500); shot ("ch_badge_61.png"); press ({}); } } m.settingsFile.removeValue ("keys"); ok ("never covers a note, with 88 or 61 keys", clear); }

    m.loadChords ("C major chords, ii7-V7-Imaj7"); { String all; for (auto& c : m.engine.song.chordNames) all << c.numeral << " "; ok ("numerals of ii7-V7-Imaj7", all == "ii7 V7 Imaj7 "); }
    press ({ 62, 65, 69, 72 }); ok ("ii7", shows ("ii7", "Dm7", "2nd chord of C major")); press ({ 62, 65, 69 }); ok ("not without its 7th", ! m.chordHeld); press ({ 60, 64, 67, 71 }); ok ("Imaj7", shows ("Imaj7", "Cmaj7", "1st chord of C major")); m.engine.seek (8); loop (500); shot ("ch_jazz.png");
    press ({}); m.loadChords ("Bbmaj7 chord, inversions"); press ({ 69, 70, 74, 77 }); ok ("3rd inversion", shows ("", "Bbmaj7/A", "3rd inversion")); m.engine.seek (6); loop (500); shot ("ch_7inv.png"); press ({});

    m.loadChords ("C9 chord, root in the left hand"); m.hands = 3; m.engine.seek (2); press ({ 48, 67, 70, 74, 76 }); ok ("9th: tells its positions apart", shows ("", "C9", "5th at the bottom")); press ({ 48, 64, 67, 70, 74 }); ok ("and the first", shows ("", "C9", "3rd at the bottom")); loop (500); shot ("ch_9.png");
    press ({ 64, 67, 70, 74 }); ok ("not without its root", ! m.chordHeld); m.hands = 1; press ({}); press ({ 70, 74, 76, 79 }); ok ("unless you practice the right hand only", shows ("", "C9", "7th at the bottom")); m.hands = 3; press ({});
    m.loadChords ("C major chords, ii9-V9-Imaj9"); { String all; for (auto& c : m.engine.song.chordNames) all << c.numeral << " "; ok ("numerals of ii9-V9-Imaj9", all == "ii9 V9 Imaj9 "); } press ({ 43, 65, 69, 71, 74 }); ok ("V9", shows ("V9", "G9", "5th chord of C major")); loop (500); shot ("ch_jazz9.png"); press ({});

    // from memory: two different progressions must look the same when everything is hidden
    std::vector<Image> im;
    for (auto* n : { "C major chords, I-IV-V-I", "Eb major chords, I-IV-V-I" })
    {
        m.loadChords (n); m.setLevel (5);
        for (double at : { 0.0, 5.0 }) { m.engine.seek (at); loop (300); m.fireworks.clear(); m.sparks.clear(); m.smoke.clear(); im.push_back (m.createComponentSnapshot (m.getLocalBounds().withTrimmedTop (m.stripBottom))); }
    }
    bool same = true; for (int i = 0; i < 2; ++i) for (int y = 0; y < im[0].getHeight(); ++y) for (int x = 0; x < im[0].getWidth(); ++x) same &= im[(size_t) i].getPixelAt (x, y) == im[(size_t) i + 2].getPixelAt (x, y);
    ok ("level 5 gives nothing away, not even the name", same);
    folder.deleteRecursively(); std::printf ("%d failed\n", bad); std::fflush (stdout); TerminateProcess (GetCurrentProcess(), (UINT) bad);
}
