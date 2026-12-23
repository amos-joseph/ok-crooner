// Klatt-style formant synthesizer core, resampler and offline renderer.
#pragma once
#include "score.h"
#include <cstdint>
#include <vector>

namespace rv {

struct Reso {
    float a = 1, b = 0, c = 0, y1 = 0, y2 = 0;
    void set(float f, float bw, float fs);       // unity gain at DC
    void setNoise(float f, float bw, float fs);  // unit output power for white noise
    float tick(float x) { const float y = a * x + b * y1 + c * y2; y2 = y1; y1 = y; return y; }
    void clear() { y1 = y2 = 0; }
};
struct AntiReso { // zero pair: the inverse of a resonator
    float a = 1, b = 0, c = 0, x1 = 0, x2 = 0;
    void set(float f, float bw, float fs);
    float tick(float x) { const float y = a * x + b * x1 + c * x2; x2 = x1; x1 = x; return y; }
    void clear() { x1 = x2 = 0; }
};

class KlattCore {
public:
    explicit KlattCore(float sampleRate = 11025) : fs_(sampleRate) { reset(0); }
    void reset(int64_t samplePos);   // clears state and seeds the noise from the song position
    void setSampleRate(float fs) { fs_ = fs; }
    // Render n samples moving linearly from the previous frame to `to`.
    void render(const Frame& to, const VoiceParams& v, float* out, int n);

private:
    float noise();
    float source(float f0, float oq, float& open); // one band-limited sample
    void update(const Frame& f, const VoiceParams& v);
    static constexpr int kOver = 8, kTaps = 64;
    float fs_;
    Frame prev_{};
    bool first_ = true;
    double phase_ = 0;
    uint64_t noiseIndex_ = 0;
    float hist_[kTaps * 2] = {};
    int histPos_ = 0;
    float tiltY_ = 0, dcX_ = 0, dcY_ = 0;
    Reso r1_, r2_, r3_, r4_, nasalPole_, fr1_, fr2_, fr3_;
    AntiReso nasalZero_;
    float topF_ = 0, level_ = 1;
};

// Windowed-sinc sample-rate conversion of a whole buffer, delay compensated.
std::vector<float> resample(const std::vector<float>& in, double inRate, double outRate);
std::vector<float> upsampleLinear2x(const std::vector<float>& in); // the vintage converter

// Frames are read slightly ahead because a formant needs a moment to build up after voicing starts.
constexpr double kFrameLead = 0.0025;
constexpr double kVintageRate = 11025, kCleanRate = 22050;

// Render [startPpq, endPpq) to mono float. preRoll seconds of lead-in keep the first onset.
std::vector<float> renderScore(const CompiledScore&, double bpm, const VoiceParams&, double outRate,
                               double preRoll = 0.25, double tail = 0.25);
} // namespace rv
