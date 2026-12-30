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
 auto openIt = [&] (const char* n) { for (auto& s : builtInSongs()) if (String (n) == s.name) { MemoryInputStream i (s.data, (size_t) s.size, false); Song x; x.load (i, s.name); m.useSong (std::move (x), s.name); } loop (60); };
 auto range = [&] { int lo = 200, hi = 0; for (int p = 0; p < 128; ++p) if (! m.keyArea[p].isEmpty()) { lo = jmin (lo, p); hi = p; } return std::make_pair (lo, hi); };
 auto hands = [&] (bool on) { m.settingsFile.setValue ("hands", on); m.refresh(); loop (60); };
 auto noteHeight = [&] { return m.shown.empty() ? 0.0f : m.shown[0].first.getHeight(); };
 m.settingsFile.setValue ("keys", 88); openIt ("Hot Cross Buns"); hands (true); const auto a = m.keyArea[60]; const float h = noteHeight(); shot ("sz_88.png"); hands (false); const auto b = m.keyArea[60]; shot ("sz_88off.png");
 ok ("hands on or off: same keys, places and sizes", a.getX() == b.getX() && a.getWidth() == b.getWidth() && a.getHeight() == b.getHeight() && range() == std::make_pair (21, 108)); std::printf ("note height %.1f and %.1f\n", h, noteHeight()); ok ("notes keep their length", std::abs (h - noteHeight()) < 0.1f);
 openIt ("Clair de Lune (Debussy)"); ok ("another song: same view", m.keyArea[60].getX() == b.getX() && m.keyArea[60].getWidth() == b.getWidth());
 for (auto& s : PianoSize::all()) { m.settingsFile.setValue ("keys", s.keys); openIt ("Mary Had a Little Lamb"); int lo = s.lowest, hi = s.highest(); const bool more = PianoSize::fit (m.engine.song.notes, lo, hi); std::printf ("%d keys: shows %d to %d%s\n", s.keys, range().first, range().second, more ? " (song needs more)" : ""); ok ("shows the right keys", range() == std::make_pair (lo, hi) && (more || (lo == s.lowest && hi == s.highest())) && ! isBlackKey (lo) && ! isBlackKey (hi)); }
 m.settingsFile.setValue ("keys", 49); openIt ("Hot Cross Buns"); hands (true); m.setSize (1900, 1000); loop (80); shot ("sz_49wide.png"); m.setSize (1200, 720); openIt ("Ballade No. 4 (Chopin)"); ok ("a wide song is widened and says so", range().first < 36 && m.sizeText().isNotEmpty()); shot ("sz_49song.png");
 { SettingsPanel p (m.devices, 61, [&] (int k) { m.settingsFile.setValue ("keys", k); }); p.setVisible (true); auto i = p.createComponentSnapshot (p.getLocalBounds()); File f = out.getChildFile ("sz_set.png"); f.deleteFile(); FileOutputStream o (f); PNGImageFormat().writeImageToStream (i, o); p.size.setSelectedId (37, sendNotificationSync); ok ("the setting is kept", m.settingsFile.getIntValue ("keys") == 37); }
 { // the library says which songs do not fit
   const auto& s61 = PianoSize::find (61); const auto& s25 = PianoSize::find (25);
   ok ("fits: nothing said", s61.remark (36, 96).isEmpty() && PianoSize::find (88).remark (10, 120).isEmpty() && s61.remark (127, 0).isEmpty());
   ok ("octave buttons are enough", s61.remark (30, 80) == "use octave down" && s61.remark (50, 98) == "use octave up" && s25.remark (26, 40) == "use octave down x2");
   ok ("needs a bigger piano", s61.remark (28, 100) == "needs 73 keys" && s61.remark (21, 108) == "needs 88 keys" && s25.remark (40, 80) == "needs 49 keys");
   bool same = true; const double t0 = Time::getMillisecondCounterHiRes(); double quick = 0;
   for (auto& s : builtInSongs()) { MemoryInputStream i (s.data, (size_t) s.size, false), j (s.data, (size_t) s.size, false); Song x, y; const double t = Time::getMillisecondCounterHiRes(); x.load (i, s.name, true); quick += Time::getMillisecondCounterHiRes() - t; y.load (j, s.name); same = same && x.notes.size() == y.notes.size() && PianoSize::range (x.notes) == PianoSize::range (y.notes); }
   std::printf ("all songs: quick %.0f ms, full %.0f ms\n", quick, Time::getMillisecondCounterHiRes() - t0 - quick); ok ("reading quickly finds the same notes", same);
   m.setPianoSize (61); m.showLibrary(); auto& l = m.songList->list; loop (100);
   auto pic = [&] (const char* n) { auto i = l.createComponentSnapshot (l.getLocalBounds()); File f = out.getChildFile (n); f.deleteFile(); FileOutputStream o (f); PNGImageFormat().writeImageToStream (i, o); };
   const String wide = String (SongLibrary::builtIn) + "Ballade No. 4 (Chopin)", easy = String (SongLibrary::builtIn) + "Hot Cross Buns";
   ok ("the list says so", l.choice.getSelectedId() == 61 && l.remarkFor (wide) == "needs 88 keys" && l.remarkFor (easy).isEmpty()); l.list.scrollToEnsureRowIsOnscreen (26); pic ("sz_list61.png");
   l.choice.setSelectedId (88, sendNotificationSync); ok ("choosing the size there changes it everywhere", m.settingsFile.getIntValue ("keys") == 88 && l.remarkFor (wide).isEmpty()); l.choice.setSelectedId (25, sendNotificationSync); l.list.scrollToEnsureRowIsOnscreen (0); pic ("sz_list25.png");
   MemoryInputStream i (BinaryData::HotCrossBuns_mid, BinaryData::HotCrossBuns_midSize, false); Song x; x.load (i, {}, true); m.setPianoSize (61); m.librarySkips.clear(); const auto [lo, hi] = PianoSize::range (x.notes); for (auto& n : x.notes) if (n.pitch == lo) m.librarySkips[easy].push_back ({ n.start, n.pitch });
   m.sizeTextFor (easy); bool narrower = false; for (auto& [k, r] : m.songRanges) narrower = narrower || (k.startsWith (easy + "|") && r.first > lo && r.second == hi); ok ("skipped notes do not count", narrower);
   // hearts
   m.setPianoSize (88); m.keepFavorites ({}); m.listSongs(); l.filter.setText ({}, false); l.update(); const String clair = String (SongLibrary::builtIn) + "Clair de Lune (Debussy)";
   auto rowOf = [&] (const String& id) { for (int r = 0; r < l.getNumRows(); ++r) if (l.shown[(size_t) r].id == id) return r; return -1; };
   auto click = [&] (const String& id, int x, int clicks = 1) { const int r = rowOf (id); l.list.scrollToEnsureRowIsOnscreen (r); auto* c = l.list.getViewport()->getViewedComponent()->getComponentAt (200, r * 26 + 13); const auto now = Time::getCurrentTime(); const Point<float> p ((float) x, 13.0f);
      const MouseEvent e (Desktop::getInstance().getMainMouseSource(), p, ModifierKeys::leftButtonModifier, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, c, c, now, p, now, clicks, false); c->mouseDown (e); if (clicks == 2) c->mouseDoubleClick (e); c->mouseUp (e); loop (80); };
   const int rows = l.getNumRows(); const String before = m.progress.id; click (clair, 200); ok ("a click on the name only selects", m.favoriteSongs().isEmpty() && l.getNumRows() == rows);
   l.list.scrollToEnsureRowIsOnscreen (rowOf (clair)); const auto place = l.list.getViewport()->getViewPositionY(); click (clair, 17);
   ok ("a click on the heart brings it to the top", m.favoriteSongs() == StringArray (clair) && l.shown[0].name == "Favorites" && rowOf (clair) == 1 && l.getNumRows() == rows + 1); ok ("the list stays where it was", place > 0 && l.list.getViewport()->getViewPositionY() == place); ok ("still selected", l.list.getSelectedRow() == 1 && l.getNameForRow (1).contains ("favorite"));
   click (easy, 17); ok ("a second one", rowOf (easy) == 1 && rowOf (clair) == 2 && l.shown[3].name == "Beginner"); l.list.scrollToEnsureRowIsOnscreen (0); pic ("sz_hearts.png");
   click (easy, 17, 2); ok ("a double click on a heart opens nothing and changes nothing more", m.favoriteSongs().size() == 2 && m.progress.id == before && m.songList->isVisible());
   l.filter.setText (l.shown[2].note, false); l.update(); ok ("found by its level too", l.filter.getText().isNotEmpty() && rowOf (clair) == 1); l.filter.setText ({}, false); l.update();
   click (clair, 17); click (easy, 17); ok ("and back again", m.favoriteSongs().isEmpty() && l.shown[0].name == "Beginner" && l.getNumRows() == rows); m.songList->setVisible (false); }
 // the other windows follow the theme, side by side: settings, song list, piano panel
 { Image all (Image::ARGB, 1500, 5 * 530, true); int y = 0; bool readable = true, themed = true;
   for (auto& t : Theme::all())
   {
       m.setTheme (t.name);
       SettingsPanel p (m.devices, 61, [] (int) {}); PickList l ("Type to filter songs", "song", "Open"); l.setItems ({ { "a", "First song", "easy" }, { "b", "Second song", "hard" } }); l.list.selectRow (0); PianoPanel q; q.select (PianoStyle::all()[0], 0.3f);
       int x = 0; Graphics g (all); for (Component* c : std::initializer_list<Component*> { &p, &l, &q }) { c->setVisible (true); auto i = c->createComponentSnapshot (c->getLocalBounds()); themed = themed && i.getPixelAt (2, 2) == t.window(); g.drawImageAt (i, x, y); x += c->getWidth() + 4; }
       readable = readable && p.label.findColour (Label::textColourId).getPerceivedBrightness() - t.window().getPerceivedBrightness() > 0.7f;
       y += 530;
   }
   File f = out.getChildFile ("sz_themes.png"); f.deleteFile(); FileOutputStream o (f); PNGImageFormat().writeImageToStream (all, o); ok ("windows have the theme's background", themed); ok ("their text is easy to read", readable); }
 m.settingsFile.removeValue ("keys"); std::printf ("%d failed\n", bad); std::fflush (stdout); TerminateProcess (GetCurrentProcess(), (UINT) bad); }
