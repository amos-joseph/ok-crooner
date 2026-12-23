// Tests what a host cannot reach: Preview, hearing single notes, and the window size in saved state.
#include "../plugin/Processor.h"
#include <iostream>

static int fails = 0;
static void check(bool ok, const juce::String& what) { std::cout << (ok ? "ok    " : "FAIL  ") << what << std::endl; fails += !ok; }

struct Head : juce::AudioPlayHead {
    double ppq = 0; bool playing = false;
    juce::Optional<PositionInfo> getPosition() const override {
        PositionInfo p; p.setPpqPosition(ppq); p.setBpm(120); p.setIsPlaying(playing); p.setTimeSignature(TimeSignature{3, 4}); return p;
    }
};

int main() {
    juce::ScopedJuceInitialiser_GUI init;
    RetroVoxProcessor p;
    Head head;
    p.setPlayHead(&head);
    p.setPlayConfigDetails(0, 2, 48000, 480);
    p.prepareToPlay(48000, 480);
    juce::AudioBuffer<float> b(2, 480);
    juce::MidiBuffer m;
    auto run = [&](double seconds) { float peak = 0; for (int i = int(seconds * 100); --i >= 0;) { p.processBlock(b, m); peak = juce::jmax(peak, b.getMagnitude(0, 480)); } return peak; };

    rv::Note n; n.startPpq = 8; n.lengthPpq = 2; n.lyric.clear();
    n.id = p.notes.place({n})[0];
    juce::MemoryBlock saved;
    p.getStateInformation(saved); // saving also passes pending edits to the sound, so no message loop is needed
    check(run(0.5) < 1e-9f, "silent when stopped");
    check(p.beatsPerBar == 3, "takes the time signature from the host");
    p.audition(n); check(run(0.5) > 0.1f, "a note without a word is heard as la");
    run(1); check(run(0.5) < 1e-9f, "then it stops");

    p.marker = 7; p.preview = true;
    check(run(0.2) < 0.01f && run(0.8) > 0.1f, "Preview starts at the marker");
    check(p.shownPlaying && p.shownPpq > 8.5, "and moves the playhead");
    p.marker = 0; run(0.1); check(p.shownPpq < 0.3, "moving the marker moves Preview");
    p.marker = 9; run(2); check(!p.preview && !p.shownPlaying, "Preview ends after the last note");
    p.preview = true; run(0.1); head.playing = true; head.ppq = 0; run(0.1);
    check(!p.preview, "the host takes over from Preview");
    p.audition(n); check(run(0.5) < 0.01f, "single notes are not played over the song");
    head.playing = false; check(run(0.5) < 0.01f, "nor afterwards");

    p.editorWidth = 1234; p.editorHeight = 567;
    juce::MemoryBlock state;
    p.getStateInformation(state);
    RetroVoxProcessor q;
    q.setStateInformation(state.getData(), int(state.getSize()));
    check(q.editorWidth == 1234 && q.editorHeight == 567, "the window size is saved");
    check(q.notes.count() == 1 && q.notes.notes()[0].lyric.empty(), "a note without a word is saved as one");
    std::cout << (fails ? "FAILED" : "all passed") << std::endl;
    return fails ? 1 : 0;
}
