// Reads a melody from a MIDI file.
#pragma once
#include "NoteModel.h"

struct MidiMelody {
    juce::String name;              // track name, or "Track 2", with the channel if a track holds several
    std::vector<rv::Note> notes;    // no overlaps; time 0 is the start of the file
    int dropped = 0;                // notes left out because a higher one was sounding
    bool hasLyrics = false;
};
struct MidiImport {
    std::vector<MidiMelody> melodies;
    juce::String error;             // set when nothing could be read
};
MidiImport readMidi(juce::InputStream&);
