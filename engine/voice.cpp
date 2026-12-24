#include "voice.h"
#include <algorithm>
#include <cmath>

namespace rv {

VoiceParams shape(const Controls& c) {
    VoiceParams v;
    const float size = std::clamp(c.size, -1.0f, 1.0f), gender = std::clamp(c.gender, -1.0f, 1.0f), bright = std::clamp(c.brightness, -1.0f, 1.0f);
    const float breath = std::clamp(c.breath, 0.0f, 1.0f);
    v.formantShift *= std::exp2(-0.85f * size);
    v.gender = gender;
    v.tiltHz *= std::exp2((bright < 0 ? 2.4f : 1.7f) * bright - (gender > 0 ? 0.7f : 0.4f) * gender);
    v.buzz = 1.6f * std::max(0.0f, bright);
    v.voiceGain *= std::exp2(bright < 0 ? -0.75f * bright : -0.35f * bright); // about as loud at any brightness
    // Women's vocal folds typically stay open for more of each cycle and close less firmly.
    v.openQuotient = std::clamp(v.openQuotient + 0.09f * gender - 0.13f * bright, 0.45f, 0.88f);
    v.whisper = std::max(0.0f, (breath - kWhisperFrom) / (1 - kWhisperFrom));
    v.breath = 1.8f * std::min(1.0f, breath / kWhisperFrom) + 0.4f * std::max(0.0f, gender);
    v.consonants *= std::exp2(1.2f * std::clamp(c.consonants, -1.0f, 1.0f));
    v.intonation = std::max(0.0f, c.intonation);
    v.vibrato = std::max(0.0f, c.vibrato);
    v.glide = std::max(0.0f, c.glideMs) * 0.001f;
    v.vintage = c.vintage;
    return v;
}

void approach(VoiceParams& now, const VoiceParams& target, float amount) {
    // Resonances that move quickly release their stored energy as a thump, so these two go more slowly.
    const float slow = amount * 0.3f;
    now.gender = std::abs(target.gender - now.gender) <= 1e-4f ? target.gender : now.gender + slow * (target.gender - now.gender);
    for (auto m : {&VoiceParams::breath, &VoiceParams::whisper,
                   &VoiceParams::openQuotient, &VoiceParams::buzz, &VoiceParams::intonation,
                   &VoiceParams::vibrato, &VoiceParams::glide, &VoiceParams::outputGain}) {
        const float d = target.*m - now.*m;
        now.*m = std::abs(d) <= 1e-4f * std::abs(target.*m) + 1e-6f ? target.*m : now.*m + amount * d;
    }
    for (auto m : {&VoiceParams::formantShift, &VoiceParams::tiltHz, &VoiceParams::voiceGain, &VoiceParams::consonants}) { // these are heard as ratios
        const float ratio = target.*m / now.*m;
        now.*m = std::abs(ratio - 1) <= 1e-4f ? target.*m : now.*m * std::pow(ratio, m == &VoiceParams::formantShift ? slow : amount);
    }
    now.vintage = target.vintage;
}

} // namespace rv
