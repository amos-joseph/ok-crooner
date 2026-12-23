// Temporary, for the first milestone 3 test build: shows which keys the host lets through to the plugin.
#pragma once
#include "Look.h"
#include <set>

class KeyTest : public juce::Component {
public:
    KeyTest();
    void paint(juce::Graphics&) override;
    void resized() override;
    juce::String report() const;

private:
    enum Place { inText, inNotes };
    void saw(Place, const juce::KeyPress&);

    struct TextBox : juce::TextEditor {
        std::function<void(const juce::KeyPress&)> onKey;
        bool keyPressed(const juce::KeyPress&) override;
    };
    struct NoteArea : juce::Component {
        std::function<void(const juce::KeyPress&)> onKey;
        NoteArea() { setWantsKeyboardFocus(true); }
        void paint(juce::Graphics&) override;
        void mouseDown(const juce::MouseEvent&) override { grabKeyboardFocus(); }
        void focusGained(FocusChangeType) override { repaint(); }
        void focusLost(FocusChangeType) override { repaint(); }
        bool keyPressed(const juce::KeyPress& k) override { onKey(k); return true; }
    };
    TextBox box;
    NoteArea area;
    juce::TextButton copy{"Copy results"}, clear{"Start again"};
    std::set<int> seen[2];
    juce::String last[2];
};
