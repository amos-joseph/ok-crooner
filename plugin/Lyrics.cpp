#include "Lyrics.h"
#include <algorithm>
#include <set>

namespace lyrics {
static bool continues(const rv::Note& n) { return (n.lyric == "+" || n.lyric == "-") && n.phonemeOverride.empty(); }
static rv::Note* withId(std::vector<rv::Note>& ns, uint64_t id) {
    auto it = std::find_if(ns.begin(), ns.end(), [&](auto& n) { return n.id == id; });
    return it == ns.end() ? nullptr : &*it;
}

std::vector<rv::Phoneme> sounds(const rv::Note& n, const rv::Lexicon& lex) {
    if (!n.phonemeOverride.empty()) return n.phonemeOverride;
    return lex.pronounce(NoteModel::isBlank(n) ? std::string(NoteModel::kPlaceholder) : n.lyric, n.pronunciationIndex);
}
int syllables(const rv::Note& n, const rv::Lexicon& lex) { return int(rv::syllabify(sounds(n, lex)).size()); }

size_t wordOf(const std::vector<rv::Note>& ns, size_t i) { while (i > 0 && continues(ns[i])) --i; return i; }

Leftover assign(NoteModel& model, Ids ids, const juce::String& text, const rv::Lexicon& lex) {
    juce::StringArray words;
    words.addTokens(text, " \t\r\n", "");
    words.removeEmptyStrings();
    std::vector<rv::Note> targets;
    const std::set<uint64_t> want(ids.begin(), ids.end());
    for (auto& n : model.notes()) if (want.count(n.id)) targets.push_back(n);
    NoteModel::Group g(model, "Type lyrics");
    Leftover left;
    size_t at = 0;
    for (auto& w : words) {
        rv::Note probe;
        probe.lyric = w.toStdString();
        const bool mark = w == "+" || w == "-";
        const int count = mark ? 1 : syllables(probe, lex);
        if (count == 0) continue; // a lone dash or other punctuation
        if (at >= targets.size()) { ++left.words; continue; }
        model.setLyric(targets[at++].id, w);
        ++left.placed;
        for (int s = 1; s < count && at < targets.size(); ++s) model.setLyric(targets[at++].id, "+");
    }
    left.notes = int(targets.size() - at);
    return left;
}

int split(NoteModel& model, const Ids& ids, const rv::Lexicon& lex) {
    const auto ns = model.notes();
    NoteModel::Group g(model, "Split into syllables");
    int done = 0;
    for (size_t i = 0; i < ns.size(); ++i) {
        const auto& n = ns[i];
        if (continues(n) || std::find(ids.begin(), ids.end(), n.id) == ids.end()) continue;
        int parts = syllables(n, lex);
        for (size_t k = i + 1; k < ns.size() && continues(ns[k]); ++k) parts -= ns[k].lyric == "+";
        if (parts < 2 || n.lengthPpq / parts < NoteModel::kMinLength) continue;
        std::vector<rv::Note> out;
        for (int p = 0; p < parts; ++p) {
            auto q = n;
            q.lengthPpq = n.lengthPpq / parts;
            q.startPpq = n.startPpq + p * q.lengthPpq;
            if (p > 0) { q.id = 0; q.lyric = "+"; q.phonemeOverride.clear(); q.pronunciationIndex = 0; }
            out.push_back(q);
        }
        model.place(out);
        ++done;
    }
    return done;
}

Ids speak(NoteModel& model, const juce::String& text, double at, double bpm, const rv::Lexicon& lex) {
    auto ns = rv::layoutSpeech(text.substring(0, 20000).toStdString(), lex, bpm, 43, at);
    for (auto& n : ns) n.id = 0;
    return model.place(std::move(ns), "Paste speech");
}

std::vector<std::vector<rv::Phoneme>> alternates(const rv::Note& n, const rv::Lexicon& lex) {
    const auto w = rv::normalizeWords(NoteModel::isBlank(n) ? std::string(NoteModel::kPlaceholder) : n.lyric);
    if (w.size() != 1) return {};
    return lex.lookup(w[0]);
}

bool setSounds(NoteModel& model, uint64_t id, const juce::String& text) {
    std::vector<rv::Phoneme> ph;
    try { ph = rv::parsePhonemes(text.toUpperCase().replaceCharacters("|,\n\r", "    ").toStdString()); }
    catch (const std::exception&) { return false; }
    auto ns = model.notes();
    if (auto* n = withId(ns, id)) {
        if (n->phonemeOverride == ph) return true;
        n->phonemeOverride = std::move(ph);
        model.update({*n}, "Edit sounds");
    }
    return true;
}

void setAlternate(NoteModel& model, uint64_t id, int index) {
    auto ns = model.notes();
    if (auto* n = withId(ns, id)) { n->phonemeOverride.clear(); n->pronunciationIndex = index; model.update({*n}, "Choose pronunciation"); }
}

const char* exampleWord(rv::Ph p) {
    static const char* const words[] = {"odd", "at", "hut", "saw", "cow", "hide", "red", "hurt", "ate", "it", "eat", "oat", "toy", "hood", "two",
        "be", "cheese", "dee", "the", "fee", "green", "he", "gee", "key", "lee", "me", "knee", "ping", "pee", "read", "sea", "she", "tea",
        "theta", "vee", "we", "yield", "zee", "seizure"};
    static_assert(sizeof(words) / sizeof(*words) == size_t(rv::kNumPhonemes), "one word per phoneme");
    return words[int(p)];
}
} // namespace lyrics
