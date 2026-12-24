# RetroVox: handoff for milestone 3 (piano roll)

Written 2026-12-23. Read this first. `HANDOFF.md` is the original plan: its data model, lyric rules, real-time rules and M3/M4 checklists still apply, and this file records what has changed since.

## Where things stand

- **M1 (voice): done.** The user listened, asked for one fix and then moved on to the plugin.
- **M2 (minimal plugin): built and working in the user's Ableton.** It plays three fixed test tunes.
  - Confirmed by the user in Live: timing against the metronome.
  - Confirmed only by automated tests on Linux: seek, loop, tempo changes, two instances, saved state, offline bounce, 44.1/48/96 kHz, buffers of 32 to 2048. pluginval passes at strictness 10. The user has not reported on these in Live.
- **M3 (piano roll): done.** The user built 0.4.0 on Windows, tried it in Live and reported "everything is working as expected". 0.4.1 only renames the plugin to OK Crooner. Milestone 4 is next.
  - Keyboard focus is settled: in Live, the plugin receives every key we need, both in a text box and in the note area (user's key test of 0.2.0). Whether Live also starts on Space when the plugin declines the key is not yet known.
  - The user has not said whether an old (milestone 2) set opened correctly in Live; only automated tests cover it.

Public repo: https://github.com/amos-joseph/ok-crooner, branch `main`.

## Decisions from the user

- Open source, AGPLv3, JUCE under its AGPLv3 option. Mainly for their own music.
- Ableton Live 12 now, moving to 13 soon. Arrangement View. Windows, VST3.
- Piano roll inside the plugin. One voice per instance. No overlapping notes.
- Simple single-melody MIDI file import is part of M3.
- Singing and speaking matter equally. Intelligibility first, then tuning, then likeness to Fred.
- Vintage voice is the default. Notes jump straight to pitch; glide and vibrato are off by default and set per note.
- The user builds on Windows with a script we supply. The agent works in a Linux container and cannot build or run the Windows version.

### Piano roll decisions, 2026-12-23

- One instance holds a whole song (assume 3 to 5 minutes, a few hundred notes), with "insert time" and "delete time" commands.
- Gestures follow Ableton: double-click empty space adds, double-click a note deletes, drag moves, edges resize, drag empty space selects, B is draw mode.
- Grid 1/16 with snap on; 1/4 to 1/32, triplets and off in a menu; Alt bypasses snap. Bar lines follow the host's time signature. Label MIDI 60 as C3.
- A new note sings "la", drawn dimmed, until a word is typed.
- With the host stopped, adding, repitching or retyping a note plays it once; a speaker button turns this off.
- The ruler sets a start marker. Preview plays from it, and the host takes over when it plays. The view follows the playhead, with a toggle.
- Pasting text: onto selected notes, one syllable per note with `+` added, reporting leftovers; with nothing selected, Speak notes at the start marker.
- Phonemes use dictionary notation, with a clickable list of the 39 sounds and example words.
- One settings strip for all selected notes: Sing/Speak, vibrato, glide, fine tuning, loudness, and a lyric box. New notes are Sing. No velocity lane or pitch curves.
- MIDI import: drag in or a button; lands at the start marker; replaces only the range it covers; choose a track if several; keep the highest note of a chord and say so; use the file's lyrics; ignore its tempo.
- The test tunes became an Examples menu, removed in 1.0.0. Old sets open with their tune as editable notes.
- Look: Live's dark theme, Sing orange, Speak blue. Resizable, about 1000 x 600, remembers its size.
- Edit a lyric with Enter on a selected note, or right-click. Space and Tab save and go to the next note, Shift+Tab goes back, Enter finishes, Escape cancels. One word, `+` or `-` per note.
- A word with several syllables stays on its note. "Split into syllables" divides the note equally at the same pitch.
- The note just moved, drawn or pasted stays whole and trims what it covers, on mouse release. This replaces the plan's rule of always shortening the earlier note.
- A new word clears phonemes edited for the old one. Copied notes paste at the start marker, also into another instance. A note with too much text shows a warning.
- Two test builds before the final one: the key test, then drawing and editing.

Open:

- **Name.** The user chose **OK Crooner** on 2026-12-24. Only visible names changed. The code, build targets, saved-state tag and plugin codes still say RetroVox; the state tag and codes must never change. A web search found no clash except a free plugin called "SK-crooner"; a trademark check is still needed before release.
- **Pushing.** Always ask before each push. They need a push to get new builds.

## Code map

| Path | What it does |
|---|---|
| `engine/phonemes.*` | 39 phonemes, acoustic targets, expansion into segments (closure, burst, breath) |
| `engine/lexicon.*` | Dictionary, letter-to-sound, numbers, syllables |
| `engine/score.*` | `Note`, `compileScore`, `evalFrame` (pure function of position), `placeSegments`, `layoutSpeech` |
| `engine/audition.*` | Plays one note alone, as it sounds in its word |
| `engine/synth.*` | Klatt core and `renderScore` |
| `engine/player.*` | `Player` (real-time, crossfades on jumps) and `ScoreExchange` (lock-free hand-off) |
| `plugin/NoteModel.*` | The editable notes: trimming, undo, saving, clipboard, insert and delete time |
| `plugin/Processor.*`, `Editor.*` | JUCE processor and the window |
| `plugin/Lyrics.*` | Fitting words to notes, splitting, pronunciations |
| `plugin/NoteStrip.*` | The settings strip under the piano roll |
| `plugin/MidiImport.*` | Reads melodies from MIDI files |
| `plugin/PianoRoll.*` | Drawing and gestures. Independent of the processor, so tests drive it directly |
| `plugin/Look.h`, `Examples.*` | Colours; the example songs |
| `cli/`, `demos/` | WAV renderer and demo scores |
| `tests/tests.cpp` | Engine tests, ten groups |
| `tests/notes.cpp`, `roll.cpp`, `lyrics.cpp` | One program: note model, gestures, words, strip and MIDI import |
| `tests/processor.cpp` | Preview, single notes and window size |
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
- `NoteModel` belongs to the message thread. The host may save and load on any thread, so the processor keeps `saved`, a copy of the notes behind `stateLock`. A load publishes sound at once and the model adopts it on the message thread. An edit reaches the sound and `saved` within 50 ms, or at once when the host saves on the message thread.
- A note with no lyric is a placeholder: it is saved empty and sung as "la" (`NoteModel::withPlaceholders`).
- MSVC takes `this` in a nested lambda's capture initializer to be the outer lambda. Make such values before the lambda.
- `TextEditor::onFocusLost` is called late, from a message. The lyric boxes override `focusLost` instead, because by then the box may be open on another note. Headless tests do not show this; the standalone app under Xvfb with `xdotool` does.
- Wrap edits made of several calls in `NoteModel::Group`, so that they are one undo step.
- State version 2 holds a `NOTES` tree. Version 1 (milestone 2) held only a tune number, which `setStateInformation` converts using `exampleNotes`, so keep the order of the examples.
- `ScoreExchange::publish` and `collect` must not run at the same time as each other. The processor guards them with `stateLock`.
- Parameter changes can arrive on the audio thread, so do not compile in a parameter callback.
- Latency is zero because `Player` reads the score slightly ahead. Do not report resampler latency, whatever `HANDOFF.md` says.
- `compileScore` keeps at most 48 segments per note (`kMaxSegs`) and silently drops the rest. Very long text on one note hits this. `Event::cut` records it, and the piano roll shows a warning.
- `compileScore` skips notes with zero length and drops the earlier of two notes with the same start. `NoteModel` prevents both, and `PianoRoll::refresh` relies on one event per note.
- Speak words stretch to at most twice their natural length, then go silent.
- Ableton calls MIDI 60 "C3". The CLI's score files call it "C4". Label the piano roll Ableton's way.
- If playback or the host's loop starts exactly on a note, the consonants before the beat are cut. This is accepted for version 1 and documented. The plugin's own loop keeps them; see `HANDOFF-M4.md`.
- Notes are in quarter notes. The test tunes start at beat 0, so bar 1.

## Voice: known weak spots

Not blockers; the user has not raised them. In speech-recognition checks, "puck" was heard as "park", "Judge" as "Jog" and "Vera chewed" was misheard. "All for" in the vintage "Daisy Bell" sometimes comes out as "old for" since syllable-final L was strengthened, although the user prefers the new version.

The Fred recordings are in `fred-samples/`, on the user's machine only. They are git-ignored, for comparison only, and must never be published or copied into the code.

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
