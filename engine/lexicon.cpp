#include "lexicon.h"
#include <algorithm>
#include <cctype>
#include <cstring>
#include <fstream>
#include <sstream>

extern "C" {
extern const unsigned char cmu_lts_model[];
extern const char* const cmu_lts_phone_table[];
extern const unsigned short cmu_lts_letter_index[];
}

namespace rv {

void Lexicon::load(std::string text) {
    text_ = std::move(text);
    first_.clear();
    first_.reserve(130000);
    size_t i = 0;
    while (i < text_.size()) {
        size_t eol = text_.find('\n', i);
        if (eol == std::string::npos) eol = text_.size();
        size_t sp = text_.find(' ', i);
        if (sp < eol && text_[i] != '#') {
            std::string_view w(text_.data() + i, sp - i);
            if (w.size() < 3 || w.back() != ')') first_.emplace(w, i);
        }
        i = eol + 1;
    }
}

bool Lexicon::loadFile(const std::string& path) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return false;
    std::stringstream ss;
    ss << f.rdbuf();
    load(ss.str());
    return size() > 0;
}

std::vector<std::vector<Phoneme>> Lexicon::lookup(std::string_view word) const {
    std::vector<std::vector<Phoneme>> out;
    auto it = first_.find(word);
    if (it == first_.end()) return out;
    size_t i = it->second;
    while (i < text_.size()) { // alternates follow as word(2), word(3)
        size_t eol = std::min(text_.find('\n', i), text_.size());
        std::string_view line(text_.data() + i, eol - i);
        size_t sp = line.find(' ');
        if (sp == line.npos) break;
        auto w = line.substr(0, sp);
        bool same = w == word || (w.size() > word.size() && w.substr(0, word.size()) == word && w[word.size()] == '(');
        if (!same) break;
        auto body = line.substr(sp + 1);
        body = body.substr(0, body.find('#'));
        while (!body.empty() && (body.back() == '\r' || body.back() == ' ')) body.remove_suffix(1);
        out.push_back(parsePhonemes(body));
        i = eol + 1;
    }
    return out;
}

static void numberWords(unsigned long long n, std::vector<std::string>& out) {
    static const char* ones[] = {"zero","one","two","three","four","five","six","seven","eight","nine","ten","eleven",
        "twelve","thirteen","fourteen","fifteen","sixteen","seventeen","eighteen","nineteen"};
    static const char* tens[] = {"","","twenty","thirty","forty","fifty","sixty","seventy","eighty","ninety"};
    static const std::pair<unsigned long long, const char*> big[] = {
        {1000000000ull,"billion"},{1000000ull,"million"},{1000ull,"thousand"},{100ull,"hundred"}};
    for (auto& [v, name] : big)
        if (n >= v) {
            numberWords(n / v, out);
            out.push_back(name);
            if (n % v) numberWords(n % v, out);
            return;
        }
    if (n < 20) { out.push_back(ones[n]); return; }
    out.push_back(tens[n / 10]);
    if (n % 10) out.push_back(ones[n % 10]);
}

std::vector<std::string> normalizeWords(std::string_view text) {
    std::vector<std::string> out;
    std::string cur;
    auto flush = [&] {
        while (!cur.empty() && cur.back() == '\'') cur.pop_back();
        size_t a = cur.find_first_not_of('\'');
        // Keep a leading apostrophe only for real contractions such as 'em.
        if (a != std::string::npos && a > 0) cur = cur.substr(a - (cur.size() - a <= 4 ? 1 : 0));
        if (!cur.empty()) out.push_back(cur);
        cur.clear();
    };
    for (size_t i = 0; i < text.size(); ++i) {
        unsigned char c = (unsigned char)text[i];
        if (c == 0xE2 && i + 2 < text.size() && (unsigned char)text[i + 1] == 0x80 &&
            ((unsigned char)text[i + 2] == 0x99 || (unsigned char)text[i + 2] == 0x98)) { cur += '\''; i += 2; continue; }
        if (c >= '0' && c <= '9') {
            flush();
            std::string digits;
            while (i < text.size() && ((text[i] >= '0' && text[i] <= '9') ||
                   (text[i] == ',' && i + 1 < text.size() && isdigit((unsigned char)text[i + 1])))) {
                if (text[i] != ',') digits += text[i];
                ++i;
            }
            --i;
            if (digits.size() > 12) for (char d : digits) numberWords(unsigned(d - '0'), out);
            else numberWords(std::stoull(digits), out);
        } else if (isalpha(c)) cur += char(tolower(c));
        else if (c == '\'') cur += '\'';
        else flush();
    }
    flush();
    return out;
}

// Decision-tree walk over Flite's CMU letter-to-sound model (third_party/flite_lts).
std::vector<Phoneme> letterToSound(std::string_view word) {
    std::string w;
    for (char c : word) if (c >= 'a' && c <= 'z') w += c;
    const std::string buf = "000#" + w + "#000";
    std::vector<Phoneme> out;
    auto add = [&](std::string s) {
        for (auto& c : s) c = char(toupper(c));
        if (s == "AX0") s = "AH0";
        Phoneme p;
        if (parsePhoneme(s, p)) out.push_back(p);
    };
    for (size_t i = 0; i < w.size(); ++i) {
        const size_t pos = i + 4;
        unsigned char f[9] = {};
        std::memcpy(f, buf.data() + pos - 4, 4);
        std::memcpy(f + 4, buf.data() + pos + 1, 4);
        unsigned state = cmu_lts_letter_index[w[i] - 'a'];
        const unsigned char* r = cmu_lts_model + state * 6;
        while (r[0] != 255) {
            const unsigned char* n = f[r[0]] == r[1] ? r + 2 : r + 4;
            r = cmu_lts_model + (n[0] | n[1] << 8) * 6;
        }
        std::string s = cmu_lts_phone_table[r[1]];
        if (s == "epsilon") continue;
        size_t dash = s.find('-');
        if (dash != std::string::npos) { add(s.substr(0, dash)); add(s.substr(dash + 1)); }
        else add(s);
    }
    // The model decides each letter alone, so make sure there is exactly one main stress.
    bool seen = false;
    for (auto& p : out) if (p.stress == 1) { if (seen) p.stress = 2; seen = true; }
    if (!seen) for (auto& p : out) if (p.stress >= 0) { p.stress = 1; break; }
    return out;
}

std::vector<Phoneme> Lexicon::pronounceWord(const std::string& w, int alt) const {
    auto hits = lookup(w);
    if (!hits.empty()) return hits[size_t(std::clamp(alt, 0, int(hits.size()) - 1))];
    if (w.size() > 2 && w.compare(w.size() - 2, 2, "'s") == 0) {
        auto p = pronounceWord(w.substr(0, w.size() - 2), alt);
        if (!p.empty()) {
            const Ph l = p.back().ph;
            if (l == Ph::S || l == Ph::Z || l == Ph::SH || l == Ph::ZH || l == Ph::CH || l == Ph::JH) {
                p.push_back({Ph::IH, 0}); p.push_back({Ph::Z, -1});
            } else if (l == Ph::P || l == Ph::T || l == Ph::K || l == Ph::F || l == Ph::TH) p.push_back({Ph::S, -1});
            else p.push_back({Ph::Z, -1});
        }
        return p;
    }
    return letterToSound(w);
}

std::vector<Phoneme> Lexicon::pronounce(std::string_view text, int alt) const {
    std::vector<Phoneme> out;
    for (auto& w : normalizeWords(text)) {
        auto p = pronounceWord(w, alt);
        out.insert(out.end(), p.begin(), p.end());
    }
    return out;
}

static bool legalOnset(const Phoneme* p, size_t n) {
    static const char* const clusters[] = {
        "P R","P L","P Y","B R","B L","B Y","T R","T W","D R","D W","K R","K L","K W","K Y","G R","G L","G W",
        "F R","F L","F Y","V Y","TH R","TH W","SH R","S P","S T","S K","S M","S N","S L","S W","S F","HH Y","HH W","M Y",
        "S P R","S P L","S P Y","S T R","S K R","S K W","S K Y"};
    if (n == 0) return true;
    if (n == 1) return p[0].ph != Ph::NG;
    std::string s;
    for (size_t i = 0; i < n; ++i) { if (i) s += ' '; s += phName(p[i].ph); }
    for (auto c : clusters) if (s == c) return true;
    return false;
}

std::vector<Syllable> syllabify(const std::vector<Phoneme>& ph) {
    std::vector<Syllable> out;
    std::vector<size_t> v;
    for (size_t i = 0; i < ph.size(); ++i) if (isVowel(ph[i].ph)) v.push_back(i);
    if (v.empty()) {
        if (!ph.empty()) { Syllable s; s.hasVowel = false; s.onset = ph; out.push_back(s); }
        return out;
    }
    size_t start = 0;
    for (size_t k = 0; k < v.size(); ++k) {
        Syllable s;
        s.vowel = ph[v[k]];
        s.onset.assign(ph.begin() + long(start), ph.begin() + long(v[k]));
        size_t end = ph.size();
        if (k + 1 < v.size()) {
            size_t b = v[k] + 1;
            while (!legalOnset(ph.data() + b, v[k + 1] - b)) ++b;
            end = b;
        }
        s.coda.assign(ph.begin() + long(v[k]) + 1, ph.begin() + long(end));
        start = end;
        out.push_back(std::move(s));
    }
    return out;
}

std::string toString(const std::vector<Syllable>& ss) {
    std::string s;
    for (auto& y : ss) {
        if (!s.empty()) s += " | ";
        std::vector<Phoneme> all = y.onset;
        if (y.hasVowel) all.push_back(y.vowel);
        all.insert(all.end(), y.coda.begin(), y.coda.end());
        s += toString(all);
    }
    return s;
}

} // namespace rv
