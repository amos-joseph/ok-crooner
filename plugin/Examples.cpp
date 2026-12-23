#include "Examples.h"

std::vector<rv::Note> exampleNotes(int index, const rv::Lexicon& lexicon) {
    if (index == 2) return rv::layoutSpeech("Hello, I am a computer. It sure is great to get out of that bag.", lexicon, 120, 43);
    struct N { const char* lyric; int pitch; double length; }; // an empty lyric is a rest
    static const std::vector<N> daisy = {
        {"Daisy", 62, 3}, {"+", 59, 3}, {"Daisy", 55, 3}, {"+", 50, 3}, {"give", 52, 1}, {"me", 54, 1}, {"your", 55, 1},
        {"answer", 52, 2}, {"+", 55, 1}, {"do", 50, 5}, {"", 0, 1}, {"I'm", 57, 3}, {"half", 62, 3}, {"crazy", 59, 3}, {"+", 55, 3},
        {"all", 52, 1}, {"for", 54, 1}, {"the", 55, 1}, {"love", 57, 2}, {"of", 59, 1}, {"you", 57, 5}};
    static const std::vector<N> hello = {{"hello", 48, 1}, {"+", 52, 1}, {"world", 55, 1}, {"-", 52, 1}, {"-", 48, 4}};
    std::vector<rv::Note> notes;
    double at = 0;
    for (auto& s : index == 0 ? daisy : hello) {
        rv::Note n;
        n.id = notes.size() + 1;
        n.lyric = s.lyric;
        n.midiPitch = s.pitch;
        n.startPpq = at;
        n.lengthPpq = s.length;
        at += s.length;
        if (*s.lyric) notes.push_back(n);
    }
    return notes;
}
