// Phoneme inventory (CMUdict's 39 ARPAbet symbols) and synthesis targets.
#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace rv {

enum class Ph : uint8_t {
    AA, AE, AH, AO, AW, AY, EH, ER, EY, IH, IY, OW, OY, UH, UW, // vowels first
    B, CH, D, DH, F, G, HH, JH, K, L, M, N, NG, P, R, S, SH, T, TH, V, W, Y, Z, ZH,
    Count
};
constexpr int kNumPhonemes = int(Ph::Count);

struct Phoneme {
    Ph ph = Ph::AH;
    int8_t stress = -1; // 0, 1, 2 for vowels, -1 for consonants
    bool operator==(const Phoneme& o) const { return ph == o.ph && stress == o.stress; }
};

inline bool isVowel(Ph p) { return p <= Ph::UW; }
const char* phName(Ph p);
bool parsePhoneme(std::string_view text, Phoneme& out);               // "OW1", "HH"
std::vector<Phoneme> parsePhonemes(std::string_view text);            // throws std::invalid_argument
std::string toString(const std::vector<Phoneme>& phones);

// Every synthesis parameter that is interpolated from frame to frame.
enum Param {
    pF1, pF2, pF3, pF4, pB1, pB2, pB3, pB4, // cascade resonators
    pFNZ,                                   // nasal zero; cancels the nasal pole at 270 Hz when equal
    pAV, pASP,                              // voicing and aspiration amplitude (linear)
    pFR1, pBR1, pGR1,                       // frication resonators: frequency, bandwidth, RMS level
    pFR2, pBR2, pGR2,
    pFR3, pBR3, pGR3,
    pGBY,                                   // unfiltered frication
    kNumParams
};
using Params = std::array<float, kNumParams>;
constexpr float kNasalPole = 270.0f;

// One acoustic segment. A phoneme becomes one or more (stop = closure + burst + aspiration).
struct Seg {
    Params v{};              // steady-state targets
    float glideF[3] = {};    // diphthong end point for F1..F3 (used when isGlide)
    bool isGlide = false;
    bool vowel = false;      // stretches with the note
    bool borrowFormants = false; // takes the neighbouring vowel's formants (HH, aspiration)
    float dur = 0;           // natural seconds
    int rank = 0;            // the higher-ranked neighbour shapes the transition
    float ext = 0, intl = 0; // transition length outside / inside this segment, seconds
    float prop = 0.5f;       // how far the boundary value moves toward the neighbour
    float ampT = 0.006f;     // amplitude change time at this segment's start
    Ph ph = Ph::AH;
};

struct SegContext {
    Ph prev = Ph::Count, next = Ph::Count; // Count = silence / word edge
    bool wordFinal = false;
    bool unstressedNext = false;
};
void appendSegments(Phoneme p, const SegContext& ctx, std::vector<Seg>& out);

} // namespace rv
