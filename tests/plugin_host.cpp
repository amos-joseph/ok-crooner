// Loads the built VST3 as a DAW would, drives its transport, and checks what comes out.
#include <juce_audio_processors/juce_audio_processors.h>
#include <iostream>

using namespace juce;
static int fails = 0;
static void check(bool ok, const String& what) { std::cout << (ok ? "ok    " : "FAIL  ") << what << std::endl; fails += !ok; }

struct Playhead : AudioPlayHead {
    double ppq = 0, bpm = 120, rate = 48000;
    bool playing = true;
    Optional<PositionInfo> getPosition() const override {
        PositionInfo p;
        p.setPpqPosition(ppq); p.setBpm(bpm); p.setIsPlaying(playing);
        p.setTimeInSeconds(ppq * 60 / bpm); p.setTimeInSamples(int64(ppq * 60 / bpm * rate));
        p.setTimeSignature(AudioPlayHead::TimeSignature{4, 4});
        return p;
    }
};

struct Host {
    std::unique_ptr<AudioPluginInstance> plug;
    Playhead head;
    int block;
    Host(AudioPluginFormatManager& fm, const PluginDescription& d, double rate, int blockSize) : block(blockSize) {
        String err;
        plug = fm.createPluginInstance(d, rate, blockSize, err);
        if (!plug) { std::cout << "FAIL  load: " << err << std::endl; std::exit(1); }
        head.rate = rate;
        plug->setPlayHead(&head);
        plug->setPlayConfigDetails(0, 2, rate, blockSize);
        plug->prepareToPlay(rate, blockSize);
    }
    ~Host() { plug->setPlayHead(nullptr); }
    void set(const String& name, float v) { for (auto* p : plug->getParameters()) if (p->getName(64) == name) { p->setValue(v); return; } check(false, "parameter " + name); }
    float get(const String& name) { for (auto* p : plug->getParameters()) if (p->getName(64) == name) return p->getValue(); return -1; }
    void settle() { AudioBuffer<float> b(2, block); MidiBuffer m; const bool was = head.playing; head.playing = false;
        for (int i = 0; i < 6; ++i) { plug->processBlock(b, m); MessageManager::getInstance()->runDispatchLoopUntil(40); } head.playing = was; }
    std::vector<float> run(double seconds) {
        std::vector<float> out;
        AudioBuffer<float> b(2, block); MidiBuffer m;
        for (int n = int(seconds * head.rate / block); --n >= 0;) {
            plug->processBlock(b, m);
            out.insert(out.end(), b.getReadPointer(0), b.getReadPointer(0) + block);
            if (head.playing) head.ppq += block / head.rate * head.bpm / 60;
        }
        return out;
    }
};
static float peak(const std::vector<float>& x) { float p = 0; for (float s : x) p = jmax(p, std::abs(s)); return p; }
static float diff(const std::vector<float>& a, const std::vector<float>& b) { float d = 0; for (size_t i = 0; i < jmin(a.size(), b.size()); ++i) d = jmax(d, std::abs(a[i] - b[i])); return d; }
static float step(const std::vector<float>& a) { float d = 0; for (size_t i = 1; i < a.size(); ++i) d = jmax(d, std::abs(a[i] - a[i - 1])); return d; }

int main(int argc, char** argv) {
    ScopedJuceInitialiser_GUI init;
    AudioPluginFormatManager fm;
    fm.addFormat(std::make_unique<VST3PluginFormat>());
    OwnedArray<PluginDescription> found;
    fm.getFormat(0)->findAllTypesForFile(found, File::getCurrentWorkingDirectory().getChildFile(argc > 1 ? argv[1] : "").getFullPathName());
    check(found.size() == 1, "one plugin in the bundle");
    if (found.isEmpty()) return 1;
    const auto d = *found[0];
    check(d.isInstrument, "is an instrument");

    std::vector<float> first;
    for (double rate : {44100.0, 48000.0, 96000.0}) {
        std::vector<float> ref;
        for (int block : {32, 512, 2048}) {
            Host h(fm, d, rate, block);
            check(h.plug->getLatencySamples() == 0, "no latency");
            const auto x = h.run(4.0);
            check(peak(x) > 0.15f && peak(x) < 1, "sings at " + String(rate) + " Hz, " + String(block) + " samples, peak " + String(peak(x)));
            if (ref.empty()) ref = x;
            else check(diff(x, ref) < 2e-3f, "same sound whatever the block size, difference " + String(diff(x, ref)));
            if (rate == 48000 && block == 512) first = x;
        }
    }

    Host a(fm, d, 48000, 512), b(fm, d, 48000, 512);
    check(diff(a.run(4), first) == 0, "a new instance repeats exactly");
    auto restart = [&](bool offline) { a.plug->releaseResources(); a.plug->setNonRealtime(offline); a.plug->prepareToPlay(48000, 512); a.head.ppq = 0; };
    // Without a restart, only the few milliseconds of fade-out from the old position may differ.
    a.head.ppq = 0;
    auto again = a.run(4);
    int lastDiff = -1;
    for (size_t i = 0; i < again.size(); ++i) if (std::abs(again[i] - first[i]) > 1e-3f) lastDiff = int(i);
    check(lastDiff < 48 * 5, "jumping back to the start matches after the fade, last difference at sample " + String(lastDiff));
    restart(true);
    check(diff(a.run(4), first) < 1e-3f, "offline bounce matches playback");
    restart(false);

    // Loop, seek and tempo changes.
    std::vector<float> x;
    auto more = [&](double s) { auto y = a.run(s); x.insert(x.end(), y.begin(), y.end()); };
    for (double at : {4.3, 9.1, 4.3, 20.0, 1.2}) { a.head.ppq = at; more(0.7); }
    a.head.bpm = 171; more(0.7); a.head.bpm = 63; more(0.7); a.head.bpm = 120;
    check(step(x) < step(first) * 1.3f + 0.05f, "no clicks when seeking or changing tempo, step " + String(step(x)) + " against " + String(step(first)));
    a.head.playing = false; a.run(0.1);
    check(peak(a.run(0.3)) == 0, "silent when stopped");

    // Two instances, different tunes; then state.
    b.set("Test tune", 0.5f); b.set("Voice", 1.0f); b.settle();
    a.head.playing = b.head.playing = true; a.head.ppq = b.head.ppq = 0;
    const auto xa = a.run(3), xb = b.run(3);
    check(diff(xa, xb) > 0.1f, "two instances play different tunes");
    MemoryBlock state;
    b.plug->getStateInformation(state);
    Host c(fm, d, 48000, 512);
    c.plug->setStateInformation(state.getData(), int(state.getSize())); c.settle();
    check(std::abs(c.get("Test tune") - 0.5f) < 1e-4f && c.get("Voice") == 1.0f, "state restores the settings");
    c.head.ppq = 0; b.head.ppq = 0; b.head.playing = false; b.run(0.1); b.head.playing = true;
    check(diff(c.run(3), xb) < 1e-3f, "state restores the sound");
    std::cout << (fails ? "FAILED" : "all passed") << std::endl;
    return fails ? 1 : 0;
}
