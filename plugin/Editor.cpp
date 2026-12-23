#include "Editor.h"

static const juce::Colour kBack{0xff20241f}, kInk{0xffb8e0a0}, kDim{0xff7c8f72};

// A ComboBox must hold its items before the attachment is made, so fill it here.
static juce::ComboBox& filled(juce::ComboBox& box, juce::AudioProcessorValueTreeState& s, const char* id) {
    if (auto* p = dynamic_cast<juce::AudioParameterChoice*>(s.getParameter(id))) box.addItemList(p->choices, 1);
    return box;
}

RetroVoxEditor::RetroVoxEditor(RetroVoxProcessor& p)
    : AudioProcessorEditor(p), proc(p),
      tuneAtt(p.params, "tune", filled(tune, p.params, "tune")),
      voiceAtt(p.params, "voice", filled(voice, p.params, "voice")),
      gainAtt(p.params, "gain", gain) {
    for (auto* l : {&tuneLabel, &voiceLabel, &gainLabel, &status}) { l->setColour(juce::Label::textColourId, l == &status ? kDim : kInk); addAndMakeVisible(l); }
    for (juce::Component* c : std::initializer_list<juce::Component*>{&tune, &voice, &gain, &preview}) addAndMakeVisible(c);
    preview.setClickingTogglesState(true);
    preview.setToggleState(proc.preview, juce::dontSendNotification);
    preview.onClick = [this] { proc.preview = preview.getToggleState(); };
    setSize(420, 250);
    startTimerHz(15);
    timerCallback();
}

void RetroVoxEditor::timerCallback() {
    const double ppq = proc.shownPpq;
    status.setText(proc.shownPlaying ? "Playing, beat " + juce::String(ppq + 1, 1) : juce::String("Stopped. Press play in your DAW, or Preview."),
                   juce::dontSendNotification);
}

void RetroVoxEditor::paint(juce::Graphics& g) {
    g.fillAll(kBack);
    g.setColour(kInk);
    g.setFont(juce::FontOptions(24.0f, juce::Font::bold));
    g.drawText("RetroVox", 20, 14, 240, 28, juce::Justification::left);
    g.setColour(kDim);
    g.setFont(juce::FontOptions(13.0f));
    g.drawText("version " JucePlugin_VersionString, getWidth() - 160, 18, 140, 22, juce::Justification::right);
}

void RetroVoxEditor::resized() {
    auto r = getLocalBounds().reduced(20).withTrimmedTop(38);
    auto row = [&](juce::Component& label, juce::Component& c) {
        auto x = r.removeFromTop(28);
        label.setBounds(x.removeFromLeft(90));
        c.setBounds(x);
        r.removeFromTop(8);
    };
    row(tuneLabel, tune);
    row(voiceLabel, voice);
    row(gainLabel, gain);
    auto x = r.removeFromTop(30);
    preview.setBounds(x.removeFromLeft(90));
    x.removeFromLeft(10);
    status.setBounds(x);
}
