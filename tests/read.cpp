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
// Sheet music in the real window, and the reading exercises.
int main()
{
    ScopedJuceInitialiser_GUI gui;
    const File out (File::getSpecialLocation (File::tempDirectory).getChildFile ("FallingNotesTestOut")); out.createDirectory();
    MainComponent m; m.devices.removeMidiInputDeviceCallback ({}, &m.engine); m.engine.volume = 0;
    m.addToDesktop (ComponentPeer::windowIsTemporary); m.setTopLeftPosition (40, 40); m.setVisible (true); m.setSize (1200, 720);
    auto loop = [] (int ms) { const auto end = GetTickCount64() + ms; MSG g; while (GetTickCount64() < end) { while (GetTickCount64() < end && PeekMessageW (&g, nullptr, 0, 0, PM_REMOVE)) { TranslateMessage (&g); DispatchMessageW (&g); } MsgWaitForMultipleObjects (0, nullptr, FALSE, 1, QS_ALLINPUT); } };
    auto picture = [&] { return m.createComponentSnapshot (m.getLocalBounds(), true, 1.0f, SoftwareImageType()); };
    auto shot = [&] (const String& n) { auto i = picture(); File f = out.getChildFile (n); f.deleteFile(); FileOutputStream o (f); PNGImageFormat().writeImageToStream (i, o); };
    int bad = 0; auto ok = [&] (const char* n, bool b) { bad += ! b; std::printf ("%s  %s\n", b ? "PASS" : "FAIL", n); std::fflush (stdout); };
    const File folder = m.settingsFile.getFile().getSiblingFile ("progress"); if (! folder.getFullPathName().contains ("Falling Notes Test")) return 9; folder.deleteRecursively(); for (auto* s : { "exercises", "sheet", "skill" }) m.settingsFile.removeValue (s); m.setTheme ("Aurora"); m.settingsFile.setValue ("hands", true);
    using R = Reading;
    auto click = [&] (Point<float> p) { const auto now = Time::getCurrentTime(); const MouseEvent e (Desktop::getInstance().getMainMouseSource(), p, ModifierKeys::leftButtonModifier, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, &m, &m, now, p, now, 1, false); m.mouseDown (e); m.mouseUp (e); };

    // the song as sheet music
    m.openPiece ("built-in:Ode to Joy"); m.setWaiting (true); m.choose (3); m.goTo (0); loop (60); ok ("off at first", m.sheetShown() == 0 && m.sheetArea.isEmpty()); const auto key = m.keyArea[60]; const float beat = m.fallPerBeat;
    m.showSheet (1); loop (60); shot ("read_both.png"); ok ("both: keys and falling notes keep their size", m.keyArea[60] == key && m.fallPerBeat == beat && m.fallTop > m.stripBottom + 100 && ! m.shown.empty()); ok ("lit in the View menu", m.sheetBoth.getToggleState() && ! m.sheetOff.getToggleState());
    { auto& s = m.sheet; const size_t line = s.lineAt (0); const auto at = s.placeOf (0); const Point<float> p (at.x + s.lines[line].xOf (6 * 48) * s.unit, at.y + 10); click (p); ok ("a click on the sheet goes there", std::abs (m.engine.position - 6) < 0.05); loop (40); }
    m.goTo (4); { std::set<int> want; for (auto i : m.chord()) want.insert (m.engine.song.notes[i].pitch); for (int p : want) m.key (p, true, 0); ok ("Wait for me goes on as always", m.engine.position > 4.5); for (int p : want) m.key (p, false, 0); }
    { bool ahead = true; auto& s = m.sheet; for (double b = 0; b < m.engine.song.length; b += 4) { m.goTo (b); picture(); const auto& l = s.lines[s.lineAt (b * 48)]; ahead &= b / 4 + 1 < l.last || l.last == s.view.music().bars; } ok ("the next bar is always in sight", ahead); }
    m.choose (1); m.goTo (0); loop (40); shot ("read_right.png"); m.choose (3);
    m.showSheet (2); m.goTo (0); loop (60); shot ("read_only.png"); { const auto i = picture(); const auto k = m.keyArea[64].toNearestInt(); const auto c = i.getPixelAt (k.getCentreX(), k.getBottom() - 30); ok ("sheet only: no lit key gives it away", c.getSaturation() < 0.2f); ok ("no hands and no falling notes", m.fallTop >= m.fallBottom - 1); }
    { m.setByHeart (true); m.setSectionLevel (m.sectionHere(), 5); m.goTo (0); loop (40); bool some = ! m.hidden.empty(); shot ("read_hidden.png"); const auto a = picture(); ok ("hidden notes are not on the sheet either", some); m.setByHeart (false); m.goTo (0); const auto b = picture(); int differ = 0; const auto s = m.sheetArea.toNearestInt(); for (int x = s.getX(); x < s.getRight(); x += 2) for (int y = s.getY(); y < s.getBottom(); y += 2) differ += a.getPixelAt (x, y) != b.getPixelAt (x, y); ok ("and come back", m.hidden.empty() && differ > 200); }
    m.showSheet (1); m.startEditing(); loop (40); ok ("not while editing", m.sheetShown() == 0 && m.sheetArea.isEmpty()); m.stopEditing(); m.openPiece ("built-in:Clair de Lune (Debussy)"); m.goTo (60); loop (60); shot ("read_clair.png"); m.setSize (860, 560); loop (60); shot ("read_smallest.png"); ok ("both staves fit in the smallest window", m.sheet.view.space().height() * m.sheet.unit <= m.sheetArea.getHeight() + 0.5f); m.setSize (1200, 720);
    m.setWaiting (false); m.settingsFile.setValue ("startMode", "keys"); m.goTo (0); m.togglePlay(); loop (60); ok ("the banner is below the sheet", m.readyToPlay && m.startBannerBounds().getY() >= m.sheetArea.getBottom()); shot ("read_banner.png"); m.togglePlay(); m.showSheet (0); loop (40);

    // the questions
    Random r (5); bool good = true, grows = true, told = true; size_t before = 0;
    for (int k = 0; k < R::kinds; ++k) for (int l = 1; l <= R::levels; ++l) { const auto all = R::all (k, l, r); std::set<String> keys; for (auto& q : all) { keys.insert (q.key); good &= ! q.answer.empty() && q.name.isNotEmpty(); for (int p : q.answer) good &= p >= 36 && p <= 84; const auto w = Sheet::write (q.song(), true); size_t n = 0; for (auto& i : w.items[q.hand]) for (auto& h : i.heads) { good &= w.sharps == 0 && h.accidental == isBlackKey (q.answer[h.note]); ++n; } good &= n == q.answer.size() && w.items[1 - q.hand].empty(); told &= ! q.prompt.contains (R::noteName (q.answer.back())); if (k == R::landmarks) good &= R::explain (k, q).isNotEmpty(); }
        std::printf ("      %s %d: %d, %s\n", R::kindName (k).toRawUTF8(), l, (int) all.size(), R::describe (k, l).toRawUTF8()); if (k == R::landmarks) { grows &= all.size() > before && keys.size() == all.size(); before = all.size(); } }
    ok ("every question can be written and played", good); ok ("more notes at each level", grows); ok ("the question does not tell the answer", told);
    { auto find = [&] (int l, const char* key) { for (auto& q : R::all (0, l, r)) if (q.key == key) return R::explain (0, q); return String(); }; ok ("says how to find it", find (3, "69 upper") == "It is 1 step above treble G, on the line that the treble clef curls around." && find (1, "60 lower").startsWith ("This is middle C") && find (5, "66 upper").contains ("1 step below treble G") && find (5, "66 upper").contains ("sharp")); ok ("distances", R::distance (60, 62) == "a step up" && R::distance (64, 60) == "a skip down (a 3rd)" && R::distance (60, 67) == "a 5th up" && R::distance (60, 60) == "the same note again"); }

    // a round
    m.showScales(); for (auto* b : m.kindButtons) if (b->getButtonText() == "Reading") b->onClick(); loop (60);
    { auto& l = m.scaleList->list; auto i = l.createComponentSnapshot (l.getLocalBounds(), true, 1.0f, SoftwareImageType()); File f = out.getChildFile ("read_list.png"); f.deleteFile(); FileOutputStream o (f); PNGImageFormat().writeImageToStream (i, o); ok ("two kinds in the list", l.shown.size() == 2); l.choose (0); } loop (60);
    ok ("opens", m.readPanel != nullptr && m.hasPanel() && ! m.scaleList->isVisible()); auto& p = *m.readPanel; shot ("read_0.png"); const double place = m.engine.position;
    auto press = [&] (std::vector<int> keys) { for (int x : keys) { m.key (x, true, 0); m.key (x, false, 0); } };
    m.keyPressed (KeyPress (KeyPress::spaceKey)); loop (40); ok ("Space starts", p.state == ReadPanel::asking); shot ("read_ask.png"); m.keyPressed (KeyPress (KeyPress::spaceKey)); ok ("and does not skip a question", p.state == ReadPanel::asking && p.results.empty());
    { const int a = p.question.answer[0]; press ({ a + 12 }); ok ("another octave is wrong, and says so", p.state == ReadPanel::wrong && p.detail().contains ("another octave")); loop (40); shot ("read_wrong.png"); press ({ a + 1 }); ok ("still wrong", ! p.fixed); press ({ a }); ok ("played right: goes on", p.fixed); loop (1250); ok ("by itself", p.state == ReadPanel::asking && p.results.size() == 1); }
    auto finish = [&] (int wrongs) { for (int i = 0; i < 40 && p.state != ReadPanel::finished; ++i) { if (p.state != ReadPanel::asking) { m.keyPressed (KeyPress (KeyPress::spaceKey)); continue; } if (wrongs-- > 0) p.show.onClick(); else press (p.question.answer); } };
    finish (0); ok ("9 of 10: up a level, and saved", p.change == 1 && p.level() == 2 && m.store.load ("read:Landmark notes").runs.back().correct == 9); loop (40); shot ("read_done.png"); m.keyPressed (KeyPress (KeyPress::spaceKey)); finish (6); ok ("4 of 10: down again", p.level() == 1); ok ("the song did not move", std::abs (m.engine.position - place) < 0.001);
    m.key (60, true, 0); m.keyPressed (KeyPress (KeyPress::escapeKey)); m.key (60, false, 0); ok ("Escape closes", m.readPanel == nullptr && ! m.hasPanel());
    m.openReading (1); { auto& q = *m.readPanel; for (int l : { 1, 3, 5 }) { q.levelButtons[l - 1]->onClick(); q.pressMain(); press ({ q.question.answer[0] }); loop (40); ok ("the first note alone is not enough", q.state == ReadPanel::asking && q.done == 1); shot ("read_steps" + String (l) + ".png"); press (std::vector<int> (q.question.answer.begin() + 1, q.question.answer.end())); ok ("all in order is right", q.state == ReadPanel::right); if (l == 5) { loop (40); shot ("read_right5.png"); } } q.levelButtons[4]->onClick(); q.pressMain(); auto a = q.question.answer; q.press (a[0]); q.press (a[1] + 1); ok ("a mistake in the middle", q.state == ReadPanel::wrong); press ({ a[0], a[0] + 1 }); press (a); ok ("and once more from the start", q.fixed); m.setSize (860, 560); loop (40); shot ("read_small.png"); m.setSize (1200, 720); }
    m.openPiece ("built-in:Hot Cross Buns"); m.closeProgress(); m.showProgress(); ok ("not among the songs", std::none_of (m.panel->songs.begin(), m.panel->songs.end(), [] (const SongProgress& s) { return R::isId (s.id); })); m.closeProgress(); { Random x; const auto plan = Plan::make (m.store.loadAll(), m.catalogue(), 15, Time::getCurrentTime(), x); bool none = true; for (auto& i : plan.items) for (auto& c : i.choices) none &= ! c.id.startsWith ("read:"); ok ("the practice plan is not confused by it", none && plan.items.size() >= 2); }
    folder.deleteRecursively(); std::printf ("%d failed\n", bad); std::fflush (stdout); TerminateProcess (GetCurrentProcess(), (UINT) bad);
}
