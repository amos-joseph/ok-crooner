#include "score.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <set>

namespace rv {

namespace {
constexpr int kMaxSegs = 48;      // per event; compileScore enforces it
constexpr float kMinVowel = 0.05f;
constexpr double kPhraseGapPpq = 0.5, kLinkGapPpq = 0.4;
constexpr int8_t kNoLink = -9;

inline float ease(float x) { x = std::clamp(x, 0.0f, 1.0f); return x * x * (3 - 2 * x); }
inline float bump(double x) { return std::abs(x) >= 1 ? 0.0f : float(0.5 + 0.5 * std::cos(3.14159265358979 * x)); }

// How consonants at one end of a note are squeezed to leave room for the vowel.
struct Fit { float kOnsetNext = 1, kCoda = 1; double bodyEnd = 0, cutAt = 1e300; };

struct Layout {
    double t0[kMaxSegs + 1]; // start of each segment in seconds (absolute), plus the end
    int first = 0, n = 0;    // the segments heard are first .. n-1; a loop may cut some off
    bool stay = false;       // the last one is cut before its diphthong would have moved
};
inline float glideTime(float len) { return std::min(0.16f, len * 0.75f); }

class Timeline {
public:
    Timeline(const CompiledScore& s, double bpm, const VoiceParams& v)
        : ev_(s.events), spq_(60.0 / std::max(1.0, bpm)), c_(v.consonants) {}

    double start(int i) const { return ev_[size_t(i)].start * spq_; }
    double end(int i) const { return ev_[size_t(i)].end * spq_; }
    // The whole note, including what a loop cuts off.
    double noteStart(int i) const { const Event& e = ev_[size_t(i)]; return (e.start - e.headCut) * spq_; }
    double noteEnd(int i) const { const Event& e = ev_[size_t(i)]; return (e.end + e.tailCut) * spq_; }
    int size() const { return int(ev_.size()); }

    // Fit between event i and event i+1.
    Fit fit(int i) const {
        Fit f;
        const Event& e = ev_[size_t(i)];
        const float C = e.codaDur * c_, B = e.bodyFixed * c_;
        const bool cut = e.tailCut > 0, hasNext = i + 1 < size() && !cut;
        const float O = hasNext ? ev_[size_t(i) + 1].onsetDur * c_ : 0;
        const float L = float(noteEnd(i) - noteStart(i));
        const float G = hasNext ? float(start(i + 1) - end(i)) : 1e9f;
        int vowels = 0;
        for (int s = e.nOnset; s < e.nOnset + e.nBody; ++s) vowels += e.segs[size_t(s)].vowel;
        const float minV = std::min(kMinVowel * float(std::max(vowels, 1)), 0.4f * L);
        const float excess = std::max(0.0f, O - G);
        if (minV + C + B + excess > L) {
            float k = (L - minV + std::min(G, O)) / std::max(1e-6f, C + B + O);
            if (k * O <= G || O <= G) { // the next onset fits in the gap
                f.kCoda = std::clamp((L - minV) / std::max(1e-6f, C + B), 0.004f, 1.0f);
                f.kOnsetNext = O > 0 ? std::clamp(G / O, 0.004f, 1.0f) : 1;
            } else f.kCoda = f.kOnsetNext = std::clamp(k, 0.004f, 1.0f);
        }
        f.bodyEnd = noteEnd(i);
        if (hasNext) f.bodyEnd = std::min(f.bodyEnd, start(i + 1) - double(O * f.kOnsetNext));
        if (cut) { // laid out as if it went on, then stopped to make way for the next note's opening consonants
            f.cutAt = end(i);
            if (i + 1 < size()) {
                const float lead = ev_[size_t(i) + 1].onsetDur * c_;
                const double gap = start(i + 1) - end(i), room = gap + 0.6 * (end(i) - start(i));
                if (lead > 0) f.kOnsetNext = float(std::clamp(room / double(lead), 0.004, 1.0));
                f.cutAt = std::min(f.cutAt, start(i + 1) - double(lead * f.kOnsetNext));
            }
        }
        return f;
    }

    void layout(int i, const Fit& before, const Fit& after, Layout& out) const {
        const Event& e = ev_[size_t(i)];
        const int n = int(e.segs.size());
        out.first = 0;
        out.n = n;
        out.stay = false;
        double t = noteStart(i);
        for (int s = e.nOnset - 1; s >= 0; --s) { t -= double(e.segs[size_t(s)].dur * c_ * before.kOnsetNext); out.t0[s] = t; }
        const float kc = c_ * after.kCoda;
        const float room = std::max(0.0f, float(after.bodyEnd - noteStart(i)) - (e.codaDur + e.bodyFixed) * kc);
        const float N = std::max(1e-6f, e.bodyVowels);
        float scale = 1, extra = 0;
        if (e.mode == NoteMode::Speak) scale = std::min(room / N, 2.0f); // speech is not held like a sung note
        else if (room <= N) scale = room / N;
        else extra = room - N;
        t = noteStart(i);
        for (int s = e.nOnset; s < n; ++s) {
            out.t0[s] = t;
            const Seg& g = e.segs[size_t(s)];
            t += double(g.vowel ? g.dur * scale + (s == e.mainVowel ? extra : 0.0f) : g.dur * kc);
        }
        out.t0[n] = t;
        if (e.headCut > 0) {
            while (out.first < out.n && out.t0[out.first + 1] <= start(i)) ++out.first;
            out.t0[out.first] = std::max(out.t0[out.first], start(i));
        }
        if (after.cutAt < out.t0[out.n]) {
            while (out.n > out.first && out.t0[out.n - 1] >= after.cutAt) --out.n;
            if (out.n > out.first) {
                const float len = float(out.t0[out.n] - out.t0[out.n - 1]);
                out.stay = out.t0[out.n] - after.cutAt > double(glideTime(len));
                out.t0[out.n] = after.cutAt;
            }
        }
        if (out.first >= out.n) out.first = out.n = 0;
    }

private:
    const std::vector<Event>& ev_;
    double spq_;
    float c_;
};

constexpr float kVoiced = 0.3f;
constexpr double kJoin = 0.004; // segments closer than this are contiguous

float notePitch(const CompiledScore& cs, int i, double t, double ppq, double spq, const VoiceParams& v) {
    const Event& e = cs.events[size_t(i)];
    float st = e.pitch;
    const double since = t - (e.start - e.headCut) * spq;
    if (e.mode == NoteMode::Sing) {
        const float glide = e.glide + v.glide, vibrato = e.vibDepth + v.vibrato;
        if (glide > 0 && i > 0 && cs.events[size_t(i) - 1].mode == NoteMode::Sing) {
            const float from = cs.events[size_t(i) - 1].pitch;
            st = from + (e.pitch - from) * ease(float(since / glide));
        }
        if (vibrato > 0) {
            const float in = ease(float((since - 0.15) / 0.25));
            st += vibrato * 0.01f * in * float(std::sin(2 * 3.14159265358979 * e.vibRate * since));
        }
        return st;
    }
    // Speak: falling baseline + accents on stressed syllables + final fall or rise.
    const double p = std::clamp((ppq - e.phraseStart) / std::max(0.01, e.phraseEnd - e.phraseStart), 0.0, 1.0);
    double m = 1.0 - 2.0 * p;
    for (int j = std::max(0, i - 1); j <= std::min(int(cs.events.size()) - 1, i + 1); ++j) {
        const Event& a = cs.events[size_t(j)];
        if (a.accent <= 0 || a.mode != NoteMode::Speak || a.phraseStart != e.phraseStart) continue;
        double at = (a.start - a.headCut) * spq + 0.055;
        // Accent the stressed vowel, which may not be the first in the word.
        for (int s = a.nOnset; s < a.mainVowel; ++s) at += double(a.segs[size_t(s)].dur);
        const double d = t - at;
        m += a.accent * bump(d < 0 ? d / 0.13 : d / 0.20);
    }
    if (e.phraseLast) {
        const double left = e.phraseEnd * spq - t;
        const float x = ease(float(1.0 - left / 0.32));
        m += e.question ? 6.5 * x : -2.5 * x;
    }
    return st + float(m) * v.intonation;
}
} // namespace

Frame evalFrame(const CompiledScore& cs, double ppq, double bpm, const VoiceParams& v) {
    Frame fr;
    fr.p[pF1] = 500; fr.p[pF2] = 1500; fr.p[pF3] = 2500; fr.p[pF4] = 3050;
    fr.p[pB1] = 90; fr.p[pB2] = 110; fr.p[pB3] = 160; fr.p[pB4] = 200;
    fr.p[pFNZ] = kNasalPole;
    fr.p[pFR1] = 1500; fr.p[pFR2] = 3000; fr.p[pFR3] = 6000;
    fr.p[pBR1] = fr.p[pBR2] = fr.p[pBR3] = 1000;
    fr.f0 = 110;
    if (cs.events.empty()) return fr;
    if (cs.loop.active()) // always the second pass, which has a pass on either side of it
        ppq = cs.loop.position(ppq) + (cs.loop.end - cs.loop.start);

    const Timeline tl(cs, bpm, v);
    const double spq = 60.0 / std::max(1.0, bpm), t = ppq * spq;
    const int n = tl.size();
    int e = int(std::upper_bound(cs.events.begin(), cs.events.end(), ppq,
                                 [](double p, const Event& ev) { return p < ev.start; }) - cs.events.begin()) - 1;

    // Lay out this event and its neighbours.
    const int lo = std::max(0, e - 1), hi = std::min(n - 1, e + 1);
    Layout lay[3];
    Fit prevFit; // an unlimited lead-in before the first event
    if (lo > 0) prevFit = tl.fit(lo - 1);
    for (int i = lo; i <= hi; ++i) {
        const Fit f = tl.fit(i);
        tl.layout(i, prevFit, f, lay[i - lo]);
        prevFit = f;
    }

    // Find the segment at time t; the next note's onset wins where they meet.
    int ci = -1, sj = -1;
    for (int i = hi; i >= lo && ci < 0; --i) {
        const Layout& L = lay[i - lo];
        if (L.n == 0 || t < L.t0[L.first] || t >= L.t0[L.n]) continue;
        sj = int(std::upper_bound(L.t0 + L.first, L.t0 + L.n + 1, t) - L.t0) - 1;
        sj = std::min(sj, L.n - 1);
        ci = i;
    }
    const int pitchEvent = ci >= 0 ? ci : std::max(0, e);
    fr.f0 = 440.0f * std::pow(2.0f, (notePitch(cs, pitchEvent, t, ppq, spq, v) - 69.0f) / 12.0f);
    if (ci < 0) return fr;

    struct Ref { const Seg* s = nullptr; double t0 = 0, t1 = 0; int ev = 0; bool stay = false; };
    auto neighbour = [&](int i, int s, int dir) -> Ref {
        const Layout& L = lay[i - lo];
        s += dir;
        if (s >= L.first && s < L.n) return {&cs.events[size_t(i)].segs[size_t(s)], L.t0[s], L.t0[s + 1], i, L.stay && s == L.n - 1};
        const int k = i + dir;
        if (k < lo || k > hi || lay[k - lo].n == 0) return {};
        const Layout& M = lay[k - lo];
        if (dir > 0) { if (M.t0[M.first] - L.t0[L.n] > kJoin) return {}; return {&cs.events[size_t(k)].segs[size_t(M.first)], M.t0[M.first], M.t0[M.first + 1], k, M.stay && M.first == M.n - 1}; }
        if (L.t0[L.first] - M.t0[M.n] > kJoin) return {};
        return {&cs.events[size_t(k)].segs[size_t(M.n - 1)], M.t0[M.n - 1], M.t0[M.n], k, M.stay};
    };

    const Layout& L = lay[ci - lo];
    const Event& E = cs.events[size_t(ci)];
    const Seg& S = E.segs[size_t(sj)];
    const double a = L.t0[sj], b = L.t0[sj + 1];
    const float len = float(std::max(1e-5, b - a));
    const Ref P = neighbour(ci, sj, -1), N = neighbour(ci, sj, +1);

    const bool stay = L.stay && sj == L.n - 1;

    // Formant targets at the start and end of a segment, allowing for borrowed ones.
    auto formant = [&](const Seg& s, int k, bool atEnd, bool stays) -> float {
        return (s.isGlide && atEnd && !stays && k <= pF3) ? s.glideF[k - pF1] : s.v[size_t(k)];
    };
    float x[kNumParams];
    for (int k = 0; k < kNumParams; ++k) x[k] = S.v[size_t(k)];

    const float since = float(t - a), left = float(b - t);
    if (S.isGlide && !stay) {
        // Hold the first vowel, then move to the second near the end.
        const float g = glideTime(len);
        const float w = ease((since - (len - g)) / (g * 0.9f));
        for (int k = pF1; k <= pF3; ++k) x[k] += w * (S.glideF[k - pF1] - x[k]);
    }

    auto blend = [&](const Ref& R, bool atStart) {
        if (!R.s) return;
        const Seg& O = *R.s;
        const bool meDominant = S.rank > O.rank || (S.rank == O.rank && atStart);
        const Seg& D = meDominant ? S : O;
        const Seg& W = meDominant ? O : S;
        const bool dAtEnd = (&D == &S) != atStart, wAtEnd = !dAtEnd;
        const bool dStays = meDominant ? stay : R.stay, wStays = meDominant ? R.stay : stay;
        float T = std::min(meDominant ? D.intl : D.ext, len * 0.6f);
        if (D.rank == W.rank) T = std::min(0.045f, len * 0.5f);
        const float d = atStart ? since : left;
        if (T <= 1e-4f || d >= T) return;
        const float w = 1 - ease(d / T);
        for (int k = pF1; k <= pFNZ; ++k) {
            const float dv = formant(D, k, dAtEnd, dStays), wv = formant(W, k, wAtEnd, wStays);
            const float edge = dv + D.prop * (wv - dv);
            const float mine = formant(S, k, !atStart, stay);
            x[k] += w * (edge - mine);
        }
    };
    if (!(E.holds && sj == 0 && P.s)) blend(P, true);
    // Across a held note the vowel does not change, so there is nothing to blend.
    if (!(N.s && N.ev != ci && cs.events[size_t(N.ev)].holds)) blend(N, false);

    // Amplitudes: change over ampT at the start of each segment.
    static constexpr int amps[] = {pAV, pASP, pGR1, pGR2, pGR3, pGBY};
    const float w = 1 - std::clamp(since / std::max(0.001f, std::min(S.ampT, len)), 0.0f, 1.0f);
    const float gain = E.gain, pgain = P.s ? cs.events[size_t(P.ev)].gain : 0;
    for (int k : amps) {
        float prev = P.s ? P.s->v[size_t(k)] * pgain : 0;
        x[k] = x[k] * gain;
        if (k == pAV && P.s && prev > kVoiced && x[k] > kVoiced) prev = 0.5f * (prev + x[k]);
        x[k] += w * (prev - x[k]);
    }
    // Between two voiced sounds, start changing level before the boundary, along with the formants.
    // Otherwise the voice swells as F1 drops onto the fundamental.
    if (N.s) {
        const float mine = S.v[pAV] * gain, next = N.s->v[pAV] * cs.events[size_t(N.ev)].gain;
        if (mine > kVoiced && next > kVoiced)
            x[pAV] += (1 - ease(left / std::min(0.03f, len * 0.5f))) * 0.5f * (next - mine);
    }
    // Fade into silence rather than stopping dead.
    if (!N.s) {
        const float rel = std::min(S.vowel ? 0.05f : 0.025f, len * 0.5f);
        const float g = std::clamp(left / rel, 0.0f, 1.0f);
        for (int k : amps) x[k] *= g;
    }
    // Keep a noise resonator where it was while it dies away.
    if (P.s && w > 0 && S.v[pGR1] <= 0 && P.s->v[pGR1] > 0)
        for (int k : {pFR1, pBR1, pFR2, pBR2, pFR3, pBR3}) x[k] = P.s->v[size_t(k)];

    for (int k = 0; k < kNumParams; ++k) fr.p[size_t(k)] = x[k];
    return fr;
}

std::vector<Placed> placeSegments(const CompiledScore& cs, double bpm, const VoiceParams& v) {
    std::vector<Placed> out;
    const Timeline tl(cs, bpm, v);
    Fit prev;
    for (int i = 0; i < tl.size(); ++i) {
        const Fit f = tl.fit(i);
        Layout L;
        tl.layout(i, prev, f, L);
        for (int s = L.first; s < L.n; ++s) {
            const Seg& g = cs.events[size_t(i)].segs[size_t(s)];
            out.push_back({i, s, g.ph, g.vowel, L.t0[s], L.t0[s + 1]});
        }
        prev = f;
    }
    return out;
}

// ---------------------------------------------------------------------------
// Compiler

static bool endsPhrase(const std::string& s, bool& question) {
    for (auto it = s.rbegin(); it != s.rend(); ++it) {
        if (*it == '?') { question = true; return true; }
        if (*it == '.' || *it == '!' || *it == ',' || *it == ';' || *it == ':') return true;
        if (*it != '"' && *it != '\'' && *it != ')' && *it != ' ') return false;
    }
    return false;
}

static bool isFunctionWord(const std::string& lyric) {
    static const std::set<std::string> words = {"a","an","the","of","to","is","am","are","was","were","be","it","its","i",
        "my","your","his","her","our","their","and","or","but","in","on","at","for","from","with","as","that","this",
        "you","he","she","we","they","me","him","us","them","do","does","did","can","could","will","would","have","has","had","so","if"};
    auto w = normalizeWords(lyric);
    return w.size() == 1 && words.count(w[0]);
}

CompiledScore compileScore(std::vector<Note> notes, const Lexicon& lex) {
    CompiledScore cs;
    std::stable_sort(notes.begin(), notes.end(), [](auto& a, auto& b) { return a.startPpq < b.startPpq; });
    // Overlaps shorten the earlier note; notes with the same start keep the last one.
    std::vector<Note> ns;
    for (auto& n : notes) {
        if (!(n.lengthPpq > 0)) continue;
        while (!ns.empty() && ns.back().startPpq >= n.startPpq) ns.pop_back();
        if (!ns.empty()) ns.back().lengthPpq = std::min(ns.back().lengthPpq, n.startPpq - ns.back().startPpq);
        ns.push_back(std::move(n));
    }

    // Pass 1: decide which syllables each note carries.
    struct Item { std::vector<Syllable> syl; bool hold = false, word = false; int wordNote = -1; };
    std::vector<Item> items(ns.size());
    for (size_t i = 0; i < ns.size();) {
        const Note& n = ns[i];
        std::vector<Phoneme> ph = !n.phonemeOverride.empty() ? n.phonemeOverride : lex.pronounce(n.lyric, n.pronunciationIndex);
        auto syl = syllabify(ph);
        size_t k = i + 1;
        while (k < ns.size() && (ns[k].lyric == "+" || ns[k].lyric == "-") && ns[k].phonemeOverride.empty()) ++k;
        size_t next = 0; // next syllable to hand out
        size_t lastTaker = i;
        for (size_t j = i; j < k; ++j) {
            const bool take = j == i || (ns[j].lyric == "+" && next < syl.size());
            items[j].wordNote = int(i);
            items[j].word = j == i;
            if (take) { if (next < syl.size()) items[j].syl.push_back(syl[next++]); lastTaker = j; }
            else items[j].hold = true;
        }
        // Syllables with no note of their own stay on the last note that took one.
        while (next < syl.size()) items[lastTaker].syl.push_back(syl[next++]);
        i = k;
    }

    bool lastLinks = false;
    // Pass 2: build segments. A held vowel moves the word's final consonants to its last note.
    for (size_t i = 0; i < ns.size(); ++i) {
        const Note& n = ns[i];
        Item& it = items[i];
        Event e;
        e.start = n.startPpq; e.end = n.startPpq + n.lengthPpq;
        e.pitch = float(n.midiPitch) + n.centsOffset * 0.01f;
        e.mode = n.mode;
        e.gain = std::pow(std::clamp(n.velocity, 0.0f, 1.0f) / 0.8f, 1.2f);
        e.vibDepth = n.vibratoDepth; e.vibRate = n.vibratoRate; e.glide = n.glideMs * 0.001f;
        const bool nextHolds = i + 1 < ns.size() && items[i + 1].hold;

        std::vector<Phoneme> onset, body, coda;
        if (it.hold) {
            // Find the vowel being held, and take over the consonants after it.
            size_t j = i;
            while (j > 0 && items[j].hold) --j;
            if (!items[j].syl.empty() && items[j].syl.back().hasVowel) {
                body.push_back(items[j].syl.back().vowel);
                coda = items[j].syl.back().coda;
                e.holds = true;
            }
        } else if (!it.syl.empty()) {
            onset = it.syl[0].onset;
            for (size_t s = 0; s < it.syl.size(); ++s) {
                auto& y = it.syl[s];
                if (s > 0) body.insert(body.end(), y.onset.begin(), y.onset.end());
                if (y.hasVowel) body.push_back(y.vowel);
                if (s + 1 < it.syl.size()) body.insert(body.end(), y.coda.begin(), y.coda.end());
                else coda = y.coda;
            }
        }
        if (nextHolds) coda.clear();

        // Expand to segments with their phonetic context.
        std::vector<Phoneme> all = onset;
        all.insert(all.end(), body.begin(), body.end());
        all.insert(all.end(), coda.begin(), coda.end());
        const size_t bodyAt = onset.size(), codaAt = bodyAt + body.size();
        const bool wordEnds = i + 1 >= ns.size() || items[i + 1].word || items[i + 1].wordNote != it.wordNote;
        // Neighbouring words with no pause between them are pronounced as connected speech.
        Phoneme linked{Ph::AH, kNoLink};
        bool q = false;
        if (i + 1 < ns.size() && items[i + 1].word && !items[i + 1].syl.empty() &&
            ns[i + 1].startPpq - e.end < kLinkGapPpq && !endsPhrase(ns[size_t(it.wordNote)].lyric, q)) {
            const auto& y = items[i + 1].syl[0];
            linked = y.onset.empty() ? y.vowel : y.onset[0];
        }
        Ph linkedFrom = Ph::Count;
        if (it.word && !cs.events.empty() && lastLinks && !cs.events.back().segs.empty()) linkedFrom = cs.events.back().segs.back().ph;
        lastLinks = linked.stress != kNoLink;
        int bestStress = -1;
        for (size_t p = 0; p < all.size(); ++p) {
            if (p == bodyAt) e.nOnset = int(e.segs.size());
            if (p == codaAt) e.nBody = int(e.segs.size()) - e.nOnset;
            SegContext c;
            if (p > 0) c.prev = all[p - 1].ph;
            if (p + 1 < all.size()) { c.next = all[p + 1].ph; c.unstressedNext = all[p + 1].stress == 0; }
            c.wordFinal = p + 1 == all.size() && wordEnds;
            if (c.wordFinal && linked.stress != kNoLink) { // run straight on into the next word
                c.next = linked.ph;
                c.unstressedNext = isVowel(linked.ph);
                c.wordFinal = false;
            }
            if (p == 0 && linkedFrom != Ph::Count && !isVowel(all[0].ph)) c.prev = linkedFrom;
            const size_t before = e.segs.size();
            appendSegments(all[p], c, e.segs);
            if (e.segs.size() > size_t(kMaxSegs)) { e.segs.resize(before); all.resize(p); e.cut = true; break; }
            if (isVowel(all[p].ph)) {
                // Extra length goes to the main stress; ties go to the later vowel.
                const int st = all[p].stress == 1 ? 2 : all[p].stress == 2 ? 1 : 0;
                if (st >= bestStress) { bestStress = st; e.mainVowel = int(before); }
            }
        }
        if (all.size() <= bodyAt) e.nOnset = int(e.segs.size());
        else if (all.size() <= codaAt) e.nBody = int(e.segs.size()) - e.nOnset;

        e.phones = all;

        // A diphthong held over several notes only glides on the last one.
        if (nextHolds)
            for (int s = int(e.segs.size()) - 1; s >= 0; --s)
                if (e.segs[size_t(s)].vowel) { e.segs[size_t(s)].isGlide = false; break; }

        // HH and aspiration are whispered versions of the vowel beside them.
        for (size_t s = 0; s < e.segs.size(); ++s) {
            if (!e.segs[s].borrowFormants) continue;
            const Seg* src = nullptr;
            bool end = false;
            for (size_t q = s + 1; q < e.segs.size() && q <= s + 2 && !src; ++q)
                if (!e.segs[q].borrowFormants && e.segs[q].v[pAV] > 0.2f) src = &e.segs[q];
            for (int q = int(s) - 1; q >= 0 && !src; --q) if (e.segs[size_t(q)].vowel) { src = &e.segs[size_t(q)]; end = true; }
            if (!src) continue;
            for (int k = pF1; k <= pF4; ++k)
                e.segs[s].v[size_t(k)] = (end && src->isGlide && k <= pF3) ? src->glideF[k - pF1] : src->v[size_t(k)];
        }

        for (int s = 0; s < int(e.segs.size()); ++s) {
            const Seg& g = e.segs[size_t(s)];
            if (s < e.nOnset) e.onsetDur += g.dur;
            else if (s >= e.nOnset + e.nBody) e.codaDur += g.dur;
            else if (g.vowel) e.bodyVowels += g.dur;
            else e.bodyFixed += g.dur;
        }
        cs.endPpq = std::max(cs.endPpq, e.end);
        cs.events.push_back(std::move(e));
    }

    // Pass 3: Speak phrases.
    for (size_t i = 0; i < cs.events.size();) {
        if (cs.events[i].mode != NoteMode::Speak) { ++i; continue; }
        size_t j = i;
        bool question = false;
        while (true) {
            // Punctuation sits on the word, but the phrase ends with the word's last note.
            const bool wordEnds = j + 1 >= ns.size() || items[j + 1].word;
            const bool stop = wordEnds && endsPhrase(ns[size_t(items[j].wordNote)].lyric, question);
            if (stop || j + 1 >= cs.events.size() || cs.events[j + 1].mode != NoteMode::Speak ||
                cs.events[j + 1].start - cs.events[j].end > kPhraseGapPpq) break;
            ++j;
        }
        bool first = true;
        for (size_t k = i; k <= j; ++k) {
            Event& e = cs.events[k];
            e.phraseStart = cs.events[i].start; e.phraseEnd = cs.events[j].end;
            e.question = question; e.phraseLast = k == j;
            const bool lone = i == j;
            bool stressed = false;
            for (auto& y : items[k].syl) stressed |= y.hasVowel && y.vowel.stress == 1;
            if (stressed && !items[k].hold && (lone || !isFunctionWord(ns[size_t(items[k].wordNote)].lyric))) {
                e.accent = first ? 6.5f : 5.0f;
                first = false;
            }
        }
        i = j + 1;
    }
    return cs;
}

double Loop::position(double ppq) const {
    if (!active()) return ppq;
    const double length = end - start;
    double in = std::fmod(ppq - start, length);
    if (in < 0) in += length;
    return in < length ? start + in : start; // rounding can reach the end
}

CompiledScore withLoop(CompiledScore cs, const Loop& loop) {
    if (!loop.active()) return cs;
    const std::vector<Event> song = std::move(cs.events);
    const double length = loop.end - loop.start;
    constexpr double kTiny = 1e-6; // a note that only just reaches in is not meant to be heard
    cs.events.clear();
    cs.events.reserve(song.size() * 3);
    for (int pass = 0; pass < 3; ++pass) {
        const double from = loop.start, shift = pass * length;
        bool first = true;
        for (const Event& s : song) {
            if (s.end <= from + kTiny || s.start >= loop.end - kTiny) continue;
            Event e = s;
            if (e.start < from - kTiny) { e.headCut = from - e.start; e.start = from; e.onsetDur = 0; }
            if (e.end > loop.end + kTiny) { e.tailCut = e.end - loop.end; e.end = loop.end; }
            if (first) e.holds = false; // the vowel it held is not the one before it now
            first = false;
            e.start += shift; e.end += shift;
            e.phraseStart += shift; e.phraseEnd += shift;
            cs.events.push_back(std::move(e));
        }
    }
    cs.loop = loop;
    return cs;
}

std::vector<Note> layoutSpeech(const std::string& text, const Lexicon& lex, double bpm, int midiPitch, double startPpq) {
    std::vector<Note> out;
    size_t i = 0;
    while (i < text.size()) {
        while (i < text.size() && isspace((unsigned char)text[i])) ++i;
        size_t j = i;
        while (j < text.size() && !isspace((unsigned char)text[j])) ++j;
        Note n;
        n.lyric = text.substr(i, j - i);
        i = j;
        if (normalizeWords(n.lyric).empty()) continue;
        n.id = out.size() + 1;
        n.mode = NoteMode::Speak;
        n.midiPitch = midiPitch;
        n.startPpq = double(out.size()); // placeholder: back to back, so that words link
        n.lengthPpq = 1;
        out.push_back(n);
    }
    // Each word's natural length depends on its neighbours, so compile first, then place.
    const CompiledScore cs = compileScore(out, lex);
    const double qps = bpm / 60.0;
    double t = startPpq / qps;
    for (size_t k = 0; k < out.size(); ++k) {
        const Event& e = cs.events[k];
        bool q = false;
        const bool last = endsPhrase(out[k].lyric, q) || k + 1 == out.size();
        double vowels = double(e.bodyVowels);
        if (isFunctionWord(out[k].lyric) && !last) vowels *= 0.75;
        if (last) vowels *= 1.45; // phrase-final lengthening
        if (k > 0) t += double(e.onsetDur);
        const double len = std::max(0.03, vowels + double(e.bodyFixed + e.codaDur));
        out[k].startPpq = t * qps;
        out[k].lengthPpq = len * qps;
        t += len;
        if (last) t += out[k].lyric.find(',') != std::string::npos ? 0.22 : 0.45;
    }
    return out;
}

} // namespace rv
