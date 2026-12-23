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

// The plugin's own saved state, inside the wrapper that JUCE's VST3 host puts around it.
static std::unique_ptr<XmlElement> innerState(AudioPluginInstance& p) {
    MemoryBlock outer, inner;
    p.getStateInformation(outer);
    if (auto xml = AudioProcessor::getXmlFromBinary(outer.getData(), int(outer.getSize())))
        if (auto* c = xml->getChildByName("IComponent")) { inner.fromBase64Encoding(c->getAllSubText().trim()); return AudioProcessor::getXmlFromBinary(inner.getData(), int(inner.getSize())); }
    return {};
}
static void setInnerState(AudioPluginInstance& p, const String& text) {
    MemoryBlock outer, inner;
    p.getStateInformation(outer);
    auto xml = AudioProcessor::getXmlFromBinary(outer.getData(), int(outer.getSize()));
    auto state = parseXML(text);
    if (!xml || !state || !xml->getChildByName("IComponent")) { check(false, "build a saved state"); return; }
    AudioProcessor::copyXmlToBinary(*state, inner);
    auto* c = xml->getChildByName("IComponent");
    c->deleteAllChildElements();
    c->addTextElement(inner.toBase64Encoding());
    if (auto* e = xml->getChildByName("IEditController")) xml->removeChildElement(e, true);
    AudioProcessor::copyXmlToBinary(*xml, outer);
    p.setStateInformation(outer.getData(), int(outer.getSize()));
}
// What version 0.1.0 (milestone 2) saved, copied from that build.
static String m2State(int tune, int voice) {
    return "<RetroVox version=\"1\"><PARAM id=\"gain\" value=\"0.0\"/><PARAM id=\"tune\" value=\"" + String(tune)
         + ".0\"/><PARAM id=\"voice\" value=\"" + String(voice) + ".0\"/></RetroVox>";
}

struct Host {
    std::unique_ptr<AudioPluginInstance> plug;
    Playhead head;
    int block;
    Host(AudioPluginFormatManager& fm, const PluginDescription& d, double rate, int blockSize, int tune = 0, int voice = 0) : block(blockSize) {
        String err;
        plug = fm.createPluginInstance(d, rate, blockSize, err);
        if (!plug) { std::cout << "FAIL  load: " << err << std::endl; std::exit(1); }
        head.rate = rate;
        plug->setPlayHead(&head);
        plug->setPlayConfigDetails(0, 2, rate, blockSize);
        if (tune >= 0) setInnerState(*plug, m2State(tune, voice));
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

    if (argc > 2 && String(argv[2]) == "--state") { // show what a build saves
        Host h(fm, d, 48000, 512, -1);
        std::cout << innerState(*h.plug)->toString() << std::endl;
        return 0;
    }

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

    Host a(fm, d, 48000, 512);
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

    // Two instances with different notes; then state.
    Host b(fm, d, 48000, 512, 1, 1);
    check(b.get("Voice") == 1.0f, "an old project keeps its voice setting");
    a.head.playing = true; a.head.ppq = 0;
    const auto xa = a.run(3), xb = b.run(3);
    check(peak(xb) > 0.15f && diff(xa, xb) > 0.1f, "two instances sing different notes");
    b.head.playing = false; b.settle();
    auto xml = innerState(*b.plug);
    auto* ns = xml ? xml->getChildByName("NOTES") : nullptr;
    check(ns && ns->getNumChildElements() == 5 && xml->getIntAttribute("version") == 2, "an old test tune becomes 5 saved notes");
    check(xml && !xml->toString().contains("\"tune\""), "the old tune setting is not saved again");
    MemoryBlock state;
    b.plug->getStateInformation(state);
    Host c(fm, d, 48000, 512, -1);
    check(peak(c.run(1)) == 0, "a new instance is empty and silent");
    c.plug->setStateInformation(state.getData(), int(state.getSize()));
    // Save again before the plugin's message loop has run: nothing may be lost.
    auto soon = innerState(*c.plug);
    check(soon && soon->getChildByName("NOTES") && soon->getChildByName("NOTES")->getNumChildElements() == 5, "saving straight after loading keeps the notes");
    c.settle();
    check(c.get("Voice") == 1.0f, "state restores the settings");
    c.head.ppq = 0; b.head.ppq = 0; b.run(0.1); b.head.playing = true;
    check(diff(c.run(3), xb) < 1e-3f, "state restores the sound");
    setInnerState(*c.plug, "<RetroVox version=\"2\"><NOTES/></RetroVox>");
    c.head.playing = false; c.settle(); c.head.playing = true; c.head.ppq = 0;
    check(peak(c.run(1)) == 0, "loading an empty project removes the notes");
    std::cout << (fails ? "FAILED" : "all passed") << std::endl;
    return fails ? 1 : 0;
}
