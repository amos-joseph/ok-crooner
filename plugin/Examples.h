// Ready-made songs for the Examples menu. Milestone 2 saved these as tune 0, 1 and 2, so keep the order.
#pragma once
#include "score.h"

constexpr const char* kExampleNames[] = {"Daisy Bell", "Hello World", "Spoken introduction"};
std::vector<rv::Note> exampleNotes(int index, const rv::Lexicon&);
