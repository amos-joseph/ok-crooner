#include "Editor.h"
#include "Examples.h"

// A ComboBox must hold its items before the attachment is made, so fill it here.
static juce::ComboBox& filled(juce::ComboBox& box, juce::AudioProcessorValueTreeState& s, const char* id) {
    if (auto* p = dynamic_cast<juce::AudioParameterChoice*>(s.getParameter(id))) box.addItemList(p->choices, 1);
    return box;
}

RetroVoxEditor::RetroVoxEditor(RetroVoxProcessor& p)
    : AudioProcessorEditor(p), proc(p),
      voiceAtt(p.params, "voice", filled(voice, p.params, "voice")),
      gainAtt(p.params, "gain", gain) {
    setLookAndFeel(&theme);
    for (juce::Component* c : std::initializer_list<juce::Component*>{&preview, &undo, &redo, &examples, &voice, &gain, &status, &keyTest}) addAndMakeVisible(c);
    status.setColour(juce::Label::textColourId, look::dim);
    gain.setTitle("Output");
    voice.setTitle("Voice");
    preview.setClickingTogglesState(true);
    preview.setToggleState(proc.preview, juce::dontSendNotification);
    preview.onClick = [this] { proc.preview = preview.getToggleState(); };
    undo.onClick = [this] { proc.notes.undo.undo(); timerCallback(); };
    redo.onClick = [this] { proc.notes.undo.redo(); timerCallback(); };
    examples.onClick = [this] {
        juce::PopupMenu m;
        m.setLookAndFeel(&theme);
        int id = 0;
        for (auto* name : kExampleNames) m.addItem(++id, name);
        // Made outside the capture list: there, MSVC takes `this` to be the enclosing lambda.
        juce::Component::SafePointer<RetroVoxEditor> safe(this);
        m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(examples),
                        [safe](int chosen) {
                            if (safe && chosen > 0) { safe->proc.loadExample(chosen - 1); safe->timerCallback(); }
                        });
    };
    setSize(820, 420);
    startTimerHz(15);
    timerCallback();
}

void RetroVoxEditor::timerCallback() {
    undo.setEnabled(proc.notes.undo.canUndo());
    redo.setEnabled(proc.notes.undo.canRedo());
    const int count = proc.notes.count();
    const auto notes = count == 0 ? juce::String("No notes. Load an example.") : juce::String(count) + " notes.";
    status.setText(notes + (proc.shownPlaying ? " Playing, beat " + juce::String(proc.shownPpq + 1, 1) : juce::String(" Stopped.")),
                   juce::dontSendNotification);
}

void RetroVoxEditor::paint(juce::Graphics& g) {
    g.fillAll(look::back);
    g.setColour(look::text);
    g.setFont(juce::FontOptions(18.0f, juce::Font::bold));
    g.drawText("RetroVox", 12, 10, 100, 26, juce::Justification::left);
    g.setColour(look::dim);
    g.setFont(juce::FontOptions(13.0f));
    g.drawText("version " JucePlugin_VersionString, getLocalBounds().removeFromBottom(28).reduced(12, 0), juce::Justification::right);
}

void RetroVoxEditor::resized() {
    auto r = getLocalBounds();
    auto bar = r.removeFromTop(46).reduced(12, 10);
    bar.removeFromLeft(104);
    auto left = [&](juce::Component& c, int w) { c.setBounds(bar.removeFromLeft(w)); bar.removeFromLeft(6); };
    left(preview, 76); left(undo, 58); left(redo, 58); left(examples, 86); left(voice, 110);
    gain.setBounds(bar);
    status.setBounds(r.removeFromBottom(28).reduced(8, 0).withTrimmedRight(120));
    keyTest.setBounds(r.reduced(12, 0));
}
