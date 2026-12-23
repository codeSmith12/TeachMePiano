#include "Plugins.h"
#include <cstdio>
using namespace juce;
struct Fake : AudioProcessor {
  String preset { "default" }; File watch; bool aside = false;
  const String getName() const override { return "Fake"; } void prepareToPlay (double, int) override {} void releaseResources() override {}
  void processBlock (AudioBuffer<float>&, MidiBuffer&) override {} double getTailLengthSeconds() const override { return 0; }
  bool acceptsMidi() const override { return true; } bool producesMidi() const override { return false; }
  AudioProcessorEditor* createEditor() override { return nullptr; } bool hasEditor() const override { return false; }
  int getNumPrograms() override { return 1; } int getCurrentProgram() override { return 0; } void setCurrentProgram (int) override {}
  const String getProgramName (int) override { return {}; } void changeProgramName (int, const String&) override {}
  void getStateInformation (MemoryBlock& m) override { m.reset(); m.append (preset.toRawUTF8(), preset.getNumBytesAsUTF8()); }
  void setStateInformation (const void* d, int n) override { aside = ! watch.existsAsFile(); preset = String::fromUTF8 ((const char*) d, n); } };
static int bad = 0; static void ok (const char* w, bool b) { bad += ! b; std::printf ("%s  %s\n", b ? "PASS" : "FAIL", w); }
int main() {
  ScopedJuceInitialiser_GUI init; auto dir = File::createTempFile ("d"); auto f = dir.getChildFile ("x/a.state");
  { Fake p; ok ("nothing saved yet: plugin keeps defaults", ! PluginSettings::restore (p, f) && p.preset == "default"); }
  { Fake p; p.preset = "Felt Upright"; ok ("saves", PluginSettings::save (p, f)); }
  { Fake p; p.watch = f; ok ("restores in a new copy", PluginSettings::restore (p, f) && p.preset == "Felt Upright"); ok ("file set aside during restore, then put back", p.aside && f.existsAsFile()); }
  { Fake p; p.preset = "Grand"; PluginSettings::save (p, f); Fake q; PluginSettings::restore (q, f); ok ("newer settings replace older", q.preset == "Grand"); }
  { Fake p; p.preset = ""; ok ("empty settings do not wipe saved ones", ! PluginSettings::save (p, f) && f.getSize() == 5); }
  ok ("each plugin gets its own file", PluginSettings::fileFor ("C:\\a\\Piano.vst3") != PluginSettings::fileFor ("C:\\b\\Piano.vst3"));
  std::printf ("e.g. %s\n", PluginSettings::fileFor ("C:\\a\\Piano One.vst3").getFullPathName().toRawUTF8());
  dir.deleteRecursively(); std::printf ("%d failed\n", bad); return bad; }
