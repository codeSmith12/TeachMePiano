// Written music: names, note values, rests, ties, beams and accidentals, and pictures of it to look at.
#include <juce_audio_utils/juce_audio_utils.h>
#include <cstdio>
#define private public
#include "SheetView.h"
#include "BuiltInSongs.h"
#include "Arpeggios.h"
#undef private
using namespace juce;
int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI gui;
    int bad = 0; auto ok = [&] (const char* n, bool b) { bad += ! b; std::printf ("%s  %s\n", b ? "PASS" : "FAIL", n); };
    const File out (File::getSpecialLocation (File::tempDirectory).getChildFile ("FallingNotesTestOut")); out.createDirectory();
    auto text = [] (int pitch, int sharps) { return Sheet::text (Sheet::nameOf (pitch, sharps)); };
    ok ("names", text (60, 0) == "C4" && text (59, 0) == "B3" && text (66, 0) == "F#4" && text (70, 0) == "Bb4" && text (63, 0) == "Eb4" && text (68, 0) == "G#4" && text (66, -5) == "Gb4" && text (61, -4) == "Db4" && text (61, 3) == "C#4" && text (60, 7) == "B#3" && text (59, -7) == "Cb4" && text (21, 0) == "A0" && text (108, 0) == "C8");
    { bool good = true; static const int base[7] { 0, 2, 4, 5, 7, 9, 11 }; for (int k = -7; k <= 7; ++k) for (int p = 21; p <= 108; ++p) { const auto n = Sheet::nameOf (p, k); good &= (n.step / 7 + 1) * 12 + base[n.step % 7] + n.alter == p && (! Sheet::inKey (p, k) || n.alter == Sheet::signatureOf (n.step, k)); } ok ("every name is the right key, and those of the key need no sign", good); }

    auto song = [] (std::vector<Note> n, double bar = 4) { Song s; s.notes = std::move (n); s.beatsPerBar = bar; for (auto& x : s.notes) s.length = jmax (s.length, x.start + x.length); return s; };
    auto say = [] (const Sheet& s, int h) { String t; for (auto& i : s.items[h]) { if (i.at % s.barTicks == 0 && i.at > 0) t << "| "; t << (i.isRest() ? (i.wholeBar ? "R" : "r") : ""); for (auto& x : i.heads) t << (x.tied ? "~" : "") << (x.accidental ? "!" : "") << Sheet::text (x.name); t << ":" << (i.triplet ? "t" : "") << (1 << i.value) << String::repeatedString (".", i.dots) << (i.beam >= 0 ? "_" : "") << " "; } return t.trim(); };
    auto check = [&] (const char* n, const Sheet& s, const String& wanted, int h = 0) { const auto t = say (s, h); if (t != wanted) std::printf ("      %s\n", t.toRawUTF8()); ok (n, t == wanted); };
    check ("quarters let go early have no rests, and real rests stay", Sheet::write (song ({ { 60, 0, 0.8, 0 }, { 62, 1, 0.9, 0 }, { 64, 2, 1, 0 } })), "C4:4 D4:4 E4:4 r:4");
    check ("a hand without notes rests for whole bars", Sheet::write (song ({ { 60, 0, 4, 0 }, { 60, 4, 4, 0 } })), "R:1 | R:1", 1);
    check ("tied over the bar line", Sheet::write (song ({ { 60, 0, 3, 0 }, { 67, 3, 2, 0 }, { 60, 5, 3, 0 } })), "C4:2. G4:4 | ~G4:4 C4:2.");
    check ("eighths under one beam, half a bar at a time", Sheet::write (song ({ { 60, 0, .5, 0 }, { 62, .5, .5, 0 }, { 64, 1, .5, 0 }, { 65, 1.5, .5, 0 }, { 67, 2, 1.5, 0 }, { 65, 3.5, .5, 0 } })), "C4:8_ D4:8_ E4:8_ F4:8_ G4:4. F4:8");
    check ("triplets and sixteenths", Sheet::write (song ({ { 60, 0, .33, 0 }, { 62, .333, .33, 0 }, { 64, .667, .33, 0 }, { 60, 1, .25, 0 }, { 62, 1.25, .25, 0 }, { 64, 1.5, .5, 0 }, { 60, 2, 2, 0 } })), "C4:t8_ D4:t8_ E4:t8_ C4:16_ D4:16_ E4:8_ C4:2");
    check ("offbeats", Sheet::write (song ({ { 60, 0, .5, 0 }, { 62, .5, 1, 0 }, { 64, 1.5, .5, 0 }, { 65, 2, 2, 0 } })), "C4:8 D4:4 E4:8 F4:2");
    check ("a sign counts to the end of its bar", Sheet::write (song ({ { 60, 0, 1, 0 }, { 66, 1, 1, 0 }, { 66, 2, 1, 0 }, { 65, 3, 1, 0 }, { 66, 4, 1, 0 }, { 60, 5, 1, 0 }, { 65, 6, 1, 0 }, { 65, 7, 1, 0 }, { 59, 8, 1, 0 }, { 62, 9, 1, 0 }, { 69, 10, 1, 0 }, { 65, 11, 1, 0 } })), "C4:4 !F#4:4 F#4:4 !F4:4 | !F#4:4 C4:4 !F4:4 F4:4 | B3:4 D4:4 A4:4 F4:4");
    { auto s = song ({ { 60, 0, .5, 0 }, { 62, .5, .5, 0 }, { 64, 1, .5, 0 }, { 65, 1.5, 1.5, 0 } }, 3); s.timeBottom = 8; const auto w = Sheet::write (s); check ("6/8 has two beats", w, "C4:8_ D4:8_ E4:8_ F4:4."); ok ("and says 6/8", w.timeTop == 6 && w.timeBottom == 8); }
    { Song s = song ({ { 60, 0, 1, 0 }, { 60, 0.02, 1, 0 }, { 64, 0.03, 1, 0 }, { 67, 1.02, .97, 0 } }); check ("a chord not played quite together, and the same key only once", Sheet::write (s), "C4E4:4 G4:4 r:2"); }
    { Random r (1); std::vector<Note> n; double t = 0; for (int i = 0; i < 200; ++i) { n.push_back ({ 60 + i % 5, t, .3, 0 }); t += 0.3 + r.nextDouble(); } ok ("free playing is recognized", Sheet::write (song (n)).fit < 0.7); }

    // every built-in song and exercise: complete bars, and every note is there
    int off = 0, lost = 0;
    auto complete = [&] (const Sheet& w, const Song& s) { for (auto& list : w.items) { int at = 0; for (auto& i : list) { off += i.at != at || i.length <= 0; at += i.length; } off += at != w.bars * w.barTicks; } std::set<size_t> seen; for (auto& list : w.items) for (auto& i : list) for (auto& h : i.heads) seen.insert (h.note); lost += (int) (s.notes.size() - seen.size()); };
    static const std::map<String, int> keys { { "Ode to Joy", 0 }, { "Clair de Lune (Debussy)", -5 }, { "Maple Leaf Rag (Joplin)", -4 }, { "Black Key Etude, Op. 10 No. 5 (Chopin)", -6 } };
    for (auto& b : builtInSongs()) { MemoryInputStream in (b.data, (size_t) b.size, false); Song s; s.load (in, b.name); const int before = lost; const auto w = Sheet::write (s); complete (w, s); std::printf ("      %-42s key %+d  %d/%d  fits %.2f  %d the same as another\n", b.name, w.sharps, w.timeTop, w.timeBottom, w.fit, lost - before); if (keys.count (b.name)) ok (b.name, w.sharps == keys.at (b.name)); if (String (b.level) == "Beginner") ok ("  a beginner song fits, with nothing lost", w.fit == 1 && lost == before); }
    std::printf ("      %d gaps\n", off); ok ("bars are always full", off == 0);
    for (auto& s : Scale::all()) for (int o : { 1, 2 }) { const auto x = s.song (o); const auto w = Sheet::write (x); complete (w, x); if (w.sharps != s.key.sharps) { ok (s.name().toRawUTF8(), false); } } for (auto& c : ChordExercise::all()) complete (Sheet::write (c.song()), c.song()); for (auto& a : Arpeggio::all()) complete (Sheet::write (a.song (2)), a.song (2)); ok ("exercises too, scales in their own key", off == 0);

    // pictures
    const auto& theme = Theme::all()[0];
    auto draw = [&] (const Song& s, const String& name, int w, int h, bool many, double beat) { Image i (Image::RGB, w, h, true, SoftwareImageType()); { SongSheet sheet; Graphics g (i); g.fillAll (theme.back); std::vector<size_t> now; for (size_t k = 0; k < s.notes.size(); ++k) if (std::abs (s.notes[k].start - beat) < 0.02) now.push_back (k);
        const SheetView::Look look { theme.dimText, theme.back, Colours::white, [&] (size_t n) { return theme.hand[s.notes[n].hand][0]; } }; const double t = Time::getMillisecondCounterHiRes(); sheet.draw (g, i.getBounds().toFloat(), s, beat, many, now, 1, look); const double t2 = Time::getMillisecondCounterHiRes(); const double all = s.length; double turn = 0; int turns = 0; for (double b = 0; b < all; b += 0.5) { const auto was = sheet.drawnFrom; const double a = Time::getMillisecondCounterHiRes(); sheet.draw (g, i.getBounds().toFloat(), s, b, many, now, 1, look); if (sheet.drawnFrom != was) { turn = jmax (turn, Time::getMillisecondCounterHiRes() - a); ++turns; } } std::printf ("      %d turns, %.1f ms at most\n", turns, turn); g.fillAll (theme.back); for (int k = 0; k < 1; ++k) sheet.draw (g, i.getBounds().toFloat(), s, beat, many, now, 1, look); std::printf ("      %s: first %.1f ms, then %.2f ms\n", name.toRawUTF8(), t2 - t, (Time::getMillisecondCounterHiRes() - t2) / 1); }
        const File f = out.getChildFile ("sheet_" + name + ".png"); f.deleteFile(); FileOutputStream o (f); PNGImageFormat().writeImageToStream (i, o); };
    auto open = [] (const char* n) { Song s; for (auto& b : builtInSongs()) if (String (b.name) == n) { MemoryInputStream in (b.data, (size_t) b.size, false); s.load (in, b.name); } return s; };
    draw (open ("Ode to Joy"), "ode", 1200, 190, false, 5); draw (open ("Ode to Joy"), "ode_page", 1200, 420, true, 21); draw (open ("London Bridge"), "london", 1200, 190, false, 2);
    draw (open ("Clair de Lune (Debussy)"), "clair", 1200, 420, true, 12); draw (open ("The Entertainer (Joplin)"), "rag", 1200, 420, true, 8); draw (Scale::all()[8].song (2), "scale", 1200, 190, false, 3); draw (Arpeggio::all()[5].song (2), "arp", 1200, 190, false, 3);
    if (argc > 1) { FileInputStream in ((File (argv[1]))); Song s; s.load (in, "mine"); const auto w = Sheet::write (s); std::printf ("      yours: key %+d fits %.2f\n", w.sharps, w.fit); draw (s, "mine", 1200, 420, true, argc > 2 ? String (argv[2]).getDoubleValue() : 0); }
    std::printf ("%d failed\n", bad); return bad;
}
