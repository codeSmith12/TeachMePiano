# Falling Notes (standalone app, version 0.1)

## Build

You need CMake 3.22+ and a C++17 compiler. The first run downloads JUCE.

Mac (install Xcode, then CMake):

    cmake -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build --config Release -j8
    open "build/FallingNotes_artefacts/Release/Falling Notes.app"

Windows (install Visual Studio with "Desktop development with C++", then CMake):

    cmake -B build
    cmake --build build --config Release
    "build\FallingNotes_artefacts\Release\Falling Notes.exe"

If you already have JUCE, add -DJUCE_DIR=/path/to/JUCE to the first command.

## Using it

- Space: play or stop. Left and right arrows: one note or chord back or forward.
- Right / Left / Both: the hand you are practicing.
- Wait for me: holds until you press the right keys.
- Mute my part: silences the hand you are practicing during playback.
- Load piano: choose a .vst3 file (or .component on Mac).
- One-track MIDI files are split into hands by estimate. Click a note to switch it.

## Layout

- Source/Song.h    MIDI loading, sections, hand splitting (no UI, reusable)
- Source/Engine.h  timing, playback, built-in placeholder sound, plugin audio
- Source/Main.cpp  window, falling notes, practice logic

## Not done yet

Memory and timed tests, finger numbers and hands, section buttons and looping,
song library, saving your settings and hand corrections, real piano samples,
plugin (VST3/AU) version.

## Licensing

JUCE is offered under AGPLv3 or the JUCE licence. Choose one and check its terms
before sharing builds: https://juce.com
Windows builds include ASIO, which has its own Steinberg license terms.
