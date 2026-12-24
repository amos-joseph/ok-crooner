// Drives the piano roll with made-up mouse and key events, as a user would.
#include "../plugin/PianoRoll.h"

void check(bool ok, const juce::String& what);
const rv::Lexicon& testLexicon();

namespace {
using juce::ModifierKeys;
struct Fixture {
    NoteModel model;
    PianoRoll::View view;
    std::unique_ptr<PianoRoll> roll;
    std::vector<int> heard;
    Fixture() {
        view.placed = true;
        roll = std::make_unique<PianoRoll>(model, view, testLexicon());
        roll->onAudition = [this](const rv::Note& n) { heard.push_back(n.midiPitch); };
        roll->setSize(1000, 500);
    }
    juce::MouseEvent event(double beat, int pitch, int mods, int clicks, bool dragged, juce::Point<float> down) {
        const juce::Point<float> p(roll->xOf(beat), roll->yOf(pitch) + view.rowHeight / 2);
        return {juce::Desktop::getInstance().getMainMouseSource(), p, ModifierKeys(mods | ModifierKeys::leftButtonModifier), 0, 0, 0, 0, 0,
                roll.get(), roll.get(), juce::Time(), down, juce::Time(), clicks, dragged};
    }
    void press(double b, int p, int mods = 0, int clicks = 1) { at = {roll->xOf(b), roll->yOf(p) + view.rowHeight / 2}; roll->mouseDown(event(b, p, mods, clicks, false, at)); }
    void drag(double b, int p, int mods = 0) { roll->mouseDrag(event(b, p, mods, 1, true, at)); }
    void release(double b, int p, int mods = 0) { roll->mouseUp(event(b, p, mods, 1, true, at)); }
    void click(double b, int p, int mods = 0) { press(b, p, mods); release(b, p, mods); }
    void twice(double b, int p) { click(b, p); press(b, p, 0, 2); release(b, p); }
    void pull(double b, int p, double b2, int p2, int mods = 0) { press(b, p, mods); drag((b + b2) / 2, p, mods); drag(b2, p2, mods); release(b2, p2, mods); }
    void key(int code, int mods = 0) { roll->keyPressed(juce::KeyPress(code, ModifierKeys(mods), 0)); }
    juce::Point<float> at;
    juce::String show() const {
        juce::String s;
        for (auto& n : model.notes()) s << n.midiPitch << "@" << n.startPpq << "+" << n.lengthPpq << (roll->selection().count(n.id) ? "*" : "") << " ";
        return s.trimEnd();
    }
    void is(const juce::String& want, const juce::String& what) { check(show() == want, what + (show() == want ? juce::String() : ": got '" + show() + "', wanted '" + want + "'")); }
};
} // namespace

void testRoll() {
    constexpr int shift = ModifierKeys::shiftModifier, ctrl = ModifierKeys::ctrlModifier, alt = ModifierKeys::altModifier;
    using K = juce::KeyPress;
    check(PianoRoll::pitchName(60) == "C3" && PianoRoll::pitchName(0) == "C-2" && PianoRoll::pitchName(70) == "A#3", "pitch names match Live's");
    {
        Fixture f;
        f.twice(1.1, 60);
        f.is("60@1+0.25*", "double-click adds a note on the grid");
        check(f.heard == std::vector<int>{60} && f.model.notes()[0].lyric.empty(), "the new note is heard, and has no word yet");
        f.twice(1.1, 60);
        f.is("", "double-click on a note deletes it");
        f.key('z', ctrl); f.is("60@1+0.25", "Ctrl+Z");
        f.key('z', ctrl); f.is("", "adding is one undo step");
        f.key('y', ctrl); f.is("60@1+0.25", "Ctrl+Y");
        f.press(4.05, 62, 0, 2); f.drag(5.4, 62); f.release(5.4, 62);
        f.is("60@1+0.25 62@4+1.5*", "double-click and drag sets the length");
        f.click(8, 70); f.is("60@1+0.25 62@4+1.5", "clicking empty space deselects");
    }
    {
        Fixture f;
        auto n = [](double s, double l, int p) { rv::Note x; x.startPpq = s; x.lengthPpq = l; x.midiPitch = p; x.lyric = "a"; return x; };
        f.model.place({n(0, 1, 60), n(1, 1, 62), n(2, 2, 64)});
        f.pull(1.5, 62, 1.5, 65); f.is("60@0+1 65@1+1* 64@2+2", "dragging up changes only the pitch");
        check(f.heard == std::vector<int>{65}, "the new pitch is heard once");
        f.pull(1.5, 65, 4.6, 65); f.is("60@0+1 64@2+2 65@4+1*", "dragging sideways snaps to the grid");
        f.pull(4.5, 65, 4.6, 65, alt); check(std::abs(f.model.notes()[2].startPpq - 4.1) < 1e-4, "Alt bypasses snap");
        f.key('z', ctrl);
        f.pull(4.5, 65, 3.0, 65); f.is("60@0+1 64@2+0.5 65@2.5+1*", "a moved note trims the one it lands on");
        f.key('z', ctrl); f.is("60@0+1 64@2+2 65@4+1*", "undo restores both");
        f.press(4.5, 65); f.drag(3, 65); f.is("60@0+1 64@2+2 65@4+1*", "nothing is trimmed before the mouse is released");
        f.key(K::escapeKey); f.release(3, 65); f.is("60@0+1 64@2+2 65@4+1*", "Escape cancels a drag");
        f.pull(3.98, 64, 3.0, 64); f.is("60@0+1 64@2+1* 65@4+1", "dragging the right edge");
        f.pull(2.02, 64, 0.52, 64); f.is("60@0+0.5 64@0.5+2.5* 65@4+1", "dragging the left edge trims the note before");
        f.key('z', ctrl);
        f.pull(2.98, 64, 1.0, 64); f.is("60@0+1 64@2+0.25* 65@4+1", "a note cannot be shorter than the grid");
        f.key('z', ctrl);
        f.pull(4.5, 65, 6.5, 67, ctrl); f.is("60@0+1 64@2+1 65@4+1 67@6+1*", "Ctrl+drag copies");
        f.pull(4.5, 65, -5, 65); f.is("65@0+1* 64@2+1 67@6+1", "notes stop at the start of the song");
    }
    {
        Fixture f;
        auto n = [](double s, int p) { rv::Note x; x.startPpq = s; x.lengthPpq = 1; x.midiPitch = p; x.lyric = "a"; return x; };
        f.model.place({n(1, 60), n(2, 62), n(4, 64)});
        f.pull(0.5, 66, 3.5, 58); f.is("60@1+1* 62@2+1* 64@4+1", "dragging over empty space selects");
        f.click(4.5, 64, shift); f.is("60@1+1* 62@2+1* 64@4+1*", "Shift+click adds to the selection");
        f.click(2.5, 62, shift); f.is("60@1+1* 62@2+1 64@4+1*", "Shift+click again removes");
        f.pull(1.5, 60, 2.5, 61); f.is("61@2+1* 65@5+1*", "several notes move together");
        f.key('z', ctrl); f.click(1.5, 60); f.is("60@1+1* 62@2+1 64@4+1", "a plain click picks one of several");
        f.key('a', ctrl); f.key(K::upKey, shift); f.is("72@1+1* 74@2+1* 76@4+1*", "Ctrl+A and Shift+Up");
        f.key(K::downKey); f.key(K::leftKey); f.is("71@0.75+1* 73@1.75+1* 75@3.75+1*", "arrow keys");
        f.key(K::rightKey); f.key(K::leftKey, shift); f.is("71@1+0.75* 73@2+0.75* 75@4+0.75*", "Shift+Left shortens");
        f.key('d', ctrl); f.is("71@1+0.75 73@2+0.75 75@4+0.75 71@4.75+0.75* 73@5.75+0.75* 75@7.75+0.75*", "Ctrl+D");
        f.key(K::deleteKey); f.is("71@1+0.75 73@2+0.75 75@4+0.75", "Delete");
        f.view.marker = 4; f.roll->insertBars(1); f.is("71@1+0.75 73@2+0.75 75@8+0.75", "insert a bar at the marker");
        f.roll->deleteBars(1); f.is("71@1+0.75 73@2+0.75 75@4+0.75", "delete a bar");
        check(!f.roll->keyPressed(K(K::spaceKey)), "Space is left to the host");
    }
    {
        Fixture f;
        int told = 0;
        f.roll->onLoopChange = [&](const rv::Loop&) { ++told; };
        auto mouse = [&](double b, int mods, bool dragged) { return f.event(b, 60, mods, 1, dragged, f.at).withNewPosition(juce::Point<float>(f.roll->xOf(b), 5)); };
        auto pull = [&](double a, double b, int mods = 0, bool release = true) {
            f.at = {f.roll->xOf(a), 5};
            f.roll->mouseDown(mouse(a, mods, false)); f.roll->mouseDrag(mouse((a + b) / 2, mods, true)); f.roll->mouseDrag(mouse(b, mods, true));
            if (release) f.roll->mouseUp(mouse(b, mods, true));
        };
        auto is = [&](double a, double b, bool on, const juce::String& what) {
            const auto l = f.roll->loop();
            const bool ok = std::abs(l.start - a) < 1e-3 && std::abs(l.end - b) < 1e-3 && l.on == on;
            check(ok, what + (ok ? juce::String() : ": got " + juce::String(l.start) + " to " + juce::String(l.end) + (l.on ? " on" : " off")));
        };
        pull(4.05, 8.1); is(4, 8, true, "dragging in the strip draws a loop and turns it on");
        check(told == 1, "it is reported once, on release");
        pull(7.98, 6.1); is(4, 6, true, "dragging its end");
        pull(4.02, 3.1); is(3, 6, true, "dragging its start");
        pull(4.5, 6.6); is(5, 8, true, "dragging its middle moves it");
        pull(6, -9); is(0, 3, true, "it stops at the start of the song");
        f.key('l'); is(0, 3, false, "L turns it off and keeps the points");
        pull(2.98, 4.1); is(0, 4, false, "an adjusted loop stays off");
        f.key('l'); is(0, 4, true, "L turns it on again");
        pull(3.98, -2); is(0, 0.25, true, "a loop cannot be shorter than the grid");
        pull(9, 6.3, alt); is(6.3, 9, true, "drawing backwards, and Alt bypasses snap");
        told = 0; pull(6.32, 1, 0, false); is(6.3, 9, true, "nothing changes before the mouse is released");
        f.key(K::escapeKey); f.roll->mouseUp(mouse(1, 0, true)); is(6.3, 9, true, "Escape cancels"); check(told == 0, "without a report");
        f.at = {f.roll->xOf(1), 5}; f.roll->mouseDown(mouse(1, 0, false)); f.roll->mouseUp(mouse(1, 0, false)); is(6.3, 9, true, "a click alone does nothing");
        check(f.view.marker == 0 && !f.model.undo.canUndo(), "the marker and undo are not involved");

        auto n = [](double s, double l) { rv::Note x; x.startPpq = s; x.lengthPpq = l; x.midiPitch = 60; x.lyric = "a"; return x; };
        f.model.place({n(1.1, 1), n(3, 0.6), n(6, 1)});
        f.roll->refresh();
        f.key('l', ctrl); is(6.3, 9, true, "Ctrl+L does nothing without a selection");
        f.pull(0.5, 62, 3.2, 58); f.key('l', ctrl); is(1, 3.75, true, "Ctrl+L loops the selection, rounded outward to the grid");
        f.view.marker = 0; f.roll->insertBars(1); is(1, 3.75, true, "inserting bars leaves the loop where it is");
        f.roll->setLoop({}); f.key('l'); is(5, 7.75, true, "with no loop, L loops the selection");
        f.roll->setTransport(0, false, 3, 4);
        f.view.marker = 6; f.key(K::escapeKey); f.roll->setLoop({}); f.key('l'); is(6, 18, true, "or four bars from the marker");
        juce::Image image(juce::Image::ARGB, 1000, 500, true, juce::SoftwareImageType());
        { juce::Graphics g(image); f.roll->paint(g); } // Windows cannot read an image that is still being drawn on
        check(image.getPixelAt(int(f.roll->xOf(8)), 6) == look::sing, "the loop is drawn");
    }
    {
        Fixture f;
        f.key('b'); check(f.view.draw, "B turns on draw mode");
        f.pull(2.1, 60, 3.4, 60); f.is("60@2+1.5*", "drawing");
        f.click(2.5, 60); f.is("", "clicking a note in draw mode deletes it");
        f.view.grid = 0; f.key('b'); f.twice(1.1, 60);
        check(std::abs(f.model.notes().at(0).startPpq - 1.1) < 1e-4, "no snapping when snap is off");
        f.view.grid = 1.0 / 3; f.twice(5.4, 60);
        check(std::abs(f.model.notes().at(1).startPpq - 16.0 / 3) < 1e-9, "triplet grid");
        f.view.grid = 0.25;
        auto ruler = [&](double b) { f.at = {f.roll->xOf(b), PianoRoll::kLoop + 5}; auto e = f.event(b, 60, 0, 1, false, f.at).withNewPosition(f.at); f.roll->mouseDown(e); f.roll->mouseUp(e); };
        ruler(8.05); check(std::abs(f.view.marker - 8) < 1e-9, "clicking the ruler sets the marker");
        f.roll->setTransport(100, true, 3, 4); check(f.view.left > 90 && f.view.left < 100, "the view follows the playhead");
        f.view.follow = false; f.roll->setTransport(300, true, 3, 4); check(f.view.left < 100, "unless Follow is off");
        juce::Image image(juce::Image::ARGB, 1000, 500, true);
        juce::Graphics g(image);
        f.roll->paint(g);
        f.view.left = 0; f.view.beatWidth = 3; f.roll->setSize(80, 60); f.roll->paint(g);
        check(true, "paints at extreme sizes");
    }
}
