#include "audition.h"
#include <algorithm>

namespace rv {

static bool continues(const Note& n) { return (n.lyric == "+" || n.lyric == "-") && n.phonemeOverride.empty(); }

CompiledScore compileAudition(const std::vector<Note>& song, const Note& target, const Lexicon& lex, double bpm) {
    std::vector<Note> word;
    size_t at = 0, i = 0;
    while (i < song.size() && (target.id == 0 || song[i].id != target.id)) ++i;
    if (i < song.size()) {
        size_t a = i, b = i + 1;
        if (continues(target)) while (a > 0 && continues(song[a])) --a;
        while (b < song.size() && continues(song[b])) ++b;
        word.assign(song.begin() + long(a), song.begin() + long(b));
        at = i - a;
        const double start = word[at].startPpq, length = word[at].lengthPpq;
        word[at] = target; // it may be in the middle of a drag, so keep its place in the word
        word[at].startPpq = start;
        word[at].lengthPpq = length;
    } else word = {target};

    CompiledScore cs = compileScore(word, lex);
    if (at >= cs.events.size()) return {};
    Event e = std::move(cs.events[at]);
    const double beatsPerSecond = std::max(1.0, bpm) / 60;
    e.end = e.start + std::clamp(e.end - e.start, 0.3 * beatsPerSecond, 1.0 * beatsPerSecond);
    CompiledScore one;
    one.endPpq = e.end;
    one.events.push_back(std::move(e));
    return one;
}

void Auditioner::play(CompiledScore s) { scores_.publish(std::make_unique<CompiledScore>(std::move(s))); }

void Auditioner::process(bool allowed, double bpm, const VoiceParams& v, float* out, int n) {
    // Each request is a new score, and the old one is still alive when it is made, so the address always changes.
    const CompiledScore* s = scores_.acquire();
    if (s != last_) {
        last_ = s;
        playing_ = s && !s->events.empty();
        if (playing_) {
            const Event& e = s->events[0];
            ppq_ = e.start - double(e.onsetDur * v.consonants) * bpm / 60; // start with the opening consonants
            end_ = e.end;
        }
    }
    playing_ = playing_ && allowed && ppq_ < end_;
    player_.process(s, {ppq_, bpm, playing_}, v, out, n);
    if (playing_) ppq_ += n * bpm / 60 / rate_;
}

} // namespace rv
