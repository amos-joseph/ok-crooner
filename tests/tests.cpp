// Engine tests. Each group runs as its own ctest entry so that they can run in parallel.
#include "audition.h"
#include "voice.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <map>
#include <new>
#include <thread>

// Count allocations on a thread that has asked for it, to prove that the audio path makes none.
static thread_local bool gWatch = false;
static thread_local int gAllocs = 0;
void* operator new(std::size_t n) { if (gWatch) ++gAllocs; if (void* p = std::malloc(n ? n : 1)) return p; throw std::bad_alloc(); }
void operator delete(void* p) noexcept { if (gWatch && p) ++gAllocs; std::free(p); }
void operator delete(void* p, std::size_t) noexcept { if (gWatch && p) ++gAllocs; std::free(p); }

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

static CompiledScore tune(int transpose = 0) {
    return compileScore({note(0, 1, 48 + transpose, "hello"), note(1, 1, 52 + transpose, "+"), note(2, 2, 55 + transpose, "world"),
                         note(4, 2, 50 + transpose, "strange"), note(6, 2, 47 + transpose, "machines")}, lex());
}
static std::vector<float> play(const CompiledScore& cs, double rate, int block, double ppq, double beats, const VoiceParams& v, double bpm = 120) {
    Player p; p.prepare(rate);
    std::vector<float> x(size_t(beats * 60 / bpm * rate));
    for (size_t i = 0; i < x.size(); i += size_t(block))
        p.process(&cs, {ppq + double(i) / rate * bpm / 60, bpm, true}, v, x.data() + i, int(std::min(x.size() - i, size_t(block))));
    return x;
}
static float maxStep(const std::vector<float>& x) { float m = 0; for (size_t i = 1; i < x.size(); ++i) m = std::max(m, std::abs(x[i] - x[i - 1])); return m; }

static void stream() {
    const auto cs = tune();
    for (bool vintage : {true, false}) {
        VoiceParams v; v.vintage = vintage;
        for (double rate : {44100.0, 48000.0, 96000.0}) {
            const auto ref = play(cs, rate, 512, 0, 9, v);
            float peak = 0;
            for (float s : ref) peak = std::max(peak, std::abs(s));
            CHECK(peak > 0.2f, "silent at %g", rate);
            for (int block : {32, 64, 333, 2048}) { // the block size must not change the sound
                const auto x = play(cs, rate, block, 0, 9, v);
                float d = 0;
                for (size_t i = 0; i < x.size(); ++i) d = std::max(d, std::abs(x[i] - ref[i]));
                CHECK(d < 1e-3f, "block %d at %g Hz differs by %g", block, rate, double(d));
            }
            const double cents = 1200 * std::log2(measureHz(ref, rate, 1.3, 1.7, hz(55)) / hz(55));
            CHECK(std::abs(cents) < 3, "%.2f cents at %g Hz", cents, rate);
        }
        // Loop, seek, stop, tempo and voice changes: no clicks, and the right place in the song afterwards.
        const float normal = maxStep(play(cs, 48000, 128, 0, 9, v));
        Player p; p.prepare(48000);
        std::vector<float> x;
        double ppq = 2.5, bpm = 120;
        auto run = [&](int blocks, bool playing) { for (int b = 0; b < blocks; ++b) { float o[128]; p.process(&cs, {ppq, bpm, playing}, v, o, 128); x.insert(x.end(), o, o + 128); if (playing) ppq += 128 / 48000.0 * bpm / 60; } };
        run(100, true); ppq = 6.7; run(100, true); ppq = 2.5; run(100, true); bpm = 171; run(100, true); bpm = 60; run(100, true);
        v.vintage = !v.vintage; run(50, true); v.vintage = !v.vintage; run(50, true);
        CHECK(maxStep(x) < normal * 1.25f, "click: step %.3f, normal %.3f", double(maxStep(x)), double(normal));
        run(4, false);
        x.clear(); run(20, false);
        for (float s : x) CHECK(s == 0, "sound while stopped");
        ppq = 0; run(1, true);
    }
    // Two players at once do not affect each other.
    const VoiceParams v;
    const auto a = tune(), b = tune(5);
    const auto wantA = play(a, 48000, 128, 0, 8, v), wantB = play(b, 48000, 128, 0, 8, v);
    std::vector<float> gotA, gotB;
    std::thread ta([&] { gotA = play(a, 48000, 128, 0, 8, v); }), tb([&] { gotB = play(b, 48000, 128, 0, 8, v); });
    ta.join(); tb.join();
    CHECK(gotA == wantA && gotB == wantB && gotA != gotB, "instances interfere");
}

static void realtime() {
    const auto cs = tune();
    Player p; p.prepare(48000);
    ScoreExchange ex;
    ex.publish(std::make_unique<CompiledScore>(cs));
    float o[256];
    double ppq = 0;
    gAllocs = 0; gWatch = true;
    for (int b = 0; b < 1500; ++b) {
        if (b % 200 == 199) ppq = double(b % 7);
        VoiceParams v; v.vintage = (b / 300) % 2 == 0;
        p.process(ex.acquire(), {ppq, 120, b % 400 < 380}, v, o, 256);
        ppq += 256 / 48000.0 * 2;
        if (b == 700) { gWatch = false; ex.publish(std::make_unique<CompiledScore>(tune(3))); gWatch = true; }
    }
    gWatch = false;
    CHECK(gAllocs == 0, "%d allocations or frees on the audio thread", gAllocs);
    // Publish from one thread while another plays.
    std::atomic<bool> done{false};
    std::thread audio([&] { double q = 0; while (!done) { p.process(ex.acquire(), {q, 120, true}, {}, o, 256); q += 256 / 48000.0 * 2; if (q > 9) q = 0; } });
    for (int i = 0; i < 300; ++i) { ex.publish(std::make_unique<CompiledScore>(cs)); std::this_thread::yield(); }
    done = true; audio.join();
}

static void audition() {
    std::vector<Note> song = {note(4, 1, 48, "hello"), note(5, 1, 52, "+"), note(6, 4, 55, "-"), note(10, 1, 50, "robot")};
    for (size_t i = 0; i < song.size(); ++i) song[i].id = i + 1;
    auto one = [&](Note t) { return compileAudition(song, t, lex(), 120); };
    auto sounds = [](const CompiledScore& c) { std::string s; for (auto& e : c.events) for (auto& g : e.segs) s += std::string(phName(g.ph)) + " "; return s; };
    CHECK(sounds(one(song[1])).find("L OW") == 0, "%s", sounds(one(song[1])).c_str());
    CHECK(sounds(one(song[2])).find("OW") == 0, "%s", sounds(one(song[2])).c_str());
    CHECK(sounds(one(song[0])).find("AH") != std::string::npos && sounds(one(song[0])).find("OW") == std::string::npos, "%s", sounds(one(song[0])).c_str());
    auto up = song[1]; up.midiPitch = 60; up.startPpq = 40;
    CHECK(one(up).events.size() == 1 && one(up).events[0].pitch == 60, "dragged pitch");
    CHECK(one(song[2]).events[0].end == 8, "long notes are cut to a second, %g", one(song[2]).events[0].end);
    auto fresh = note(20, 0.25, 57, "la");
    CHECK(one(fresh).events.size() == 1, "a note that is not in the song yet");

    Auditioner a; a.prepare(48000);
    float o[256];
    auto run = [&](bool allowed, int blocks) { float p = 0; gWatch = true; for (int b = 0; b < blocks; ++b) { a.process(allowed, 120, {}, o, 256); for (float x : o) p = std::max(p, std::abs(x)); } gWatch = false; return p; };
    gAllocs = 0;
    CHECK(run(true, 20) == 0, "silent before the first request");
    a.play(one(song[0]));
    CHECK(run(true, 60) > 0.1f, "plays");
    run(true, 200);
    CHECK(run(true, 50) == 0, "ends");
    a.collect(); a.play(one(song[3]));
    CHECK(run(false, 50) == 0 && run(true, 50) == 0, "dropped while the song plays");
    a.play(one(song[3])); a.play(one(song[1]));
    CHECK(run(true, 60) > 0.1f, "two requests at once");
    CHECK(gAllocs == 0, "%d allocations on the audio thread", gAllocs);
}

static void controls() {
    // Neutral knobs must leave songs made before there were knobs exactly as they were.
    const VoiceParams plain, neutral = shape({});
    const auto cs = tune();
    CHECK(play(cs, 48000, 128, 0, 9, plain) == play(cs, 48000, 128, 0, 9, neutral), "neutral controls change the sound");
    CHECK(neutral.formantShift == 1 && neutral.gender == 0 && neutral.breath == 0 && neutral.whisper == 0 && neutral.voiceGain == 1 && neutral.tiltHz == plain.tiltHz &&
          neutral.openQuotient == plain.openQuotient && neutral.buzz == 0 && neutral.consonants == 1 && neutral.intonation == 1 && neutral.vibrato == 0 && neutral.glide == 0, "neutral");

    // Every end of every control, alone and all together: finite, no clipping, in tune, silent at the ends.
    struct Knob { const char* name; float Controls::*at; float lo, hi; };
    const Knob knobs[] = {{"size", &Controls::size, -1, 1}, {"gender", &Controls::gender, -1, 1}, {"brightness", &Controls::brightness, -1, 1},
        {"breath", &Controls::breath, 0, 1}, {"consonants", &Controls::consonants, -1, 1}, {"intonation", &Controls::intonation, 0, 3},
        {"vibrato", &Controls::vibrato, 0, 200}, {"glide", &Controls::glideMs, 0, 500}};
    std::vector<std::pair<std::string, Controls>> all;
    for (auto& k : knobs) for (float x : {k.lo, k.hi}) { Controls c; c.*k.at = x; all.push_back({std::string(k.name) + " " + std::to_string(x), c}); }
    for (int m = 0; m < 32; ++m) { Controls c; for (int k = 0; k < 5; ++k) c.*knobs[k].at = m >> k & 1 ? knobs[k].hi : knobs[k].lo; c.vibrato = 200; c.glideMs = 500; all.push_back({"mix " + std::to_string(m), c}); }
    const auto speech = compileScore(layoutSpeech("Judge the strange church, sister?", lex(), 120, 43), lex());
    for (auto& [name, c0] : all) for (bool vintage : {true, false}) {
        auto c = c0; c.vintage = vintage;
        const auto v = shape(c);
        for (auto* score : {&cs, &speech}) {
            const auto x = renderScore(*score, 120, v, 44100);
            float peak = 0; bool finite = true;
            for (float s : x) { finite &= std::isfinite(s); peak = std::max(peak, std::abs(s)); }
            CHECK(finite && peak > 0.08f && peak < 0.985f, "%s: peak %.3f", name.c_str(), double(peak));
            CHECK(std::abs(x.back()) < 1e-3f, "%s does not end in silence", name.c_str());
        }
        if (c.vibrato > 0 || c.glideMs > 0 || c.breath > 0) continue;
        Note n = note(0, 2, 50, "x"); n.phonemeOverride = parsePhonemes("AA1");
        const double cents = 1200 * std::log2(measureHz(renderScore(compileScore({n}, lex()), 120, v, 44100, 0.1), 44100, 0.35, 0.85, hz(50)) / hz(50));
        CHECK(std::abs(cents) < 3, "%s: %.2f cents", name.c_str(), cents);
    }

    // Full breath has no pitch left: nothing repeats from one period to the next.
    auto periodic = [&](float breath) {
        Controls c; c.breath = breath;
        Note n = note(0, 2, 50, "x"); n.phonemeOverride = parsePhonemes("AA1");
        const auto x = renderScore(compileScore({n}, lex()), 120, shape(c), 44100, 0.1);
        const int lag = int(std::lround(44100 / hz(50)));
        double s = 0, e = 0;
        for (size_t i = 13000; i < 35000; ++i) { s += double(x[i]) * x[i + size_t(lag)]; e += double(x[i]) * x[i]; }
        return s / e;
    };
    CHECK(periodic(0) > 0.95 && periodic(0.6f) > 0.6 && std::abs(periodic(1)) < 0.2, "periodic: %.2f, breathy %.2f, whisper %.2f", periodic(0), periodic(0.6f), periodic(1));

    // Vibrato and glide add to what the notes have.
    auto two = compileScore({note(0, 2, 48, "la"), note(2, 2, 60, "la")}, lex());
    VoiceParams g; g.glide = 0.2f;
    auto pitchAt = [&](const CompiledScore& s, double q, const VoiceParams& v) { return 69 + 12 * std::log2(double(evalFrame(s, q, 120, v).f0) / 440); };
    CHECK(std::abs(pitchAt(two, 2.2, g) - 54) < 0.1 && std::abs(pitchAt(two, 2.2, {}) - 60) < 0.01, "glide: %.2f", pitchAt(two, 2.2, g));
    two.events[1].glide = 0.2f;
    CHECK(std::abs(pitchAt(two, 2.4, g) - 54) < 0.1, "glides add: %.2f", pitchAt(two, 2.4, g));
    auto widest = [&](float own, float all2) { auto s = compileScore({note(0, 4, 48, "la")}, lex()); s.events[0].vibDepth = own; VoiceParams v; v.vibrato = all2; double m = 0; for (double q = 1; q < 3; q += 0.005) m = std::max(m, pitchAt(s, q, v) - 48); return m * 100; };
    CHECK(std::abs(widest(30, 50) - 80) < 1 && std::abs(widest(0, 50) - 50) < 1, "vibrato: %.1f", widest(30, 50));

    // Controls that jump while a note is held must not click, whatever the block size.
    const auto held = compileScore({note(0, 16, 48, "la")}, lex());
    for (auto& k : knobs) for (int block : {64, 2048}) {
        auto run = [&](bool move) {
            Player p; p.prepare(48000);
            std::vector<float> x(size_t(block) * size_t(96000 / block));
            for (size_t i = 0, b = 0; i < x.size(); i += size_t(block), ++b) {
                Controls c; c.*k.at = move && i / 12000 % 2 ? k.hi : k.lo;
                p.process(&held, {1 + double(i) / 24000, 120, true}, shape(c), x.data() + i, block);
            }
            return x;
        };
        Controls hi; hi.*k.at = k.hi;
        const float still = std::max(maxStep(run(false)), maxStep(play(held, 48000, 512, 1, 4, shape(hi))));
        const float moving = maxStep(run(true));
        // Steps also vary with where samples fall on the glottal pulse, so compare the peak as well.
        auto peakOf = [](const std::vector<float>& x) { float m = 0; for (float s : x) m = std::max(m, std::abs(s)); return m; };
        CHECK(peakOf(run(true)) < 1.3f * std::max({peakOf(run(false)), peakOf(play(held, 48000, 512, 1, 4, shape(hi))), peakOf(play(held, 48000, 512, 1, 4, shape({})))}), "%s swells", k.name);
        CHECK(moving < still * 1.6f + 0.01f, "%s clicks: step %.3f, normal %.3f", k.name, double(moving), double(still));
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

static void looping() {
    const VoiceParams v;
    const Loop loop{4, 8, true};
    CHECK(loop.position(3) == 7 && loop.position(0) == 4 && loop.position(-1) == 7 && loop.position(4) == 4 && loop.position(-1e-18) == 4 && loop.position(8) == 4 && loop.position(11) == 7 && loop.position(12) == 4 && loop.position(18.5) == 6.5, "position");
    CHECK((Loop{4, 8, false}.position(11)) == 11, "off");
    CHECK(!(Loop{4, 4.1, true}.active()) && !(Loop{-1, 4, true}.active()) && !(Loop{NAN, 4, true}.active()) && !(Loop{0, NAN, true}.active()), "refuses a bad loop");

    auto far = [](const Frame& a, const Frame& b) { float d = std::abs(a.f0 - b.f0) / 100; for (size_t k = 0; k < a.p.size(); ++k) d = std::max(d, std::abs(a.p[k] - b.p[k]) / (1 + std::abs(a.p[k]))); return d; };
    // Whole notes: the same as writing the notes out again, so the first word keeps its consonants on every pass.
    const std::vector<Note> intro = {note(0, 1, 50, "hello"), note(2, 1.5, 48, "there")};
    const std::vector<Note> part = {note(4, 1, 48, "stop"), note(5.5, 1, 52, "daisy"), note(6.5, 0.9, 55, "+")};
    auto song = intro; song.insert(song.end(), part.begin(), part.end());
    auto copied = song;
    for (int pass = 1; pass < 4; ++pass) for (auto n : part) { n.startPpq += 4 * pass; copied.push_back(n); }
    song.push_back(note(8, 2, 60, "never"));
    const auto plain = compileScore(copied, lex()), looped = withLoop(compileScore(song, lex()), loop);
    float worst = 0;
    for (double q = 8; q < 17; q += 0.003) worst = std::max(worst, far(evalFrame(plain, q, 120, v), evalFrame(looped, q, 120, v)));
    CHECK(worst < 1e-3f, "differs from copied notes by %.4f", double(worst));
    for (double q = -1; q < 8; q += 0.01) CHECK(far(evalFrame(looped, q, 120, v), evalFrame(looped, q + 12, 120, v)) < 0.01f, "something else is heard at %.2f", q);
    float before = 0;
    for (double q = 7.7; q < 8; q += 0.005) { const auto f = evalFrame(looped, q, 120, v); before = std::max({before, f.p[pGR1], f.p[pGR2], f.p[pGR3]}); }
    CHECK(before > 0.01f, "the S of stop comes before the repeat");

    // Notes across both ends: stopped at the end, and picked up part of the way through, exactly where they were.
    const auto held = compileScore({note(2, 4, 48, "strange"), note(6, 4, 52, "days")}, lex());
    const auto cut = withLoop(held, loop);
    for (double q = 4.3; q < 5; q += 0.05) CHECK(far(evalFrame(held, q, 120, v), evalFrame(cut, q + 4, 120, v)) < 1e-3f, "not picked up in place at %.2f", q);
    for (double q = 6.3; q < 7.8; q += 0.05) CHECK(far(evalFrame(held, q, 120, v), evalFrame(cut, q, 120, v)) < 1e-3f, "changed before the end at %.2f", q);
    for (double q = 8; q < 12; q += 0.01) CHECK(far(evalFrame(cut, q, 120, v), evalFrame(cut, q + 400, 120, v)) < 0.01f, "passes differ at %.2f", q);

    // No clicks at the joins, and no loop or note that upsets it.
    for (bool vintage : {true, false}) {
        VoiceParams w; w.vintage = vintage;
        for (auto [a, b] : std::vector<std::pair<double, double>>{{4, 8}, {3, 5}, {2.5, 2.625}, {0, 0.5}, {0.9, 7.1}, {20, 24}, {5, 30}}) {
            const auto whole = tune();
            const auto cs = withLoop(whole, {a, b, true});
            const auto x = play(cs, 48000, 256, 0, 40, w);
            float peak = 0; bool finite = true;
            for (float s : x) { finite &= std::isfinite(s); peak = std::max(peak, std::abs(s)); }
            CHECK(finite && peak < 1, "loop %.3f to %.3f: peak %.2f", a, b, double(peak));
            CHECK(maxStep(x) < maxStep(play(whole, 48000, 256, 0, 10, w)) * 1.35f, "click in loop %.3f to %.3f: step %.3f", a, b, double(maxStep(x)));
        }
    }
    for (const char* w : {"", "+", "-", "...", "s", "antidisestablishmentarianism"})
        for (NoteMode m : {NoteMode::Sing, NoteMode::Speak}) {
            const auto cs = withLoop(compileScore({note(0, 3, 60, w, m), note(3, 0.1, 60, w, m), note(3.1, 9, 50, w, m)}, lex()), {1, 3.5, true});
            for (double q = 0; q < 20; q += 0.01) for (float p : evalFrame(cs, q, 120, v).p) CHECK(std::isfinite(p), "%s at %.2f", w, q);
        }
    for (float p : evalFrame(withLoop(compileScore({}, lex()), loop), 50, 120, v).p) CHECK(std::isfinite(p), "empty song");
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
        {"pitch", pitch}, {"phonemes", phonemes}, {"ringing", ringing}, {"stream", stream}, {"realtime", realtime}, {"audition", audition}, {"controls", controls}, {"determinism", determinism}, {"looping", looping}, {"robustness", robustness}};
    for (auto& [name, fn] : groups) if (argc < 2 || name == argv[1]) { fn(); std::printf("%s: %s\n", name.c_str(), fails ? "FAILED" : "ok"); }
    return fails ? 1 : 0;
}
