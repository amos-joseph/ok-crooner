#include "VoiceRow.h"
using namespace juce;

static constexpr std::pair<const char*, const char*> kKnobs[] = {
    {"size", "How large the mouth and throat are"},
    {"gender", "More masculine to the left, more feminine to the right. Notes keep their pitch, so also try higher or lower ones"},
    {"brightness", "Dark to buzzy"},
    {"breath", "Adds air, then turns into a whisper"},
    {"consonants", "Short to long consonants"},
    {"intonation", "How much the melody of Speak notes moves. 0 is a monotone"},
    {"vibrato", "Added to the vibrato of each sung note"},
    {"glide", "Added to the glide of each sung note"},
    {"gain", "Output level"}};

VoiceRow::VoiceRow(State& s) {
    for (auto& [id, tip] : kKnobs) {
        auto k = std::make_unique<Knob>();
        auto& p = *s.getParameter(id);
        auto& d = k->slider;
        k->name = p.getName(32);
        d.setSliderStyle(Slider::RotaryHorizontalVerticalDrag);
        d.setTextBoxStyle(Slider::TextBoxBelow, false, 72, 18);
        d.setTitle(k->name);
        d.setTooltip(tip);
        d.setScrollWheelEnabled(false);
        d.setWantsKeyboardFocus(false);
        d.setMouseClickGrabsKeyboardFocus(false);
        k->attachment = std::make_unique<State::SliderAttachment>(s, id, d); // also makes a double-click reset the knob
        d.onDragEnd = [this] { if (onChanged) onChanged(); };
        addAndMakeVisible(d);
        knobs.push_back(std::move(k));
    }
    if (auto* p = dynamic_cast<AudioParameterChoice*>(s.getParameter("voice"))) type.addItemList(p->choices, 1);
    typeAttachment = std::make_unique<State::ComboBoxAttachment>(s, "voice", type);
    type.setTitle("Voice");
    type.setTooltip("Vintage has the narrow sound of an old computer. Clean has the full range");
    type.setWantsKeyboardFocus(false);
    type.setMouseClickGrabsKeyboardFocus(false);
    addAndMakeVisible(type);
}

void VoiceRow::resized() {
    auto r = getLocalBounds().reduced(8, 4);
    type.setBounds(r.removeFromLeft(86).withSizeKeepingCentre(86, 26));
    r.removeFromLeft(6);
    const int n = int(knobs.size());
    for (int i = 0; i < n; ++i) {
        auto cell = r.removeFromLeft(r.getWidth() / (n - i));
        knobs[size_t(i)]->label = cell.removeFromTop(16);
        knobs[size_t(i)]->slider.setBounds(cell);
    }
}

void VoiceRow::paint(Graphics& g) {
    g.fillAll(look::back);
    g.setColour(look::line);
    g.drawHorizontalLine(0, 0, float(getWidth()));
    g.setColour(look::text);
    g.setFont(FontOptions(13.0f));
    for (auto& k : knobs) g.drawText(k->name, k->label, Justification::centred);
}
