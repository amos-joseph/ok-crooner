#include "MidiImport.h"
#include <algorithm>
#include <map>
#include <juce_audio_basics/juce_audio_basics.h>
using namespace juce;

namespace {
struct Lyric { double at; String text; };
constexpr double kTouch = 1.0 / 16; // overlaps up to this long are legato playing, not chords

// Keeps the top line of whatever is played.
void keepHighest(MidiMelody& m) {
    std::stable_sort(m.notes.begin(), m.notes.end(), [](auto& a, auto& b) {
        return a.startPpq < b.startPpq || (!(b.startPpq < a.startPpq) && a.midiPitch > b.midiPitch); });
    std::vector<rv::Note> out;
    for (auto& n : m.notes) {
        if (!out.empty()) {
            auto& p = out.back();
            const double overlap = p.startPpq + p.lengthPpq - n.startPpq;
            const bool together = n.startPpq - p.startPpq < NoteModel::kMinLength;
            if (overlap > 0) {
                if (together || (overlap > kTouch && n.midiPitch < p.midiPitch)) {
                    ++m.dropped;
                    if (n.midiPitch > p.midiPitch) { const double s = p.startPpq; p = n; p.startPpq = s; } // a chord not played quite together
                    continue;
                }
                p.lengthPpq = n.startPpq - p.startPpq;
            }
        }
        out.push_back(n);
    }
    m.notes = std::move(out);
}

// Files mark syllables in two ways: "hel-" "lo", or by putting a space only between words.
void attachLyrics(MidiMelody& m, const std::vector<Lyric>& lyrics) {
    bool spaced = false;
    for (auto& l : lyrics) spaced |= l.text.trim().isNotEmpty() && (l.text.startsWithChar(' ') || l.text.endsWithChar(' '));
    size_t word = 0;        // the note that holds the current word
    bool open = false;      // the next syllable belongs to it
    size_t from = 0;
    for (auto& l : lyrics) {
        while (from < m.notes.size() && m.notes[from].startPpq < l.at - kTouch) ++from;
        if (from >= m.notes.size()) break;
        if (std::abs(m.notes[from].startPpq - l.at) > kTouch) continue; // its note was left out
        const String t = l.text.trim();
        if (t.isEmpty()) continue;
        auto& n = m.notes[from];
        if (t == "-" || t == "_") { n.lyric = "-"; ++from; continue; }
        if (t == "+") { n.lyric = "+"; ++from; continue; }
        const bool hyphen = t.endsWithChar('-');
        const String part = hyphen ? t.dropLastCharacters(1) : t;
        if (open && !(spaced && l.text.startsWithChar(' '))) { m.notes[word].lyric += part.toStdString(); n.lyric = "+"; }
        else { n.lyric = part.toStdString(); word = from; }
        open = hyphen || (spaced && !l.text.endsWithChar(' '));
        m.hasLyrics = true;
        ++from;
    }
}
} // namespace

MidiImport readMidi(InputStream& in) {
    MidiImport out;
    MidiFile file;
    if (in.getTotalLength() > 20 * 1024 * 1024 || (!file.readFrom(in) && file.getNumTracks() == 0)) { // it also fails on stray bytes after the last track
        out.error = "This is not a MIDI file that can be read."; return out; }
    const double ticks = file.getTimeFormat();
    if (ticks <= 0) { out.error = "This MIDI file counts in seconds, not beats, so it cannot be imported."; return out; }

    std::vector<Lyric> everyLyric;
    std::vector<std::vector<Lyric>> trackLyrics;
    std::vector<size_t> source;
    for (int t = 0; t < file.getNumTracks(); ++t) {
        MidiMessageSequence seq(*file.getTrack(t));
        seq.updateMatchedPairs();
        std::map<int, MidiMelody> byChannel;
        std::vector<Lyric> words;
        String name;
        for (auto* e : seq) {
            const auto& msg = e->message;
            const double at = msg.getTimeStamp() / ticks;
            if (msg.isTrackNameEvent()) name = msg.getTextFromTextMetaEvent().trim();
            else if (msg.isMetaEvent() && msg.getMetaEventType() == 5)
                words.push_back({at, msg.getTextFromTextMetaEvent().removeCharacters("\r\n")});
            else if (msg.isNoteOn()) {
                rv::Note n;
                n.startPpq = at;
                n.lengthPpq = e->noteOffObject ? e->noteOffObject->message.getTimeStamp() / ticks - at : 0.25;
                n.midiPitch = msg.getNoteNumber();
                n.velocity = msg.getFloatVelocity();
                n.lyric.clear();
                if (n.lengthPpq >= NoteModel::kMinLength) byChannel[msg.getChannel()].notes.push_back(n);
            }
        }
        if (name.isEmpty()) name = "Track " + String(t + 1);
        for (auto& [channel, m] : byChannel) {
            m.name = byChannel.size() > 1 ? name + ", channel " + String(channel) : name;
            keepHighest(m);
            out.melodies.push_back(std::move(m));
            source.push_back(trackLyrics.size());
        }
        everyLyric.insert(everyLyric.end(), words.begin(), words.end());
        trackLyrics.push_back(std::move(words));
    }
    std::stable_sort(everyLyric.begin(), everyLyric.end(), [](auto& a, auto& b) { return a.at < b.at; });
    for (size_t i = 0; i < out.melodies.size(); ++i) // some files keep the words on a track of their own
        attachLyrics(out.melodies[i], trackLyrics[source[i]].empty() ? everyLyric : trackLyrics[source[i]]);
    if (out.melodies.empty()) out.error = "This MIDI file has no notes.";
    return out;
}
