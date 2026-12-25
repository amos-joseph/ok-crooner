// The piano roll: draws the notes and turns mouse and keyboard gestures into edits of the note model.
// It knows nothing of the processor, so the tests can drive it without a window.
#pragma once
#include "Look.h"
#include "Lyrics.h"
#include "NoteModel.h"
#include "Scale.h"
#include <algorithm>
#include <array>
#include <numeric>
#include <set>

class PianoRoll : public juce::Component, private juce::ScrollBar::Listener {
public:
    // Outlives the window, so that reopening it shows the same place.
    struct View {
        double left = 0;            // quarter note at the left edge
        double beatWidth = 80;      // pixels per quarter note
        std::vector<int> rows = [] { std::vector<int> r(128); std::iota(r.begin(), r.end(), 0); return r; }(); // the pitches shown, lowest first
        float top = 76;             // row at the top edge, counted in `rows`; that row is fully visible
        float rowHeight = 16;
        double grid = 0.25;         // quarter notes; 0 = snap off
        double marker = 0;          // where Preview and Paste start
        bool draw = false, follow = true, sound = true, placed = false;
    };
    static constexpr int kKeys = 56, kLoop = 12, kRuler = 24, kTop = kLoop + kRuler, kBar = 12;

    PianoRoll(NoteModel&, View&, const rv::Lexicon&);

    std::function<void(const rv::Note&)> onAudition;
    std::function<void(const juce::String&)> onMessage; // something the user should know
    std::function<void(const rv::Loop&)> onLoopChange; // the user changed it; not called in mid-drag
    std::function<void(const Scale&)> onScaleChange; // the user changed it
    double bpm = 120;                       // for the timing of pasted speech
    std::function<void()> onViewChange;     // marker or draw mode changed

    void setTransport(double ppq, bool playing, int beatsPerBar, int beatUnit);
    const rv::Loop& loop() const { return looping; }
    void setLoop(const rv::Loop&);          // shows it; does not call onLoopChange
    void toggleLoop();                      // with no loop yet, makes one from the selection or at the marker
    void loopSelection();
    const Scale& scale() const { return key; }
    void setScale(const Scale&);            // shows it; does not call onScaleChange
    void toggleHiding();
    void fitToScale();                      // the selected notes
    void refresh();                         // picks up edits made elsewhere, such as undo
    void editLyric(uint64_t id);            // opens the box over the note
    void editLyric();                       // the first selected note
    void typeLyrics(NoteModel::Ids, const juce::String&, bool onward); // one word for the first note, or a line for them all
    void splitSelected();
    void setMode(rv::NoteMode);
    void import(std::vector<rv::Note>, const juce::String& message);
    void hear(uint64_t id);
    const std::vector<rv::Note>& all() const { return notes; }
    int cutNotes() const { return int(std::count(tooLong.begin(), tooLong.end(), true)); } // too much text to sing in full
    juce::String soundsOn(size_t i) const { return i < sung.size() ? sung[i] : juce::String(); }
    juce::TextEditor& lyricBox() { return box; }
    void setGrid(double);
    void setDraw(bool);
    void showNotes();                       // scrolls to the notes
    const std::set<uint64_t>& selection() const { return selected; }
    static juce::String pitchName(int midi); // 60 = C3, as in Live

    void cut();
    void copy();
    void paste();
    void duplicate();
    void removeSelected();
    void selectAll();
    void nudge(double beats, int semitones);
    void climb(int by);                     // one row up or down: a semitone, or a note of the scale while hiding
    void stretch(double beats);
    void insertBars(int);
    void deleteBars(int);

    float xOf(double beat) const { return float(kKeys + (beat - view.left) * view.beatWidth); }
    float yOf(int pitch) const { return float(kTop) + (view.top - rowOf[size_t(pitch)]) * view.rowHeight; }
    double beatAt(float x) const { return view.left + double(x - float(kKeys)) / view.beatWidth; }
    int pitchAt(float y) const;

    void paint(juce::Graphics&) override;
    void resized() override;
    bool keyPressed(const juce::KeyPress&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseMove(const juce::MouseEvent&) override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void mouseMagnify(const juce::MouseEvent&, float) override;
    void focusGained(FocusChangeType) override { repaint(); }
    void focusLost(FocusChangeType) override { repaint(); }

private:
    enum class Drag { none, move, left, right, create, marquee, ruler, keys, loopNew, loopStart, loopEnd, loopMove };
    struct Hit { const rv::Note* note = nullptr; Drag part = Drag::none; };
    Hit hitTest(juce::Point<float>) const;
    juce::Rectangle<float> boundsOf(const rv::Note&) const;
    juce::Rectangle<int> gridArea() const;
    int rowAt(float y) const;
    float lastRow() const { return float(view.rows.size() - 1); }
    float rowsInView() const { return float(gridArea().getHeight()) / view.rowHeight; }
    void buildRows();                       // keeps the middle of the view in place
    void changeScale(const Scale&);
    void showScaleMenu();
    Drag loopPartAt(float x) const;
    bool loopDragging() const { return drag >= Drag::loopNew; }
    void dragLoop(juce::Point<float>, bool free);
    void changeLoop(const rv::Loop&);
    rv::Loop around(const std::vector<rv::Note>&) const; // rounded outward to the grid
    void updateDrag(juce::Point<float>, juce::ModifierKeys);
    void cancelDrag();
    void showMenu();
    void listen(const rv::Note&);
    double snap(double beat, bool bypass) const;
    double gridStep() const { return view.grid > 0 ? view.grid : 0.25; }
    double barLength() const { return 4.0 * num / den; }
    std::vector<rv::Note> chosen() const;
    void scrollBy(double beats, float rows);
    void zoomTime(double factor, float atX);
    void zoomPitch(float factor, float atY);
    void limitView();
    void reveal(const rv::Note&);
    void moveLyricBox();
    void closeLyric(bool keep, bool takeFocus);
    void stepLyric(int by);
    void say(const juce::String& s) { if (onMessage) onMessage(s); }
    void scrollBarMoved(juce::ScrollBar*, double) override;
    void drawNote(juce::Graphics&, const rv::Note&, bool isSelected) const;

    NoteModel& model;
    View& view;
    std::vector<rv::Note> notes;            // copy of the model, sorted
    std::vector<juce::String> sung;         // the sounds on each note
    std::vector<bool> tooLong;           // more text than one note can sing
    const rv::Lexicon& lexicon;
    int seen = -1;
    struct Box : juce::TextEditor {
        std::function<bool(const juce::KeyPress&)> onKey;
        std::function<void()> onLeave;
        // Not onFocusLost, which arrives late: by then the box may be open again on another note.
        void focusLost(FocusChangeType t) override { TextEditor::focusLost(t); onLeave(); }
        bool keyPressed(const juce::KeyPress& k) override { return onKey(k) || TextEditor::keyPressed(k); }
    } box;
    uint64_t typing = 0;                    // the note whose lyric is being typed
    std::set<uint64_t> selected;

    Drag drag = Drag::none;
    std::vector<rv::Note> before, moving;   // the notes being dragged, as they were and as they will be
    rv::Note grabbed;
    double downBeat = 0;
    int downPitch = 0, heardPitch = -1;
    juce::Point<float> downAt, lastAt;
    bool dragged = false, copying = false, narrow = false;
    std::set<uint64_t> marqueeBase;
    juce::Rectangle<float> marquee;

    rv::Loop looping, newLoop;              // newLoop: as it will be when the mouse is released
    Scale key;
    std::array<float, 128> rowOf{};         // index into view.rows; halfway between two rows for a hidden pitch
    struct Corner : juce::Button {          // above the piano keys: shows the scale and opens its menu
        explicit Corner(PianoRoll& r) : Button("Scale"), roll(r) {}
        void paintButton(juce::Graphics&, bool over, bool pressed) override;
        PianoRoll& roll;
    } corner{*this};
    double playPpq = 0;
    bool playing = false, wanderedOff = false; // the user scrolled away from the playhead
    int num = 4, den = 4;
    juce::ScrollBar across{false}, down{true};
};
