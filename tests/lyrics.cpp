// Typing, splitting, pasting and pronouncing words; the settings strip; MIDI import.
#include "../plugin/MidiImport.h"
#include "../plugin/NoteStrip.h"
#include <juce_audio_basics/juce_audio_basics.h>

void check(bool ok, const juce::String& what);
const rv::Lexicon& testLexicon() {
    static rv::Lexicon l;
    if (l.size() == 0) check(l.loadFile(RV_DICT_PATH), "load the dictionary");
    return l;
}

namespace {
rv::Note note(double s, double len, const char* lyric = "", int pitch = 60) {
    rv::Note n; n.startPpq = s; n.lengthPpq = len; n.lyric = lyric; n.midiPitch = pitch; return n;
}
juce::String words(const NoteModel& m) { juce::StringArray s; for (auto& n : m.notes()) s.add(n.lyric.empty() ? "." : juce::String(n.lyric)); return s.joinIntoString(" "); }
juce::String times(const NoteModel& m) { juce::String s; for (auto& n : m.notes()) s << n.lyric << "@" << n.startPpq << "+" << n.lengthPpq << " "; return s.trimEnd(); }
void is(const juce::String& got, const juce::String& want, const juce::String& what) { check(got == want, what + (got == want ? juce::String() : ": got '" + got + "', wanted '" + want + "'")); }
NoteModel::Ids row(NoteModel& m, int count) { std::vector<rv::Note> ns; for (int i = 0; i < count; ++i) ns.push_back(note(i, 1)); return m.place(ns); }
MidiImport reread(juce::MidiFile& f, int extraBytes = 0) {
    juce::MemoryOutputStream o; f.writeTo(o); o.writeRepeatedByte(0, size_t(extraBytes));
    juce::MemoryInputStream i(o.getData(), o.getDataSize(), true); return readMidi(i);
}
} // namespace

void testLyrics() {
    using K = juce::KeyPress;
    const auto& lex = testLexicon();
    {
        NoteModel m;
        auto ids = row(m, 6);
        auto left = lyrics::assign(m, ids, "hello  computer\nworld --", lex);
        is(words(m), "hello + computer + + world", "a pasted line puts one syllable on each note");
        check(left.words == 0 && left.notes == 0 && left.placed == 3, "nothing left over");
        m.undo.undo(); is(words(m), ". . . . . .", "a pasted line is one undo step");
        left = lyrics::assign(m, {ids[0], ids[1]}, "hello big world", lex);
        check(left.words == 2 && left.notes == 0, "counts words left over"); is(words(m), "hello + . . . .", "other notes are not touched");
        left = lyrics::assign(m, ids, "oh - no", lex);
        is(words(m), "oh - no . . .", "typed marks are kept"); check(left.notes == 3, "counts notes left over");
    }
    {
        NoteModel m;
        auto id = m.place({note(1, 3, "computer"), note(4, 1, "cat")});
        check(lyrics::split(m, id, lex) == 1, "only words with several syllables are split");
        is(times(m), "computer@1+1 +@2+1 +@3+1 cat@4+1", "split into equal parts");
        check(lyrics::split(m, id, lex) == 0, "splitting again does nothing");
        m.undo.undo(); // the second split changed nothing, so it is not a step
        is(times(m), "computer@1+3 cat@4+1", "undo split");
        m.clear(); id = m.place({note(0, 2, "computer"), note(2, 1, "+")});
        lyrics::split(m, id, lex); is(times(m), "computer@0+1 +@1+1 +@2+1", "split counts syllables that already have a note");
    }
    {
        NoteModel m;
        const auto ids = lyrics::speak(m, "Hello, I am a computer.", 8, 120, lex);
        const auto ns = m.notes();
        check(ids.size() == 5 && ns[0].mode == rv::NoteMode::Speak && ns[0].startPpq >= 8 && ns[0].startPpq < 8.5 && ns[4].lyric == "computer.", "a sentence becomes Speak notes at the marker");
    }
    {
        NoteModel m;
        const auto id = m.place({note(0, 1, "read"), note(1, 1, "+")})[0];
        check(lyrics::alternates(m.notes()[0], lex).size() == 2 && lyrics::wordOf(m.notes(), 1) == 0, "finds the alternates of a word");
        const auto was = lyrics::sounds(m.notes()[0], lex);
        lyrics::setAlternate(m, id, 1); check(!(lyrics::sounds(m.notes()[0], lex) == was), "choosing an alternate changes the sounds");
        check(lyrics::setSounds(m, id, "r iy1 | d") && rv::toString(m.notes()[0].phonemeOverride) == "R IY1 D", "typed sounds may be lower case");
        check(!lyrics::setSounds(m, id, "R QQ D") && m.notes()[0].phonemeOverride.size() == 3, "unknown sounds are refused");
        check(lyrics::setSounds(m, id, " ") && m.notes()[0].phonemeOverride.empty(), "clearing them goes back to the dictionary");
        for (int i = 0; i < rv::kNumPhonemes; ++i) {
            bool has = false;
            for (auto& p : lex.lookup(lyrics::exampleWord(rv::Ph(i)))) for (auto& q : p) has |= q.ph == rv::Ph(i);
            check(has, juce::String("example word for ") + rv::phName(rv::Ph(i)) + ": " + lyrics::exampleWord(rv::Ph(i)));
        }
    }
    {
        // Typing in the piano roll.
        NoteModel m;
        PianoRoll::View view; view.placed = true;
        PianoRoll roll(m, view, lex);
        roll.setSize(900, 400);
        juce::String message; int heard = 0;
        roll.onMessage = [&](const juce::String& s) { message = s; };
        roll.onAudition = [&](const rv::Note&) { ++heard; };
        row(m, 4); roll.refresh(); roll.selectAll();
        auto& box = roll.lyricBox();
        roll.keyPressed(K(K::returnKey)); check(box.isVisible(), "Enter opens the lyric of the first selected note");
        auto type = [&](const char* text, K k) { box.setText(text); box.keyPressed(k); };
        type("hello", K(K::spaceKey)); type("+", K(K::tabKey)); type("world", K(K::tabKey, juce::ModifierKeys::shiftModifier, 0));
        is(box.getText(), "+", "Space and Tab go on, Shift+Tab goes back");
        type("nope", K(K::escapeKey)); is(words(m), "hello + world .", "Escape leaves the word as it was");
        check(!box.isVisible() && heard == 3, "each new word is heard once");
        roll.editLyric(m.notes()[3].id); type("x", K(K::tabKey)); check(!box.isVisible(), "Tab on the last note finishes");
        roll.editLyric(m.notes()[1].id); type("one two three four", K(K::returnKey));
        is(words(m), "hello one two three", "a line pasted into one note runs on"); check(message.contains("1 word left"), "and says what did not fit");
        roll.editLyric(m.notes()[0].id); m.clear(); roll.refresh(); check(!box.isVisible(), "the box closes when its note goes");

        const auto ids = m.place({note(0, 1, "supercalifragilisticexpialidocious antidisestablishmentarianism extraordinary"), note(1, 1, "to"), note(2, 1, "hello"), note(3, 1, "+"), note(4, 1, "-")});
        roll.refresh();
        check(roll.cutNotes() == 1, "a note with too much text is marked");
        is(roll.soundsOn(2) + "/" + roll.soundsOn(3) + "/" + roll.soundsOn(4), "HH AH0/L OW1/OW1", "each note shows the sounds it sings");

        // The settings strip.
        NoteStrip strip(m, roll, lex);
        strip.setSize(900, NoteStrip::kHeight);
        roll.selectAll(); strip.refresh();
        juce::Slider* vib = nullptr; juce::TextEditor* lyric = nullptr; juce::TextEditor* sound = nullptr;
        for (auto* c : strip.getChildren()) {
            if (c->getTitle() == "Vibrato") vib = dynamic_cast<juce::Slider*>(c);
            if (c->getTitle() == "Lyric") lyric = dynamic_cast<juce::TextEditor*>(c);
            if (c->getTitle() == "Sounds") sound = dynamic_cast<juce::TextEditor*>(c);
        }
        check(vib && lyric && sound, "the strip has its controls");
        vib->setValue(40, juce::sendNotificationSync);
        bool all = true; for (auto& n : m.notes()) all &= std::abs(n.vibratoDepth - 40) < 0.01f;
        check(all, "a setting applies to every selected note");
        m.undo.undo(); check(m.notes()[4].vibratoDepth < 0.01f, "and is one undo step");
        const auto before = words(m); lyric->focusLost(juce::Component::focusChangedDirectly); is(words(m), before, "leaving the lyric box unchanged changes nothing");
        roll.editLyric(ids[4]); box.keyPressed(K(K::escapeKey)); strip.refresh();
        is(sound->getText(), "HH AH0 L OW1", "a held note shows its whole word's sounds");
        sound->setText("HH EH1 L OW0"); sound->onReturnKey();
        check(m.notes()[2].phonemeOverride.size() == 4 && m.notes()[4].phonemeOverride.empty(), "editing them changes the word");
        roll.setMode(rv::NoteMode::Speak); check(m.notes()[4].mode == rv::NoteMode::Speak && m.notes()[3].mode == rv::NoteMode::Sing, "Speak applies to the selection");
        juce::Image image(juce::Image::ARGB, 900, 400, true); juce::Graphics g(image); roll.paint(g); strip.paint(g);
    }
    {
        // MIDI import.
        juce::MidiFile f; f.setTicksPerQuarterNote(480);
        juce::MidiMessageSequence lead, bass;
        auto add = [](juce::MidiMessageSequence& s, int ch, int p, double a, double b) { s.addEvent(juce::MidiMessage::noteOn(ch, p, juce::uint8(100)), a * 480); s.addEvent(juce::MidiMessage::noteOff(ch, p), b * 480); };
        auto lyric = [](juce::MidiMessageSequence& s, const char* t, double a) { s.addEvent(juce::MidiMessage::textMetaEvent(5, t), a * 480); };
        lead.addEvent(juce::MidiMessage::textMetaEvent(3, "Lead"), 0);
        add(lead, 1, 60, 4, 5.02); add(lead, 1, 64, 5, 6); add(lead, 1, 55, 5, 6); add(lead, 1, 48, 5.5, 6); add(lead, 1, 67, 6, 8);
        lyric(lead, "hel-", 4); lyric(lead, "lo", 5); lyric(lead, "world", 6);
        add(bass, 2, 36, 0, 4);
        lead.sort(); lead.updateMatchedPairs(); bass.updateMatchedPairs();
        f.addTrack(lead); f.addTrack(bass);
        auto r = reread(f);
        check(r.error.isEmpty() && r.melodies.size() == 2 && r.melodies[0].name == "Lead" && r.melodies[1].name == "Track 2", "finds the tracks");
        NoteModel m;
        m.place({note(0, 6, "a"), note(6, 1, "b"), note(9, 3, "c"), note(12, 1, "d")});
        auto ns = r.melodies[0].notes; for (auto& n : ns) n.startPpq += 2;
        m.replaceRange(ns, "Import MIDI");
        is(times(m), "a@0+6 hello@6+1 +@7+1 world@8+2 c@10+2 d@12+1", "import joins syllables and replaces only the range it covers");
        check(m.notes()[2].midiPitch == 64 && r.melodies[0].dropped == 2, "keeps the highest note of a chord and counts the rest");
        m.undo.undo(); is(times(m), "a@0+6 b@6+1 c@9+3 d@12+1", "import is one undo step");

        juce::MidiFile k; k.setTicksPerQuarterNote(96);
        juce::MidiMessageSequence tune, text;
        auto at = [](double b) { return b * 96; };
        for (int i = 0; i < 4; ++i) { tune.addEvent(juce::MidiMessage::noteOn(1, 60 + i, juce::uint8(90)), at(i)); tune.addEvent(juce::MidiMessage::noteOff(1, 60 + i), at(i + 1)); }
        int i = 0; for (auto* t : {"com", "pu", "ter ", "love"}) text.addEvent(juce::MidiMessage::textMetaEvent(5, t), at(i++));
        tune.updateMatchedPairs(); k.addTrack(tune); k.addTrack(text);
        r = reread(k);
        juce::String got; for (auto& n : r.melodies.at(0).notes) got << n.lyric << " ";
        is(got.trimEnd(), "computer + + love", "words on their own track, separated by spaces");
        check(reread(k, 3).error.isEmpty(), "accepts stray bytes at the end of a file");
        juce::MemoryInputStream junk("MThd nonsense", 13, false); check(readMidi(junk).error.isNotEmpty(), "refuses a damaged file");
        juce::MidiFile none; none.setTicksPerQuarterNote(96); none.addTrack({}); check(reread(none).error.isNotEmpty(), "refuses a file without notes");
    }
    {
        NoteModel m; PianoRoll::View view; PianoRoll roll(m, view, lex); roll.setSize(900, 400);
        std::vector<rv::Note> many; for (int i = 0; i < 600; ++i) many.push_back(note(i, 1, i % 2 ? "computer" : "daisy"));
        m.place(many);
        const auto t = juce::Time::getMillisecondCounterHiRes(); roll.refresh();
        const auto ms = juce::Time::getMillisecondCounterHiRes() - t;
        check(ms < 100, "refreshing 600 notes takes " + juce::String(ms, 1) + " ms");
    }
}
