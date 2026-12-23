#include "KeyTest.h"
#include <juce_audio_processors/juce_audio_processors.h>
using juce::KeyPress;

namespace {
struct Key { const char* name; KeyPress press; };
const std::vector<Key>& keys() {
    static const auto ctrl = juce::ModifierKeys::ctrlModifier, shift = juce::ModifierKeys::shiftModifier;
    static const std::vector<Key> k = {
        {"Space", KeyPress(KeyPress::spaceKey)}, {"Tab", KeyPress(KeyPress::tabKey)}, {"Shift+Tab", KeyPress(KeyPress::tabKey, shift, 0)},
        {"Enter", KeyPress(KeyPress::returnKey)}, {"Escape", KeyPress(KeyPress::escapeKey)}, {"Delete", KeyPress(KeyPress::deleteKey)},
        {"Backspace", KeyPress(KeyPress::backspaceKey)}, {"Left", KeyPress(KeyPress::leftKey)}, {"Up", KeyPress(KeyPress::upKey)},
        {"Shift+Up", KeyPress(KeyPress::upKey, shift, 0)}, {"B", KeyPress('b')}, {"+", KeyPress('+')}, {"-", KeyPress('-')},
        {"Ctrl+Z", KeyPress('z', ctrl, 0)}, {"Ctrl+Y", KeyPress('y', ctrl, 0)}, {"Ctrl+A", KeyPress('a', ctrl, 0)},
        {"Ctrl+C", KeyPress('c', ctrl, 0)}, {"Ctrl+X", KeyPress('x', ctrl, 0)}, {"Ctrl+V", KeyPress('v', ctrl, 0)}, {"Ctrl+D", KeyPress('d', ctrl, 0)}};
    return k;
}
bool matches(const Key& want, const KeyPress& got) {
    // "+" needs Shift on many keyboards, and either may come from the number pad, so go by the character.
    const auto c = got.getTextCharacter();
    if (want.press.getKeyCode() == '+' || want.press.getKeyCode() == '-') return c == juce::juce_wchar(want.press.getKeyCode());
    return want.press == KeyPress(got.getKeyCode(), got.getModifiers().withoutMouseButtons(), 0);
}
} // namespace

bool KeyTest::TextBox::keyPressed(const KeyPress& k) {
    onKey(k);
    if (k.getKeyCode() == KeyPress::tabKey) return true; // stay here instead of moving to the next control
    TextEditor::keyPressed(k);
    return true;
}

void KeyTest::NoteArea::paint(juce::Graphics& g) {
    g.fillAll(look::field);
    g.setColour(hasKeyboardFocus(false) ? look::speak : look::line);
    g.drawRect(getLocalBounds(), hasKeyboardFocus(false) ? 2 : 1);
    g.setColour(look::dim);
    g.drawText(hasKeyboardFocus(false) ? "Now press each key" : "Click here", getLocalBounds(), juce::Justification::centred);
}

KeyTest::KeyTest() {
    for (juce::Component* c : std::initializer_list<juce::Component*>{&box, &area, &copy, &clear}) addAndMakeVisible(c);
    box.setFont(juce::FontOptions(15.0f));
    box.setTextToShowWhenEmpty("Click here, type a few words", look::dim);
    box.onKey = [this](const KeyPress& k) { saw(inText, k); };
    area.onKey = [this](const KeyPress& k) { saw(inNotes, k); };
    copy.onClick = [this] { juce::SystemClipboard::copyTextToClipboard(report()); copy.setButtonText("Copied"); };
    clear.onClick = [this] { for (auto& s : seen) s.clear(); for (auto& l : last) l.clear(); box.clear(); copy.setButtonText("Copy results"); repaint(); };
}

void KeyTest::saw(Place where, const KeyPress& k) {
    last[where] = k.getTextDescription();
    for (size_t i = 0; i < keys().size(); ++i) if (matches(keys()[i], k)) seen[where].insert(int(i));
    copy.setButtonText("Copy results");
    repaint();
}

juce::String KeyTest::report() const {
    juce::String s = "RetroVox " JucePlugin_VersionString " key test in " + juce::String(juce::PluginHostType().getHostDescription()) + "\n";
    for (int p : {inText, inNotes}) {
        juce::StringArray yes, no;
        for (size_t i = 0; i < keys().size(); ++i) (seen[p].count(int(i)) ? yes : no).add(keys()[i].name);
        s << (p == inText ? "Text box" : "Note area") << " received: " << yes.joinIntoString(", ") << "\n"
          << (p == inText ? "Text box" : "Note area") << " did not receive: " << no.joinIntoString(", ") << "\n";
    }
    return s;
}

void KeyTest::resized() {
    auto r = getLocalBounds().reduced(12);
    r.removeFromTop(24);
    auto top = r.removeFromTop(60);
    const int half = (top.getWidth() - 12) / 2;
    box.setBounds(top.removeFromLeft(half).withHeight(28));
    top.removeFromLeft(12);
    area.setBounds(top);
    auto foot = r.removeFromBottom(26);
    copy.setBounds(foot.removeFromLeft(120));
    foot.removeFromLeft(8);
    clear.setBounds(foot.removeFromLeft(120));
}

void KeyTest::paint(juce::Graphics& g) {
    g.fillAll(look::panel);
    auto r = getLocalBounds().reduced(12);
    g.setFont(juce::FontOptions(14.0f));
    g.setColour(look::text);
    g.drawText("Key test: press every key below in both places. Keys turn orange when they arrive.", r.removeFromTop(20), juce::Justification::left);
    r.removeFromTop(4 + 60 + 8);
    r.removeFromBottom(34);
    const int half = (r.getWidth() - 12) / 2;
    for (int p : {inText, inNotes}) {
        auto col = juce::Rectangle<int>(r.getX() + p * (half + 12), r.getY(), half, r.getHeight());
        g.setColour(look::dim);
        g.drawText("Last key: " + (last[p].isEmpty() ? juce::String("none yet") : last[p]), col.removeFromTop(20), juce::Justification::left);
        col.removeFromTop(4);
        for (size_t i = 0; i < keys().size(); ++i) {
            const auto cell = juce::Rectangle<int>(col.getX() + int(i % 4) * half / 4, col.getY() + int(i / 4) * 28, half / 4 - 4, 24);
            const bool on = seen[p].count(int(i)) > 0;
            g.setColour(on ? look::sing : look::back);
            g.fillRect(cell);
            g.setColour(on ? juce::Colours::black : look::dim);
            g.drawText(keys()[i].name, cell, juce::Justification::centred);
        }
    }
}
