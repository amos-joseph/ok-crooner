# OK Crooner: handoff for milestone 4 (voice controls, presets, release)

Started 2026-12-24. Read this first, then [HANDOFF-M3.md](HANDOFF-M3.md), whose decisions, code map and warnings still apply. `HANDOFF.md` is the original plan.

## Where things stand

- **0.5.0 (voice controls) and 0.6.0 (presets): done.** The user tried them and said that the presets sound good. Their one complaint: the feminine settings were not very feminine.
- **0.6.1, new feminine side of Gender: done.** The user said that it sounds much better.
- **1.0.0: released 2026-12-24.** https://github.com/amos-joseph/ok-crooner/releases/tag/v1.0.0, tag `v1.0.0` on `c613eac`. The user built the zip on Windows with `-Release` and tested it. The agent checked the published download: contents, version, plugin IDs, source link, and no personal paths inside.
- **1.1.0 (looping): released 2026-12-24.** https://github.com/amos-joseph/ok-crooner/releases/tag/v1.1.0, tag `v1.1.0` on `10552ce`. The user tried looping in Live and said that it works. The agent checked the published download in the same way as for 1.0.0. See "The loop" below.
- **1.2.0 (key and scale): released 2026-12-25.** https://github.com/amos-joseph/ok-crooner/releases/tag/v1.2.0, tag `v1.2.0` on `1dd2c00`. The user tried it and said that it works. The agent checked the published download in the same way as for 1.0.0. See "Key and scale" below.
- The user asked about a stronger Vibrato knob, then withdrew it: the test notes were too short. Vibrato fades in over the first 0.4 s of a note, and Speak notes ignore it. Leave it as it is.
- The Examples button was removed at the user's request. `exampleNotes` stays, because sets from milestone 2 hold only a tune number.
- The repo is now `ok-crooner`; the old address redirects.
- Open: the user has not said whether they did the trademark search for the name.
- All four milestones of the plan are done. Ideas for later are at the end of section 4 in `HANDOFF.md`. The user has not chosen any.

People may now have songs that depend on how 1.0.0 sounds. Do not change the sound of existing settings without asking the user.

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
- The user does the trademark check.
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

## The loop

New in 1.1.0, at the user's request. The user tested it in Live on Windows.

Decisions from the user:

- It works in Preview and while the host plays. Only the section is heard while it is on. (The first version played the song up to the loop first. The user tried it and called that a bug.) When the host starts or jumps, the section begins at its start, or at the host's position if that is inside it, just as Preview does from the marker. (Lining the repeats up with the host's bars made bars 2-6 begin at bar 6 with the host at bar 1. The user called that a bug.) Exports include the repeats, and match playback started from the same place.
- Set it in the strip above the ruler, with the Loop button, L, Ctrl+L or "Loop selection". It snaps to the grid.
- It is saved with the project, but is not in undo, not automatable, and not moved by inserting or deleting bars.
- The first word keeps its opening consonants on every repeat. Notes across the loop's ends are cut there, and picked up part of the way through.
- Changes are heard at once, or when the mouse is released. The playhead shows the place being sung.

How it works: `withLoop` in `engine/score.cpp` writes only the section into the compiled score, three times. `evalFrame` maps every position onto the second pass, which has a pass on either side of it. `processBlock` keeps `hostShift`, the distance between the host and the place being played, until the host stops or jumps. So the position given to `Player` never jumps at the join, and the voice runs on through the join. `Event::headCut` and `tailCut` hold what the loop cuts off a note, so the rest is laid out as in the whole note. Without a loop, the output is identical to 1.0.0; keep it so. State version is still 2: `loop`, `loopStart` and `loopEnd` are absent in older projects, which means no loop.

## Key and scale

Asked for by the user after 1.1.0.

Decisions from the user:

- Hiding removes whole rows. A row outside the scale stays while a note is on it, is drawn darker, and accepts other notes. It never goes in the middle of a drag.
- The same scales as Live 12. Ableton does not publish the list. Names, order and notes come from community sources that agree with each other (the `chord-overlay-m4l` device and an issue in `transit-audio/transit`), not from Live itself, so the user should compare them with Live.
- One button above the piano keys, with a menu. G hides and shows. (Live's published shortcuts do not list G for this.)
- While hiding, dragging and Up/Down move by steps of the scale, and Shift+Up/Down by an octave. Otherwise by semitones, as before.
- "Fit to scale" in the right-click menu: selected notes only, ties go down. Pasting and importing never change pitches.
- Every key is labelled while hiding, only the key note while a scale is shown, and only C without a scale. Sharps, never flats.
- Saved with the project, not in undo, not automatable, and never changes the sound.

How it works: `plugin/Scale.h` holds the list and the arithmetic. `View::rows` lists the pitches shown, and `View::top` counts in rows, not pitches. Always go through `yOf`, `pitchAt` and `rowOf`. `buildRows` runs when the notes or the scale change, and keeps the middle of the view in place. The project stores the scale's name (`scale`, `scaleRoot`, `scaleHide`), so never rename one. State version is still 2; without them, there is no scale.

## How presets work

- `plugin/Presets.*`: `PresetBank` holds the built-in list and reads the user's folder. Message thread only. The file name is the preset's name. Anything missing from a file is neutral.
- The project saves only the preset's name; the knobs are saved as parameters. `*` is worked out by comparing the two.
- A project from before presets has no name, so `guess` picks the built-in preset that matches its knobs, or Default.
- The name is typed in a box inside the plugin window, not a separate dialog, because hosts handle those badly.

Speech recognition (two sentences, 17 words) got every word at neutral. The worst single settings were Size at its largest, with 4 words wrong, and Consonants at its longest, with 3 wrong. This is a rough check, not a judgement of the sound.
