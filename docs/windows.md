# Building and testing on Windows

## Build

You need Visual Studio with the "Desktop development with C++" workload, and Git.

1. Open PowerShell in the project folder. (In File Explorer, open the folder, type `powershell` in the address bar and press Enter.)
2. Run:

       powershell -ExecutionPolicy Bypass -File .\build-windows.ps1

The first run downloads JUCE and compiles all of it. Later runs only rebuild what changed. The script tests the engine, then copies `OK Crooner.vst3` to `Documents\VST3`. Close Live before running it again, because Live keeps the plugin file open.

## Load it in Ableton Live

1. Open Settings > Plug-Ins.
2. Turn on the VST3 custom folder and choose the `VST3` folder that the script printed.
3. Click Rescan.
4. In the browser, find OK Crooner under Plug-Ins and drag it to a MIDI track.
5. Open the plugin window, click Examples and choose a song. In Arrangement View, go to bar 1 and press play. No MIDI notes are needed.

## Using the piano roll

A new note sings "la" until you give it a word.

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

## Words

- Select a note and press Enter to type its word. Space or Tab goes to the next note, Shift+Tab goes back, Enter finishes and Escape cancels.
- `+` sings the word's next syllable. `-` holds the vowel at a new pitch.
- **Split** divides the selected words into one note per syllable.
- To paste a line of text, select the notes first and press Ctrl+V. Each note gets one syllable. With nothing selected, the line is spoken from the start marker, at a natural speed for the current tempo.
- **Sing** and **Speak** switch the selected notes. Sung notes are orange, spoken ones blue.
- The sounds of each note are shown under it. If a word is pronounced wrongly, try **Other** for the dictionary's alternatives, or edit the Sounds box. **Sound list** shows all 39 sounds. Clear the box to go back to the dictionary.
- The sliders apply to every selected note. Double-click one to reset it.

## MIDI files

Click **Import MIDI**, or drag a file onto the window. The melody goes in at the start marker and replaces only the bars it covers. Chords keep their highest note. Lyrics in the file are used, and its tempo is ignored.

## Voice knobs

These change the whole voice, and all of them can be automated in Live. Double-click a knob to reset it. The **Voice** button hides or shows the row.

| Knob | What it does |
|---|---|
| Vintage / Clean | The narrow sound of an old computer, or the full range |
| Size | Small to large mouth and throat |
| Gender | More masculine to the left, more feminine to the right. It does not move your notes, so also try notes up to an octave higher or lower |
| Brightness | Dark to buzzy |
| Breath | Adds air up to 60 %, then turns into a whisper |
| Consonants | Short to long |
| Intonation | How much the melody of Speak notes moves. 0 % is a monotone, 100 % is natural |
| Vibrato, Glide | Added to the settings of each sung note |
| Output | Level |

## Presets

The button above Vintage / Clean shows the preset. Click it to choose another, or to save your own with **Save as...**

- A preset sets the voice knobs and Vintage / Clean. It leaves your notes, lyrics and Output alone.
- `*` after the name means that a knob has moved since. Choose the preset again to restore it.
- Your own presets are files in `Documents\OK Crooner\Presets`. To share one, send the file. To add one, put it in that folder. **Open the presets folder** in the menu takes you there.
- If a knob is automated in Live, the automation wins over the preset.
- Undo covers notes, not knobs or presets.

## What to check (version 0.6.0)

The bottom right corner of the plugin window should say "version 0.6.0".

1. Try all ten presets on a song with sung and spoken notes. Which ones need changing, and how?
2. Move a knob. Does `*` appear, and does choosing the preset again restore it?
3. Save a preset of your own. Can you type its name in Live, including spaces?
4. Open the presets folder from the menu. Is your file there?
5. Load your preset in a second set. Then delete it from the menu; it should land in the recycle bin.
6. Save, close and reopen a set. Does it show the same preset?
