#include "player.h"
#include <algorithm>
#include <cmath>

namespace rv {
namespace {
constexpr double kPi = 3.14159265358979323846;
constexpr double kFade = 0.004;  // seconds
constexpr double kFollow = 0.012; // seconds; how quickly the voice follows a moving control
}

void Player::prepare(double hostRate) {
    rate_ = hostRate;
    const double cut = std::min(1.0, hostRate / kCleanRate) * 0.97;
    sinc_.assign(size_t(kHalf) * kRes + 2, 0.0f);
    for (size_t i = 0; i < sinc_.size(); ++i) {
        const double x = double(i) / kRes, a = kPi * x * cut;
        const double w = x >= kHalf ? 0 : 0.42 + 0.5 * std::cos(kPi * x / kHalf) + 0.08 * std::cos(2 * kPi * x / kHalf);
        sinc_[i] = float((i ? std::sin(a) / a : 1.0) * w * cut);
    }
    for (auto& r : runs_) r.ring.assign(size_t(kRing), 0.0f);
    // Fill the synth's shared table now rather than on the audio thread.
    KlattCore warm;
    float tmp[8];
    warm.render(Frame{}, VoiceParams{}, tmp, 8);
    reset();
}

void Player::reset() { for (auto& r : runs_) r.active = false; }

void Player::start(Run& r, const Transport& t, const VoiceParams& v) {
    r.active = true;
    r.vintage = v.vintage;
    r.voice = v;
    r.fs = v.vintage ? kVintageRate : kCleanRate;
    r.block = v.vintage ? 32 : 64;
    r.anchor = t.ppq * 60.0 / t.bpm;
    // Begin on a fixed grid in song time, early enough to fill the resampler. Because the score can be
    // read ahead of time, the resampler adds no latency.
    const double first = (r.anchor - double(kHalf + 2) / kCleanRate) * r.fs;
    r.firstCore = int64_t(std::floor(first / r.block)) * r.block;
    r.coreMade = 0;
    r.outCount = 0;
    r.ppq = t.ppq;
    r.last = 0;
    r.gain = 0;
    r.gainStep = float(1.0 / (kFade * rate_));
    std::fill(r.ring.begin(), r.ring.end(), 0.0f);
    r.core.setSampleRate(float(r.fs));
    r.core.reset(r.firstCore);
}

void Player::render(Run& r, const CompiledScore* score, double ppq, double bpm, const VoiceParams& v, float* out, int n) {
    static const CompiledScore empty;
    const double qps = bpm / 60.0, ratio = kCleanRate / rate_;
    const int up = r.vintage ? 2 : 1;
    const int64_t blockStart = r.outCount;
    const double base = r.anchor * kCleanRate - double(r.firstCore) * up; // ring position of output sample 0
    const float follow = float(1 - std::exp(-r.block / r.fs / kFollow));
    float buf[64];
    for (int i = 0; i < n; ++i) {
        const double pos = base + double(r.outCount) * ratio;
        const int64_t c = int64_t(std::floor(pos));
        while ((r.coreMade - 1) * up <= c + kHalf) { // the last sample waits for its successor when interpolating
            // Song position at the end of this control block, measured from the start of the host block.
            const double sec = double(r.firstCore + r.coreMade + r.block) / r.fs - r.anchor - double(blockStart) / rate_;
            approach(r.voice, v, follow);
            const Frame f = evalFrame(score ? *score : empty, ppq + (sec + kFrameLead) * qps, bpm, r.voice);
            r.core.render(f, r.voice, buf, r.block);
            for (int k = 0; k < r.block; ++k) {
                const int64_t at = (r.coreMade + k) * up;
                if (up == 2) r.ring[size_t((at - 1) & (kRing - 1))] = 0.5f * (r.last + buf[k]); // the vintage converter
                r.ring[size_t(at & (kRing - 1))] = buf[k];
                r.last = buf[k];
            }
            r.coreMade += r.block;
        }
        float y = 0;
        for (int64_t k = c - kHalf + 1; k <= c + kHalf; ++k) {
            const double d = std::abs(pos - double(k)) * kRes;
            const size_t di = size_t(d);
            const float w = sinc_[di] + float(d - double(di)) * (sinc_[di + 1] - sinc_[di]);
            y += r.ring[size_t(k & (kRing - 1))] * w;
        }
        r.gain = std::clamp(r.gain + r.gainStep, 0.0f, 1.0f);
        out[i] += y * r.gain;
        ++r.outCount;
        if (r.gain <= 0 && r.gainStep < 0) { r.active = false; break; }
    }
    r.ppq = ppq + double(n) / rate_ * qps;
}

void Player::process(const CompiledScore* score, const Transport& t0, const VoiceParams& v, float* out, int n) {
    std::fill(out, out + n, 0.0f);
    if (sinc_.empty() || n <= 0) return;
    Transport t = t0;
    if (!(t.bpm >= 1 && t.bpm < 10000)) t.bpm = 120;
    if (!std::isfinite(t.ppq)) t.playing = false;
    Run* r = &runs_[cur_];
    const bool running = r->active && r->gainStep > 0;
    // A stop, a jump of more than 2 ms, or a change of voice type ends the current run.
    const bool jumped = running && std::abs(t.ppq - r->ppq) * 60.0 / t.bpm > 0.002;
    if (running && (!t.playing || jumped || r->vintage != v.vintage)) r->gainStep = -r->gainStep;
    if (t.playing && !(r->active && r->gainStep > 0)) {
        cur_ ^= 1;
        r = &runs_[cur_];
        start(*r, t, v);
    }
    if (runs_[cur_].active && runs_[cur_].gainStep > 0) render(runs_[cur_], score, t.ppq, t.bpm, v, out, n);
    for (auto& q : runs_) if (q.active && q.gainStep < 0) render(q, score, q.ppq, t.bpm, v, out, n);
}

std::vector<float> renderScore(const CompiledScore& cs, double bpm, const VoiceParams& v, double outRate, double preRoll, double tail) {
    std::vector<float> out(size_t(std::ceil((preRoll + cs.endPpq * 60 / bpm + tail) * outRate)));
    Player p;
    p.prepare(outRate);
    constexpr int kBlock = 512;
    for (size_t i = 0; i < out.size(); i += kBlock) {
        const Transport t{(double(i) / outRate - preRoll) * bpm / 60, bpm, true};
        p.process(&cs, t, v, out.data() + i, int(std::min(out.size() - i, size_t(kBlock))));
    }
    return out;
}

ScoreExchange::~ScoreExchange() { delete pending_.load(); delete retired_.load(); delete current_; }

void ScoreExchange::publish(std::unique_ptr<CompiledScore> s) {
    collect();
    delete pending_.exchange(s.release());
}
void ScoreExchange::collect() { delete retired_.exchange(nullptr); }

const CompiledScore* ScoreExchange::acquire() {
    if (retired_.load() == nullptr) // otherwise wait until the last one has been collected
        if (auto* p = pending_.exchange(nullptr)) {
            retired_.store(current_);
            current_ = p;
        }
    return current_;
}

} // namespace rv
