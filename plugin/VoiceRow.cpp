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

bool VoiceRow::NameBox::keyPressed(const KeyPress& k) {
    if (k.getKeyCode() == KeyPress::escapeKey) { cancel(); return true; }
    TextEditor::keyPressed(k);
    return true; // the piano roll must not see these keys
}

VoiceRow::VoiceRow(State& s, PresetBank& b) : bank(b) {
    preset.setTooltip("Choose or save a preset. * means that a knob has moved since; choose the preset again to restore it");
    preset.setTitle("Preset");
    preset.setWantsKeyboardFocus(false);
    preset.setMouseClickGrabsKeyboardFocus(false);
    preset.onClick = [this] { showMenu(); };
    addAndMakeVisible(preset);
    nameBox.setFont(FontOptions(14.0f));
    nameBox.setTitle("Preset name");
    nameBox.setInputRestrictions(40);
    nameBox.setTextToShowWhenEmpty("Preset name", look::dim);
    nameBox.onReturnKey = [this] { save(); };
    nameBox.onTextChange = [this] { replacing.clear(); };
    nameBox.cancel = [this] { endSave(); };
    addChildComponent(nameBox);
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
    auto left = r.removeFromLeft(124).withSizeKeepingCentre(124, 58);
    preset.setBounds(left.removeFromTop(27));
    nameBox.setBounds(preset.getBounds());
    type.setBounds(left.removeFromBottom(27));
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

void VoiceRow::refresh() {
    const auto name = presetName();
    const auto* p = bank.find(name);
    preset.setButtonText(p && bank.matches(*p) ? p->name : name + " *");
}

void VoiceRow::showMenu() {
    bank.rescan(); // files may have been added since
    enum { saveAs = 1, saveNow, removeIt, openFolder, first };
    const auto name = presetName();
    const auto* now = bank.find(name);
    const auto& all = bank.all();
    PopupMenu m;
    m.setLookAndFeel(&getLookAndFeel());
    bool own = false;
    for (size_t i = 0; i < all.size(); ++i) {
        if (!all[i].builtIn && !own) { m.addSectionHeader("Your presets"); own = true; }
        m.addItem(first + int(i), all[i].name, true, now == &all[i]);
    }
    m.addSeparator();
    if (now && !now->builtIn) m.addItem(saveNow, "Save \"" + now->name + "\"", !bank.matches(*now));
    m.addItem(saveAs, "Save as...");
    if (now && !now->builtIn) m.addItem(removeIt, "Delete \"" + now->name + "\"");
    m.addItem(openFolder, "Open the presets folder");
    Component::SafePointer<VoiceRow> safe(this);
    m.showMenuAsync(PopupMenu::Options().withTargetComponent(preset), [safe, name](int item) {
        if (!safe || item == 0) return;
        auto& me = *safe;
        if (item == saveAs) return me.beginSave();
        if (item == saveNow) { const auto error = me.bank.save(name); me.onMessage(error.isEmpty() ? "Saved \"" + name + "\"." : error); }
        else if (item == removeIt) me.onMessage(me.bank.remove(name) ? "Moved \"" + name + "\" to the recycle bin." : "Could not delete \"" + name + "\".");
        else if (item == openFolder) { me.bank.folder().createDirectory(); me.bank.folder().startAsProcess(); }
        else if (size_t(item - first) < me.bank.all().size()) {
            const auto& p = me.bank.all()[size_t(item - first)];
            me.setPresetName(p.name);
            me.bank.apply(p);
            if (me.onChanged) me.onChanged();
        }
        me.refresh();
    });
}

void VoiceRow::beginSave() {
    const auto* now = bank.find(presetName());
    nameBox.setText(now && !now->builtIn ? now->name : String(), false);
    replacing.clear();
    nameBox.setVisible(true);
    nameBox.grabKeyboardFocus();
    nameBox.selectAll();
    onMessage("Type a name and press Enter. Escape cancels.");
}

void VoiceRow::save() {
    const auto name = PresetBank::cleanName(nameBox.getText());
    if (auto* p = bank.find(name); p && !p->builtIn && !name.equalsIgnoreCase(replacing)) {
        replacing = name;
        onMessage("You already have \"" + p->name + "\". Press Enter again to replace it.");
        return;
    }
    const auto error = bank.save(name);
    if (error.isNotEmpty()) { onMessage(error); return; }
    setPresetName(bank.find(name)->name);
    onMessage("Saved \"" + name + "\".");
    endSave();
    if (onDone) onDone();
}

void VoiceRow::endSave() { nameBox.setVisible(false); refresh(); }
