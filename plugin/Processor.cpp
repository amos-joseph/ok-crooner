#include "Processor.h"
#include "Editor.h"
#include "Examples.h"
#include "RetroVoxData.h"

SharedLexicon::SharedLexicon() {
    lexicon.load(std::string(RetroVoxData::cmudict_dict, size_t(RetroVoxData::cmudict_dictSize)));
}

static juce::AudioProcessorValueTreeState::ParameterLayout makeParams() {
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout p;
    p.add(std::make_unique<AudioParameterChoice>(ParameterID{"voice", 1}, "Voice", StringArray{"Vintage", "Clean"}, 0));
    p.add(std::make_unique<AudioParameterFloat>(ParameterID{"gain", 1}, "Output", NormalisableRange<float>(-40.0f, 6.0f, 0.1f), 0.0f,
                                                AudioParameterFloatAttributes().withLabel("dB").withStringFromValueFunction([](float v, int) { return String(v, 1) + " dB"; })));
    // Added in version 0.5.0. The neutral values must leave the voice as it was, because older projects do not contain them.
    auto add = [&](const char* id, const char* name, float lo, float hi, float step, float neutral, std::function<String(float)> show) {
        p.add(std::make_unique<AudioParameterFloat>(ParameterID{id, 2}, name, NormalisableRange<float>(lo, hi, step), neutral,
                                                    AudioParameterFloatAttributes().withStringFromValueFunction([show](float v, int) { return show(v); })
                                                        .withValueFromStringFunction([](const String& s) { return s.trim().startsWithIgnoreCase("w") ? 100.0f : s.getFloatValue(); })));
    };
    auto plain = [](float v) { return (v > 0 ? "+" : "") + String(roundToInt(v)); };
    auto unit = [](const char* u) { return [u](float v) { return String(roundToInt(v)) + u; }; };
    add("size", "Size", -100, 100, 1, 0, plain);
    add("gender", "Gender", -100, 100, 1, 0, plain);
    add("brightness", "Brightness", -100, 100, 1, 0, plain);
    add("breath", "Breath", 0, 100, 1, 0, [](float v) { return v >= 99.5f ? String("Whisper") : String(roundToInt(v)) + " %"; });
    add("consonants", "Consonants", -100, 100, 1, 0, plain);
    add("intonation", "Intonation", 0, 300, 1, 100, unit(" %"));
    add("vibrato", "Vibrato", 0, 200, 1, 0, unit(" ct"));
    add("glide", "Glide", 0, 500, 1, 0, unit(" ms"));
    return p;
}

RetroVoxProcessor::RetroVoxProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      params(*this, nullptr, "RetroVox", makeParams()), // names the saved state: never change it
      voiceParam(params.getRawParameterValue("voice")),
      gainParam(params.getRawParameterValue("gain")),
      sizeParam(params.getRawParameterValue("size")), genderParam(params.getRawParameterValue("gender")),
      brightnessParam(params.getRawParameterValue("brightness")), breathParam(params.getRawParameterValue("breath")),
      consonantsParam(params.getRawParameterValue("consonants")), intonationParam(params.getRawParameterValue("intonation")),
      vibratoParam(params.getRawParameterValue("vibrato")), glideParam(params.getRawParameterValue("glide")) {
    notes.onChange = [this] { if (!adopting) edited = true; };
    startTimerHz(20);
}

rv::Controls RetroVoxProcessor::controls() const {
    rv::Controls c;
    c.vintage = voiceParam->load() < 0.5f;
    c.size = sizeParam->load() / 100;
    c.gender = genderParam->load() / 100;
    c.brightness = brightnessParam->load() / 100;
    c.breath = breathParam->load() / 100;
    c.consonants = consonantsParam->load() / 100;
    c.intonation = intonationParam->load() / 100;
    c.vibrato = vibratoParam->load();
    c.glideMs = glideParam->load();
    return c;
}

void RetroVoxProcessor::publish(const std::vector<rv::Note>& ns) {
    auto plain = rv::compileScore(NoteModel::withPlaceholders(ns), shared->lexicon);
    const juce::ScopedLock sl(stateLock);
    auto s = std::make_unique<rv::CompiledScore>(rv::withLoop(std::move(plain), looping));
    songEnd = s->endPpq;
    scores.publish(std::move(s));
}

void RetroVoxProcessor::adoptLoadedNotes() {
    juce::ValueTree t;
    {
        const juce::ScopedLock sl(stateLock);
        if (!loaded) return;
        loaded = false;
        t = saved.createCopy();
    }
    const juce::ScopedValueSetter<bool> quiet(adopting, true);
    notes.load(t);
    edited = false; // what was loaded replaces any edit still waiting
}

void RetroVoxProcessor::flushEdits() {
    if (!edited) return;
    edited = false;
    auto t = notes.copyTree();
    const auto ns = NoteModel::toNotes(t);
    {
        const juce::ScopedLock sl(stateLock); // re-entrant, so that a load cannot slip in between
        if (loaded) return;
        saved = std::move(t);
        publish(ns);
    }
    updateHostDisplay(ChangeDetails{}.withNonParameterStateChanged(true)); // the project has unsaved changes
}

void RetroVoxProcessor::setScale(const Scale& s) {
    {
        const juce::ScopedLock sl(stateLock);
        if (key == s) return;
        key = s;
    }
    updateHostDisplay(ChangeDetails().withNonParameterStateChanged(true));
}

void RetroVoxProcessor::setLoop(const rv::Loop& l) {
    adoptLoadedNotes(); // or the project being loaded would replace this
    {
        const juce::ScopedLock sl(stateLock);
        if (looping == l) return;
        looping = l;
    }
    edited = true;
}

void RetroVoxProcessor::audition(const rv::Note& n) {
    if (shownPlaying) return;
    auditioner.play(rv::compileAudition(NoteModel::withPlaceholders(notes.notes()), NoteModel::withPlaceholders({n})[0],
                                        shared->lexicon, bpmNow));
}

void RetroVoxProcessor::timerCallback() {
    adoptLoadedNotes();
    flushEdits();
    const juce::ScopedLock sl(stateLock);
    scores.collect();
    auditioner.collect();
}

void RetroVoxProcessor::prepareToPlay(double sampleRate, int maxBlock) {
    player.prepare(sampleRate);
    auditioner.prepare(sampleRate);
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
            if (auto sig = pos->getTimeSignature(); sig && sig->numerator > 0 && sig->denominator > 0) { beatsPerBar = sig->numerator; beatUnit = sig->denominator; }
            if (auto ppq = pos->getPpqPosition()) { t.ppq = *ppq; t.playing = pos->getIsPlaying(); }
            else if (auto sec = pos->getTimeInSeconds()) { t.ppq = *sec * t.bpm / 60; t.playing = pos->getIsPlaying(); }
        }
    const double ppqPerSample = t.bpm / 60.0 / getSampleRate();
    bpmNow = t.bpm;
    const rv::CompiledScore* score = scores.acquire();
    const rv::Loop loop = score ? score->loop : rv::Loop{};
    const bool hostPlays = t.playing;
    if (hostPlays) {
        preview = previewing = false; // the host takes over
        // Begin at the start of the loop unless the host is inside it, then run on beside the host. A jump begins again.
        const double host = t.ppq;
        const bool begin = !hostPlaying || std::abs(host - hostNext) * 60 / t.bpm > 0.1; // more than tempo changes can cause
        if (!loop.active()) hostShift = 0;
        else if (begin || loop != hostLoop) hostShift = loop.enter(begin ? host : hostLoop.position(host + hostShift)) - host;
        hostLoop = loop;
        hostNext = host + buffer.getNumSamples() * ppqPerSample;
        t.ppq += hostShift;
    }
    else if (preview.load()) {
        const double from = marker.load();
        const bool begin = !previewing || std::abs(from - previewFrom) > 1e-9; // or the marker moved
        if (begin) previewPpq = previewFrom = from;
        else if (loop != previewLoop) previewPpq = previewLoop.position(previewPpq); // carry on from the place being sung
        if (begin || loop != previewLoop) previewPpq = loop.enter(previewPpq);
        previewLoop = loop;
        previewing = true;
        t.ppq = previewPpq;
        t.playing = true;
        previewPpq += buffer.getNumSamples() * ppqPerSample;
        if (!loop.active() && previewPpq > songEnd.load() + 0.5) preview = previewing = false;
    } else previewing = false;

    const rv::VoiceParams v = rv::shape(controls());
    const float target = juce::Decibels::decibelsToGain(gainParam->load());
    const int total = buffer.getNumSamples(), chunk = int(mono.size());
    auto mix = [&](int at, int n, float from, float to) {
        for (int c = 0; c < buffer.getNumChannels(); ++c) buffer.addFromWithRamp(c, at, mono.data(), n, from, to);
    };
    for (int at = 0; at < total; at += chunk) { // some hosts exceed the size they promised
        const int n = juce::jmin(chunk, total - at);
        rv::Transport part = t;
        part.ppq += at * ppqPerSample;
        player.process(score, part, v, mono.data(), n);
        const float to = gain + (target - gain) * float(at + n) / float(total);
        const float from = gain + (target - gain) * float(at) / float(total);
        mix(at, n, from, to);
        auditioner.process(!t.playing, t.bpm, v, mono.data(), n);
        mix(at, n, from, to);
    }
    gain = target;
    hostPlaying = hostPlays;
    shownPpq = t.playing ? loop.position(t.ppq) : loop.enter(t.ppq);
    shownPlaying = t.playing;
}

void RetroVoxProcessor::getStateInformation(juce::MemoryBlock& out) {
    if (juce::MessageManager::existsAndIsCurrentThread()) { adoptLoadedNotes(); flushEdits(); }
    auto state = params.copyState();
    state.setProperty("version", kStateVersion, nullptr);
    state.setProperty("width", editorWidth.load(), nullptr);
    state.setProperty("height", editorHeight.load(), nullptr);
    state.setProperty("knobs", showKnobs.load(), nullptr);
    {
        const juce::ScopedLock sl(stateLock);
        state.appendChild(saved.createCopy(), nullptr);
        state.setProperty("preset", preset, nullptr);
        state.setProperty("loop", looping.on, nullptr);
        state.setProperty("loopStart", looping.start, nullptr);
        state.setProperty("loopEnd", looping.end, nullptr);
        state.setProperty("scale", juce::String(key.name()), nullptr);
        state.setProperty("scaleRoot", key.root, nullptr);
        state.setProperty("scaleHide", key.hide, nullptr);
    }
    if (auto xml = state.createXml()) copyXmlToBinary(*xml, out);
}

void RetroVoxProcessor::setStateInformation(const void* data, int size) {
    auto xml = getXmlFromBinary(data, size);
    if (!xml || !xml->hasTagName(params.state.getType())) return;
    auto state = juce::ValueTree::fromXml(*xml);
    auto tree = state.getChildWithName(NoteModel::kNotes);
    if (tree.isValid()) state.removeChild(tree, nullptr);
    else tree = juce::ValueTree{NoteModel::kNotes};
    if (auto tune = state.getChildWithProperty("id", "tune"); tune.isValid()) {
        // Milestone 2 played one of three fixed tunes, chosen by a parameter that no longer exists.
        if (int(state.getProperty("version", 1)) < 2)
            tree = NoteModel::toTree(exampleNotes(juce::jlimit(0, 2, juce::roundToInt(double(tune["value"]))), shared->lexicon));
        state.removeChild(tune, nullptr);
    }
    editorWidth = int(state.getProperty("width", editorWidth.load())); // the editor limits these
    editorHeight = int(state.getProperty("height", editorHeight.load()));
    showKnobs = bool(state.getProperty("knobs", true));
    // A setting that an older version did not save must become neutral, not keep whatever it is now.
    for (auto* p : getParameters())
        if (auto* q = dynamic_cast<juce::RangedAudioParameter*>(p); q && !state.getChildWithProperty("id", q->getParameterID()).isValid())
            state.appendChild(juce::ValueTree("PARAM", {{"id", q->getParameterID()}, {"value", q->convertFrom0to1(q->getDefaultValue())}}), nullptr);
    params.replaceState(state);
    const auto ns = NoteModel::toNotes(tree);
    rv::Loop l{double(state.getProperty("loopStart", 0.0)), double(state.getProperty("loopEnd", 0.0)), bool(state.getProperty("loop", false))};
    if (!l.valid()) l = {}; // also a project from before loops
    Scale k{juce::jlimit(0, 11, int(state.getProperty("scaleRoot", 0))), Scale::find(state.getProperty("scale", "").toString().toStdString()), bool(state.getProperty("scaleHide", false))};
    if (!k.set()) k = {}; // also a project from before scales
    {
        const juce::ScopedLock sl(stateLock);
        looping = l;
        key = k;
        saved = tree;
        preset = state.getProperty("preset", "").toString();
        loaded = true;
        publish(ns); // at once, in case the host bounces before the message thread gets a turn
    }
    if (juce::MessageManager::existsAndIsCurrentThread()) adoptLoadedNotes();
}

juce::AudioProcessorEditor* RetroVoxProcessor::createEditor() { return new RetroVoxEditor(*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new RetroVoxProcessor(); }
