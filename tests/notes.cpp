// Tests of the note model: editing rules, undo, saving and the clipboard. Needs JUCE, but no window or host.
#include "../plugin/NoteModel.h"
#include <iostream>
#include <limits>

int fails = 0;
void check(bool ok, const juce::String& what);
void testRoll();   // roll.cpp
void testLyrics(); // lyrics.cpp
void check(bool ok, const juce::String& what) { std::cout << (ok ? "ok    " : "FAIL  ") << what << std::endl; fails += !ok; }
static rv::Note note(double s, double len, const char* lyric, int pitch = 60) {
    rv::Note n; n.startPpq = s; n.lengthPpq = len; n.lyric = lyric; n.midiPitch = pitch; return n;
}
static juce::String show(const NoteModel& m) {
    juce::String s;
    for (auto& n : m.notes()) s << n.lyric << "@" << n.startPpq << "+" << n.lengthPpq << " ";
    return s.trimEnd();
}
static void is(const NoteModel& m, const juce::String& want, const juce::String& what) {
    check(show(m) == want, what + (show(m) == want ? juce::String() : ": got '" + show(m) + "', wanted '" + want + "'"));
}

int main() {
    juce::ScopedJuceInitialiser_GUI init;
    {
        NoteModel m;
        int changes = 0;
        m.onChange = [&] { ++changes; };
        m.place({note(0, 4, "a"), note(4, 4, "b"), note(8, 4, "c")});
        is(m, "a@0+4 b@4+4 c@8+4", "add");
        check(changes > 0, "reports changes");
        m.place({note(3, 6, "x")});
        is(m, "a@0+3 x@3+6 c@9+3", "a new note trims both sides and removes what it covers");
        m.undo.undo();
        is(m, "a@0+4 b@4+4 c@8+4", "undo restores trimmed and removed notes in one step");
        m.undo.redo();
        is(m, "a@0+3 x@3+6 c@9+3", "redo");
        m.undo.undo();
        auto b = m.notes()[1];
        const auto id = b.id;
        b.startPpq = 9; b.lengthPpq = 1;
        m.place({b}, "Move notes");
        is(m, "a@0+4 c@8+1 b@9+1", "moving into a note shortens it");
        check(m.notes()[2].id == id && m.notes().size() == 3, "a moved note keeps its id");
        m.undo.undo(); m.undo.undo();
        is(m, "", "undo back to the start");
        check(!m.undo.canUndo(), "nothing more to undo");
    }
    {
        NoteModel m;
        m.place({note(0, 4, "a"), note(2, 4, "b"), note(2, 1, "c")});
        is(m, "a@0+2 c@2+1", "overlaps within one edit are resolved");
        m.place({note(-1, 1, "x"), note(5, 0, "y"), note(std::numeric_limits<double>::quiet_NaN(), 1, "z")});
        check(m.notes().size() == 2, "impossible notes are refused");
        const auto before = show(m);
        { NoteModel::Group g(m, "Several edits"); m.place({note(8, 1, "p")}); m.remove({m.notes()[0].id}); m.setLyric(m.notes()[0].id, "q"); }
        is(m, "q@2+1 p@8+1", "grouped edits");
        m.undo.undo();
        is(m, before, "grouped edits are one undo step");
        m.clear(); is(m, "", "clear"); m.undo.undo(); is(m, before, "undo clear");
    }
    {
        NoteModel m;
        auto n = note(0, 1, "read"); n.pronunciationIndex = 1; n.phonemeOverride = rv::parsePhonemes("R EH1 D");
        const auto id = m.place({n})[0];
        m.setLyric(id, "read");
        check(m.notes()[0].phonemeOverride.size() == 3, "retyping the same word keeps its phonemes");
        m.setLyric(id, "book");
        check(m.notes()[0].phonemeOverride.empty() && m.notes()[0].pronunciationIndex == 0, "a new word clears its phonemes");
        m.undo.undo();
        check(m.notes()[0].phonemeOverride.size() == 3 && m.notes()[0].pronunciationIndex == 1 && m.notes()[0].lyric == "read", "undo brings them back");
    }
    {
        NoteModel m;
        m.place({note(0, 4, "a"), note(4, 4, "b"), note(8, 4, "c")});
        m.insertTime(4, 8);
        is(m, "a@0+4 b@12+4 c@16+4", "insert time");
        m.deleteTime(4, 8);
        is(m, "a@0+4 b@4+4 c@8+4", "delete the same time");
        m.deleteTime(3, 6);
        is(m, "a@0+3 c@3+3", "delete time trims at both edges");
        m.undo.undo();
        m.deleteTime(1, 2);
        is(m, "a@0+2 b@2+4 c@6+4", "delete time inside a note");
    }
    {
        // Everything survives saving as XML text, including awkward numbers and text.
        auto n = note(1.0 / 3, 2.0 / 7, "caf\xC3\xA9 <&\"'>", 47);
        n.id = 12345; n.mode = rv::NoteMode::Speak; n.centsOffset = -12.5f; n.velocity = 0.3f; n.vibratoDepth = 33; n.vibratoRate = 6.1f;
        n.glideMs = 80; n.pronunciationIndex = 2; n.phonemeOverride = rv::parsePhonemes("HH AH0 L OW1");
        NoteModel m;
        m.load(juce::ValueTree::fromXml(NoteModel::toTree({n}).toXmlString()));
        const auto r = m.notes().at(0);
        check(r.id == n.id && std::abs(r.startPpq - n.startPpq) < 1e-12 && std::abs(r.lengthPpq - n.lengthPpq) < 1e-12 && r.midiPitch == 47, "timing and pitch survive saving");
        check(r.lyric == n.lyric && r.mode == n.mode && r.phonemeOverride == n.phonemeOverride && r.pronunciationIndex == 2, "words survive saving");
        check(std::abs(r.centsOffset - n.centsOffset) < 1e-4f && std::abs(r.velocity - n.velocity) < 1e-6f && std::abs(r.vibratoDepth - 33) < 1e-4f
              && std::abs(r.vibratoRate - n.vibratoRate) < 1e-5f && std::abs(r.glideMs - 80) < 1e-3f, "settings survive saving");
        check(!m.undo.canUndo(), "loading cannot be undone");
        m.load(juce::ValueTree::fromXml("<NOTES><N id='1' start='0' len='1' pitch='999' lyric='a' ph='QQ'/><N id='1' start='1' len='1'/><N/><X/>"
                                        "<N start='nan' len='1'/><N id='-4' start='2' len='1' vel='7'/></NOTES>"));
        const auto d = m.notes();
        check(d.size() == 3 && d[0].midiPitch == 127 && d[0].phonemeOverride.empty() && d[2].velocity == 1, "damaged data is repaired");
        check(d[0].id != d[1].id && d[1].id != d[2].id && d[0].id != d[2].id, "ids are made unique");
    }
    {
        NoteModel m, other;
        m.place({note(5, 1, "a"), note(6.5, 1, "b")});
        const auto text = NoteModel::toClipboard(m.notes());
        check(other.paste(text, 16).size() == 2, "paste into another instance");
        is(other, "a@16+1 b@17.5+1", "pasted notes keep their spacing");
        m.paste(text, 5.5);
        is(m, "a@5+0.5 a@5.5+1 b@6.5+0.5 b@7+1", "pasted notes trim what they cover");
        m.undo.undo();
        is(m, "a@5+1 b@6.5+1", "undo paste");
        check(m.paste("just some words", 0).empty() && m.paste("<NOTES", 0).empty(), "other text is not pasted as notes");
    }
    {
        NoteModel m;
        std::vector<rv::Note> many;
        for (int i = 0; i < 2000; ++i) many.push_back(note(i, 1, "la"));
        const auto t = juce::Time::getMillisecondCounterHiRes();
        m.place(many);
        for (auto& n : many) n.midiPitch = 70;
        auto all = m.notes(); for (auto& n : all) n.midiPitch = 70;
        m.place(all, "Move notes"); m.undo.undo();
        const auto ms = juce::Time::getMillisecondCounterHiRes() - t;
        check(m.notes()[0].midiPitch == 60 && ms < 2000, "2000 notes: add, move and undo in " + juce::String(ms, 0) + " ms");
    }
    testRoll();
    testLyrics();
    std::cout << (fails ? "FAILED" : "all passed") << std::endl;
    return fails ? 1 : 0;
}
