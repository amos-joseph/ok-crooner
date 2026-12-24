// Real-time playback: follows a transport and renders at the host's sample rate.
// process() never allocates, locks or blocks.
#pragma once
#include "synth.h"
#include "voice.h"
#include <atomic>
#include <memory>

namespace rv {

struct Transport {
    double ppq = 0;     // song position at the start of the block, quarter notes
    double bpm = 120;
    bool playing = false;
};

class Player {
public:
    void prepare(double hostRate);              // allocates; not for the audio thread
    void reset();                               // silence at once
    void process(const CompiledScore* score, const Transport&, const VoiceParams&, float* out, int n);

private:
    // One continuous run of the synth. A jump in the song starts a new run and fades the old one out.
    struct Run {
        KlattCore core;
        bool active = false, vintage = true;
        double fs = kVintageRate;
        int block = 32;
        double anchor = 0;       // seconds of song time at output sample 0, at the tempo when it started
        int64_t firstCore = 0;   // core sample index of the first generated sample
        int64_t coreMade = 0;    // core samples generated so far
        int64_t outCount = 0;    // output samples produced so far
        double ppq = 0;          // expected position of the next output sample
        float last = 0;          // previous core sample, for linear interpolation
        VoiceParams voice;       // follows the settings smoothly
        float gain = 0, gainStep = 0;
        std::vector<float> ring; // 22,050 Hz signal
    };
    void start(Run&, const Transport&, const VoiceParams&);
    void render(Run&, const CompiledScore*, double ppq, double bpm, const VoiceParams&, float* out, int n);

    static constexpr int kRing = 4096, kHalf = 25, kRes = 512;
    double rate_ = 44100;
    std::vector<float> sinc_;
    Run runs_[2];
    int cur_ = 0;
};

// Hands compiled scores to the audio thread without locks. Old scores are freed by the publisher.
class ScoreExchange {
public:
    ~ScoreExchange();
    void publish(std::unique_ptr<CompiledScore>); // message thread
    void collect();                               // message thread: free what the audio thread has finished with
    const CompiledScore* acquire();               // audio thread, once per block

private:
    std::atomic<CompiledScore*> pending_{nullptr}, retired_{nullptr};
    CompiledScore* current_ = nullptr;
};

} // namespace rv
