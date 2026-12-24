// The voice controls a user sees, and what they mean to the synthesizer.
#pragma once
#include "score.h"

namespace rv {

struct Controls {           // neutral settings leave the voice exactly as VoiceParams{} describes it
    float size = 0;         // -1 small mouth and throat .. 1 large
    float gender = 0;       // -1 more masculine .. 1 more feminine; the built-in voice is an adult male
    float brightness = 0;   // -1 dark .. 1 buzzy
    float breath = 0;       // 0..1; from kWhisperFrom on, the voice gives way to a whisper
    float consonants = 0;   // -1 short .. 1 long
    float intonation = 1;   // Speak melody: 0 = monotone, 1 = natural
    float vibrato = 0;      // cents, added to each note's own
    float glideMs = 0;      // added to each note's own
    bool vintage = true;
};
constexpr float kWhisperFrom = 0.6f;

VoiceParams shape(const Controls&);

// Moves one step of the way to a new setting, so that an automated control does not click.
void approach(VoiceParams& now, const VoiceParams& target, float amount);

} // namespace rv
