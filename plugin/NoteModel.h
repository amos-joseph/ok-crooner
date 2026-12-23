// The editable notes, with undo. Message thread only, except for the static functions.
#pragma once
#include "score.h"
#include <juce_data_structures/juce_data_structures.h>

class NoteModel : private juce::ValueTree::Listener {
public:
    using Ids = std::vector<uint64_t>;
    static constexpr double kMinLength = 1.0 / 128; // quarter notes

    NoteModel();
    ~NoteModel() override { tree.removeListener(this); }

    int count() const { return tree.getNumChildren(); }
    std::vector<rv::Note> notes() const { return toNotes(tree); } // sorted, never overlapping
    juce::ValueTree copyTree() const { return tree.createCopy(); }
    void load(const juce::ValueTree&);          // replaces everything and forgets the undo history

    // Every edit below is one undo step, unless it is made inside a Group.
    struct Group {
        Group(NoteModel& m, const juce::String& name) : model(m) { model.step(name); ++model.depth; }
        ~Group() { --model.depth; }
        NoteModel& model;
    };

    // The notes given stay whole. Whatever they cover is trimmed, or removed if nothing is left.
    // Notes whose id is 0 or unknown are added. Returns the ids, in time order.
    Ids place(std::vector<rv::Note>, const juce::String& name = "Add notes");
    // Changes words or settings, not times. With `sameStep`, joins the undo step before it, as when dragging a slider.
    void update(const std::vector<rv::Note>&, const juce::String& name, bool sameStep = false);
    Ids replaceRange(std::vector<rv::Note>, const juce::String& name); // also clears the gaps between the new notes
    void remove(const Ids&);
    void clear();
    void setLyric(uint64_t id, const juce::String&); // also clears pronunciation edits, which belong to the old word
    void insertTime(double at, double length);
    void deleteTime(double at, double length);
    static juce::String toClipboard(std::vector<rv::Note>);
    Ids paste(const juce::String&, double at);  // empty if the text is not RetroVox notes

    int version() const { return edits; }       // changes with every edit
    // What to sing: notes without a word yet sing "la".
    static std::vector<rv::Note> withPlaceholders(std::vector<rv::Note>);
    static bool isBlank(const rv::Note& n) { return n.lyric.empty() && n.phonemeOverride.empty(); }
    static constexpr const char* kPlaceholder = "la";

    juce::UndoManager undo;
    std::function<void()> onChange;             // may be called several times for one edit

    static juce::ValueTree toTree(const std::vector<rv::Note>&);
    static std::vector<rv::Note> toNotes(const juce::ValueTree&); // tolerates damaged data
    static const juce::Identifier kNotes;

private:
    void step(const juce::String& name) { if (depth == 0) undo.beginNewTransaction(name); }
    juce::ValueTree find(uint64_t id) const;
    void valueTreePropertyChanged(juce::ValueTree&, const juce::Identifier&) override { changed(); }
    void valueTreeChildAdded(juce::ValueTree&, juce::ValueTree&) override { changed(); }
    void valueTreeChildRemoved(juce::ValueTree&, juce::ValueTree&, int) override { changed(); }
    void valueTreeChildOrderChanged(juce::ValueTree&, int, int) override { changed(); }
    void changed() { ++edits; if (onChange) onChange(); }

    juce::ValueTree tree{kNotes};
    int depth = 0, edits = 0;
};
