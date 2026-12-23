#pragma once
#include "player.h"
#include <juce_audio_utils/juce_audio_utils.h>

// The dictionary is read-only and large, so all instances in a project share one copy.
struct SharedLexicon { SharedLexicon(); rv::Lexicon lexicon; };

class RetroVoxProcessor : public juce::AudioProcessor, private juce::Timer {
public:
    RetroVoxProcessor();
    ~RetroVoxProcessor() override { stopTimer(); }

    void prepareToPlay(double sampleRate, int maxBlock) override;
    void releaseResources() override { player.reset(); }
    bool isBusesLayoutSupported(const BusesLayout&) const override;
    using AudioProcessor::processBlock;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.05; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return "Default"; }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

    juce::AudioProcessorValueTreeState params;
    std::atomic<bool> preview{false};       // plays without the host transport
    std::atomic<double> shownPpq{0};        // for the editor
    std::atomic<bool> shownPlaying{false};

    static constexpr int kStateVersion = 1;

private:
    void timerCallback() override;
    void compileTune();                     // message thread
    juce::SharedResourcePointer<SharedLexicon> shared;
    rv::ScoreExchange scores;
    rv::Player player;
    std::vector<float> mono;
    std::atomic<float>*tuneParam, *voiceParam, *gainParam;
    std::atomic<double> tuneEnd{0};
    int compiledTune = -1;
    juce::CriticalSection compileLock;      // never taken by the audio thread
    double previewPpq = 0;
    float gain = 1;
};
