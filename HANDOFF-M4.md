# OK Crooner: handoff for milestone 4 (voice controls, presets, release)

Started 2026-12-24. Read this first, then [HANDOFF-M3.md](HANDOFF-M3.md), whose decisions, code map and warnings still apply. `HANDOFF.md` is the original plan.

## Where things stand

- **0.5.0 (voice controls) and 0.6.0 (presets): done.** The user tried them and said that the presets sound good. Their one complaint: the feminine settings were not very feminine.
- **0.6.1, new feminine side of Gender: done.** The user said that it sounds much better.
- **1.0.0: prepared, not released.** The Examples button is gone at the user's request, and the guide, notices and packaging script are written. `exampleNotes` stays, because sets from milestone 2 hold only a tune number.
- Left for the user: rename the repo to `ok-crooner` (the guide, README and `SOURCE.txt` already link to that name), do the trademark check, build with `-Release` on Windows, try the plugin from the zip, and publish it. See `docs/windows.md`. The packaging script was tested only with PowerShell 7 on Linux and stand-in plugin files.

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
- Gender moves each formant by a different amount, by vowel. The feminine side was set so that full feminine lands near typical published formant values for women (Peterson and Barney, quoted from memory). It also softens the source and adds a little breath. The masculine side is a guess that the user has not complained about.
- What made it work: front vowels need F2 about 35 % higher, and F4 must rise as well. Raising all formants by 15 to 18 % (0.5.0) still sounded male. Breath and a softer source alone made little difference.
- Two public classifiers (`Xenova/wav2vec2-large-xlsr-53-gender-recognition-librispeech` and `prithivMLmods/Common-Voice-Gender-Detection-ONNX`) agreed with the user about 0.6.0, and both hear full feminine as female from MIDI 52 up. Below that, pitch wins. They are a rough guide, not a replacement for listening.
- Formants pushed near the top of the range are widened. Without this they pile up and whistle.
- An older project lacks the new settings, so `setStateInformation` fills in neutral values. State version is still 2.
- `retrovox-cli` takes `--size`, `--gender`, `--brightness`, `--breath`, `--consonants`, `--intonation`, `--vibrato` and `--glide`.

## How presets work

- `plugin/Presets.*`: `PresetBank` holds the built-in list and reads the user's folder. Message thread only. The file name is the preset's name. Anything missing from a file is neutral.
- The project saves only the preset's name; the knobs are saved as parameters. `*` is worked out by comparing the two.
- A project from before presets has no name, so `guess` picks the built-in preset that matches its knobs, or Default.
- The name is typed in a box inside the plugin window, not a separate dialog, because hosts handle those badly.

Speech recognition (two sentences, 17 words) got every word at neutral. The worst single settings were Size at its largest, with 4 words wrong, and Consonants at its longest, with 3 wrong. This is a rough check, not a judgement of the sound.
