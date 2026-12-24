// Saved positions of the voice knobs. Notes, lyrics and the output level are not part of a preset.
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <map>

struct Preset {
    juce::String name;
    std::map<juce::String, float> values; // by parameter ID, in the units the knob shows; what is missing is neutral
    bool builtIn = false;
};

// Message thread only.
class PresetBank {
public:
    using State = juce::AudioProcessorValueTreeState;
    static juce::File defaultFolder(); // Documents/OK Crooner/Presets
    explicit PresetBank(State& s, juce::File folder = defaultFolder()) : state(s), dir(std::move(folder)) { rescan(); }

    void rescan();                                    // reads the folder again
    const std::vector<Preset>& all() const { return list; }
    const Preset* find(const juce::String& name) const;
    void apply(const Preset&);                        // tells the host about each knob that moves
    bool matches(const Preset&) const;                // are the knobs where the preset puts them?
    juce::String guess() const;                       // a name for a project that has none
    static juce::String cleanName(const juce::String& typed); // fit for a file name; may be empty
    juce::String save(const juce::String& name);      // an error message, or empty
    bool remove(const juce::String& name);            // to the recycle bin
    const juce::File& folder() const { return dir; }

private:
    static const juce::StringArray& ids();
    float wanted(const Preset&, const juce::String& id) const; // 0..1
    State& state;
    juce::File dir;
    std::vector<Preset> list;
};
