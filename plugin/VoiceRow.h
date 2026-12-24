// The row of knobs for the whole voice. Every one is a plugin parameter, so the host can automate it.
#pragma once
#include "Look.h"
#include "Presets.h"
#include <juce_audio_processors/juce_audio_processors.h>

class VoiceRow : public juce::Component {
public:
    VoiceRow(juce::AudioProcessorValueTreeState&, PresetBank&);
    void refresh(); // call often: shows the preset's name, with * once a knob has moved
    void paint(juce::Graphics&) override;
    void resized() override;
    std::function<void()> onChanged; // the user let go of a knob or chose a preset
    std::function<juce::String()> presetName; // the project's preset
    std::function<void(const juce::String&)> setPresetName, onMessage;
    std::function<void()> onDone;    // the user finished typing a name
    static constexpr int kHeight = 84;

private:
    struct NameBox : juce::TextEditor {
        std::function<void()> cancel;
        void focusLost(FocusChangeType t) override { TextEditor::focusLost(t); cancel(); }
        bool keyPressed(const juce::KeyPress&) override;
    };
    void showMenu();
    void beginSave();
    void save();
    void endSave();
    PresetBank& bank;
    juce::TextButton preset;
    NameBox nameBox;
    juce::String replacing; // Return again replaces this preset
    using State = juce::AudioProcessorValueTreeState;
    struct Knob { juce::Slider slider; juce::String name; juce::Rectangle<int> label; std::unique_ptr<State::SliderAttachment> attachment; };
    std::vector<std::unique_ptr<Knob>> knobs;
    juce::ComboBox type;
    std::unique_ptr<State::ComboBoxAttachment> typeAttachment;
};
