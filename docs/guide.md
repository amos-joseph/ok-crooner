# OK Crooner guide

OK Crooner is a singing and speaking synthesizer with the voice of an old computer. Draw notes, type words on them, and it sings or speaks them in time with your song. It is a VST3 plugin for Windows, made for and tested in Ableton Live 12. It also runs on its own, without a DAW.

![The OK Crooner window](images/window.png)

## Install

1. Unzip the download.
2. Copy `OK Crooner.vst3` into `Documents\VST3`. Create that folder if you don't have it. `OK Crooner.vst3` is itself a folder: copy all of it.

OK Crooner is not signed with a paid certificate, so Windows may warn you when you download it or open `OK Crooner.exe`. If you see "Windows protected your PC", click **More info**, then **Run anyway**. Only do this with a copy from the project's own [releases page](https://github.com/amos-joseph/ok-crooner/releases).

### Turn on the folder in Live

1. Open Settings > Plug-Ins.
2. Turn on the VST3 custom folder and choose `Documents\VST3`.
3. Click Rescan.

To update, close Live and replace `OK Crooner.vst3` with the new one. To remove the plugin, delete it. Your presets are kept in `Documents\OK Crooner`.

## Your first words

1. In Live's browser, find OK Crooner under Plug-Ins and drag it to a MIDI track.
2. Double-click in the plugin's grid to add a note. It sings "la".
3. Press Enter, type a word, and press Enter again.
4. Go to bar 1 in Arrangement View and press play.

The notes live inside the plugin, so the MIDI track itself stays empty. **Preview** plays without Live, from the start marker.

## The piano roll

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
| Set a loop | Drag in the strip above the ruler |
| Turn the loop on or off | **Loop**, or L |
| Loop the selected notes | Ctrl+L |
| Choose a key and scale | The **Scale** button above the piano keys |
| Hide or show the notes outside the scale | G |
| Scroll | Mouse wheel; with Shift, sideways. Or drag the ruler sideways |
| Zoom | Ctrl+wheel for time, Alt+wheel for pitch. Or drag the ruler up and down |
| Insert or delete bars | Right-click |

A note you move or add stays whole, and shortens or replaces whatever it lands on. Bar numbers assume that the whole song has the same time signature as the current position.

## Looping

Drag in the strip above the ruler to mark a section. Drag its ends to adjust it, or its middle to move it. It keeps to the grid unless you hold Alt. The **Loop** button and L turn it on and off. If nothing is marked yet, they loop the selected notes, or four bars from the start marker.

- While Loop is on, only the marked section is heard. Everything before and after it is left out.
- When you press play in Live, the section starts from its beginning, or from Live's position if that is inside the loop. It then repeats for as long as Live plays. If Live jumps to another place, the same happens again.
- Use whole bars to stay in time with the rest of the song. Any other length shifts against it on each pass.
- **Preview** repeats the section until you stop it. It starts at the start of the loop, or at the start marker if that is inside the loop.
- **An export from Live includes the repeats**, starting from the first bar you export. Check that Loop is off if you don't want them.
- The loop is saved with the project. Undo does not affect it, and inserting or deleting bars does not move it.

## Key and scale

Click **Scale**, above the piano keys, to choose a key and one of 35 scales. The names are those of Live 12. The rows of the scale turn lighter, the others darker, and the rows of the key note are tinted.

**Hide notes outside the scale** in the same menu, or G, leaves only the rows of the scale. While they are hidden:

- Dragging, Up and Down move notes by steps of the scale. Shift+Up and Shift+Down still move an octave.
- A note outside the scale keeps its row, which is darker, so you can always see everything you hear. The row goes when its last note does.
- Pasted and imported notes keep their pitches, even outside the scale.

To move notes into the scale, select them, right-click and choose **Fit to scale**. Each goes to the nearest note of the scale, or to the lower one if two are equally near.

Choosing a scale never changes the sound. It is saved with the project, Undo does not affect it, and it is separate from the scale set in Live.

## Words

![The settings of the selected notes](images/note-strip.png)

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

![The voice knobs with the Feminine preset](images/voice-knobs.png)

These change the whole voice, and all of them can be automated in Live. Double-click a knob to reset it. The **Voice** button hides or shows the row.

| Knob | What it does |
|---|---|
| Vintage / Clean | The narrow sound of an old computer, or the full range |
| Size | Small to large mouth and throat |
| Gender | More masculine to the left, more feminine to the right. It does not move your notes. The feminine side works best from about E2 up, and better still from A2 |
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
- Undo covers notes, not knobs, presets, the loop or the scale.

## Good to know

- One plugin sings one note at a time. For harmonies, add it to more tracks.
- The words are English.
- If playback starts exactly on a note, the consonants before the beat are cut off. Start a little earlier. Repeats of the plugin's own loop keep them.
- Words are clearest between C1 and E4. Higher notes stay in tune, but the words blur.
- If a note is marked as having too much text, use **Split** or add more notes.

## License

OK Crooner is free software under the [GNU Affero General Public License, version 3](https://www.gnu.org/licenses/agpl-3.0.html). It comes with no warranty. The [source code](https://github.com/amos-joseph/ok-crooner) is on GitHub. The music you make with it is yours.

It contains the CMU Pronouncing Dictionary, Flite's letter-to-sound model, JUCE and other third-party software; see `THIRD_PARTY_LICENSES.txt`. VST is a registered trademark of Steinberg Media Technologies GmbH. Ableton Live is a trademark of Ableton AG. OK Crooner is not connected with either company.
