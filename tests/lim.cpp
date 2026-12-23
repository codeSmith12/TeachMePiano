#include "Engine.h"
#include <cstdio>
#include <map>
using namespace juce; static std::map<String, MemoryBlock> files;
int main() { int bad = 0; auto ok = [&] (const String& n, bool b) { bad += ! b; std::printf ("%s  %s\n", b ? "PASS" : "FAIL", n.toRawUTF8()); };
 for (auto& f : File ((juce::String (FALLING_NOTES_SOURCE_DIR) + "/Piano")).findChildFiles (File::findFiles, false, "*.ogg")) f.loadFileAsData (files[f.getFileNameWithoutExtension() + "_ogg"]);
 PianoLoader l ([] (const String& n, int& size) -> const char* { auto i = files.find (n); if (i == files.end()) return nullptr; size = (int) i->second.getSize(); return (const char*) i->second.getData(); }); while (! l.isDone()) Thread::sleep (1); auto s = l.getResult();
 struct Out { std::vector<float> x[2]; };
 // plays notes given as (seconds, pitch, velocity, length) straight into an engine-like chain
 struct N { double at; int pitch; float vel; double len; };
 auto render = [&] (const PianoStyle& st, std::vector<N> ns, double seconds, float volume, float scale, bool limit) { BuiltInPiano p; Limiter lim; lim.prepare (48000); p.prepare (48000); p.use (s, st); p.setReverb (0); Out o; const int total = (int) (seconds * 48000); for (int at = 0; at < total; at += 480) { AudioBuffer<float> b (2, 480); b.clear(); MidiBuffer m; for (auto& n : ns) { const int a = (int) (n.at * 48000) - at, z = (int) ((n.at + n.len) * 48000) - at; if (z >= 0 && z < 480) m.addEvent (MidiMessage::noteOff (1, n.pitch), z); if (a >= 0 && a < 480) m.addEvent (MidiMessage::noteOn (1, n.pitch, n.vel * scale), a); } p.render (b, m, 480); b.applyGain (volume); if (limit) lim.process (b, 0, 480); for (int c = 0; c < 2; ++c) o.x[c].insert (o.x[c].end(), b.getReadPointer (c), b.getReadPointer (c) + 480); } return o; };
 auto peak = [] (const Out& o) { float p = 0; for (auto& c : o.x) for (float v : c) p = jmax (p, std::abs (v)); return p; };
 std::vector<N> chord; for (int p : { 36, 43, 48, 55, 60, 64, 67, 72 }) for (int k = 0; k < 3; ++k) chord.push_back ({ 0.1 + k * 0.5, p, 1.0f, 0.45 });
 // distortion: how far the sound is from a smoothly scaled copy of the undistorted one. Each 5 ms may have its own gain and slope.
 auto distortion = [&] (const Out& clean, const Out& real, int delay) { double err = 0, all = 0; const auto& a = clean.x[0]; const auto& b = real.x[0]; const int w = 240; for (size_t i = 0; i + w + delay < a.size(); i += w) { double aa = 0, ab = 0, tt = 0, at = 0, tb = 0, bb = 0; for (int k = 0; k < w; ++k) { const double x = a[i + k], t = x * k / w, y = b[i + k + delay]; aa += x * x; ab += x * y; tt += t * t; at += x * t; tb += t * y; bb += y * y; } const double det = aa * tt - at * at; double g = aa > 0 ? ab / aa : 0, h = 0; if (det > 1e-12 * aa * tt) { g = (ab * tt - tb * at) / det; h = (tb * aa - ab * at) / det; } for (int k = 0; k < w; ++k) { const double x = a[i + k], e = b[i + k + delay] - x * (g + h * k / w); err += e * e; } all += bb; } return 100 * std::sqrt (err / jmax (1e-12, all)); };
 for (auto& st : PianoStyle::all()) for (float volume : { 1.0f, 4.0f }) {
   Out clean = render (st, chord, 2, volume, 1, false);
   Out real = render (st, chord, 2, volume, 1, true);
#ifdef OLD
   for (auto& c : real.x) for (auto& v : c) v = jlimit (-1.0f, 1.0f, v);     // what a sound card does
   // the old chain has its rounding inside, so the clean one is made at a low level: same notes, quieter by a filterless factor
   { PianoStyle q = st; q.gain -= 40; static PianoStyle keep[8]; static int k = 0; keep[k] = q; clean = render (keep[k++ % 8], chord, 2, volume, 1, false); }
   const int delay = 0;
#else
   const int delay = (int) (48000 * Limiter::delaySeconds);
#endif
   const float before = peak (clean), after = peak (real); const double d = distortion (clean, real, delay); std::printf ("%s, 8 note chords as hard as possible, volume %d%%: peak %.2f -> %.2f, distortion %.2f%%\n", st.name, (int) (volume * 100), before, after, d); ok ("no clipping", after <= 0.8901f); ok ("clean", d < 3); }
#ifndef OLD
 { Out a = render (PianoStyle::all()[1], { { 0.1, 60, 0.5f, 1 }, { 0.2, 64, 0.5f, 1 } }, 1.5, 1, 1, false), b = render (PianoStyle::all()[1], { { 0.1, 60, 0.5f, 1 }, { 0.2, 64, 0.5f, 1 } }, 1.5, 1, 1, true); bool same = true; for (size_t i = 0; i + 96 < a.x[0].size(); ++i) same &= a.x[0][i] == b.x[0][i + 96]; ok ("quiet playing is untouched", same); }
 { Random r (3); bool fine = true; for (double rate : { 44100.0, 48000.0, 96000.0, 192000.0 }) for (int ch : { 1, 2 }) { Limiter x; x.prepare (rate); float top = 0; for (int k = 0; k < 400; ++k) { const int n = 1 + r.nextInt (900); AudioBuffer<float> b (ch, n); for (int c = 0; c < ch; ++c) for (int i = 0; i < n; ++i) b.setSample (c, i, (r.nextFloat() * 2 - 1) * (k % 7 == 0 ? 30.0f : k % 3 == 0 ? 2.0f : 0.5f)); if (k == 50) b.setSample (0, 0, std::numeric_limits<float>::infinity()); x.process (b, 0, n); top = jmax (top, b.getMagnitude (0, n)); } fine &= top <= 0.8901f && top > 0.8f; } ok ("noise up to 30 times too loud never passes the ceiling", fine); }
#endif
 // more notes than voices, pedal down: a click is a jump that does not fit with the samples around it
 { BuiltInPiano p; p.prepare (48000); p.use (s, PianoStyle::all()[1]); p.setReverb (0); std::vector<float> x; Random r (1); MidiBuffer first; for (int at = 0, n = 0; at < 48000 * 6; at += 480) { AudioBuffer<float> b (2, 480); b.clear(); MidiBuffer m; if (at == 0) m.addEvent (MidiMessage::controllerEvent (1, 64, 127), 0); if (at % 1440 == 0) m.addEvent (MidiMessage::noteOn (1, 28 + (n++ * 7) % 60, 0.4f), 100); p.render (b, m, 480); x.insert (x.end(), b.getReadPointer (0), b.getReadPointer (0) + 480); } double worst = 0; for (size_t i = 2; i + 2 < x.size(); ++i) worst = jmax (worst, (double) std::abs (x[i-2] - 4 * x[i-1] + 6 * x[i] - 4 * x[i+1] + x[i+2])); std::printf ("biggest jump with 200 pedalled notes: %.4f\n", worst); }
 // a loud piece through the whole engine
 { Engine e; e.setPiano (s, PianoStyle::all()[1]); e.setReverb (0.35f); FileInputStream in (File ((juce::String (FALLING_NOTES_SOURCE_DIR) + "/Songs/Ballade4.mid"))); e.song.load (in, "x"); e.prepareToPlay (480, 48000); e.volume = 4; e.click = true; e.playing = true; float top = 0; const auto t = Time::getMillisecondCounterHiRes(); for (int i = 0; i < 6000; ++i) { AudioBuffer<float> b (2, 480); b.clear(); e.getNextAudioBlock (AudioSourceChannelInfo (b)); top = jmax (top, b.getMagnitude (0, 480)); } std::printf ("Ballade at 400%%: peak %.3f, %.1f%% of a core\n", top, (Time::getMillisecondCounterHiRes() - t) / 600); ok ("whole engine never clips", top <= 0.8901f); }
 std::printf ("%d failed\n", bad); return bad; }
