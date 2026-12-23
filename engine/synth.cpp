#include "synth.h"
#include <algorithm>
#include <cmath>

namespace rv {
namespace {
constexpr float kVoiceGain = 0.40f;
constexpr float kPi = 3.14159265358979f;

const float* decimator() { // low-pass for the 8x oversampled glottal source
    static const auto table = [] {
        std::array<float, 64> h{};
        double sum = 0;
        for (int i = 0; i < 64; ++i) {
            const double x = (i - 31.5) / 8.0 * 0.92, w = 0.42 - 0.5 * std::cos(2 * M_PI * (i + 0.5) / 64) + 0.08 * std::cos(4 * M_PI * (i + 0.5) / 64);
            h[size_t(i)] = float(std::sin(M_PI * x) / (M_PI * x) * w);
            sum += h[size_t(i)];
        }
        for (auto& v : h) v = float(v / sum);
        return h;
    }();
    return table.data();
}
} // namespace

void Reso::set(float f, float bw, float fs) {
    const float r = std::exp(-kPi * bw / fs);
    c = -r * r;
    b = 2 * r * std::cos(2 * kPi * f / fs);
    a = 1 - b - c;
}
void Reso::setNoise(float f, float bw, float fs) {
    const float r = std::exp(-kPi * bw / fs), th = 2 * kPi * f / fs, r2 = r * r;
    c = -r2;
    b = 2 * r * std::cos(th);
    a = std::sqrt((1 - r2) * (1 - 2 * r2 * std::cos(2 * th) + r2 * r2) / (1 + r2));
}
void AntiReso::set(float f, float bw, float fs) {
    Reso r;
    r.set(f, bw, fs);
    a = 1 / r.a; b = -r.b / r.a; c = -r.c / r.a;
}

void KlattCore::reset(int64_t pos) {
    first_ = true;
    phase_ = 0;
    noiseIndex_ = uint64_t(pos) * 2;
    std::fill(std::begin(hist_), std::end(hist_), 0.0f);
    histPos_ = 0;
    tiltY_ = dcX_ = dcY_ = 0;
    for (Reso* r : {&r1_, &r2_, &r3_, &r4_, &nasalPole_, &fr1_, &fr2_, &fr3_}) r->clear();
    nasalZero_.clear();
}

float KlattCore::noise() { // splitmix64 of the sample index: repeatable from any position
    uint64_t z = (noiseIndex_++ + 1) * 0x9E3779B97F4A7C15ull;
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    z ^= z >> 31;
    return float(double(z >> 11) * (2 * 1.7320508 / 9007199254740992.0) - 1.7320508); // unit variance
}

float KlattCore::source(float f0, float oq, float& open) {
    // Derivative of the KLGLOTT88 pulse, evaluated at 8x with a fractional phase.
    const double inc = double(f0) / (double(fs_) * kOver);
    for (int i = 0; i < kOver; ++i) {
        phase_ += inc;
        if (phase_ >= 1) phase_ -= std::floor(phase_);
        const float x = float(phase_) / oq;
        const float g = x < 1 ? 2 * x - 3 * x * x : 0;
        hist_[histPos_] = hist_[histPos_ + kTaps] = g;
        histPos_ = (histPos_ + 1) % kTaps;
    }
    open = float(phase_) < oq ? 1.0f : 0.0f;
    const float* h = decimator();
    const float* s = hist_ + histPos_;
    float y = 0;
    for (int i = 0; i < kTaps; ++i) y += h[i] * s[i];
    return y;
}

void KlattCore::update(const Frame& f, const VoiceParams& v) {
    const auto& p = f.p;
    const float top = 0.46f * fs_, sh = v.formantShift;
    auto lim = [&](float x) { return std::clamp(x, 60.0f, top); };
    // Keep F1 at or above the fundamental so that high notes stay full.
    const float f1 = std::max(p[pF1] * sh, f.f0 * 1.03f);
    const float f2 = std::max(p[pF2] * sh, f1 + 150);
    const float b1 = std::max(p[pB1], 0.22f * f.f0);
    r1_.set(lim(f1), b1, fs_);
    // When a harmonic lands on F1 a sung note would jump out. Measure that gain and even it out.
    const float h = std::max(1.0f, std::round(f1 / f.f0)), th = 2 * kPi * std::min(h * f.f0, top) / fs_;
    const float re = 1 - r1_.b * std::cos(th) - r1_.c * std::cos(2 * th), im = r1_.b * std::sin(th) + r1_.c * std::sin(2 * th);
    const float g1 = r1_.a / std::sqrt(re * re + im * im) * (1 + f.f0 / 400);
    level_ = 1 / (1 + 0.16f * std::max(0.0f, g1 - 2.0f));
    r2_.set(lim(f2), p[pB2], fs_);
    r3_.set(lim(std::max(p[pF3] * sh, f2 + 150)), p[pB3], fs_);
    r4_.set(lim(p[pF4] * sh), p[pB4], fs_);
    nasalPole_.set(kNasalPole, 100, fs_);
    nasalZero_.set(p[pFNZ], 100, fs_);
    fr1_.setNoise(lim(p[pFR1]), p[pBR1], fs_);
    fr2_.setNoise(lim(p[pFR2]), p[pBR2], fs_);
    fr3_.setNoise(lim(p[pFR3]), p[pBR3], fs_);
    topF_ = p[pFR3] < top ? 1.0f : 0.0f;
}

void KlattCore::render(const Frame& to, const VoiceParams& v, float* out, int n) {
    if (first_) { prev_ = to; first_ = false; }
    // Voicing that starts from silence begins just before a glottal closure, so it speaks on time.
    if (prev_.p[pAV] <= 0 && to.p[pAV] > 0) phase_ = 0.55 * double(v.openQuotient);
    constexpr int kSub = 8; // filter coefficients are refreshed this often
    const float tiltA = 1 - std::exp(-2 * kPi * std::min(v.tiltHz, 0.45f * fs_) / fs_);
    const float dcR = 1 - 2 * kPi * 25 / fs_;
    for (int i = 0; i < n; i += kSub) {
        const int m = std::min(kSub, n - i);
        const float w = float(i + m) / float(n), w0 = float(i) / float(n);
        Frame f, g;
        for (int k = 0; k < kNumParams; ++k) {
            f.p[size_t(k)] = prev_.p[size_t(k)] + w * (to.p[size_t(k)] - prev_.p[size_t(k)]);
            g.p[size_t(k)] = prev_.p[size_t(k)] + w0 * (to.p[size_t(k)] - prev_.p[size_t(k)]);
        }
        f.f0 = prev_.f0 + w * (to.f0 - prev_.f0);
        update(f, v);
        for (int j = 0; j < m; ++j) {
            const float u = float(j + 1) / float(m);
            auto amp = [&](int k) { return g.p[size_t(k)] + u * (f.p[size_t(k)] - g.p[size_t(k)]); };
            float open;
            const float s = source(std::min(f.f0, 0.2f * fs_), v.openQuotient, open);
            const float n1 = noise(), n2 = noise();
            const float av = amp(pAV);
            const float mod = av > 0.05f ? 0.4f + 0.6f * open : 1.0f; // voiced noise pulses with the voice
            tiltY_ += tiltA * (s - tiltY_);
            const float asp = (amp(pASP) + v.breath * 0.25f * av) * n1 * mod * 0.16f;
            float x = tiltY_ * av + asp;
            x = nasalZero_.tick(nasalPole_.tick(x));
            x = r4_.tick(r3_.tick(r2_.tick(r1_.tick(x))));
            const float fn = n2 * mod;
            float fr = fr1_.tick(fn * amp(pGR1)) - fr2_.tick(fn * amp(pGR2)) + topF_ * fr3_.tick(fn * amp(pGR3)) + fn * amp(pGBY);
            float y = (x * kVoiceGain * level_ + fr) * v.outputGain;
            const float dc = y - dcX_ + dcR * dcY_;
            dcX_ = y; dcY_ = dc;
            // Transparent below 0.7, then a soft ceiling just under full scale.
            const float ay = std::abs(dc);
            out[i + j] = ay <= 0.7f ? dc : std::copysign(0.7f + 0.28f * std::tanh((ay - 0.7f) / 0.28f), dc);
        }
    }
    prev_ = to;
}

std::vector<float> upsampleLinear2x(const std::vector<float>& in) {
    std::vector<float> out(in.size() * 2);
    for (size_t i = 0; i < in.size(); ++i) {
        out[2 * i] = in[i];
        out[2 * i + 1] = 0.5f * (in[i] + (i + 1 < in.size() ? in[i + 1] : 0));
    }
    return out;
}

std::vector<float> resample(const std::vector<float>& in, double inRate, double outRate) {
    if (inRate == outRate) return in;
    const double ratio = inRate / outRate, cut = std::min(1.0, 1 / ratio) * 0.97;
    const int half = int(std::ceil(24 / cut));
    // Tabulated windowed sinc, linearly interpolated.
    constexpr int kRes = 512;
    std::vector<float> tab(size_t(half) * kRes + 2);
    for (size_t i = 0; i < tab.size(); ++i) {
        const double x = double(i) / kRes, a = M_PI * x * cut;
        const double w = x >= half ? 0 : 0.42 + 0.5 * std::cos(M_PI * x / half) + 0.08 * std::cos(2 * M_PI * x / half);
        tab[i] = float((i ? std::sin(a) / a : 1.0) * w * cut);
    }
    std::vector<float> out(size_t(double(in.size()) / ratio));
    for (size_t n = 0; n < out.size(); ++n) {
        const double pos = double(n) * ratio;
        const long c = long(std::floor(pos));
        double y = 0;
        for (long k = std::max(0L, c - half + 1); k <= std::min(long(in.size()) - 1, c + half); ++k) {
            const double d = std::abs(pos - double(k)) * kRes;
            const size_t di = size_t(d);
            if (di + 1 >= tab.size()) continue;
            y += double(in[size_t(k)]) * (tab[di] + (d - double(di)) * (tab[di + 1] - tab[di]));
        }
        out[n] = float(y);
    }
    return out;
}

std::vector<float> renderScore(const CompiledScore& cs, double bpm, const VoiceParams& v, double outRate, double preRoll, double tail) {
    const double fs = v.vintage ? kVintageRate : kCleanRate;
    const int block = v.vintage ? 32 : 64; // about 2.9 ms
    const double dur = preRoll + cs.endPpq * 60 / bpm + tail;
    const int blocks = int(std::ceil(dur * fs / block));
    std::vector<float> buf(size_t(blocks) * size_t(block));
    KlattCore core{float(fs)};
    core.reset(0);
    for (int b = 0; b < blocks; ++b) {
        const double t = double((b + 1) * block) / fs - preRoll + kFrameLead;
        core.render(evalFrame(cs, t * bpm / 60, bpm, v), v, buf.data() + size_t(b) * size_t(block), block);
    }
    if (v.vintage) return resample(upsampleLinear2x(buf), kCleanRate, outRate);
    return resample(buf, kCleanRate, outRate);
}
} // namespace rv
