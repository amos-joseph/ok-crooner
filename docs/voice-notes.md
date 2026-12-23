# Voice notes

## What the reference recordings showed

Measured from recordings made with `say -v Fred`. They are used for comparison only and are not in this repository.

- The voice is synthesized at **11,025 Hz** and doubled to 22,050 Hz by plain linear interpolation (every other sample is the mean of its neighbours, to within rounding). That leaves quiet mirror images of the formants between 5.5 and 11 kHz, which are part of the sound.
- Pitch sits near 100 Hz, rises to about 150 Hz on stressed words, falls to about 77 Hz at the end of a statement and rises to about 155 Hz for a question.
- Voicing is perfectly regular. Stop closures are completely silent.

## Choices that follow from this

- The default **vintage** mode runs the core at 11,025 Hz with the same linear interpolation. **Clean** mode runs at 22,050 Hz.
- Source defaults (open quotient 0.70, 1.9 kHz tilt) were chosen by comparing vowel spectra; the match is about 3 dB RMS up to 3.3 kHz.
- Voiced stops keep a faint hum during the closure, unlike the reference, because it makes B, D and G easier to tell from P, T and K.
- Frames are read 2.5 ms ahead so that voicing is audible on the beat.
- Vowels are shorter before voiceless consonants and longer before voiced ones. Speech-recognition checks showed "duck" heard as "dug" without this.
- Words with no pause between them are linked, as in connected speech ("get out" has a flapped T).
