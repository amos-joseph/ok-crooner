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
5. Open the plugin window, click Examples and choose a song. In Arrangement View, go to bar 1 and press play. No MIDI notes are needed.

## What to check (milestone 3, first test build, version 0.2.0)

The bottom right corner of the plugin window should say "version 0.2.0". If it does not, rescan the plug-ins.

1. **Keys.** In the key test, click the box on the left and press every key listed. Then click the area on the right and do the same. Keys turn orange when they reach the plugin.
2. Watch whether Live also reacts, for example by starting playback on Space or undoing something on Ctrl+Z.
3. Click **Copy results** and paste them into the chat, along with anything Live did.
4. **An old set.** Open a set saved with the previous version. It should play the same tune as before.
5. **Saving.** Load an example, save the set, close it and open it again. The notes should still be there.

The examples start at bar 1 and play once. "Daisy Bell" is a waltz with three beats to the bar, so it drifts against Live's four-beat metronome. That is expected.
