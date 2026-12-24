// The three fixed tunes of milestone 2. A project saved back then holds only a tune number, 0 to 2, and still has to
// open with its notes, so keep these and their order.
#pragma once
#include "score.h"

std::vector<rv::Note> exampleNotes(int index, const rv::Lexicon&);
