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

## Using the piano roll (version 0.3.0)

Words cannot be typed yet; that comes next. New notes sing "la".

| To do this | Do this |
|---|---|
| Add a note | Double-click empty space. Keep the button down and drag to set the length |
| Delete a note | Double-click it, or select it and press Delete |
| Move, or change the length | Drag the note, or drag one of its edges |
| Copy while dragging | Hold Ctrl |
| Ignore the grid | Hold Alt while dragging |
| Select several | Drag over empty space, or Shift+click |
| Change pitch | Up and Down; with Shift, an octave |
| Move or resize in grid steps | Left and Right; with Shift, change the length |
| Draw mode | B. Drag to draw, click a note to delete it |
| Cut, copy, paste, duplicate, select all, undo, redo | Ctrl+X, C, V, D, A, Z, Y |
| Set the start marker | Click the ruler. Preview and Paste start there |
| Scroll | Mouse wheel; with Shift, sideways. Or drag the ruler sideways |
| Zoom | Ctrl+wheel for time, Alt+wheel for pitch. Or drag the ruler up and down |
| Insert or delete bars | Right-click |

A note you move or add stays whole, and shortens or replaces whatever it lands on. Bar numbers assume that the whole song has the same time signature as the current position.

## What to check (second milestone 3 test build)

The bottom right corner of the plugin window should say "version 0.3.0".

1. Draw a short melody, then move, resize, copy and delete some notes. Does anything feel different from Live's own piano roll?
2. Do you hear each note as you add it or change its pitch, with Live stopped?
3. Click in the piano roll and press Space. Does Live start and stop?
4. Edit notes while Live is playing. Are there any clicks or dropouts?
5. Does the playhead follow Live, and do the bar numbers agree?
6. Drag the corner to resize the window, then save, close and reopen the set. Are the notes and the window size the same?

The examples start at bar 1. "Daisy Bell" has three beats to the bar, so it drifts against a 4/4 set.
