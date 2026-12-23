#include "Editor.h"
#include "Examples.h"

// A ComboBox must hold its items before the attachment is made, so fill it here.
static juce::ComboBox& filled(juce::ComboBox& box, juce::AudioProcessorValueTreeState& s, const char* id) {
    if (auto* p = dynamic_cast<juce::AudioParameterChoice*>(s.getParameter(id))) box.addItemList(p->choices, 1);
    return box;
}

static const std::pair<const char*, double> kGrids[] = {{"1/4", 1.0}, {"1/8", 0.5}, {"1/16", 0.25}, {"1/32", 0.125},
    {"1/4 triplet", 2.0 / 3}, {"1/8 triplet", 1.0 / 3}, {"1/16 triplet", 1.0 / 6}, {"1/32 triplet", 1.0 / 12}, {"Snap off", 0.0}};

RetroVoxEditor::RetroVoxEditor(RetroVoxProcessor& p)
    : AudioProcessorEditor(p), proc(p), roll(p.notes, p.view),
      voiceAtt(p.params, "voice", filled(voice, p.params, "voice")),
      gainAtt(p.params, "gain", gain) {
    setLookAndFeel(&theme);
    for (juce::Component* c : std::initializer_list<juce::Component*>{&preview, &undo, &redo, &examples, &draw, &follow, &sound, &voice, &grid, &gain}) {
        addAndMakeVisible(c);
        c->setWantsKeyboardFocus(false); // keys stay with the piano roll after a click up here
        c->setMouseClickGrabsKeyboardFocus(false);
    }
    addAndMakeVisible(status);
    addAndMakeVisible(roll);
    status.setColour(juce::Label::textColourId, look::dim);
    gain.setTitle("Output");
    voice.setTitle("Voice");
    grid.setTitle("Grid");

    preview.setTooltip("Play from the start marker without Live");
    preview.onClick = [this] { proc.preview = !proc.preview; };
    undo.onClick = [this] { proc.notes.undo.undo(); timerCallback(); };
    redo.onClick = [this] { proc.notes.undo.redo(); timerCallback(); };
    draw.onClick = [this] { roll.setDraw(!proc.view.draw); };
    follow.onClick = [this] { proc.view.follow = !proc.view.follow; timerCallback(); };
    sound.onClick = [this] { proc.view.sound = !proc.view.sound; timerCallback(); };
    int id = 0;
    for (auto& [name, beats] : kGrids) {
        grid.addItem(name, ++id);
        if (std::abs(beats - proc.view.grid) < 1e-9) grid.setSelectedId(id, juce::dontSendNotification);
    }
    grid.onChange = [this] { if (const int i = grid.getSelectedItemIndex(); i >= 0) roll.setGrid(kGrids[i].second); };
    examples.onClick = [this] {
        juce::PopupMenu m;
        m.setLookAndFeel(&theme);
        int item = 0;
        for (auto* name : kExampleNames) m.addItem(++item, name);
        // Made outside the capture list: there, MSVC takes `this` to be the enclosing lambda.
        juce::Component::SafePointer<RetroVoxEditor> safe(this);
        m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(examples), [safe](int chosen) {
            if (safe && chosen > 0) { safe->proc.loadExample(chosen - 1); safe->roll.showNotes(); safe->timerCallback(); }
        });
    };
    roll.onAudition = [this](const rv::Note& n) { proc.audition(n); };
    roll.onViewChange = [this] { proc.marker = proc.view.marker; timerCallback(); };

    const int w = proc.editorWidth, h = proc.editorHeight; // read before setResizable, which may call resized()
    setResizable(true, true);
    setResizeLimits(760, 360, 3000, 2000);
    setSize(juce::jlimit(760, 3000, w), juce::jlimit(360, 2000, h));
    startTimerHz(30);
    timerCallback();
}

void RetroVoxEditor::timerCallback() {
    roll.refresh();
    roll.setTransport(proc.shownPpq, proc.shownPlaying, proc.beatsPerBar, proc.beatUnit);
    undo.setEnabled(proc.notes.undo.canUndo());
    redo.setEnabled(proc.notes.undo.canRedo());
    preview.setToggleState(proc.preview, juce::dontSendNotification);
    draw.setToggleState(proc.view.draw, juce::dontSendNotification);
    follow.setToggleState(proc.view.follow, juce::dontSendNotification);
    sound.setToggleState(proc.view.sound, juce::dontSendNotification);
    const int count = proc.notes.count(), chosen = int(roll.selection().size());
    status.setText(count == 0 ? juce::String("Double-click to add a note, or load an example.")
                              : juce::String(count) + (count == 1 ? " note" : " notes") + (chosen > 0 ? ", " + juce::String(chosen) + " selected" : juce::String()),
                   juce::dontSendNotification);
}

void RetroVoxEditor::paint(juce::Graphics& g) {
    g.fillAll(look::back);
    g.setColour(look::text);
    g.setFont(juce::FontOptions(18.0f, juce::Font::bold));
    g.drawText("RetroVox", 12, 8, 90, 26, juce::Justification::left);
    g.setColour(look::dim);
    g.setFont(juce::FontOptions(12.0f));
    g.drawText("version " JucePlugin_VersionString, getLocalBounds().removeFromBottom(24).withTrimmedRight(24), juce::Justification::centredRight);
}

void RetroVoxEditor::resized() {
    proc.editorWidth = getWidth();
    proc.editorHeight = getHeight();
    auto r = getLocalBounds();
    auto bar = r.removeFromTop(42).reduced(12, 8);
    bar.removeFromLeft(94);
    auto left = [&](juce::Component& c, int w, int gap = 5) { c.setBounds(bar.removeFromLeft(w)); bar.removeFromLeft(gap); };
    left(preview, 68, 12); left(undo, 50); left(redo, 50, 12); left(draw, 50); left(grid, 104); left(follow, 58); left(sound, 80, 12); left(examples, 76);
    // What is left goes to the voice and output controls, on the bottom row if there is no room here.
    auto foot = r.removeFromBottom(24);
    if (bar.getWidth() < 230) { bar = foot.withTrimmedLeft(260).withTrimmedRight(130).reduced(0, 1); foot.setWidth(255); }
    voice.setBounds(bar.removeFromLeft(90));
    gain.setBounds(bar.withTrimmedLeft(6).withWidth(juce::jmin(260, bar.getWidth() - 6)));
    status.setBounds(foot.reduced(8, 0).withTrimmedRight(100));
    roll.setBounds(r);
}
