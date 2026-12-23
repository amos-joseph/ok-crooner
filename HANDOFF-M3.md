# RetroVox: handoff for milestone 3 (piano roll)

Written 2026-12-23. Read this first. `HANDOFF.md` is the original plan: its data model, lyric rules, real-time rules and M3/M4 checklists still apply, and this file records what has changed since.

## Where things stand

- **M1 (voice): done.** The user listened, asked for one fix and then moved on to the plugin.
- **M2 (minimal plugin): built and working in the user's Ableton.** It plays three fixed test tunes.
  - Confirmed by the user in Live: timing against the metronome.
  - Confirmed only by automated tests on Linux: seek, loop, tempo changes, two instances, saved state, offline bounce, 44.1/48/96 kHz, buffers of 32 to 2048. pluginval passes at strictness 10. The user has not reported on these in Live.
- **M3 (piano roll): not started.** This is the next job.

Public repo: https://github.com/amos-joseph/retrovox, branch `main`.

## Decisions from the user

- Open source, AGPLv3, JUCE under its AGPLv3 option. Mainly for their own music.
- Ableton Live 12 now, moving to 13 soon. Arrangement View. Windows, VST3.
- Piano roll inside the plugin. One voice per instance. No overlapping notes.
- Simple single-melody MIDI file import is part of M3.
- Singing and speaking matter equally. Intelligibility first, then tuning, then likeness to Fred.
- Vintage voice is the default. Notes jump straight to pitch; glide and vibrato are off by default and set per note.
- The user builds on Windows with a script we supply. The agent works in a Linux container and cannot build or run the Windows version.

Open:

- **Name.** The user said RetroVox is fine, before learning that Nomad Factory sells a vocal effect called "E RetroVox". They have not answered since. Ask before any release.
- **Pushing.** The user asked for the first push. They have not said whether to push later updates without being asked, so ask. They need a push to get new builds.

## Code map

| Path | What it does |
|---|---|
| `engine/phonemes.*` | 39 phonemes, acoustic targets, expansion into segments (closure, burst, breath) |
| `engine/lexicon.*` | Dictionary, letter-to-sound, numbers, syllables |
| `engine/score.*` | `Note`, `compileScore`, `evalFrame` (pure function of position), `placeSegments`, `layoutSpeech` |
| `engine/synth.*` | Klatt core and `renderScore` |
| `engine/player.*` | `Player` (real-time, crossfades on jumps) and `ScoreExchange` (lock-free hand-off) |
| `plugin/` | JUCE processor and a small editor |
| `cli/`, `demos/` | WAV renderer and demo scores |
| `tests/tests.cpp` | Engine tests, ten groups |
| `tests/plugin_host.cpp` | Loads the built VST3 and drives it like a DAW |
| `tools/` | `check-plugin.sh`, `intelligibility.py` |
| `build-windows.ps1`, `docs/windows.md` | Windows build and Live instructions |
| `docs/voice-notes.md` | What the Fred recordings showed, and the choices that followed |

The engine must stay free of JUCE.

## What M3 can build on

Already in the engine and tested: `+` and `-` lyrics, leftover syllables, overlap shortening, phoneme overrides, pronunciation alternates, Sing and Speak per note, per-note velocity, vibrato and glide (the last three are implemented but have no dedicated tests).

- **Phonemes under notes:** `placeSegments` gives each segment's time and phoneme. `syllabify(lexicon.pronounce(...))` gives the text form. `Lexicon::lookup` lists the alternates.
- **Split into syllables:** use `syllabify`, then put the word on the first note and `+` on the rest.
- **Paste a sentence as speech:** `layoutSpeech` returns naturally timed Speak notes.
- **Editing during playback:** build a new `CompiledScore` and call `ScoreExchange::publish`. The running voice glides to it without restarting.

## Things to know before changing code

- **Never change the plugin codes** `Rvox` / `Rvs1` in `plugin/CMakeLists.txt`. Hosts use them to find the plugin in saved projects.
- `RetroVoxProcessor::compileTune` is a placeholder for the note model. The `tune` parameter exists only for M2. When it goes, decide what old sets should do, and update `plugin_host.cpp`, which selects tunes with it.
- State is a ValueTree with a `version` property (now 1), but nothing reads the version yet. Notes should go in this tree and raise it to 2.
- `ScoreExchange::publish` and `collect` must not run at the same time as each other. The processor guards them with `compileLock`. `setStateInformation` may arrive on any thread.
- Parameter changes can arrive on the audio thread, so the processor polls them from a 20 Hz timer instead of compiling in a callback.
- Latency is zero because `Player` reads the score slightly ahead. Do not report resampler latency, whatever `HANDOFF.md` says.
- `compileScore` keeps at most 48 segments per note (`kMaxSegs`) and silently drops the rest. Very long text on one note hits this. The plan says never to drop phonemes silently, so the UI should warn or split.
- `compileScore` skips notes with zero length and drops the earlier of two notes with the same start. The editor should prevent both, or the display and the sound will disagree.
- Speak words stretch to at most twice their natural length, then go silent.
- Ableton calls MIDI 60 "C3". The CLI's score files call it "C4". Label the piano roll Ableton's way.
- If playback or a loop starts exactly on a note, the consonants before the beat are cut. This is accepted for version 1 and documented.
- Notes are in quarter notes. The test tunes start at beat 0, so bar 1.

## Voice: known weak spots

Not blockers; the user has not raised them. In speech-recognition checks, "puck" was heard as "park", "Judge" as "Jog" and "Vera chewed" was misheard. "All for" in the vintage "Daisy Bell" sometimes comes out as "old for" since syllable-final L was strengthened, although the user prefers the new version.

The Fred recordings are in `fred-samples/`, on the user's machine only. They are git-ignored, for comparison only, and must never be published or copied into the code.

## Suggested order for M3

1. Note model: a ValueTree of notes with stable ids, an UndoManager, conversion to `rv::Note`, state version 2. Test it without a UI.
2. Drawing the grid, notes, keyboard and playhead, with zoom and scroll.
3. Mouse editing: draw, select, move, resize, delete, snap, copy and paste.
4. Lyrics: type on a note, Tab to the next, `+` / `-`, split, paste a line.
5. Phoneme display and editing, alternates, Sing/Speak switch, per-note vibrato and glide.
6. MIDI file import.
7. A Windows build for the user to try in Live. Consider giving them one after step 3 too, since they are the only person who can test in Live.

**Check early: keyboard focus.** Hosts can intercept keys typed in a plugin window, especially Space, Tab, Delete and Ctrl+Z. How Live 12 treats them has not been tested. Typing lyrics depends on it, so get an early build to the user that has a text field in it.

Questions worth asking the user before building the UI: default grid and snap, how long songs usually are, whether one plugin should hold a whole song, and whether they prefer Ableton's own piano-roll gestures (double-click to add, for example).

## Build and test (Linux container)

    # engine only: quick
    cmake -S . -B /tmp/build -G Ninja && cmake --build /tmp/build
    ctest --test-dir /tmp/build -j 8

    # plugin
    sudo apt-get install -y libasound2-dev libx11-dev libxext-dev libxinerama-dev libxrandr-dev libxcursor-dev \
      libxcomposite-dev libxi-dev libfreetype-dev libfontconfig1-dev libgl1-mesa-dev ladspa-sdk xvfb pkg-config
    cmake -S . -B /tmp/plugbuild -G Ninja -DRETROVOX_PLUGIN=ON
    cmake --build /tmp/plugbuild
    tools/check-plugin.sh /tmp/plugbuild /path/to/pluginval

- Build outside the project folder. It sits on a Windows drive, and builds there would clutter the repo.
- pluginval is built from https://github.com/Tracktion/pluginval (recurse submodules).
- If this container is still running, `/tmp/plugbuild`, `/tmp/pvbuild` (pluginval) and `/tmp/src/juce` already exist. Add `-DRETROVOX_JUCE_DIR=/tmp/src/juce` to skip the JUCE download.
- For a picture of the UI, run the standalone app under Xvfb and capture it with ImageMagick's `import -window root`.

The user can hear and use Live; the agent can do neither. Give them short, specific things to check, and say plainly what has only been tested automatically.
