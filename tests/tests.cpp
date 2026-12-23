// Engine tests. Each group runs as its own ctest entry so that they can run in parallel.
#include "synth.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <functional>
#include <map>

using namespace rv;
static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { ++fails; std::printf("FAIL %s:%d %s  ", __FILE__, __LINE__, #c); std::printf(__VA_ARGS__); std::printf("\n"); } } while (0)

static const Lexicon& lex() {
    static Lexicon l;
    if (l.size() == 0 && !l.loadFile(RV_DICT_PATH)) { std::printf("no dictionary\n"); std::exit(2); }
    return l;
}
static Note note(double s, double len, int pitch, const char* lyric, NoteMode m = NoteMode::Sing) {
    Note n; n.startPpq = s; n.lengthPpq = len; n.midiPitch = pitch; n.lyric = lyric; n.mode = m; return n;
}
static std::string syl(const char* w) { return toString(syllabify(lex().pronounce(w))); }
static double hz(double midi) { return 440 * std::pow(2, (midi - 69) / 12); }

// Autocorrelation pitch near an expected value, refined over many periods.
static double measureHz(const std::vector<float>& x, double fs, double t0, double t1, double expect) {
    const int a = int(t0 * fs), b = int(t1 * fs), n = b - a;
    double lag = fs / expect;
    for (int periods = 1; double(periods) * lag < n / 2.0; periods *= 2) {
        const double c = lag * periods, r = std::max(2.0, periods == 1 ? c * 0.06 : 2.0);
        double best = -1e9; int bi = 0;
        auto ac = [&](int k) { double s = 0, e = 0; for (int i = a; i < b - k; ++i) { s += double(x[i]) * x[i + k]; e += double(x[i]) * x[i] + double(x[i + k]) * x[i + k]; } return 2 * s / (e + 1e-12); };
        for (int k = int(c - r); k <= int(c + r) + 1; ++k) { const double v = ac(k); if (v > best) { best = v; bi = k; } }
        const double l = ac(bi - 1), m = best, h = ac(bi + 1);
        lag = (bi + 0.5 * (l - h) / (l - 2 * m + h)) / periods;
    }
    return fs / lag;
}

static void lexicon() {
    CHECK(lex().size() > 120000, "%zu", lex().size());
    const std::map<const char*, const char*> want = {
        {"hello", "HH AH0 | L OW1"}, {"World!", "W ER1 L D"}, {"computer", "K AH0 M | P Y UW1 | T ER0"},
        {"don\xE2\x80\x99t", "D OW1 N T"}, {"21", "T W EH1 N | T IY0 | W AH1 N"}};
    for (auto& [w, s] : want) CHECK(syl(w) == s, "%s -> %s", w, syl(w).c_str());
    CHECK(lex().lookup("read").size() == 2, "alternates");
    CHECK(toString(lex().pronounce("read", 0)) != toString(lex().pronounce("read", 1)), "alternates differ");
    CHECK(lex().lookup("blorptastic").empty(), "not a word");
    for (const char* w : {"blorptastic", "zyxgorn", "retrovoxes", "q"}) {
        auto p = letterToSound(w);
        int main = 0;
        for (auto& x : p) main += x.stress == 1;
        CHECK(!p.empty(), "%s", w);
        CHECK(main <= 1, "%s has %d main stresses", w, main);
    }
    CHECK(lex().pronounce("...").empty(), "punctuation only");
    CHECK(toString(parsePhonemes("HH AH0 L OW1")) == "HH AH0 L OW1", "round trip");
    bool threw = false;
    try { parsePhonemes("HH QX"); } catch (const std::exception&) { threw = true; }
    CHECK(threw, "bad phoneme must be reported");
}

static void syllables() {
    CHECK(syl("extra") == "EH1 K | S T R AH0", "%s", syl("extra").c_str());
    CHECK(syl("singing") == "S IH1 NG | IH0 NG", "%s", syl("singing").c_str());
    CHECK(syl("strengths").find('|') == std::string::npos, "one syllable");
    // Notes: "+" takes the next syllable, "-" holds the vowel and moves the final consonants.
    auto cs = compileScore({note(0, 1, 60, "hello"), note(1, 1, 62, "+")}, lex());
    CHECK(cs.events[0].nBody == 1 && cs.events[0].codaDur == 0, "hel");
    CHECK(cs.events[1].segs[0].ph == Ph::L, "lo");
    cs = compileScore({note(0, 1, 60, "world"), note(1, 1, 62, "-"), note(2, 1, 64, "-")}, lex());
    CHECK(cs.events[0].codaDur == 0 && cs.events[1].codaDur == 0 && cs.events[2].codaDur > 0, "coda moves to the last note");
    CHECK(cs.events[1].holds && cs.events[2].segs[0].ph == Ph::ER, "vowel held");
    cs = compileScore({note(0, 1, 60, "computer"), note(1, 1, 62, "+")}, lex());
    int v = 0;
    for (auto& s : cs.events[1].segs) v += s.vowel;
    CHECK(v == 2, "leftover syllables stay on the last note, got %d vowels", v);
    // Overlap shortens the earlier note.
    cs = compileScore({note(0, 2, 60, "la"), note(1, 1, 62, "la")}, lex());
    CHECK(cs.events.size() == 2 && cs.events[0].end == 1, "overlap");
}

static void timing() {
    const VoiceParams v;
    // Layout: vowels start on the note; nothing is dropped or reversed, even when squeezed.
    const char* words[] = {"strengths", "hello", "sprints", "world", "a", "scratched", "computer"};
    for (double len : {4.0, 1.0, 0.25, 0.1, 0.05}) for (double bpm : {60.0, 120.0, 200.0}) for (double gap : {0.0, 0.03, 1.0}) {
        std::vector<Note> ns;
        double t = 0;
        for (auto w : words) { ns.push_back(note(t, len, 60, w)); t += len + gap; }
        auto cs = compileScore(ns, lex());
        auto p = placeSegments(cs, bpm, v);
        size_t total = 0;
        for (auto& e : cs.events) total += e.segs.size();
        CHECK(p.size() == total, "dropped");
        double prevEnd = -1e9;
        for (auto& s : p) {
            CHECK(s.t1 - s.t0 > 0.0001, "%s has no length (note %g, bpm %g)", phName(s.ph), len, bpm);
            CHECK(s.t0 > prevEnd - 1e-4, "%s overlaps by %g s (note %g bpm %g gap %g)", phName(s.ph), prevEnd - s.t0, len, bpm, gap);
            prevEnd = s.t1;
            if (s.seg == cs.events[size_t(s.event)].nOnset)
                CHECK(std::abs(s.t0 - ns[size_t(s.event)].startPpq * 60 / bpm) < 1e-9, "vowel off the beat");
        }
    }
    // Voicing amplitude passes half its target within 5 ms of the note, after any kind of consonant.
    for (const char* w : {"see", "tie", "ha", "fee", "she", "pa", "key", "cheese", "stay", "play"}) {
        auto cs = compileScore({note(1, 1, 52, w)}, lex());
        const int first = [&] { for (auto& s : placeSegments(cs, 120, v)) if (s.vowel) return s.seg; return 0; }();
        const float target = cs.events[0].segs[size_t(first)].v[pAV];
        const float at = evalFrame(cs, 1 + 0.005 * 2, 120, v).p[pAV];
        CHECK(at > 0.5f * target, "%s: voicing %.2f of %.2f after 5 ms", w, double(at), double(target));
        if (std::strcmp(w, "play")) CHECK(evalFrame(cs, 1 - 0.005 * 2, 120, v).p[pAV] < 0.5f * target, "%s: voiced too early", w);
    }
    // Measured in the audio (words without strong breath noise, which would mask the start of voicing): voicing starts within 5 ms of the note.
    for (bool vintage : {true, false}) for (const char* w : {"see", "fee", "she", "saw", "ha", "a"}) for (double shift : {0.0, 0.0013, 0.0027}) { // different places on the control grid
        VoiceParams q; q.vintage = vintage;
        auto cs = compileScore({note(1 + 2 * shift, 1, 52, w)}, lex());
        const auto x = renderScore(cs, 120, q, 44100, 0.25);
        const int on = int((0.25 + 0.5 + shift) * 44100);
        // Low-pass to isolate voicing, then find where it passes 35% of its steady level (above any breath noise).
        std::vector<double> y(x.size());
        double a1 = 0, a2 = 0;
        for (size_t i = 0; i < x.size(); ++i) { a1 += 0.05 * (double(x[i]) - a1); a2 += 0.05 * (a1 - a2); y[i] = a2; }
        double steady = 0;
        for (int i = on + 4410; i < on + 8820; ++i) steady = std::max(steady, std::abs(y[size_t(i)]));
        int first = -1;
        for (int i = on - 2205; i < on + 4410 && first < 0; ++i) if (std::abs(y[size_t(i)]) > 0.35 * steady) first = i;
        const double ms = (first - on) / 44.1;
        CHECK(std::abs(ms) <= 5.0, "%s: voicing starts %.1f ms from the note", w, ms);
    }
}

static void pitch() {
    for (bool vintage : {true, false}) for (int m = 36; m <= 76; m += vintage ? 1 : 4) for (const char* ph : {"AA1", "IY1", "UW1"}) {
        VoiceParams v; v.vintage = vintage;
        Note n = note(0, 2, m, "x"); n.phonemeOverride = parsePhonemes(ph);
        const auto x = renderScore(compileScore({n}, lex()), 120, v, 44100, 0.1);
        const double cents = 1200 * std::log2(measureHz(x, 44100, 0.35, 0.85, hz(m)) / hz(m));
        CHECK(std::abs(cents) < 3, "MIDI %d %s %s: %.2f cents", m, ph, vintage ? "vintage" : "clean", cents);
    }
}

static void phonemes() {
    for (bool vintage : {true, false}) for (int i = 0; i < kNumPhonemes; ++i) for (int m : {36, 48, 60, 76}) {
        const Ph p = Ph(i);
        VoiceParams v; v.vintage = vintage;
        Note n = note(0, 1, m, "x");
        n.phonemeOverride = isVowel(p) ? std::vector<Phoneme>{{p, 1}} : std::vector<Phoneme>{{Ph::AA, 1}, {p, -1}, {Ph::IY, 1}, {p, -1}};
        const auto cs = compileScore({n}, lex());
        const auto x = renderScore(cs, 120, v, 44100);
        float peak = 0, step = 0;
        bool finite = true;
        for (size_t k = 1; k < x.size(); ++k) { finite &= std::isfinite(x[k]); peak = std::max(peak, std::abs(x[k])); step = std::max(step, std::abs(x[k] - x[k - 1])); }
        CHECK(finite, "%s", phName(p));
        CHECK(peak > 0.05f && peak < 0.98f, "%s at %d: peak %.3f", phName(p), m, double(peak));
        CHECK(step < 0.35f, "%s at %d: jump of %.3f between samples", phName(p), m, double(step));
        CHECK(std::abs(x.front()) < 1e-3f && std::abs(x.back()) < 1e-3f, "%s does not start and end in silence", phName(p));
    }
}

static void ringing() {
    // Every filter in every frame must be damped; a zero bandwidth once let bursts ring at 60 Hz.
    const auto cs = compileScore(layoutSpeech("Bat, tip, sang. Judge the vision of each other church.", lex(), 120, 43), lex());
    for (double q = -1; q < cs.endPpq + 1; q += 0.004) {
        const auto f = evalFrame(cs, q, 120, VoiceParams{});
        for (int k : {pB1, pB2, pB3, pB4, pBR1, pBR2, pBR3}) CHECK(f.p[size_t(k)] >= 30, "bandwidth %d is %.1f at %.3f", k, double(f.p[size_t(k)]), q);
        for (int k : {pF1, pF2, pF3, pF4, pFR1, pFR2, pFR3, pFNZ}) CHECK(f.p[size_t(k)] >= 100, "frequency %d is %.1f at %.3f", k, double(f.p[size_t(k)]), q);
    }
}

static void determinism() {
    const auto cs = compileScore(layoutSpeech("She sells sea shells. Is this the same?", lex(), 120, 43), lex());
    for (bool vintage : {true, false}) {
        VoiceParams v; v.vintage = vintage;
        const auto a = renderScore(cs, 120, v, 44100), b = renderScore(cs, 120, v, 44100);
        CHECK(a.size() == b.size() && !std::memcmp(a.data(), b.data(), a.size() * sizeof(float)), "renders differ");
    }
}

static void robustness() {
    const VoiceParams v;
    CHECK(renderScore(compileScore({}, lex()), 120, v, 44100).size() > 0, "empty score");
    for (const char* w : {"", "+", "-", "...", "!!!", "\xF0\x9F\xA4\x96"}) {
        const auto x = renderScore(compileScore({note(0, 1, 60, w)}, lex()), 120, v, 44100);
        for (float s : x) CHECK(std::isfinite(s), "%s", w);
    }
    // An override with no vowel, a very long word, and a frame query far outside the song.
    Note n = note(0, 1, 60, "s"); n.phonemeOverride = parsePhonemes("S T");
    auto cs = compileScore({n, note(1, 1, 60, "antidisestablishmentarianism supercalifragilistic extraordinary")}, lex());
    for (auto& e : cs.events) CHECK(e.segs.size() <= 48, "%zu segments", e.segs.size());
    for (double t : {-1e6, -1.0, 0.0, 0.5, 1.5, 1e6}) for (float x : evalFrame(cs, t, 120, v).p) CHECK(std::isfinite(x), "at %g", t);
    for (int rate : {44100, 48000, 96000}) CHECK(renderScore(cs, 120, v, rate).size() > size_t(rate), "rate %d", rate);
}

int main(int argc, char** argv) {
    const std::map<std::string, std::function<void()>> groups = {{"lexicon", lexicon}, {"syllables", syllables}, {"timing", timing},
        {"pitch", pitch}, {"phonemes", phonemes}, {"ringing", ringing}, {"determinism", determinism}, {"robustness", robustness}};
    for (auto& [name, fn] : groups) if (argc < 2 || name == argv[1]) { fn(); std::printf("%s: %s\n", name.c_str(), fails ? "FAILED" : "ok"); }
    return fails ? 1 : 0;
}
