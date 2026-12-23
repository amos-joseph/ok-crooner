#pragma once
#include "KeyTest.h"
#include "Processor.h"

class RetroVoxEditor : public juce::AudioProcessorEditor, private juce::Timer {
public:
    explicit RetroVoxEditor(RetroVoxProcessor&);
    ~RetroVoxEditor() override { stopTimer(); setLookAndFeel(nullptr); }
    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    look::Theme theme;
    RetroVoxProcessor& proc;
    juce::TextButton preview{"Preview"}, undo{"Undo"}, redo{"Redo"}, examples{"Examples"};
    juce::ComboBox voice;
    juce::Slider gain{juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight};
    juce::Label status;
    KeyTest keyTest;
    juce::AudioProcessorValueTreeState::ComboBoxAttachment voiceAtt;
    juce::AudioProcessorValueTreeState::SliderAttachment gainAtt;
};
