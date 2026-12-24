// The row of knobs for the whole voice. Every one is a plugin parameter, so the host can automate it.
#pragma once
#include "Look.h"
#include <juce_audio_processors/juce_audio_processors.h>

class VoiceRow : public juce::Component {
public:
    explicit VoiceRow(juce::AudioProcessorValueTreeState&);
    void paint(juce::Graphics&) override;
    void resized() override;
    std::function<void()> onChanged; // the user let go of a knob or chose a voice type
    static constexpr int kHeight = 84;

private:
    using State = juce::AudioProcessorValueTreeState;
    struct Knob { juce::Slider slider; juce::String name; juce::Rectangle<int> label; std::unique_ptr<State::SliderAttachment> attachment; };
    std::vector<std::unique_ptr<Knob>> knobs;
    juce::ComboBox type;
    std::unique_ptr<State::ComboBoxAttachment> typeAttachment;
};
