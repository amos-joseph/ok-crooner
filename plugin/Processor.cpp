#include "Processor.h"
#include "Editor.h"
#include "RetroVoxData.h"

SharedLexicon::SharedLexicon() {
    lexicon.load(std::string(RetroVoxData::cmudict_dict, size_t(RetroVoxData::cmudict_dictSize)));
}

static juce::AudioProcessorValueTreeState::ParameterLayout makeParams() {
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout p;
    p.add(std::make_unique<AudioParameterChoice>(ParameterID{"tune", 1}, "Test tune",
                                                 StringArray{"Daisy Bell", "Hello World", "Spoken introduction"}, 0));
    p.add(std::make_unique<AudioParameterChoice>(ParameterID{"voice", 1}, "Voice", StringArray{"Vintage", "Clean"}, 0));
    p.add(std::make_unique<AudioParameterFloat>(ParameterID{"gain", 1}, "Output", NormalisableRange<float>(-40.0f, 6.0f, 0.1f), 0.0f,
                                                AudioParameterFloatAttributes().withLabel("dB")));
    return p;
}

RetroVoxProcessor::RetroVoxProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      params(*this, nullptr, "RetroVox", makeParams()),
      tuneParam(params.getRawParameterValue("tune")),
      voiceParam(params.getRawParameterValue("voice")),
      gainParam(params.getRawParameterValue("gain")) {
    compileTune();
    startTimerHz(20);
}

// Milestone 2 plays fixed tunes. The piano roll replaces this in milestone 3.
void RetroVoxProcessor::compileTune() {
    const juce::ScopedLock sl(compileLock);
    const int tune = int(tuneParam->load() + 0.5f);
    if (tune == compiledTune) return;
    compiledTune = tune;
    std::vector<rv::Note> notes;
    double at = 0;
    auto add = [&](const char* lyric, int pitch, double length) {
        rv::Note n;
        n.id = notes.size() + 1;
        n.lyric = lyric;
        n.midiPitch = pitch;
        n.startPpq = at;
        n.lengthPpq = length;
        at += length;
        if (*lyric) notes.push_back(n);
    };
    if (tune == 0) {
        struct N { const char* w; int p; double l; };
        for (auto& n : {N{"Daisy", 62, 3}, {"+", 59, 3}, {"Daisy", 55, 3}, {"+", 50, 3}, {"give", 52, 1}, {"me", 54, 1}, {"your", 55, 1},
                        {"answer", 52, 2}, {"+", 55, 1}, {"do", 50, 5}, {"", 0, 1}, {"I'm", 57, 3}, {"half", 62, 3}, {"crazy", 59, 3}, {"+", 55, 3},
                        {"all", 52, 1}, {"for", 54, 1}, {"the", 55, 1}, {"love", 57, 2}, {"of", 59, 1}, {"you", 57, 5}})
            add(n.w, n.p, n.l);
    } else if (tune == 1) {
        add("hello", 48, 1); add("+", 52, 1); add("world", 55, 1); add("-", 52, 1); add("-", 48, 4);
    } else {
        notes = rv::layoutSpeech("Hello, I am a computer. It sure is great to get out of that bag.", shared->lexicon, 120, 43);
    }
    auto s = std::make_unique<rv::CompiledScore>(rv::compileScore(std::move(notes), shared->lexicon));
    tuneEnd = s->endPpq;
    scores.publish(std::move(s));
}

void RetroVoxProcessor::timerCallback() {
    compileTune();
    const juce::ScopedLock sl(compileLock);
    scores.collect();
}

void RetroVoxProcessor::prepareToPlay(double sampleRate, int maxBlock) {
    player.prepare(sampleRate);
    mono.assign(size_t(juce::jmax(1, maxBlock)), 0.0f);
    gain = juce::Decibels::decibelsToGain(gainParam->load());
    setLatencySamples(0); // the player reads the score ahead of time instead of delaying the output
}

bool RetroVoxProcessor::isBusesLayoutSupported(const BusesLayout& l) const {
    const auto out = l.getMainOutputChannelSet();
    return l.getMainInputChannelSet().isDisabled() && (out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo());
}

void RetroVoxProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) {
    juce::ScopedNoDenormals noDenormals;
    midi.clear();
    buffer.clear();
    if (mono.empty()) return;

    rv::Transport t;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition()) {
            t.bpm = pos->getBpm().orFallback(120.0);
            if (!(t.bpm >= 1)) t.bpm = 120;
            if (auto ppq = pos->getPpqPosition()) { t.ppq = *ppq; t.playing = pos->getIsPlaying(); }
            else if (auto sec = pos->getTimeInSeconds()) { t.ppq = *sec * t.bpm / 60; t.playing = pos->getIsPlaying(); }
        }
    const double ppqPerSample = t.bpm / 60.0 / getSampleRate();
    if (t.playing) previewPpq = 0;
    else if (preview.load()) {
        t.ppq = previewPpq;
        t.playing = true;
        previewPpq += buffer.getNumSamples() * ppqPerSample;
        if (previewPpq > tuneEnd.load() + 1) previewPpq = 0;
    } else previewPpq = 0;

    rv::VoiceParams v;
    v.vintage = voiceParam->load() < 0.5f;
    const float target = juce::Decibels::decibelsToGain(gainParam->load());
    const rv::CompiledScore* score = scores.acquire();
    const int total = buffer.getNumSamples(), chunk = int(mono.size());
    for (int at = 0; at < total; at += chunk) { // some hosts exceed the size they promised
        const int n = juce::jmin(chunk, total - at);
        rv::Transport part = t;
        part.ppq += at * ppqPerSample;
        player.process(score, part, v, mono.data(), n);
        const float to = gain + (target - gain) * float(at + n) / float(total);
        const float from = gain + (target - gain) * float(at) / float(total);
        for (int c = 0; c < buffer.getNumChannels(); ++c) buffer.addFromWithRamp(c, at, mono.data(), n, from, to);
    }
    gain = target;
    shownPpq = t.ppq;
    shownPlaying = t.playing;
}

void RetroVoxProcessor::getStateInformation(juce::MemoryBlock& out) {
    auto state = params.copyState();
    state.setProperty("version", kStateVersion, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary(*xml, out);
}

void RetroVoxProcessor::setStateInformation(const void* data, int size) {
    if (auto xml = getXmlFromBinary(data, size))
        if (xml->hasTagName(params.state.getType())) {
            params.replaceState(juce::ValueTree::fromXml(*xml));
            compileTune();
        }
}

juce::AudioProcessorEditor* RetroVoxProcessor::createEditor() { return new RetroVoxEditor(*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new RetroVoxProcessor(); }
