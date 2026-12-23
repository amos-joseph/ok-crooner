#pragma once
#include "Processor.h"

class RetroVoxEditor : public juce::AudioProcessorEditor, private juce::Timer {
public:
    explicit RetroVoxEditor(RetroVoxProcessor&);
    ~RetroVoxEditor() override { stopTimer(); }
    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    RetroVoxProcessor& proc;
    juce::ComboBox tune, voice;
    juce::Slider gain{juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight};
    juce::TextButton preview{"Preview"};
    juce::Label tuneLabel{{}, "Test tune"}, voiceLabel{{}, "Voice"}, gainLabel{{}, "Output"}, status;
    juce::AudioProcessorValueTreeState::ComboBoxAttachment tuneAtt, voiceAtt;
    juce::AudioProcessorValueTreeState::SliderAttachment gainAtt;
};
