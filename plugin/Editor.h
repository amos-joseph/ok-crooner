#pragma once
#include "Processor.h"

class RetroVoxEditor : public juce::AudioProcessorEditor, private juce::Timer {
public:
    explicit RetroVoxEditor(RetroVoxProcessor&);
    ~RetroVoxEditor() override { stopTimer(); setLookAndFeel(nullptr); }
    void paint(juce::Graphics&) override;
    void resized() override;
    bool keyPressed(const juce::KeyPress& k) override { return roll.keyPressed(k); } // when no control wants the key

private:
    void timerCallback() override;
    look::Theme theme;
    RetroVoxProcessor& proc;
    juce::TextButton preview{"Preview"}, undo{"Undo"}, redo{"Redo"}, examples{"Examples"}, draw{"Draw"}, follow{"Follow"}, sound{"Hear edits"};
    juce::ComboBox voice, grid;
    juce::Slider gain{juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight};
    juce::Label status;
    PianoRoll roll;
    juce::AudioProcessorValueTreeState::ComboBoxAttachment voiceAtt;
    juce::AudioProcessorValueTreeState::SliderAttachment gainAtt;
};
