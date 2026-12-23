#include "phonemes.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace rv {

static const char* const kNames[kNumPhonemes] = {
    "AA","AE","AH","AO","AW","AY","EH","ER","EY","IH","IY","OW","OY","UH","UW",
    "B","CH","D","DH","F","G","HH","JH","K","L","M","N","NG","P","R","S","SH","T","TH","V","W","Y","Z","ZH"};

const char* phName(Ph p) { return p < Ph::Count ? kNames[int(p)] : "_"; }

bool parsePhoneme(std::string_view t, Phoneme& out) {
    int8_t stress = -1;
    if (!t.empty() && t.back() >= '0' && t.back() <= '2') { stress = int8_t(t.back() - '0'); t.remove_suffix(1); }
    for (int i = 0; i < kNumPhonemes; ++i)
        if (t == kNames[i]) {
            out.ph = Ph(i);
            out.stress = isVowel(out.ph) ? std::max<int8_t>(stress, 0) : int8_t(-1);
            return isVowel(out.ph) || stress < 0;
        }
    return false;
}

std::vector<Phoneme> parsePhonemes(std::string_view text) {
    std::vector<Phoneme> out;
    size_t i = 0;
    while (i < text.size()) {
        if (text[i] == ' ' || text[i] == '\t') { ++i; continue; }
        size_t j = i;
        while (j < text.size() && text[j] != ' ' && text[j] != '\t') ++j;
        Phoneme p;
        if (!parsePhoneme(text.substr(i, j - i), p))
            throw std::invalid_argument("unknown phoneme: " + std::string(text.substr(i, j - i)));
        out.push_back(p);
        i = j;
    }
    return out;
}

std::string toString(const std::vector<Phoneme>& ps) {
    std::string s;
    for (auto& p : ps) {
        if (!s.empty()) s += ' ';
        s += phName(p.ph);
        if (p.stress >= 0) s += char('0' + p.stress);
    }
    return s;
}

// ---------------------------------------------------------------------------
// Targets. Formants and bandwidths start from the tables in Klatt (1980),
// "Software for a cascade/parallel formant synthesizer", then tuned by ear and
// measurement. Transition ranks follow the idea used in rsynth / SoLoud.

namespace {
struct VowelT { float f1, f2, f3, b1, b2, b3, g1, g2, g3, ms; };
// g1..g3 is the diphthong end point; zero = monophthong.
const VowelT kVowels[15] = {
    /*AA*/ {700,1220,2600,110, 70,130,   0,   0,   0,170},
    /*AE*/ {640,1660,2450, 80,110,130,   0,   0,   0,175},
    /*AH*/ {600,1220,2570, 80, 60,130,   0,   0,   0,120},
    /*AO*/ {590, 960,2570, 90, 80, 90,   0,   0,   0,175},
    /*AW*/ {660,1230,2580, 80, 80,130, 420, 920,2450,215},
    /*AY*/ {680,1180,2620,100, 70,140, 380,1930,2550,205},
    /*EH*/ {530,1700,2520, 60, 90,140,   0,   0,   0,135},
    /*ER*/ {460,1260,1740, 70, 70,100,   0,   0,   0,170},
    /*EY*/ {470,1760,2530, 65, 90,140, 310,2060,2650,175},
    /*IH*/ {400,1820,2560, 55, 90,130,   0,   0,   0,115},
    /*IY*/ {300,2060,2850, 50, 90,150,   0,   0,   0,155},
    /*OW*/ {520,1040,2400, 70, 70, 80, 360, 860,2380,185},
    /*OY*/ {540, 940,2450, 80, 70, 90, 360,1880,2520,225},
    /*UH*/ {430,1080,2450, 65, 90,100,   0,   0,   0,115},
    /*UW*/ {320,1080,2300, 60, 90,110,   0,   0,   0,165},
};
constexpr float kF4 = 3050, kB4 = 170;
inline float db(float d) { return std::pow(10.0f, d / 20.0f); }

struct Fric { float f1, b1, g1, f2, b2, g2, f3, b3, g3, by; }; // levels in dB RMS, 0 = off
constexpr float kOff = -200;

void setFormants(Seg& s, float f1, float f2, float f3, float b1, float b2, float b3) {
    s.v[pF1] = f1; s.v[pF2] = f2; s.v[pF3] = f3; s.v[pF4] = kF4;
    s.v[pB1] = b1; s.v[pB2] = b2; s.v[pB3] = b3; s.v[pB4] = kB4;
    s.v[pFNZ] = kNasalPole;
    // Resting noise filters must stay damped, or the end of a burst would ring on through the next sound.
    s.v[pFR1] = 1500; s.v[pFR2] = 3000; s.v[pFR3] = 6000;
    s.v[pBR1] = s.v[pBR2] = s.v[pBR3] = 1000;
}
void setFric(Seg& s, const Fric& f, float gain = 0) {
    s.v[pFR1] = f.f1; s.v[pBR1] = f.b1; s.v[pGR1] = db(f.g1 + gain);
    s.v[pFR2] = f.f2; s.v[pBR2] = f.b2; s.v[pGR2] = db(f.g2 + gain);
    s.v[pFR3] = f.f3; s.v[pBR3] = f.b3; s.v[pGR3] = db(f.g3 + gain);
    s.v[pGBY] = db(f.by + gain);
}
// The third resonator sits above 5.5 kHz: it only sounds in the full-bandwidth voice.
const Fric kS  {4500, 260,-23, 3600, 450,-34, 6700,1300,-25, kOff};
const Fric kSH {2900, 320,-26, 4450, 380,-27, 6000,1800,-36, kOff};
const Fric kF  {1500,1500,-44, 4000,2500,-41, 7500,3000,-42, -46};
const Fric kTH {1700,1500,-46, 4900,1500,-39, 7500,3000,-40, -48};
const Fric kPb { 900, 900,-32, 2400,1500,-38, 4500,1200,-40, -50};
const Fric kTb {4450, 600,-26, 3100, 900,-34, 6500,2000,-32, -50};

bool isVoiceless(Ph p) {
    return p == Ph::P || p == Ph::T || p == Ph::K || p == Ph::CH || p == Ph::F || p == Ph::TH || p == Ph::S || p == Ph::SH;
}

void vowelSeg(Phoneme p, Ph next, std::vector<Seg>& out) {
    const auto& t = kVowels[int(p.ph)];
    Seg s;
    s.ph = p.ph;
    s.vowel = true;
    setFormants(s, t.f1, t.f2, t.f3, t.b1 * 1.4f, t.b2 * 1.2f, t.b3);
    s.dur = t.ms * 0.001f;
    if (p.stress == 0) {
        s.dur *= p.ph == Ph::AH ? 0.55f : 0.65f;
        if (p.ph == Ph::AH) { s.v[pF1] = 520; s.v[pF2] = 1350; } // schwa
    } else if (p.stress == 2) s.dur *= 0.85f;
    // Vowel length is the main cue that tells "duck" from "dug" and "white" from "wide".
    if (p.stress != 0 && next != Ph::Count && !isVowel(next)) {
        if (isVoiceless(next)) s.dur *= 0.78f;
        else if (next != Ph::L && next != Ph::R && next != Ph::M && next != Ph::N && next != Ph::NG) s.dur *= 1.15f;
    }
    if (t.g1 > 0) { s.isGlide = true; s.glideF[0] = t.g1; s.glideF[1] = t.g2; s.glideF[2] = t.g3; }
    s.v[pAV] = p.stress == 0 ? 0.85f : 1.0f;
    s.rank = 1; s.ext = 0.045f; s.intl = 0.045f; s.prop = 0.5f; s.ampT = 0.003f;
    out.push_back(s);
}

struct ConsT { Ph ph; float f1, f2, f3, b1, b2, b3, av, ms; int rank; float extMs, intMs, prop, ampMs; };
const ConsT kCons[] = {
    // voiced continuants
    {Ph::L, 310,1000,2750, 50,100,220, 0.55f, 65, 12, 45,25,0.15f, 12},
    {Ph::R, 320,1080,1450, 70,100,120, 0.60f, 65, 12, 65,25,0.15f, 15},
    {Ph::W, 290, 640,2200, 50, 80,120, 0.55f, 65, 12, 60,25,0.10f, 15},
    {Ph::Y, 270,2100,2950, 45,120,200, 0.55f, 55, 12, 60,25,0.10f, 15},
    {Ph::M, 480,1150,2150, 45,180,200, 0.50f, 70, 15, 32, 6,0.25f,  8},
    {Ph::N, 480,1500,2550, 45,220,260, 0.50f, 62, 15, 38, 6,0.25f,  8},
    {Ph::NG,480,1950,2650, 45,220,260, 0.50f, 75, 15, 45, 6,0.35f,  8},
    // fricatives
    {Ph::F, 340,1100,2150,200,120,150, 0.00f, 95, 18, 40,15,0.30f,  8},
    {Ph::V, 240,1100,2150, 60, 90,120, 0.42f, 60, 18, 40,15,0.30f,  8},
    {Ph::TH,320,1350,2560,200,100,200, 0.00f, 90, 18, 40,15,0.30f,  8},
    {Ph::DH,270,1350,2560, 60, 90,170, 0.45f, 45, 18, 38,12,0.30f,  8},
    {Ph::S, 320,1500,2560,200, 90,200, 0.00f,105, 18, 40,15,0.30f, 10},
    {Ph::Z, 250,1500,2560, 65, 80,180, 0.36f, 80, 18, 40,15,0.30f,  8},
    {Ph::SH,300,1840,2700,200,100,300, 0.00f,110, 18, 48,15,0.30f, 10},
    {Ph::ZH,260,1840,2700, 65,100,280, 0.36f, 75, 18, 48,15,0.30f,  8},
};
struct StopT { Ph ph; float f1, f2, f3; bool voiced; float closeMs, burstMs, aspMs; };
const StopT kStops[] = {
    {Ph::P, 350, 950,2200,false, 62,12,50}, {Ph::B, 220, 950,2200,true, 58,10,0},
    {Ph::T, 350,1700,2650,false, 52,15,46}, {Ph::D, 220,1700,2650,true, 46,12,0},
    {Ph::K, 320,1950,2700,false, 58,20,36}, {Ph::G, 220,1950,2700,true, 52,17,0},
    {Ph::CH,320,1800,2700,false, 45,65, 8}, {Ph::JH,250,1800,2700,true, 40,48,0},
};

float velarF2(Ph next) {
    // Velar bursts follow the F2 of the vowel beside them.
    if (next == Ph::Count) return 1700;
    if (isVowel(next)) return std::clamp(kVowels[int(next)].f2 * 1.12f, 1150.0f, 2350.0f);
    if (next == Ph::R || next == Ph::L || next == Ph::W) return 1300;
    return next == Ph::Y ? 2350.0f : 1800.0f;
}
} // namespace

void appendSegments(Phoneme p, const SegContext& ctx, std::vector<Seg>& out) {
    if (isVowel(p.ph)) return vowelSeg(p, ctx.next, out);

    if (p.ph == Ph::HH) {
        Seg s; s.ph = p.ph; setFormants(s, 500, 1500, 2500, 180, 110, 160);
        s.borrowFormants = true; s.dur = 0.062f; s.v[pASP] = 0.38f;
        s.rank = 2; s.ext = 0.02f; s.intl = 0.03f; s.ampT = 0.012f;
        out.push_back(s);
        return;
    }

    for (auto& c : kCons) if (c.ph == p.ph) {
        Seg s; s.ph = p.ph;
        setFormants(s, c.f1, c.f2, c.f3, c.b1, c.b2, c.b3);
        s.v[pAV] = c.av; s.dur = c.ms * 0.001f; s.rank = c.rank;
        s.ext = c.extMs * 0.001f; s.intl = c.intMs * 0.001f; s.prop = c.prop; s.ampT = c.ampMs * 0.001f;
        const bool nasal = p.ph == Ph::M || p.ph == Ph::N || p.ph == Ph::NG;
        if (nasal) s.v[pFNZ] = 450;
        if (p.ph == Ph::L && (ctx.wordFinal || (ctx.next != Ph::Count && !isVowel(ctx.next)))) {
            s.v[pF1] = 420; s.v[pF2] = 850; s.v[pF3] = 2700; s.v[pAV] = 0.65f; s.ext = 0.07f; // dark L
        }
        // After a vowel, L and R belong to the syllable's core: long, strong and gradual ("all for").
        const bool postVowel = (p.ph == Ph::L || p.ph == Ph::R) && ctx.prev != Ph::Count && isVowel(ctx.prev) &&
                               (ctx.wordFinal || (ctx.next != Ph::Count && !isVowel(ctx.next)));
        if (postVowel) {
            s.dur = 0.1f; s.v[pAV] = 0.85f; s.ext = 0.09f; s.intl = 0.03f; s.ampT = 0.025f;
            if (p.ph == Ph::R) { s.v[pF1] = 430; s.v[pF2] = 1200; s.v[pF3] = 1650; }
        }
        switch (p.ph) {
            case Ph::S: setFric(s, kS); break;
            case Ph::Z: setFric(s, kS, -6); break;
            case Ph::SH: setFric(s, kSH); break;
            case Ph::ZH: setFric(s, kSH, -6); break;
            case Ph::F: setFric(s, kF, 4); break;
            case Ph::V: setFric(s, kF, -4); break;
            case Ph::TH: setFric(s, kTH, 4); break;
            case Ph::DH: setFric(s, kTH, -4); break;
            default: break;
        }
        // Consonants are shorter in clusters.
        const bool cluster = (ctx.prev != Ph::Count && !isVowel(ctx.prev)) || (ctx.next != Ph::Count && !isVowel(ctx.next));
        if (cluster && !postVowel) s.dur *= 0.8f;
        out.push_back(s);
        return;
    }

    for (auto& c : kStops) if (c.ph == p.ph) {
        const bool velar = p.ph == Ph::K || p.ph == Ph::G;
        const bool affricate = p.ph == Ph::CH || p.ph == Ph::JH;
        const bool alveolar = p.ph == Ph::T || p.ph == Ph::D;
        const bool prevV = ctx.prev != Ph::Count && isVowel(ctx.prev);
        const bool nextV = ctx.next != Ph::Count && isVowel(ctx.next);
        float f2 = c.f2;
        if (velar) f2 = velarF2(nextV || !prevV ? ctx.next : ctx.prev);

        Seg s; s.ph = p.ph;
        setFormants(s, c.f1, f2, c.f3, 90, 110, 180);
        s.rank = 23; s.ext = velar ? 0.05f : 0.042f; s.intl = 0.004f;
        s.prop = p.ph == Ph::P || p.ph == Ph::B ? 0.35f : 0.30f;
        s.ampT = 0.005f;

        // American flap: "getting", "water".
        if (alveolar && prevV && nextV && ctx.unstressedNext) {
            s.dur = 0.028f; s.v[pAV] = 0.22f; s.v[pF1] = 260; s.ext = 0.03f;
            out.push_back(s);
            return;
        }

        Seg cl = s;
        cl.dur = c.closeMs * 0.001f;
        if (c.voiced) { cl.v[pAV] = 0.09f; cl.v[pB1] = 80; }
        const bool cluster = (ctx.prev != Ph::Count && !prevV);
        if (cluster) cl.dur *= 0.7f;
        else if (!c.voiced && prevV) cl.dur *= 1.15f;
        out.push_back(cl);

        // First of two stops in a row is not released.
        for (auto& n : kStops) if (n.ph == ctx.next) return;

        Seg bu = s;
        bu.dur = c.burstMs * 0.001f; bu.ampT = 0.001f;
        if (affricate) { setFric(bu, kSH, c.voiced ? -3.0f : 0.0f); bu.ampT = 0.003f; if (c.voiced) bu.v[pAV] = 0.2f; }
        else if (alveolar) setFric(bu, kTb, c.voiced ? -3.0f : 0.0f);
        else if (velar) {
            Fric k{f2, 260, -23, 2 * f2 > 3400 ? 3900.0f : 3300.0f, 900, -36, 6500, 2000, -48, -50};
            setFric(bu, k, c.voiced ? -3.0f : 0.0f);
        } else setFric(bu, kPb, c.voiced ? -3.0f : 0.0f);
        out.push_back(bu);

        const bool afterS = ctx.prev == Ph::S;
        float asp = c.aspMs * 0.001f;
        if (afterS) asp = 0.008f;
        else if (ctx.wordFinal) asp = c.voiced ? 0.03f : 0.05f;
        else if (!nextV) asp *= 0.6f;
        if (asp > 0) {
            Seg h; h.ph = p.ph; setFormants(h, 500, 1500, 2500, 200, 120, 180);
            h.borrowFormants = !ctx.wordFinal;
            h.dur = asp; h.v[pASP] = ctx.wordFinal ? 0.26f : 0.38f;
            if (ctx.wordFinal && c.voiced) { h.v[pAV] = 0.10f; h.v[pASP] = 0.06f; }
            h.rank = 2; h.ext = 0.02f; h.intl = 0.03f; h.ampT = 0.006f;
            out.push_back(h);
        }
        return;
    }
}

} // namespace rv
