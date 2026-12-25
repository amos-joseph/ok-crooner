#pragma once
#include "NoteModel.h"
#include "PianoRoll.h"
#include "Presets.h"
#include "audition.h"
#include "voice.h"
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
    PresetBank presets{params};             // message thread
    juce::String presetName() const { const juce::ScopedLock sl(stateLock); return preset; } // saved with the project
    void setPresetName(const juce::String& s) { const juce::ScopedLock sl(stateLock); preset = s; }
    void audition(const rv::Note&);         // message thread; plays one note if the song is stopped
    std::atomic<bool> preview{false};       // plays without the host transport, from `marker`; ends itself
    std::atomic<double> marker{0};
    rv::Loop loop() const { const juce::ScopedLock sl(stateLock); return looping; } // saved with the project
    void setLoop(const rv::Loop&);          // message thread; heard within 50 ms
    Scale scale() const { const juce::ScopedLock sl(stateLock); return key; } // saved with the project; only for the piano roll
    void setScale(const Scale&);            // message thread
    std::atomic<double> shownPpq{0};        // for the editor: the place being sung, which is not the host's while looping
    std::atomic<double> bpmNow{120};
    std::atomic<int> beatsPerBar{4}, beatUnit{4};
    std::atomic<int> editorWidth{1000}, editorHeight{680}; // saved with the project
    std::atomic<bool> showKnobs{true};      // saved with the project
    PianoRoll::View view;                   // message thread; keeps the view while the window is closed
    std::atomic<bool> shownPlaying{false};

    NoteModel notes;                        // message thread
    const rv::Lexicon& lexicon() const { return shared->lexicon; }

    static constexpr int kStateVersion = 2; // 1: test tunes only, milestone 2. 2: notes.

private:
    void timerCallback() override;
    void publish(const std::vector<rv::Note>&); // any thread but the audio thread; takes stateLock
    void adoptLoadedNotes();                // message thread
    void flushEdits();                      // message thread
    juce::SharedResourcePointer<SharedLexicon> shared;
    rv::ScoreExchange scores;
    rv::Player player;
    rv::Auditioner auditioner;
    std::vector<float> mono;
    rv::Controls controls() const;          // the knobs as they are now
    std::atomic<float>*voiceParam, *gainParam, *sizeParam, *genderParam, *brightnessParam, *breathParam, *consonantsParam, *intonationParam, *vibratoParam, *glideParam;
    std::atomic<double> songEnd{0};
    // Hosts may save and load on any thread, but the note model belongs to the message thread.
    // They meet here: `saved` always holds what a save should contain.
    juce::CriticalSection stateLock;        // never taken by the audio thread
    juce::String preset{"Default"};         // empty if the project did not say
    juce::ValueTree saved{NoteModel::kNotes};
    rv::Loop looping;
    Scale key;
    bool loaded = false;                    // `saved` came from the host and the model has not taken it yet
    bool edited = false, adopting = false;  // message thread
    double previewPpq = 0, previewFrom = 0; // audio thread; runs on past the end of the loop, as a host does
    rv::Loop previewLoop, hostLoop;         // audio thread
    double hostNext = 0, hostShift = 0;     // audio thread; where the host should be next, and how far from it we play
    bool hostPlaying = false;               // audio thread
    bool previewing = false;                // audio thread
    float gain = 1;
};
