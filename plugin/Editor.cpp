#include "Editor.h"
#include "Examples.h"
#include "MidiImport.h"

static const std::pair<const char*, double> kGrids[] = {{"1/4", 1.0}, {"1/8", 0.5}, {"1/16", 0.25}, {"1/32", 0.125},
    {"1/4 triplet", 2.0 / 3}, {"1/8 triplet", 1.0 / 3}, {"1/16 triplet", 1.0 / 6}, {"1/32 triplet", 1.0 / 12}, {"Snap off", 0.0}};

RetroVoxEditor::RetroVoxEditor(RetroVoxProcessor& p)
    : AudioProcessorEditor(p), proc(p), roll(p.notes, p.view, p.lexicon()), strip(p.notes, roll, p.lexicon()), voice(p.params, p.presets) {
    setLookAndFeel(&theme);
    for (juce::Component* c : std::initializer_list<juce::Component*>{&preview, &undo, &redo, &examples, &import, &draw, &follow, &sound, &knobs, &grid}) {
        addAndMakeVisible(c);
        c->setWantsKeyboardFocus(false); // keys stay with the piano roll after a click up here
        c->setMouseClickGrabsKeyboardFocus(false);
    }
    addAndMakeVisible(status);
    addAndMakeVisible(roll);
    addAndMakeVisible(strip);
    addChildComponent(voice);
    status.setColour(juce::Label::textColourId, look::dim);
    grid.setTitle("Grid");

    preview.setTooltip("Play from the start marker without Live");
    preview.onClick = [this] { proc.preview = !proc.preview; };
    undo.onClick = [this] { proc.notes.undo.undo(); timerCallback(); };
    redo.onClick = [this] { proc.notes.undo.redo(); timerCallback(); };
    draw.onClick = [this] { roll.setDraw(!proc.view.draw); };
    follow.onClick = [this] { proc.view.follow = !proc.view.follow; timerCallback(); };
    sound.onClick = [this] { proc.view.sound = !proc.view.sound; timerCallback(); };
    knobs.setTooltip("Show or hide the voice knobs");
    knobs.onClick = [this] { proc.showKnobs = !proc.showKnobs; resized(); timerCallback(); };
    voice.presetName = [this] {
        auto name = proc.presetName();
        if (name.isEmpty()) proc.setPresetName(name = proc.presets.guess()); // a project from before presets
        return name;
    };
    voice.setPresetName = [this](const juce::String& s) {
        proc.setPresetName(s);
        proc.updateHostDisplay(juce::AudioProcessor::ChangeDetails().withNonParameterStateChanged(true));
    };
    voice.onMessage = [this](const juce::String& s) { say(s); };
    voice.onDone = [this] { roll.grabKeyboardFocus(); };
    // Let a stopped song be heard with the new setting.
    voice.onChanged = [this] { if (auto& s = roll.selection(); !s.empty()) roll.hear(*s.begin()); };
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
    import.onClick = [this] {
        chooser = std::make_unique<juce::FileChooser>("Import a melody from a MIDI file", juce::File(), "*.mid;*.midi");
        juce::Component::SafePointer<RetroVoxEditor> safe(this);
        chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [safe](const juce::FileChooser& c) {
            if (safe && c.getResult().existsAsFile()) safe->importMidi(c.getResult());
        });
    };
    roll.onMessage = [this](const juce::String& s) { say(s); };
    roll.onAudition = [this](const rv::Note& n) { proc.audition(n); };
    roll.onViewChange = [this] { proc.marker = proc.view.marker; timerCallback(); };

    const int w = proc.editorWidth, h = proc.editorHeight; // read before setResizable, which may call resized()
    setResizable(true, true);
    setResizeLimits(840, 440, 3000, 2000);
    setSize(juce::jlimit(840, 3000, w), juce::jlimit(440, 2000, h));
    startTimerHz(30);
    timerCallback();
}

void RetroVoxEditor::timerCallback() {
    roll.bpm = proc.bpmNow;
    roll.refresh();
    strip.refresh();
    voice.refresh();
    roll.setTransport(proc.shownPpq, proc.shownPlaying, proc.beatsPerBar, proc.beatUnit);
    undo.setEnabled(proc.notes.undo.canUndo());
    redo.setEnabled(proc.notes.undo.canRedo());
    preview.setToggleState(proc.preview, juce::dontSendNotification);
    draw.setToggleState(proc.view.draw, juce::dontSendNotification);
    follow.setToggleState(proc.view.follow, juce::dontSendNotification);
    sound.setToggleState(proc.view.sound, juce::dontSendNotification);
    if (voice.isVisible() != proc.showKnobs) resized(); // a project was loaded
    knobs.setToggleState(proc.showKnobs, juce::dontSendNotification);
    const int count = proc.notes.count(), chosen = int(roll.selection().size());
    juce::String text = count == 0 ? juce::String("Double-click to add a note, or load an example.")
                                   : juce::String(count) + (count == 1 ? " note" : " notes") + (chosen > 0 ? ", " + juce::String(chosen) + " selected" : juce::String());
    const int cut = roll.cutNotes();
    if (message.isNotEmpty() && juce::Time::getMillisecondCounter() < messageUntil) text = message;
    else if (cut > 0) text = juce::String(cut) + (cut == 1 ? " note has" : " notes have") + " too much text to sing in full. Use Split, or more notes.";
    status.setColour(juce::Label::textColourId, cut > 0 ? juce::Colours::orangered : look::dim);
    status.setText(text, juce::dontSendNotification);
}

void RetroVoxEditor::say(const juce::String& s) {
    message = s;
    messageUntil = juce::Time::getMillisecondCounter() + 8000;
    timerCallback();
}

bool RetroVoxEditor::isInterestedInFileDrag(const juce::StringArray& files) {
    return files.size() == 1 && juce::File(files[0]).hasFileExtension("mid;midi");
}
void RetroVoxEditor::filesDropped(const juce::StringArray& files, int, int) { importMidi(juce::File(files[0])); }

void RetroVoxEditor::importMidi(const juce::File& file) {
    juce::FileInputStream in(file);
    if (!in.openedOk()) { say("Could not open " + file.getFileName() + "."); return; }
    auto found = std::make_shared<MidiImport>(readMidi(in));
    if (found->error.isNotEmpty()) { say(found->error); return; }
    juce::Component::SafePointer<RetroVoxEditor> safe(this);
    auto use = [safe, found](int item) {
        if (!safe || item <= 0) return;
        auto& m = found->melodies[size_t(item - 1)];
        auto text = "Imported " + juce::String(m.notes.size()) + (m.notes.size() == 1 ? " note" : " notes") + (m.hasLyrics ? " with lyrics" : "") + " at the start marker.";
        if (m.dropped > 0) text << " Left out " << m.dropped << " lower notes that overlapped.";
        safe->roll.import(m.notes, text);
    };
    if (found->melodies.size() == 1) { use(1); return; }
    juce::PopupMenu menu;
    menu.setLookAndFeel(&theme);
    menu.addSectionHeader("Which track is the melody?");
    int item = 0;
    for (auto& m : found->melodies) menu.addItem(++item, m.name + " (" + juce::String(m.notes.size()) + (m.hasLyrics ? " notes, lyrics)" : " notes)"));
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(import), use);
}

void RetroVoxEditor::paint(juce::Graphics& g) {
    g.fillAll(look::back);
    g.setColour(look::text);
    g.setFont(juce::FontOptions(18.0f, juce::Font::bold));
    g.drawText("OK Crooner", 12, 8, 106, 26, juce::Justification::left);
    g.setColour(look::dim);
    g.setFont(juce::FontOptions(12.0f));
    g.drawText("version " JucePlugin_VersionString, getLocalBounds().removeFromBottom(24).withTrimmedRight(24), juce::Justification::centredRight);
}

void RetroVoxEditor::resized() {
    proc.editorWidth = getWidth();
    proc.editorHeight = getHeight();
    auto r = getLocalBounds();
    auto bar = r.removeFromTop(42).reduced(12, 8);
    bar.removeFromLeft(110);
    auto left = [&](juce::Component& c, int w, int gap = 5) { c.setBounds(bar.removeFromLeft(w)); bar.removeFromLeft(gap); };
    left(preview, 68, 12); left(undo, 50); left(redo, 50, 12); left(draw, 50); left(grid, 96); left(follow, 58); left(sound, 76, 12); left(examples, 72); left(import, 88);
    knobs.setBounds(bar.removeFromRight(56));
    status.setBounds(r.removeFromBottom(24).reduced(8, 0).withTrimmedRight(120));
    voice.setVisible(proc.showKnobs);
    if (proc.showKnobs) voice.setBounds(r.removeFromBottom(VoiceRow::kHeight));
    strip.setBounds(r.removeFromBottom(NoteStrip::kHeight));
    roll.setBounds(r);
}
