# Where the piano sound comes from

The recordings in this folder are from the **Salamander Grand Piano V3** by **Alexander Holm**, a Yamaha C5 grand
piano. They are used under the [Creative Commons Attribution 3.0 license](https://creativecommons.org/licenses/by/3.0/),
which also applies to the changed versions here. Thank you, Alexander.

- Original: https://archive.org/details/SalamanderGrandPianoV3
- Downloaded from: https://github.com/sfzinstruments/SalamanderGrandPiano (the `Samples` folder)

What was changed: 3 of the 16 loudness layers are used (5, 10 and 15). `convert.cpp` cut the silence at the start,
shortened the end with a fade, evened out the loudness and compressed them to Ogg Vorbis. The app plays them back
with tone filters, reverb and, for the keys in between, a small change of pitch.

The files are named after the MIDI note and the layer, so `n060_1.ogg` is middle C, medium loud.
