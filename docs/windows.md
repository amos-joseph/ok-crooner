# Building and testing on Windows

## Build

You need Visual Studio with the "Desktop development with C++" workload, and Git.

1. Open PowerShell in the project folder. (In File Explorer, open the folder, type `powershell` in the address bar and press Enter.)
2. Run:

       powershell -ExecutionPolicy Bypass -File .\build-windows.ps1

The first run downloads JUCE and compiles all of it. Later runs only rebuild what changed. The script tests the engine, then copies `RetroVox.vst3` to `Documents\VST3`. Close Live before running it again, because Live keeps the plugin file open.

## Load it in Ableton Live

1. Open Settings > Plug-Ins.
2. Turn on the VST3 custom folder and choose the `VST3` folder that the script printed.
3. Click Rescan.
4. In the browser, find RetroVox under Plug-Ins and drag it to a MIDI track.
5. In Arrangement View, go to bar 1 and press play. No MIDI notes are needed.

## What to check (milestone 2)

- Playing from bar 1 sings the tune, in time with Live's metronome.
- Clicking elsewhere in the timeline, or looping a section, continues from the right place without clicks.
- Changing the tempo changes the speed but not the pitch.
- Two tracks can play different test tunes at once.
- Saving, closing and reopening the set keeps the tune, voice and output settings.
- Exporting audio sounds the same as playback.

The test tunes always start at bar 1 and play once. Live's metronome counts four beats to the bar, while "Daisy Bell" is a waltz with three, so its accents drift against the bar lines. That is expected.
