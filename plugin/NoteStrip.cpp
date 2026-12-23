#include "NoteStrip.h"
using namespace juce;

namespace {
struct SliderInfo { const char* name; double lo, hi, step; const char* unit; };
constexpr SliderInfo kInfo[] = {{"Vibrato", 0, 200, 1, " ct"}, {"Rate", 2, 10, 0.1, " Hz"}, {"Glide", 0, 500, 5, " ms"},
                                {"Tune", -100, 100, 1, " ct"}, {"Level", 0, 100, 1, " %"}};
}

NoteStrip::Field::Field() {
    setFont(FontOptions(14.0f));
    setSelectAllWhenFocused(true);
    onReturnKey = [this] { keep(); done(); };
}
bool NoteStrip::Field::keyPressed(const KeyPress& k) {
    if (k.getKeyCode() == KeyPress::escapeKey) { revert(); return true; }
    TextEditor::keyPressed(k);
    return true; // keys that mean nothing here must not reach the piano roll
}

NoteStrip::NoteStrip(NoteModel& m, PianoRoll& r, const rv::Lexicon& lex) : model(m), roll(r), lexicon(lex) {
    for (auto* c : std::initializer_list<Component*>{&lyric, &sounds, &split, &sing, &speak, &list, &other}) addAndMakeVisible(c);
    for (auto* b : {&split, &sing, &speak, &list, &other}) { b->setWantsKeyboardFocus(false); b->setMouseClickGrabsKeyboardFocus(false); }
    lyric.setTitle("Lyric");
    sounds.setTitle("Sounds");
    lyric.revert = sounds.revert = [this] { seen = -1; refresh(); lyric.done(); };
    lyric.done = sounds.done = [this] { if (roll.isShowing()) roll.grabKeyboardFocus(); };
    lyric.keep = [this] {
        const auto ns = chosen();
        // Only the first note's word is shown, so leaving the box without typing must not copy it to the others.
        if (filling || ns.empty() || lyric.getText() == String::fromUTF8(ns.front().lyric.c_str())) return;
        roll.typeLyrics({shown.begin(), shown.end()}, lyric.getText(), false);
        seen = -1; // show what the note got, even while the box is in use
        refresh();
    };
    sounds.keep = [this] { if (!filling) keepSounds(); };
    split.onClick = [this] { roll.splitSelected(); };
    sing.onClick = [this] { roll.setMode(rv::NoteMode::Sing); };
    speak.onClick = [this] { roll.setMode(rv::NoteMode::Speak); };
    list.onClick = [this] { showSoundList(); };
    other.onClick = [this] { showAlternates(); };
    const rv::Note standard;
    for (int i = 0; i < kSliders; ++i) {
        auto& s = sliders[i];
        s.setSliderStyle(Slider::LinearHorizontal);
        s.setTextBoxStyle(Slider::TextBoxRight, false, 58, 20);
        s.setRange(kInfo[i].lo, kInfo[i].hi, kInfo[i].step);
        s.setTextValueSuffix(kInfo[i].unit);
        s.setDoubleClickReturnValue(true, double(value(standard, i)));
        s.setTitle(kInfo[i].name);
        s.setScrollWheelEnabled(false);
        s.setWantsKeyboardFocus(false);
        s.setMouseClickGrabsKeyboardFocus(false);
        s.onDragStart = [this] { sliding = false; };
        s.onValueChange = [this, i] { slide(i); };
        s.onDragEnd = [this] { sliding = false; if (!shown.empty()) roll.hear(chosen().front().id); };
        addAndMakeVisible(s);
    }
    refresh();
}

float NoteStrip::value(const rv::Note& n, int which) {
    switch (which) {
        case vibrato: return n.vibratoDepth;
        case rate: return n.vibratoRate;
        case glide: return n.glideMs;
        case tune: return n.centsOffset;
        default: return n.velocity * 100;
    }
}

std::vector<rv::Note> NoteStrip::chosen() const {
    std::vector<rv::Note> out;
    for (auto& n : roll.all()) if (shown.count(n.id)) out.push_back(n);
    return out;
}

void NoteStrip::slide(int which) {
    if (filling) return;
    auto ns = chosen();
    if (ns.empty()) return;
    const auto v = float(sliders[which].getValue());
    for (auto& n : ns) switch (which) {
        case vibrato: n.vibratoDepth = v; break;
        case rate: n.vibratoRate = v; break;
        case glide: n.glideMs = v; break;
        case tune: n.centsOffset = v; break;
        default: n.velocity = v / 100; break;
    }
    // A whole drag is one undo step.
    model.update(ns, String("Change ") + String(kInfo[which].name).toLowerCase(), sliding);
    sliding = sliders[which].isMouseButtonDown();
    roll.refresh();
}

void NoteStrip::keepSounds() {
    if (word == 0) return;
    for (auto& n : roll.all()) {
        if (n.id != word) continue;
        if (sounds.getText().trim() == String(rv::toString(lyrics::sounds(n, lexicon)))) return; // not edited
        if (lyrics::setSounds(model, word, sounds.getText())) { roll.refresh(); seen = -1; refresh(); roll.hear(word); }
        else {
            sounds.applyColourToAllText(Colours::orangered);
            if (roll.onMessage) roll.onMessage("Unknown sound. Open the sound list to see them all. Escape puts it back.");
        }
        return;
    }
}

void NoteStrip::showSoundList() {
    struct List : Component {
        std::vector<std::unique_ptr<TextButton>> buttons;
        List(Component::SafePointer<NoteStrip> strip) {
            for (int i = 0; i < rv::kNumPhonemes; ++i) {
                const auto p = rv::Ph(i);
                const String name = String(rv::phName(p)) + (rv::isVowel(p) ? "1" : "");
                auto b = std::make_unique<TextButton>(String(rv::phName(p)) + "  " + lyrics::exampleWord(p));
                b->setWantsKeyboardFocus(false);
                b->setMouseClickGrabsKeyboardFocus(false);
                b->onClick = [strip, name] {
                    if (!strip) return;
                    auto& box = strip->sounds;
                    const auto text = box.getText();
                    const int at = jlimit(0, text.length(), box.getHighlightedRegion().isEmpty() ? box.getCaretPosition() : text.length());
                    const auto head = (text.substring(0, at).trim() + " " + name).trim();
                    box.setText((head + " " + text.substring(at).trim()).trim(), false);
                    strip->keepSounds();
                    box.setCaretPosition(head.length());
                };
                addAndMakeVisible(*b);
                buttons.push_back(std::move(b));
            }
            setSize(6 * 92 + 8, 7 * 26 + 8);
        }
        void resized() override { for (size_t i = 0; i < buttons.size(); ++i) buttons[i]->setBounds(4 + int(i % 6) * 92, 4 + int(i / 6) * 26, 90, 24); }
    };
    auto* top = getParentComponent(); // inside the plugin's own window, which some hosts require
    if (top == nullptr) return;
    CallOutBox::launchAsynchronously(std::make_unique<List>(Component::SafePointer<NoteStrip>(this)), top->getLocalArea(&list, list.getLocalBounds()), top);
}

void NoteStrip::showAlternates() {
    for (auto& n : roll.all()) {
        if (n.id != word) continue;
        PopupMenu m;
        m.setLookAndFeel(&getLookAndFeel());
        const auto found = lyrics::alternates(n, lexicon);
        const bool edited = !n.phonemeOverride.empty();
        for (size_t i = 0; i < found.size(); ++i)
            m.addItem(int(i) + 1, rv::toString(rv::syllabify(found[i])), true, !edited && int(i) == jmin(n.pronunciationIndex, int(found.size()) - 1));
        if (found.empty()) m.addItem(1, "Pronounce as spelled", edited, !edited);
        Component::SafePointer<NoteStrip> safe(this);
        const auto id = word;
        m.showMenuAsync(PopupMenu::Options().withTargetComponent(other), [safe, id](int chosenItem) {
            if (!safe || chosenItem == 0) return;
            lyrics::setAlternate(safe->model, id, chosenItem - 1);
            safe->roll.refresh();
            safe->roll.hear(id);
        });
        return;
    }
}

void NoteStrip::refresh() {
    if (seen == model.version() && shown == roll.selection()) return;
    // Someone typing in a box keeps their text, unless they moved to other notes.
    const bool sameNotes = shown == roll.selection() && seen >= 0;
    seen = model.version();
    shown = roll.selection();
    repaint();
    const ScopedValueSetter<bool> quiet(filling, true);
    const auto ns = chosen();
    const bool any = !ns.empty();
    for (auto* c : std::initializer_list<Component*>{&lyric, &sounds, &split, &sing, &speak, &list, &other}) c->setEnabled(any);
    for (auto& s : sliders) s.setEnabled(any);
    const rv::Note first = any ? ns.front() : rv::Note{};
    word = 0;
    String text;
    if (any) {
        auto& all = roll.all();
        for (size_t i = 0; i < all.size(); ++i)
            if (all[i].id == first.id) { const auto& w = all[lyrics::wordOf(all, i)]; word = w.id; text = rv::toString(lyrics::sounds(w, lexicon)); }
    }
    if (!(sameNotes && lyric.hasKeyboardFocus(true))) lyric.setText(any ? String::fromUTF8(first.lyric.c_str()) : String(), false);
    if (!(sameNotes && sounds.hasKeyboardFocus(true))) sounds.setText(text, false);
    sounds.applyColourToAllText(look::text);
    lyric.setTextToShowWhenEmpty(any ? "la" : "", look::dim);
    sing.setToggleState(any && first.mode == rv::NoteMode::Sing, dontSendNotification);
    speak.setToggleState(any && first.mode == rv::NoteMode::Speak, dontSendNotification);
    for (int i = 0; i < kSliders; ++i) if (!sliders[i].isMouseButtonDown()) sliders[i].setValue(double(value(first, i)), dontSendNotification);
}

void NoteStrip::resized() {
    auto r = getLocalBounds().reduced(8, 5);
    auto top = r.removeFromTop(28).reduced(0, 1);
    r.removeFromTop(6);
    auto left = [&](Component& c, int w, int gap = 5) { c.setBounds(top.removeFromLeft(w)); top.removeFromLeft(gap); };
    labels[kSliders] = top.removeFromLeft(38);
    left(lyric, 130); left(split, 48, 12); left(sing, 48, 1); left(speak, 54, 12);
    labels[kSliders + 1] = top.removeFromLeft(52);
    other.setBounds(top.removeFromRight(54)); top.removeFromRight(5);
    list.setBounds(top.removeFromRight(78)); top.removeFromRight(5);
    sounds.setBounds(top);
    const int w = r.getWidth() / kSliders;
    for (int i = 0; i < kSliders; ++i) {
        auto cell = r.removeFromLeft(w).withTrimmedRight(8);
        labels[i] = cell.removeFromLeft(46);
        sliders[i].setBounds(cell);
    }
}

void NoteStrip::paint(Graphics& g) {
    g.fillAll(look::panel);
    g.setFont(FontOptions(13.0f));
    g.setColour(shown.empty() ? look::dim : look::text);
    for (int i = 0; i < kSliders; ++i) g.drawText(kInfo[i].name, labels[i], Justification::centredLeft);
    g.drawText("Lyric", labels[kSliders], Justification::centredLeft);
    g.drawText("Sounds", labels[kSliders + 1], Justification::centredLeft);
}
