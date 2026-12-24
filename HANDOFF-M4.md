# OK Crooner: handoff for milestone 4 (voice controls, presets, release)

Started 2026-12-24. Read this first, then [HANDOFF-M3.md](HANDOFF-M3.md), whose decisions, code map and warnings still apply. `HANDOFF.md` is the original plan.

## Where things stand

- **0.5.0, voice controls: builds on the user's Windows machine.** They then asked for the presets, but have not said what they think of the sound of Gender, Whisper and the ends of the ranges. Ask again.
- **0.6.0, presets: built. The user has not yet tried it.**
- 1.0.0, guide, notices and download: not started.

## Decisions from the user, 2026-12-24

- Controls: Size, Gender, Brightness, Breath, Consonants, Intonation, Vibrato, Glide, Output, and the Vintage/Clean switch. All can be automated. No transpose control.
- Gender is separate from Size and does not move notes.
- Vibrato and Glide add to each note's own settings. Breath at maximum is a full whisper. The ends of the ranges may be extreme.
- Knobs in one row below the note settings, with a button to hide them. Hiding is saved with the project.
- Presets: Default, Clean, Giant, Tiny, Whisper, Monotone, Old Radio, Overexcited, Feminine, Androgynous. They hold the knobs and Vintage/Clean, but not notes, lyrics or Output.
- Preset menu shows the name, with `*` after a change; picking it again restores it. Double-click resets a knob. Undo stays for notes only. The user's own presets go in `Documents\OK Crooner\Presets`.
- If the host automates a knob, the automation wins over a preset.
- Release: a Windows zip on GitHub Releases with the plugin, the standalone app, a one-page guide with pictures, and licenses. No installer. The build script makes the zip on the user's PC.
- **No GitHub automation of any kind.**
- The user renames the repo to `ok-crooner` before the release, and does the trademark check.
- No general retuning of the voice; fix only words the user names.
- **Always ask before each push.** Each approval covers one push.

## How the controls work

- `engine/voice.*`: `Controls` (what the user sees) and `shape`, which turns them into `VoiceParams`. Neutral controls give exactly `VoiceParams{}`, so songs from before 0.5.0 sound the same. Tests hold this; keep it true.
- `approach` smooths the controls inside `Player`. Resonances move more slowly than the rest because quick changes release their energy as a thump.
- Gender moves each formant by a different amount, by vowel, and changes how long the vocal folds stay open, the tilt and a little breath. The amounts are the agent's approximations of typical differences between adult voices, not taken from a specific source.
- Formants pushed near the top of the range are widened. Without this they pile up and whistle.
- An older project lacks the new settings, so `setStateInformation` fills in neutral values. State version is still 2.
- `retrovox-cli` takes `--size`, `--gender`, `--brightness`, `--breath`, `--consonants`, `--intonation`, `--vibrato` and `--glide`.

## How presets work

- `plugin/Presets.*`: `PresetBank` holds the built-in list and reads the user's folder. Message thread only. The file name is the preset's name. Anything missing from a file is neutral.
- The project saves only the preset's name; the knobs are saved as parameters. `*` is worked out by comparing the two.
- A project from before presets has no name, so `guess` picks the built-in preset that matches its knobs, or Default.
- The name is typed in a box inside the plugin window, not a separate dialog, because hosts handle those badly.

Speech recognition (two sentences, 17 words) got every word at neutral. The worst single settings were Size at its largest, with 4 words wrong, and Consonants at its longest, with 3 wrong. This is a rough check, not a judgement of the sound.
