// Edits that need the dictionary: fitting words to notes, splitting them, and changing how they sound.
#pragma once
#include "NoteModel.h"

namespace lyrics {
using Ids = NoteModel::Ids;

struct Leftover { int words = 0, notes = 0, placed = 0; };

int syllables(const rv::Note&, const rv::Lexicon&);
// One syllable per note, adding "+" for the later ones. Notes without a word are left alone.
Leftover assign(NoteModel&, Ids, const juce::String& text, const rv::Lexicon&);
// Divides each word's note into equal parts. Notes that already follow with "+" count. Returns how many words were split.
int split(NoteModel&, const Ids&, const rv::Lexicon&);
// Naturally timed Speak notes.
Ids speak(NoteModel&, const juce::String& text, double at, double bpm, const rv::Lexicon&);

// The note that carries the word sung on notes[i]: itself, or the one before its "+" and "-" notes.
size_t wordOf(const std::vector<rv::Note>&, size_t i);
// The dictionary's pronunciations of a single word; empty when it is not in the dictionary, or is several words.
std::vector<std::vector<rv::Phoneme>> alternates(const rv::Note&, const rv::Lexicon&);
std::vector<rv::Phoneme> sounds(const rv::Note&, const rv::Lexicon&);
bool setSounds(NoteModel&, uint64_t id, const juce::String&); // false if it is not valid; empty goes back to the dictionary
void setAlternate(NoteModel&, uint64_t id, int index);

const char* exampleWord(rv::Ph);
} // namespace lyrics
