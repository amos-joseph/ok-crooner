// Text -> phonemes -> syllables. Never used on the audio thread.
#pragma once
#include "phonemes.h"
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace rv {

struct Syllable {
    std::vector<Phoneme> onset, coda;
    Phoneme vowel;
    bool hasVowel = true; // false only for overrides such as "S" or "SH"
};

class Lexicon {
public:
    // Text in cmudict.dict format. The lexicon keeps its own copy.
    void load(std::string text);
    bool loadFile(const std::string& path);
    size_t size() const { return first_.size(); }

    // All dictionary pronunciations of one word; empty if absent.
    std::vector<std::vector<Phoneme>> lookup(std::string_view word) const;

    // Dictionary, then letter-to-sound. Handles case, punctuation, numbers and hyphens.
    std::vector<Phoneme> pronounce(std::string_view text, int alternate = 0) const;

private:
    std::vector<Phoneme> pronounceWord(const std::string& word, int alternate) const;
    std::string text_;
    std::unordered_map<std::string_view, size_t> first_; // word -> offset of its first line
};

std::vector<std::string> normalizeWords(std::string_view text); // lower case, numbers expanded
std::vector<Phoneme> letterToSound(std::string_view lowerCaseWord);
std::vector<Syllable> syllabify(const std::vector<Phoneme>& phones);
std::string toString(const std::vector<Syllable>& s); // "HH AH0 | L OW1"

} // namespace rv
