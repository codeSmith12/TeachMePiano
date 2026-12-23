#include "SongTest.h"
#include <cstdio>
using namespace juce; static int bad = 0; static void ok (const char* w, bool b) { bad += ! b; std::printf ("%s  %s\n", b ? "PASS" : "FAIL", w); }
static void shot (SongTest& t, const String& f) { t.setBounds (0, 0, 1200, 380); auto i = t.createComponentSnapshot (t.getLocalBounds()); File file (f); file.deleteFile(); FileOutputStream o (file); PNGImageFormat().writeImageToStream (i, o); }
int main (int, char** v) { ScopedJuceInitialiser_GUI init;
 std::vector<Note> w { { 60, 0, 1, 0 }, { 64, 0, 1, 0 }, { 67, 0, 1, 0 }, { 62, 2, 1, 0 }, { 64, 4, 1, 0 }, { 65, 6, 1, 0 }, { 67, 8, 1, 0 }, { 67, 10, 1, 0 } };
 auto r = gradeMemory (w, { 60, 64, 67, 62, 64, 65, 67, 67 }, 4); ok ("perfect is 100%", r.percent() == 100 && r.correct == 8 && r.barsToPractice.empty());
 r = gradeMemory (w, { 67, 60, 64, 62, 64, 65, 67, 67 }, 4); ok ("chord in any order is 100%", r.percent() == 100);
 r = gradeMemory (w, { 60, 64, 67, 62 }, 4); ok ("stopping early is not a mistake", r.percent() == 100 && r.attempted == 4 && r.total == 8 && r.reachedBar == 1 && r.lastBar == 3);
 r = gradeMemory (w, { 60, 64, 67, 62, 64, 66, 67, 67 }, 4); ok ("wrong key: one missed, one extra, bar 2", r.missed == 1 && r.extra == 1 && r.barsToPractice == std::set<int> { 2 });
 r = gradeMemory (w, {}, 4); ok ("nothing played is 0%", r.percent() == 0 && r.attempted == 0); r = gradeMemory (w, { 20, 21 }, 4); ok ("nothing right is 0%", r.percent() == 0 && r.extra == 2);
 { std::vector<Note> big; std::vector<int> g; for (int i = 0; i < 4000; ++i) { big.push_back ({ 40 + i % 37, i * 0.5, 0.5, 0 }); g.push_back (40 + i % 37); } auto t0 = Time::getMillisecondCounter(); r = gradeMemory (big, g, 4); std::printf ("4000 notes: %d%% in %d ms\n", r.percent(), (int) (Time::getMillisecondCounter() - t0)); ok ("long song grades quickly", r.percent() == 100 && Time::getMillisecondCounter() - t0 < 1500); }
 Random rnd (7); String js ("var cases=[\n");
 for (int c = 0; c < 600; ++c) { std::vector<Note> a; double beat = rnd.nextInt (9); const int bpb = 3 + rnd.nextInt (2); for (int i = rnd.nextInt (30); --i >= 0;) { std::set<int> chord; for (int k = 1 + rnd.nextInt (3); --k >= 0;) chord.insert (60 + rnd.nextInt (8)); for (int p : chord) a.push_back ({ p, beat, 1, 0 }); beat += 0.5 * (1 + rnd.nextInt (3)); }
  std::vector<int> g; for (auto& n : a) { int d = rnd.nextInt (12); if (d == 0) continue; if (d == 1) g.push_back (60 + rnd.nextInt (8)); g.push_back (d == 2 ? 60 + rnd.nextInt (8) : n.pitch); } for (int k = rnd.nextInt (4); --k >= 0 && g.size() > 2;) { int q = rnd.nextInt ((int) g.size() - 1); std::swap (g[(size_t) q], g[(size_t) q + 1]); } if (rnd.nextInt (3) == 0) g.resize ((size_t) rnd.nextInt ((int) g.size() + 1));
  auto x = gradeMemory (a, g, bpb); StringArray ws, gs, bs; for (auto& n : a) ws.add ("{p:" + String (n.pitch) + ",s:" + String (n.start) + "}"); for (int p : g) gs.add (String (p)); for (int b : x.barsToPractice) bs.add (String (b));
  js << "{b:" << bpb << ",w:[" << ws.joinIntoString (",") << "],g:[" << gs.joinIntoString (",") << "],r:\"" << x.total << "," << x.correct << "," << x.attempted << "," << x.missed << "," << x.extra << "," << x.reachedBar << "," << x.lastBar << ";" << bs.joinIntoString (",") << "\"}" << (c < 599 ? ",\n" : "];\n"); }
 File dir (File::getSpecialLocation (File::tempDirectory).getChildFile ("FallingNotesTestOut")); dir.createDirectory();
 SongTest::Setup setup; setup.want = w; setup.beatsPerBar = 4; setup.heading = "right hand, bars 1-3";
 SongTest t (std::move (setup)); t.start(); for (int p : { 60, 64, 67, 62, 64, 66, 67, 67 }) t.press (p, 0); shot (t, dir.getChildFile ("run.png").getFullPathName()); t.finish(); shot (t, dir.getChildFile ("result.png").getFullPathName());
 std::printf ("%d failed\n", bad); return bad; }
