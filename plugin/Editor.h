#pragma once
#include "NoteStrip.h"
#include "Processor.h"

class RetroVoxEditor : public juce::AudioProcessorEditor, public juce::FileDragAndDropTarget, private juce::Timer {
public:
    explicit RetroVoxEditor(RetroVoxProcessor&);
    ~RetroVoxEditor() override { stopTimer(); setLookAndFeel(nullptr); }
    void paint(juce::Graphics&) override;
    void resized() override;
    bool keyPressed(const juce::KeyPress& k) override { return roll.keyPressed(k); } // when no control wants the key
    bool isInterestedInFileDrag(const juce::StringArray&) override;
    void filesDropped(const juce::StringArray&, int, int) override;

private:
    void importMidi(const juce::File&);
    void say(const juce::String&);
    void timerCallback() override;
    look::Theme theme;
    RetroVoxProcessor& proc;
    juce::TextButton preview{"Preview"}, undo{"Undo"}, redo{"Redo"}, examples{"Examples"}, import{"Import MIDI"}, draw{"Draw"}, follow{"Follow"}, sound{"Hear edits"};
    juce::ComboBox voice, grid;
    juce::Slider gain{juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight};
    juce::Label status;
    PianoRoll roll;
    NoteStrip strip;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::String message;
    juce::uint32 messageUntil = 0;
    juce::AudioProcessorValueTreeState::ComboBoxAttachment voiceAtt;
    juce::AudioProcessorValueTreeState::SliderAttachment gainAtt;
};
