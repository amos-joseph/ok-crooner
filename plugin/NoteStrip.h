// The strip below the piano roll: words, sounds and settings of the selected notes.
#pragma once
#include "PianoRoll.h"

class NoteStrip : public juce::Component {
public:
    NoteStrip(NoteModel&, PianoRoll&, const rv::Lexicon&);
    void refresh(); // call often; it does nothing unless the notes or the selection changed
    void paint(juce::Graphics&) override;
    void resized() override;
    static constexpr int kHeight = 74;

private:
    struct Field : juce::TextEditor { // Return and leaving the box keep the text, Escape puts it back
        std::function<void()> keep, revert, done;
        void focusLost(FocusChangeType t) override { TextEditor::focusLost(t); keep(); } // at once, before the selection changes
        Field();
        bool keyPressed(const juce::KeyPress&) override;
    };
    enum { vibrato, rate, glide, tune, level, kSliders };
    void slide(int which);
    void keepSounds();
    void showSoundList();
    void showAlternates();
    std::vector<rv::Note> chosen() const;
    static float value(const rv::Note&, int which);

    NoteModel& model;
    PianoRoll& roll;
    const rv::Lexicon& lexicon;
    Field lyric, sounds;
    juce::TextButton split{"Split"}, sing{"Sing"}, speak{"Speak"}, list{"Sound list"}, other{"Other"};
    juce::Slider sliders[kSliders];
    juce::Rectangle<int> labels[kSliders + 2];
    std::set<uint64_t> shown;
    int seen = -1;
    uint64_t word = 0;      // the note whose sounds are shown
    bool sliding = false, filling = false;
};
