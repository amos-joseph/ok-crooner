# OK Crooner

An open-source singing and speaking synthesizer with a vintage robot voice. Type words, place them on notes, and it sings or speaks them.

**Status:** milestone 4 in progress. The plugin has a piano roll for writing notes and lyrics, sung or spoken, with pronunciation editing and MIDI import. Knobs shape the whole voice and can be automated. Voices can be saved as presets. Next comes the first release. See [HANDOFF-M4.md](HANDOFF-M4.md) for the current state and [HANDOFF.md](HANDOFF.md) for the full plan.

## Build

Needs CMake 3.22+ and a C++17 compiler.

    cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build --config Release --parallel
    ctest --test-dir build -C Release --parallel 8

## Plugin

See [docs/windows.md](docs/windows.md). On Linux, configure with `-DRETROVOX_PLUGIN=ON` and build the `RetroVox_VST3` target.

## Use

    retrovox-cli --say "Hello, I am a computer." --out hello.wav
    retrovox-cli --score demos/daisy-bell.json --out daisy.wav
    retrovox-cli --phonemes "hello world"

Options: `--clean` (full-bandwidth voice), `--rate 48000`, `--pitch 43` (MIDI note for `--say`), `--segments` (print timing).

`demos/render.sh build` renders all the demos to `out/m1/`.

## Score files

```json
{
  "bpm": 100,
  "voice": {"vintage": true, "intonation": 1.0, "breath": 0.0, "formantShift": 1.0},
  "notes": [
    {"lyric": "hello", "pitch": "C3", "length": 1},
    {"lyric": "+",     "pitch": "E3", "length": 1},
    {"lyric": "world", "pitch": 55,   "length": 2, "vibratoDepth": 30, "glideMs": 80},
    {"lyric": "robot", "pitch": 43,   "length": 1, "start": 5, "mode": "speak"}
  ]
}
```

- Lengths and starts are in quarter notes. `start` defaults to the end of the previous note. An empty lyric is a rest.
- Pitches are MIDI numbers or names, with C4 = 60. Ableton calls that note C3.
- `+` takes the word's next syllable. `-` holds the current vowel at a new pitch.
- `"phonemes": "HH AH0 L OW1"` overrides the dictionary; `"pronunciation": 1` picks an alternate.

## Known limits

- If playback starts exactly on a note, consonants that belong before the beat are cut off.
- Clarity is tuned for MIDI 36 to 76. Higher notes stay in tune but the words blur.

## License

AGPL-3.0; see [LICENSE](LICENSE). Bundled third-party material is listed in [THIRD_PARTY.md](THIRD_PARTY.md).
