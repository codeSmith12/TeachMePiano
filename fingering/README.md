# Learning which finger plays each note

`learn.cpp` makes `../Source/FingerWeights.h`, which `../Source/Fingering.h` uses. You only need this folder to
change how the app picks fingers.

To run it (about 15 seconds), from this folder in a Visual Studio "x64 Native Tools" prompt:

    cl /std:c++17 /O2 /fp:fast /EHsc learn.cpp
    learn

It prints how often the result matches the printed fingers on pieces it did not learn from.

- `scores.txt`: every note of 92 public domain scores from the [Mutopia Project](https://www.mutopiaproject.org),
  with the 13,202 fingers printed in them. `P` starts a piece; `N` is hand (0 = right), start and length in beats,
  pitch, finger (0 = not printed) and seconds per beat.
- `set-aside.txt`: the 23 pieces that are only used for testing.
- `textbook.txt`: standard fingerings of scales, chords and five-finger positions, made by `make_textbook.pl`.
  Printed scores leave out the obvious fingers, so without these the simple tunes come out badly.
- `tunes.txt`: 41 scales, chords and simple tunes with their usual fingers, only used for testing.
- `read_score.ly`, `read_scores.sh`, `make_scores.pl`: how `scores.txt` was made, with LilyPond 2.24.

Only add scores that are in the public domain, and not the PIG dataset, which is for nonprofit academic use only.
