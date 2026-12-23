// Plays one note on its own while the song is stopped, so that edits can be heard.
#pragma once
#include "player.h"

namespace rv {

// The target as it sounds in its word: a "+" note sings its own syllable, a "-" note the vowel it holds.
// `song` is sorted and does not overlap. A target whose id is not in the song is treated as a word of its own.
CompiledScore compileAudition(const std::vector<Note>& song, const Note& target, const Lexicon&, double bpm);

class Auditioner {
public:
    void prepare(double hostRate) { player_.prepare(hostRate); rate_ = hostRate; playing_ = false; }
    void play(CompiledScore);                    // message thread
    void collect() { scores_.collect(); }        // message thread
    // Audio thread. `allowed` is false while the song plays; requests made then are dropped.
    void process(bool allowed, double bpm, const VoiceParams&, float* out, int n); // overwrites `out`

private:
    ScoreExchange scores_;
    Player player_;
    const CompiledScore* last_ = nullptr; // only compared, never read through
    double rate_ = 44100, ppq_ = 0, end_ = 0;
    bool playing_ = false;
};

} // namespace rv
