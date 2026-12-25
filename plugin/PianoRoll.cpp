#include "PianoRoll.h"
#include <cmath>
using namespace juce;

namespace {
constexpr float kEdge = 6, kThreshold = 4;
bool isBlackKey(int p) { const int k = p % 12; return k == 1 || k == 3 || k == 6 || k == 8 || k == 10; }
double endOf(const rv::Note& n) { return n.startPpq + n.lengthPpq; }
}

String PianoRoll::pitchName(int midi) {
    static const char* names[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    return names[midi % 12] + String(midi / 12 - 2);
}

PianoRoll::PianoRoll(NoteModel& m, View& v, const rv::Lexicon& lex) : model(m), view(v), lexicon(lex) {
    addChildComponent(box);
    box.setSelectAllWhenFocused(true);
    box.setFont(FontOptions(14.0f));
    box.setIndents(3, 2);
    box.onKey = [this](const KeyPress& k) {
        const int c = k.getKeyCode();
        if (c == KeyPress::tabKey) stepLyric(k.getModifiers().isShiftDown() ? -1 : 1);
        else if (c == KeyPress::spaceKey) stepLyric(1);
        else if (c == KeyPress::returnKey) closeLyric(true, true);
        else if (c == KeyPress::escapeKey) closeLyric(false, true);
        else return false;
        return true;
    };
    box.onLeave = [this] { closeLyric(true, false); };
    setWantsKeyboardFocus(true);
    setOpaque(true);
    for (auto* b : {&across, &down}) { b->setAutoHide(false); b->addListener(this); addAndMakeVisible(b); }
    addAndMakeVisible(corner);
    corner.setWantsKeyboardFocus(false);
    corner.setMouseClickGrabsKeyboardFocus(false);
    corner.setTooltip("Choose a key and scale, and hide the notes outside it (G)");
    corner.onClick = [this] { showScaleMenu(); };
    buildRows();
    refresh();
}

// --- Geometry -------------------------------------------------------------------------------

int PianoRoll::rowAt(float y) const { return jlimit(0, int(view.rows.size()) - 1, int(std::ceil(view.top - (y - float(kTop)) / view.rowHeight))); }
int PianoRoll::pitchAt(float y) const { return view.rows[size_t(rowAt(y))]; }
void PianoRoll::buildRows() {
    std::array<bool, 128> show;
    for (int p = 0; p < 128; ++p) show[size_t(p)] = !key.hiding() || key.has(p);
    for (auto& n : notes) show[size_t(n.midiPitch)] = true; // never hide something that is heard
    std::vector<int> rows;
    for (int p = 0; p < 128; ++p) {
        rowOf[size_t(p)] = float(rows.size()) - (show[size_t(p)] ? 0.0f : 0.5f);
        if (show[size_t(p)]) rows.push_back(p);
    }
    if (rows != view.rows) {
        const float half = rowsInView() / 2, middle = view.top - half;
        const int row = jlimit(0, int(view.rows.size()) - 1, roundToInt(middle));
        view.top = rowOf[size_t(view.rows[size_t(row)])] + (middle - float(row)) + half;
        view.rows = std::move(rows);
    }
    down.setRangeLimits(0, double(view.rows.size()), dontSendNotification);
}
Rectangle<int> PianoRoll::gridArea() const { return {kKeys, kTop, jmax(1, getWidth() - kKeys - kBar), jmax(1, getHeight() - kTop - kBar)}; }
Rectangle<float> PianoRoll::boundsOf(const rv::Note& n) const {
    return {xOf(n.startPpq), yOf(n.midiPitch), jmax(2.0f, float(n.lengthPpq * view.beatWidth)), view.rowHeight};
}

PianoRoll::Hit PianoRoll::hitTest(Point<float> p) const {
    for (auto& n : notes) {
        const auto r = boundsOf(n);
        if (!r.contains(p)) continue;
        const float edge = jmin(kEdge, r.getWidth() / 4);
        return {&n, p.x < r.getX() + edge ? Drag::left : p.x > r.getRight() - edge ? Drag::right : Drag::move};
    }
    return {};
}

double PianoRoll::snap(double beat, bool bypass) const {
    return bypass || view.grid <= 0 ? beat : std::round(beat / view.grid) * view.grid;
}

void PianoRoll::limitView() {
    const auto g = gridArea();
    const double wide = g.getWidth() / view.beatWidth;
    const float rows = jmin(lastRow() + 1, rowsInView());
    view.top = jlimit(jmin(lastRow(), rows - 1), lastRow(), view.top);
    view.left = jmax(0.0, view.left);
    const double end = notes.empty() ? 0 : endOf(notes.back());
    across.setRangeLimits(0, jmax(256.0, end + 64, view.left + wide), dontSendNotification);
    across.setCurrentRange(view.left, wide, dontSendNotification);
    down.setCurrentRange(double(lastRow() - view.top), rows, dontSendNotification);
    moveLyricBox();
    repaint();
}

void PianoRoll::scrollBy(double beats, float rows) { view.left += beats; view.top += rows; wanderedOff = playing; limitView(); }
void PianoRoll::zoomTime(double factor, float atX) {
    const double at = beatAt(atX);
    view.beatWidth = jlimit(3.0, 800.0, view.beatWidth * factor);
    view.left = at - double(atX - float(kKeys)) / view.beatWidth;
    limitView();
}
void PianoRoll::zoomPitch(float factor, float atY) {
    const float at = view.top - (atY - float(kTop)) / view.rowHeight;
    view.rowHeight = jlimit(6.0f, 48.0f, view.rowHeight * factor);
    view.top = at + (atY - float(kTop)) / view.rowHeight;
    limitView();
}
void PianoRoll::scrollBarMoved(ScrollBar* bar, double start) {
    if (bar == &across) { view.left = start; wanderedOff = playing; } else view.top = lastRow() - float(start);
    limitView();
}

void PianoRoll::showNotes() {
    refresh();
    if (!notes.empty()) {
        int lo = 127, hi = 0;
        for (auto& n : notes) { lo = jmin(lo, n.midiPitch); hi = jmax(hi, n.midiPitch); }
        view.top = (rowOf[size_t(lo)] + rowOf[size_t(hi)]) / 2 + rowsInView() / 2;
        view.left = jmax(0.0, notes[0].startPpq - 1);
    }
    view.placed = true;
    limitView();
}

void PianoRoll::resized() {
    auto r = getLocalBounds();
    corner.setBounds(0, 0, kKeys, kTop);
    down.setBounds(r.removeFromRight(kBar).withTrimmedTop(kTop).withTrimmedBottom(kBar));
    across.setBounds(r.removeFromBottom(kBar).withTrimmedLeft(kKeys));
    if (!view.placed && getHeight() > 100) showNotes(); else limitView();
}

// --- State ----------------------------------------------------------------------------------

void PianoRoll::refresh() {
    if (seen == model.version()) return;
    seen = model.version();
    notes = model.notes();
    const auto score = rv::compileScore(NoteModel::withPlaceholders(notes), lexicon);
    sung.assign(notes.size(), {});
    tooLong.assign(notes.size(), false);
    for (size_t i = 0; i < notes.size() && score.events.size() == notes.size(); ++i) {
        sung[i] = rv::toString(score.events[i].phones);
        tooLong[i] = score.events[i].cut;
    }
    if (typing != 0 && std::none_of(notes.begin(), notes.end(), [this](auto& n) { return n.id == typing; })) closeLyric(false, true);
    std::set<uint64_t> alive;
    for (auto& n : notes) if (selected.count(n.id)) alive.insert(n.id);
    selected = std::move(alive);
    // An edit from elsewhere, such as the Undo button, makes a drag in progress meaningless.
    if (drag == Drag::move || drag == Drag::left || drag == Drag::right) cancelDrag();
    buildRows();
    limitView();
}

void PianoRoll::setTransport(double ppq, bool isPlaying, int beatsPerBar, int beatUnit) {
    if (beatsPerBar != num || beatUnit != den) { num = jmax(1, beatsPerBar); den = jmax(1, beatUnit); repaint(); }
    if (isPlaying && !playing) wanderedOff = false;
    const auto strip = [&](double at) { repaint(int(xOf(at)) - 2, 0, 5, getHeight()); };
    if (!exactlyEqual(ppq, playPpq) || isPlaying != playing) { strip(playPpq); strip(ppq); }
    playPpq = ppq;
    playing = isPlaying;
    if (!playing || !view.follow || drag != Drag::none) return;
    const double wide = gridArea().getWidth() / view.beatWidth;
    const bool visible = ppq >= view.left && ppq < view.left + wide * 0.95;
    if (visible) wanderedOff = false;
    else if (!wanderedOff) { view.left = jmax(0.0, ppq - wide * 0.05); limitView(); }
}

// --- Loop -----------------------------------------------------------------------------------

void PianoRoll::setLoop(const rv::Loop& l) { if (looping != l) { looping = l; repaint(); } }

void PianoRoll::changeLoop(const rv::Loop& l) {
    if (looping == l) return;
    looping = l;
    repaint();
    if (onLoopChange) onLoopChange(l);
}

rv::Loop PianoRoll::around(const std::vector<rv::Note>& ns) const {
    double from = ns.front().startPpq, to = endOf(ns.back());
    if (view.grid > 0) { from = std::floor(from / view.grid + 1e-6) * view.grid; to = std::ceil(to / view.grid - 1e-6) * view.grid; }
    return {from, jmax(to, from + rv::Loop::kMinLength), true};
}

void PianoRoll::toggleLoop() {
    if (drag != Drag::none) return;
    auto l = looping;
    if (l.valid()) l.on = !l.on;
    else if (const auto ns = chosen(); !ns.empty()) l = around(ns);
    else l = {view.marker, view.marker + 4 * barLength(), true};
    changeLoop(l);
}

void PianoRoll::loopSelection() { if (const auto ns = chosen(); !ns.empty()) changeLoop(around(ns)); }

PianoRoll::Drag PianoRoll::loopPartAt(float x) const {
    if (!looping.valid()) return Drag::loopNew;
    const float a = xOf(looping.start), b = xOf(looping.end), edge = jmin(kEdge, (b - a) / 4);
    if (x < a - 2 || x > b + 2) return Drag::loopNew;
    return x < a + edge ? Drag::loopStart : x > b - edge ? Drag::loopEnd : Drag::loopMove;
}

void PianoRoll::dragLoop(Point<float> p, bool free) {
    const double beat = jmax(0.0, beatAt(p.x)), by = beat - downBeat;
    const double least = free ? rv::Loop::kMinLength : jmax(gridStep(), rv::Loop::kMinLength);
    newLoop = looping;
    if (drag == Drag::loopNew) {
        const double from = jmax(0.0, snap(downBeat, free)), to = jmax(0.0, snap(beat, free));
        newLoop = {jmin(from, to), jmax(from, to), true};
        if (newLoop.end - newLoop.start < least) {
            if (to < from) newLoop.start = jmax(0.0, newLoop.end - least);
            newLoop.end = jmax(newLoop.end, newLoop.start + least);
        }
    } else if (drag == Drag::loopStart) newLoop.start = jlimit(0.0, jmax(0.0, looping.end - jmin(least, looping.end - looping.start)), snap(looping.start + by, free));
    else if (drag == Drag::loopEnd) newLoop.end = jmax(looping.start + jmin(least, looping.end - looping.start), snap(looping.end + by, free));
    else {
        newLoop.start = jmax(0.0, snap(looping.start + by, free));
        newLoop.end = newLoop.start + (looping.end - looping.start);
    }
    repaint();
}

void PianoRoll::setGrid(double g) { view.grid = g; repaint(); }
void PianoRoll::setDraw(bool d) { view.draw = d; if (onViewChange) onViewChange(); }

std::vector<rv::Note> PianoRoll::chosen() const {
    std::vector<rv::Note> out;
    for (auto& n : notes) if (selected.count(n.id)) out.push_back(n);
    return out;
}

void PianoRoll::listen(const rv::Note& n) { if (view.sound && onAudition) onAudition(n); }

void PianoRoll::hear(uint64_t id) { for (auto& n : notes) if (n.id == id) { listen(n); return; } }

void PianoRoll::reveal(const rv::Note& n) {
    const double wide = gridArea().getWidth() / view.beatWidth;
    const float row = rowOf[size_t(n.midiPitch)], rows = rowsInView();
    if (n.startPpq < view.left || n.startPpq > view.left + wide - 100 / view.beatWidth) { view.left = n.startPpq - wide * 0.1; wanderedOff = playing; }
    if (row > view.top || row < view.top - rows + 2) view.top = row + rows / 2;
    limitView();
}

// --- Scale ----------------------------------------------------------------------------------

void PianoRoll::setScale(const Scale& s) {
    if (key == s) return;
    if (drag != Drag::none) cancelDrag(); // the rows are about to move
    key = s;
    corner.setTitle(key.set() ? "Scale: " + pitchName(key.root).upToFirstOccurrenceOf("-", false, false) + " " + key.name() : String("Scale"));
    buildRows();
    limitView();
    corner.repaint();
}

void PianoRoll::changeScale(const Scale& s) {
    if (key == s) return;
    setScale(s);
    if (onScaleChange) onScaleChange(s);
}

void PianoRoll::toggleHiding() {
    if (!key.set()) { say("Choose a scale first, with the Scale button above the piano keys."); return; }
    auto s = key;
    s.hide = !s.hide;
    changeScale(s);
}

void PianoRoll::fitToScale() {
    if (!key.set()) return;
    auto ns = chosen();
    int moved = 0;
    for (auto& n : ns) if (const int p = key.nearest(n.midiPitch); p != n.midiPitch) { n.midiPitch = p; ++moved; }
    if (moved > 0) { model.place(ns, "Fit to scale"); refresh(); listen(ns.front()); }
    say(moved == 0 ? String("The selected notes are already in the scale.") : "Moved " + String(moved) + (moved == 1 ? " note" : " notes") + " into the scale.");
}

void PianoRoll::showScaleMenu() {
    if (drag != Drag::none) return;
    PopupMenu m, roots, kinds;
    m.setLookAndFeel(&getLookAndFeel());
    for (int i = 0; i < 12; ++i) roots.addItem(100 + i, pitchName(i).upToFirstOccurrenceOf("-", false, false), true, key.set() && i == key.root);
    kinds.addItem(200, "No scale", true, !key.set());
    kinds.addSeparator();
    for (int i = 0; i < Scale::kCount; ++i) kinds.addItem(201 + i, Scale::kKinds[i].name, true, i == key.kind);
    m.addSubMenu("Key", roots);
    m.addSubMenu("Scale", kinds);
    m.addSeparator();
    m.addItem(1, "Hide notes outside the scale", key.set(), key.hiding());
    Component::SafePointer<PianoRoll> safe(this);
    m.showMenuAsync(PopupMenu::Options().withTargetComponent(corner), [safe](int id) {
        if (!safe || id <= 0) return;
        auto s = safe->key;
        if (id == 1) { safe->toggleHiding(); return; }
        if (id == 200) s = {};
        else if (id > 200) s.kind = id - 201;
        else { s.root = id - 100; if (!s.set()) s.kind = 0; } // choosing a key alone means its major scale
        safe->changeScale(s);
    });
}

void PianoRoll::Corner::paintButton(Graphics& g, bool over, bool pressed) {
    const auto& s = roll.key;
    const auto r = getLocalBounds().toFloat().reduced(2);
    g.setColour(s.hiding() ? look::sing : look::panel);
    g.fillRoundedRectangle(r, 3);
    if (over || pressed) { g.setColour(Colours::white.withAlpha(pressed ? 0.15f : 0.07f)); g.fillRoundedRectangle(r, 3); }
    g.setColour(s.hiding() ? Colours::black : look::text);
    if (!s.set()) { g.setFont(FontOptions(13.0f)); g.drawText("Scale", r, Justification::centred); return; }
    auto lines = StringArray::fromTokens(String(s.name()), " ", "");
    lines.insert(0, pitchName(s.root).upToFirstOccurrenceOf("-", false, false));
    const float each = r.getHeight() / float(lines.size());
    for (int i = 0; i < lines.size(); ++i) {
        g.setFont(i == 0 ? FontOptions(12.0f, Font::bold) : FontOptions(10.0f));
        g.drawFittedText(lines[i], r.withHeight(each).translated(0, each * float(i)).reduced(1, 0).toNearestInt(), Justification::centred, 1, 0.8f);
    }
}

// --- Lyrics ---------------------------------------------------------------------------------

void PianoRoll::editLyric() { if (const auto ns = chosen(); !ns.empty()) editLyric(ns.front().id); }

void PianoRoll::editLyric(uint64_t id) {
    closeLyric(true, false);
    for (auto& n : notes) {
        if (n.id != id) continue;
        typing = id;
        selected = {id};
        box.setText(String::fromUTF8(n.lyric.c_str()), false);
        box.setVisible(true);
        reveal(n); // also puts the box in place
        if (isShowing()) box.grabKeyboardFocus();
        box.selectAll();
        return;
    }
}

void PianoRoll::moveLyricBox() {
    if (typing == 0) return;
    for (auto& n : notes) if (n.id == typing) {
        const auto r = boundsOf(n);
        const float h = jmax(22.0f, r.getHeight());
        box.setBounds(Rectangle<float>(r.getX(), r.getCentreY() - h / 2, jlimit(90.0f, 260.0f, r.getWidth()), h).toNearestInt());
    }
}

void PianoRoll::closeLyric(bool keep, bool takeFocus) {
    if (typing == 0) return;
    const auto id = typing;
    const auto text = box.getText();
    typing = 0; // first, because hiding the box makes it lose focus, which calls this again
    box.setVisible(false);
    if (takeFocus && isShowing()) grabKeyboardFocus();
    if (!keep) return;
    NoteModel::Ids onward;
    for (auto& n : notes) if (n.id == id || !onward.empty()) onward.push_back(n.id);
    typeLyrics(onward, text, true);
}

void PianoRoll::stepLyric(int by) {
    const auto id = typing;
    closeLyric(true, true);
    for (size_t i = 0; i < notes.size(); ++i) {
        if (notes[i].id != id) continue;
        const auto to = int(i) + by;
        if (to >= 0 && to < int(notes.size())) editLyric(notes[size_t(to)].id);
        return;
    }
}

void PianoRoll::typeLyrics(NoteModel::Ids ids, const String& typed, bool onward) {
    if (ids.empty()) return;
    const auto text = typed.trim();
    const int was = model.version();
    if (text.containsAnyOf(" \t\r\n")) { // a whole line, pasted
        const auto left = lyrics::assign(model, ids, text, lexicon);
        refresh();
        if (left.words > 0) say(String(left.words) + (left.words == 1 ? " word" : " words") + " left over: not enough notes.");
        else if (left.notes > 0 && !onward) say(String(left.notes) + (left.notes == 1 ? " note" : " notes") + " left over: they were not changed.");
        return;
    }
    if (onward) model.setLyric(ids.front(), text); // one note
    else { NoteModel::Group g(model, "Edit lyric"); for (auto id : ids) model.setLyric(id, text); }
    refresh();
    if (model.version() != was) hear(ids.front());
}

void PianoRoll::splitSelected() {
    const int n = lyrics::split(model, {selected.begin(), selected.end()}, lexicon);
    refresh();
    if (n == 0) say("Nothing to split: the selected words have one syllable, or already have a note for each.");
}

void PianoRoll::setMode(rv::NoteMode mode) {
    auto ns = chosen();
    if (ns.empty()) return;
    for (auto& n : ns) n.mode = mode;
    model.update(ns, mode == rv::NoteMode::Speak ? "Speak" : "Sing");
    refresh();
    listen(ns.front());
}

void PianoRoll::import(std::vector<rv::Note> ns, const String& message) {
    for (auto& n : ns) n.startPpq += view.marker;
    const auto ids = model.replaceRange(std::move(ns), "Import MIDI");
    selected = {ids.begin(), ids.end()};
    refresh();
    if (const auto c = chosen(); !c.empty()) reveal(c.front());
    say(message);
}

// --- Commands -------------------------------------------------------------------------------

void PianoRoll::copy() { if (!selected.empty()) SystemClipboard::copyTextToClipboard(NoteModel::toClipboard(chosen())); }
void PianoRoll::cut() { if (selected.empty()) return; copy(); removeSelected(); }
void PianoRoll::paste() {
    const auto text = SystemClipboard::getTextFromClipboard();
    auto ids = model.paste(text, view.marker);
    if (ids.empty() && text.trim().isNotEmpty()) {
        if (text.trimStart().startsWithChar('<')) return; // some other program's data
        if (!selected.empty()) { typeLyrics({selected.begin(), selected.end()}, text, false); return; }
        ids = lyrics::speak(model, text, view.marker, bpm, lexicon);
    }
    if (ids.empty()) return;
    selected = {ids.begin(), ids.end()};
    refresh();
    if (const auto c = chosen(); !c.empty()) reveal(c.front());
}
void PianoRoll::duplicate() {
    auto ns = chosen();
    if (ns.empty()) return;
    // The copy follows on, keeping to the grid if the originals are on it.
    double shift = endOf(ns.back()) - ns.front().startPpq;
    if (view.grid > 0) shift = std::ceil(shift / view.grid - 1e-6) * view.grid;
    for (auto& n : ns) { n.id = 0; n.startPpq += shift; }
    const auto ids = model.place(ns, "Duplicate notes");
    selected = {ids.begin(), ids.end()};
    refresh();
}
void PianoRoll::removeSelected() {
    if (!selected.empty()) model.remove({selected.begin(), selected.end()});
    refresh();
}
void PianoRoll::selectAll() { selected.clear(); for (auto& n : notes) selected.insert(n.id); repaint(); }

void PianoRoll::nudge(double beats, int semitones) {
    auto ns = chosen();
    if (ns.empty()) return;
    beats = jmax(beats, -ns.front().startPpq);
    for (auto& n : ns) if (n.midiPitch + semitones < 0 || n.midiPitch + semitones > 127) return;
    if (exactlyEqual(beats, 0.0) && semitones == 0) return;
    for (auto& n : ns) { n.startPpq += beats; n.midiPitch += semitones; }
    model.place(ns, "Move notes");
    refresh();
    if (semitones != 0) listen(ns.front());
}
void PianoRoll::climb(int by) {
    if (!key.hiding()) { nudge(0, by); return; }
    auto ns = chosen();
    if (ns.empty()) return;
    for (auto& n : ns) if ((n.midiPitch = key.step(n.midiPitch, by)) < 0) return;
    model.place(ns, "Move notes");
    refresh();
    listen(ns.front());
}
void PianoRoll::stretch(double beats) {
    auto ns = chosen();
    if (ns.empty()) return;
    for (auto& n : ns) if (n.lengthPpq + beats > NoteModel::kMinLength) n.lengthPpq += beats;
    model.place(ns, "Resize notes");
    refresh();
}
void PianoRoll::insertBars(int bars) { model.insertTime(view.marker, bars * barLength()); refresh(); }
void PianoRoll::deleteBars(int bars) { model.deleteTime(view.marker, bars * barLength()); refresh(); }

bool PianoRoll::keyPressed(const KeyPress& k) {
    const auto mods = k.getModifiers();
    const bool ctrl = mods.isCommandDown(), shift = mods.isShiftDown();
    const int code = k.getKeyCode();
    if (code == KeyPress::spaceKey) return false; // leave it to the host, which starts and stops the song
    if (drag != Drag::none) { if (code == KeyPress::escapeKey) cancelDrag(); return true; } // no edits in mid-drag
    if (ctrl) {
        switch (CharacterFunctions::toLowerCase(juce_wchar(code))) {
            case 'z': if (shift) model.undo.redo(); else model.undo.undo(); refresh(); return true;
            case 'y': model.undo.redo(); refresh(); return true;
            case 'a': selectAll(); return true;
            case 'c': copy(); return true;
            case 'x': cut(); return true;
            case 'v': paste(); return true;
            case 'd': duplicate(); return true;
            case 'l': loopSelection(); return true;
            default: return false;
        }
    }
    if (mods.isAltDown()) return false;
    if (code == KeyPress::deleteKey || code == KeyPress::backspaceKey) removeSelected();
    else if (code == KeyPress::upKey) { if (shift) nudge(0, 12); else climb(1); }
    else if (code == KeyPress::downKey) { if (shift) nudge(0, -12); else climb(-1); }
    else if (code == KeyPress::leftKey) { if (shift) stretch(-gridStep()); else nudge(-gridStep(), 0); }
    else if (code == KeyPress::rightKey) { if (shift) stretch(gridStep()); else nudge(gridStep(), 0); }
    else if (code == KeyPress::escapeKey) { selected.clear(); repaint(); }
    else if (code == KeyPress::returnKey) editLyric();
    else if (code == 'b' || code == 'B') setDraw(!view.draw);
    else if (code == 'l' || code == 'L') toggleLoop();
    else if (code == 'g' || code == 'G') toggleHiding();
    else return false;
    return true;
}

void PianoRoll::showMenu() {
    PopupMenu m, insert, erase;
    m.setLookAndFeel(&getLookAndFeel());
    const bool any = !selected.empty();
    m.addItem(7, "Edit lyric", any);
    m.addItem(8, "Split into syllables", any);
    m.addItem(9, "Sing", any);
    m.addItem(10, "Speak", any);
    m.addSeparator();
    m.addItem(1, "Cut", any);
    m.addItem(2, "Copy", any);
    m.addItem(3, "Paste at start marker");
    m.addItem(4, "Duplicate", any);
    m.addItem(5, "Delete", any);
    m.addItem(6, "Select all", !notes.empty());
    m.addItem(11, "Loop selection", any);
    m.addItem(12, "Fit to scale", any && key.set());
    m.addSeparator();
    for (int b : {1, 2, 4, 8, 16}) {
        const String label = b == 1 ? String("1 bar") : String(b) + " bars";
        insert.addItem(100 + b, label);
        erase.addItem(200 + b, label);
    }
    m.addSubMenu("Insert time at start marker", insert);
    m.addSubMenu("Delete time after start marker", erase);
    Component::SafePointer<PianoRoll> safe(this);
    m.showMenuAsync(PopupMenu::Options().withMousePosition(), [safe](int id) {
        if (!safe) return;
        auto& r = *safe;
        if (id == 1) r.cut();
        else if (id == 2) r.copy();
        else if (id == 3) r.paste();
        else if (id == 4) r.duplicate();
        else if (id == 5) r.removeSelected();
        else if (id == 6) r.selectAll();
        else if (id == 7) r.editLyric();
        else if (id == 8) r.splitSelected();
        else if (id == 9) r.setMode(rv::NoteMode::Sing);
        else if (id == 10) r.setMode(rv::NoteMode::Speak);
        else if (id == 11) r.loopSelection();
        else if (id == 12) r.fitToScale();
        else if (id > 200) r.deleteBars(id - 200);
        else if (id > 100) r.insertBars(id - 100);
    });
}

// --- Mouse ----------------------------------------------------------------------------------

void PianoRoll::cancelDrag() {
    drag = Drag::none;
    before.clear();
    moving.clear();
    marquee = {};
    repaint();
}

void PianoRoll::mouseDown(const MouseEvent& e) {
    if (isShowing()) grabKeyboardFocus();
    closeLyric(true, false);
    refresh();
    if (drag != Drag::none) { cancelDrag(); return; } // a second button during a drag
    downAt = lastAt = e.position;
    dragged = copying = narrow = false;
    heardPitch = -1;

    downBeat = beatAt(e.position.x);
    if (e.position.y < float(kLoop) && !e.mods.isPopupMenu()) {
        if (e.position.x < float(kKeys)) return;
        drag = loopPartAt(e.position.x);
        newLoop = looping;
        beginDragAutoRepeat(40);
        return;
    }
    if (e.position.y < float(kTop)) { if (!e.mods.isPopupMenu()) drag = Drag::ruler; else showMenu(); return; }
    downPitch = pitchAt(e.position.y);
    if (e.position.x < float(kKeys)) {
        drag = Drag::keys;
        rv::Note n; n.midiPitch = heardPitch = downPitch;
        listen(n);
        return;
    }

    const auto hit = hitTest(e.position);
    if (e.mods.isPopupMenu()) {
        if (hit.note && !selected.count(hit.note->id)) selected = {hit.note->id};
        repaint();
        showMenu();
        return;
    }
    const bool twice = e.getNumberOfClicks() % 2 == 0;
    if (hit.note) {
        const auto id = hit.note->id;
        if (twice || view.draw) { model.remove({id}); refresh(); return; }
        if (e.mods.isShiftDown()) {
            if (!selected.insert(id).second) selected.erase(id);
            repaint();
            return;
        }
        if (!selected.count(id)) selected = {id}; else narrow = true; // a plain click picks one note out of many
        grabbed = *hit.note;
        heardPitch = grabbed.midiPitch;
        before = moving = chosen();
        drag = hit.part;
        copying = drag == Drag::move && e.mods.isCommandDown();
    } else if ((twice || view.draw) && e.position.y < yOf(view.rows.front()) + view.rowHeight) { // not below the lowest row
        rv::Note n;
        n.lyric.clear(); // sings "la" until a word is typed
        n.midiPitch = heardPitch = downPitch;
        n.startPpq = e.mods.isAltDown() || view.grid <= 0 ? downBeat : std::floor(downBeat / view.grid + 1e-9) * view.grid;
        n.lengthPpq = gridStep();
        grabbed = n;
        before = moving = {n};
        selected.clear();
        drag = Drag::create;
        listen(n);
    } else {
        marqueeBase = e.mods.isShiftDown() ? selected : std::set<uint64_t>{};
        selected = marqueeBase;
        drag = Drag::marquee;
    }
    beginDragAutoRepeat(40);
    repaint();
}

void PianoRoll::mouseDrag(const MouseEvent& e) {
    if (drag == Drag::none) return;
    if (!dragged && e.position.getDistanceFrom(downAt) < kThreshold) return;
    dragged = true;
    if (drag == Drag::ruler) { // as in Live: sideways scrolls, up and down zooms
        const auto d = e.position - lastAt;
        lastAt = e.position;
        view.left -= double(d.x) / view.beatWidth;
        wanderedOff = playing;
        zoomTime(std::pow(1.01, double(d.y)), e.position.x);
        return;
    }
    if (drag == Drag::keys) {
        const int p = pitchAt(e.position.y);
        if (p != heardPitch) { rv::Note n; n.midiPitch = heardPitch = p; listen(n); }
        return;
    }
    // Scroll when the mouse leaves the grid. Dragging works in beats and pitches, so it carries on correctly.
    const auto g = gridArea().toFloat();
    const float dx = e.position.x < g.getX() ? e.position.x - g.getX() : jmax(0.0f, e.position.x - g.getRight());
    const float dy = loopDragging() ? 0.0f : e.position.y < g.getY() ? e.position.y - g.getY() : jmax(0.0f, e.position.y - g.getBottom());
    if (!approximatelyEqual(dx, 0.0f) || !approximatelyEqual(dy, 0.0f))
        scrollBy(double(jlimit(-40.0f, 40.0f, dx)) / view.beatWidth, -jlimit(-1.0f, 1.0f, dy * 0.05f));
    if (loopDragging()) dragLoop(e.position, e.mods.isAltDown());
    else updateDrag(e.position, e.mods);
}

void PianoRoll::updateDrag(Point<float> p, ModifierKeys mods) {
    const bool free = mods.isAltDown();
    const double beat = beatAt(p.x);
    if (drag == Drag::marquee) {
        const double b0 = jmin(beat, downBeat), b1 = jmax(beat, downBeat);
        const int p0 = jmin(pitchAt(p.y), downPitch), p1 = jmax(pitchAt(p.y), downPitch);
        selected = marqueeBase;
        for (auto& n : notes)
            if (n.startPpq < b1 && endOf(n) > b0 && n.midiPitch >= p0 && n.midiPitch <= p1) selected.insert(n.id);
        marquee = Rectangle<float>({xOf(downBeat), downAt.y}, p);
        repaint();
        return;
    }
    if (before.empty()) return;
    // A few pixels sideways do not count, so changing only the pitch of an off-grid note is easy.
    const double raw = std::abs(p.x - downAt.x) < kThreshold && view.left <= downBeat ? 0.0 : beat - downBeat;
    moving = before;
    if (drag == Drag::move) {
        double by = exactlyEqual(raw, 0.0) ? 0.0 : snap(grabbed.startPpq + raw, free) - grabbed.startPpq;
        for (auto& n : before) by = jmax(by, -n.startPpq);
        for (auto& n : moving) n.startPpq += by;
        const int target = pitchAt(p.y);
        int now = target;
        if (key.hiding()) {
            // The note in hand goes to the row under the mouse. The others move by as many notes of the scale.
            const int wanted = key.stepsBetween(grabbed.midiPitch, target);
            int steps = wanted;
            for (auto& n : before) while (key.step(n.midiPitch, steps) < 0) steps += steps < 0 ? 1 : -1;
            if (steps != wanted) now = key.step(grabbed.midiPitch, steps);
            for (auto& n : moving) n.midiPitch = n.id == grabbed.id ? now : key.step(n.midiPitch, steps);
        } else {
            int up = target - downPitch;
            for (auto& n : before) up = jlimit(-n.midiPitch, 127 - n.midiPitch, up);
            for (auto& n : moving) n.midiPitch += up;
            now = grabbed.midiPitch + up;
        }
        if (now != heardPitch) { heardPitch = now; auto n = grabbed; n.midiPitch = now; listen(n); }
    } else if (drag == Drag::left) {
        const double by = exactlyEqual(raw, 0.0) ? 0.0 : snap(grabbed.startPpq + raw, free) - grabbed.startPpq;
        for (auto& n : moving) {
            const double least = jmin(n.lengthPpq, free ? NoteModel::kMinLength : gridStep()), end = endOf(n);
            n.startPpq = jlimit(0.0, end - least, n.startPpq + by);
            n.lengthPpq = end - n.startPpq;
        }
    } else { // right edge, or drawing a new note
        const double end = endOf(grabbed);
        double by = exactlyEqual(raw, 0.0) ? 0.0 : snap(drag == Drag::create ? beat : end + raw, free) - end;
        for (auto& n : moving) {
            const double least = jmin(n.lengthPpq, free ? NoteModel::kMinLength : gridStep());
            n.lengthPpq = jmax(least, n.lengthPpq + by);
        }
    }
    repaint();
}

void PianoRoll::mouseUp(const MouseEvent& e) {
    const Drag was = drag;
    if (was == Drag::none) return;
    if (was == Drag::ruler) {
        if (!dragged) {
            view.marker = jmax(0.0, snap(beatAt(e.position.x), e.mods.isAltDown()));
            if (onViewChange) onViewChange();
        }
    } else if (loopDragging()) {
        if (dragged) changeLoop(newLoop);
    } else if (was == Drag::create || (dragged && (was == Drag::move || was == Drag::left || was == Drag::right))) {
        auto ns = moving;
        bool changed = was == Drag::create || copying;
        for (size_t i = 0; i < ns.size() && !changed; ++i)
            changed = ns[i].midiPitch != before[i].midiPitch || !exactlyEqual(ns[i].startPpq, before[i].startPpq) || !exactlyEqual(ns[i].lengthPpq, before[i].lengthPpq);
        if (copying) for (auto& n : ns) n.id = 0;
        drag = Drag::none; // before the edit, which must not look like one from elsewhere
        if (changed) {
            const auto ids = model.place(ns, was == Drag::create ? "Add note" : copying ? "Copy notes" : was == Drag::move ? "Move notes" : "Resize notes");
            selected = {ids.begin(), ids.end()};
        }
        refresh();
    } else if (narrow && !dragged) selected = {grabbed.id};
    cancelDrag();
    mouseMove(e);
}

void PianoRoll::mouseMove(const MouseEvent& e) {
    auto shape = MouseCursor::NormalCursor;
    if (e.position.y < float(kLoop)) {
        const auto part = loopPartAt(e.position.x);
        if (part == Drag::loopStart) shape = MouseCursor::LeftEdgeResizeCursor;
        else if (part == Drag::loopEnd) shape = MouseCursor::RightEdgeResizeCursor;
        else if (part == Drag::loopMove) shape = MouseCursor::PointingHandCursor;
    } else if (e.position.y < float(kTop)) shape = MouseCursor::PointingHandCursor;
    else if (e.position.x >= float(kKeys)) {
        const auto part = hitTest(e.position).part;
        if (view.draw) shape = MouseCursor::CrosshairCursor;
        else if (part == Drag::left) shape = MouseCursor::LeftEdgeResizeCursor;
        else if (part == Drag::right) shape = MouseCursor::RightEdgeResizeCursor;
    }
    setMouseCursor(shape);
}

void PianoRoll::mouseWheelMove(const MouseEvent& e, const MouseWheelDetails& w) {
    if (e.mods.isCommandDown()) zoomTime(std::pow(2.0, double(w.deltaY) * 1.5), e.position.x);
    else if (e.mods.isAltDown()) zoomPitch(std::pow(2.0f, w.deltaY * 1.5f), e.position.y);
    else {
        float x = w.deltaX, y = w.deltaY;
        if (e.mods.isShiftDown() && approximatelyEqual(x, 0.0f)) std::swap(x, y);
        scrollBy(-double(x) * 400 / view.beatWidth, y * 200 / view.rowHeight);
    }
}
void PianoRoll::mouseMagnify(const MouseEvent& e, float f) { zoomTime(double(f), e.position.x); }

// --- Drawing --------------------------------------------------------------------------------

void PianoRoll::drawNote(Graphics& g, const rv::Note& n, bool isSelected) const {
    const auto r = boundsOf(n).reduced(0, 0.5f).withTrimmedRight(1);
    if (r.getRight() < float(kKeys) || r.getX() > float(getWidth())) return;
    const auto colour = n.mode == rv::NoteMode::Speak ? look::speak : look::sing;
    g.setColour(isSelected ? colour.brighter(0.5f) : colour);
    g.fillRect(r);
    g.setColour(isSelected ? Colours::white : look::field);
    g.drawRect(r, isSelected ? 1.5f : 1.0f);
    if (r.getWidth() < 16 || view.rowHeight < 9) return;
    const bool blank = NoteModel::isBlank(n);
    g.setColour(Colours::black.withAlpha(blank ? 0.4f : 0.9f));
    g.setFont(FontOptions(jmin(14.0f, view.rowHeight * 0.8f)));
    // Keep the word readable when the start of a long note is out of view.
    auto text = r.withLeft(jmax(r.getX(), float(kKeys))).withTrimmedLeft(3);
    g.drawText(blank ? String(NoteModel::kPlaceholder) : String::fromUTF8(n.lyric.c_str()), text, Justification::centredLeft, false);
}

void PianoRoll::paint(Graphics& g) {
    g.fillAll(look::back);
    const auto area = gridArea();
    const double from = view.left, to = beatAt(float(area.getRight()));
    const int hi = jmin(int(lastRow()), int(std::ceil(view.top))), lo = rowAt(float(area.getBottom()));
    const double bar = barLength(), beatLen = 4.0 / den;
    {
        Graphics::ScopedSaveState clip(g);
        g.reduceClipRegion(area);
        for (int i = lo; i <= hi; ++i) {
            const int p = view.rows[size_t(i)];
            const Rectangle<float> row(float(area.getX()), yOf(p), float(area.getWidth()), view.rowHeight);
            if (key.set()) g.setColour(key.isRoot(p) ? look::panel.interpolatedWith(look::sing, 0.14f) : key.has(p) ? look::panel : look::field);
            else g.setColour(isBlackKey(p) ? look::back : look::panel);
            g.fillRect(row);
            // Where the colours alone do not separate the rows.
            if (key.set() ? key.has(p) : p % 12 == 0 || p % 12 == 5) { g.setColour(look::field.withAlpha(0.6f)); g.fillRect(row.withTop(row.getBottom() - 1)); }
        }
        auto lines = [&](double step, Colour c) {
            if (step * view.beatWidth < 5) return;
            g.setColour(c);
            for (auto i = int64(std::floor(from / step)); double(i) * step <= to; ++i) g.fillRect(xOf(double(i) * step), float(area.getY()), 1.0f, float(area.getHeight()));
        };
        double fine = gridStep();
        while (fine * view.beatWidth < 7) fine *= 2;
        lines(fine, look::line.withAlpha(0.45f));
        lines(beatLen, look::line);
        lines(bar, look::dim.withAlpha(0.7f));

        const bool editing = !moving.empty();
        // The sounds go under the notes, where a note on the next row down may cover them.
        if (view.rowHeight >= 12) {
            g.setFont(FontOptions(jmin(11.0f, view.rowHeight * 0.7f)));
            for (size_t i = 0; i < notes.size(); ++i) {
                const auto r = boundsOf(notes[i]);
                if (r.getRight() < float(kKeys) || r.getX() > float(area.getRight()) || (editing && selected.count(notes[i].id))) continue;
                const auto under = r.translated(0, view.rowHeight).withLeft(jmax(r.getX(), float(kKeys))).withTrimmedLeft(3);
                g.setColour(tooLong[i] ? Colours::orangered : look::dim);
                if (tooLong[i]) g.drawText("too much text", under.withWidth(jmax(80.0f, under.getWidth())), Justification::centredLeft, false);
                else if (under.getWidth() > 14) g.drawText(sung[i], under, Justification::centredLeft, true);
            }
        }
        for (auto& n : notes) if (!(editing && !copying && selected.count(n.id))) drawNote(g, n, selected.count(n.id) > 0);
        for (auto& n : moving) drawNote(g, n, true);
        if (!marquee.isEmpty()) {
            g.setColour(look::text.withAlpha(0.15f)); g.fillRect(marquee);
            g.setColour(look::text); g.drawRect(marquee, 1);
        }
    }
    // Ruler, with bar numbers spaced so that they do not run together.
    {
        Graphics::ScopedSaveState clip(g);
        g.reduceClipRegion(kKeys, 0, area.getWidth(), getHeight() - kBar);
        g.setColour(look::field);
        g.fillRect(kKeys, kLoop, area.getWidth(), kRuler);
        g.setColour(look::panel);
        g.fillRect(kKeys, 1, area.getWidth(), kLoop - 2);
        if (const auto& l = loopDragging() && dragged ? newLoop : looping; l.valid()) {
            const float a = xOf(l.start), b = xOf(l.end);
            g.setColour(l.on ? look::sing : look::dim);
            g.fillRect(a, 1.0f, jmax(2.0f, b - a), float(kLoop) - 2);
            if (l.on) {
                g.setColour(look::sing.withAlpha(0.5f));
                for (float x : {a, b}) g.fillRect(x, float(kLoop), 1.0f, float(getHeight()));
            }
        }
        int every = 1;
        while (every * bar * view.beatWidth < 34) every *= 2;
        g.setFont(FontOptions(12.0f));
        for (auto i = int64(from / bar) / every * every; double(i) * bar <= to; i += every) {
            const float x = xOf(double(i) * bar);
            g.setColour(look::line); g.fillRect(x, float(kLoop), 1.0f, float(kRuler));
            g.setColour(look::text); g.drawText(String(i + 1), Rectangle<float>(x + 11, float(kLoop), 40, float(kRuler)), Justification::centredLeft);
        }
        Path flag;
        const float m = xOf(view.marker);
        flag.addTriangle(m, float(kTop) - 12, m + 9, float(kTop) - 6, m, float(kTop));
        g.setColour(look::sing); g.fillPath(flag);
        g.setColour(playing ? Colours::white : look::dim);
        g.fillRect(xOf(playPpq), 0.0f, 1.5f, float(getHeight()));
    }
    // Keyboard.
    {
        Graphics::ScopedSaveState clip(g);
        g.reduceClipRegion(0, kTop, kKeys, area.getHeight());
        g.setFont(FontOptions(jlimit(8.0f, 12.0f, view.rowHeight * 0.75f)));
        for (int i = lo; i <= hi; ++i) {
            const int p = view.rows[size_t(i)];
            const Rectangle<float> r(0, yOf(p), float(kKeys), view.rowHeight);
            g.setColour(isBlackKey(p) ? look::field : Colour(0xffb4b4b4));
            g.fillRect(r.withTrimmedBottom(1));
            if (key.set() ? key.isRoot(p) || (key.hide && view.rowHeight >= 9) : p % 12 == 0) {
                g.setColour(isBlackKey(p) ? look::text : Colours::black);
                g.drawText(pitchName(p), r.reduced(4, 0), Justification::centredRight);
            }
        }
    }
    g.setColour(look::back);
    g.fillRect(0, 0, kKeys, kTop);
    if (hasKeyboardFocus(false)) { g.setColour(look::dim); g.drawRect(getLocalBounds()); }
}
