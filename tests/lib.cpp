#include "Library.h"
#include <cstdio>
using namespace juce; static int bad = 0; static void ok (const char* w, bool b) { bad += ! b; std::printf ("%s  %s\n", b ? "PASS" : "FAIL", w); }
static std::vector<PickItem> one { { "built-in:Ode to Joy", "Ode to Joy", "built in" } };
int main() { ScopedJuceInitialiser_GUI init; auto t = File::createTempFile ("d"); auto src = t.getChildFile ("src"), lib = t.getChildFile ("lib"); src.createDirectory(); src.getChildFile ("two").createDirectory();
 auto a = src.getChildFile ("Song 10.mid"), b = src.getChildFile ("Song 2.mid"), a2 = src.getChildFile ("two/Song 10.mid"); a.replaceWithText ("aaa"); b.replaceWithText ("bbb"); a2.replaceWithText ("different");
 ok ("no folder yet: only the built-in song", SongLibrary::items (lib, one).size() == 1);
 ok ("adds without errors", SongLibrary::add ({ a, b }, lib).isEmpty()); auto i = SongLibrary::items (lib, one);
 ok ("built-in first, then natural order", i.size() == 3 && i[0].note == "built in" && i[1].name == "Song 2" && i[2].name == "Song 10");
 SongLibrary::add ({ a }, lib); ok ("same song twice is not duplicated", SongLibrary::items (lib, one).size() == 3);
 SongLibrary::add ({ a2 }, lib); ok ("different song, same name: both kept", SongLibrary::items (lib, one).size() == 4 && lib.getChildFile ("Song 10.mid").loadFileAsString() == "aaa");
 ok ("originals untouched", a.existsAsFile() && b.existsAsFile()); lib.getChildFile ("Beginner").createDirectory(); b.copyFileTo (lib.getChildFile ("Beginner/Tune.mid"));
 bool found = false; for (auto& x : SongLibrary::items (lib, one)) found = found || (x.name == "Tune" && x.note == "Beginner"); ok ("subfolder shown as label", found);
 ok ("missing file is reported", SongLibrary::add ({ src.getChildFile ("gone.mid") }, lib).size() == 1);
 { const auto p = t.getChildFile ("home"); p.createDirectory(); ok ("a new user gets the new name", Folders::pick (p, "TeachMePiano", "Falling Notes") == "TeachMePiano"); p.getChildFile ("TeachMePiano").createDirectory(); p.getChildFile ("Falling Notes").createDirectory(); ok ("a folder from before the rename stays in use", Folders::pick (p, "TeachMePiano", "Falling Notes") == "Falling Notes"); }
 t.deleteRecursively(); std::printf ("%d failed\n", bad); return bad; }
