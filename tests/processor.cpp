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

    // The loop.
    {
        RetroVoxProcessor r;
        r.setPlayHead(&head); r.setPlayConfigDetails(0, 2, 48000, 480); r.prepareToPlay(48000, 480);
        juce::MemoryBlock kept;
        auto play = [&](double seconds) { float peak = 0; for (int i = int(seconds * 100); --i >= 0;) { r.processBlock(b, m); peak = juce::jmax(peak, b.getMagnitude(0, 480)); if (head.playing) head.ppq += 0.02; } return peak; };
        auto sync = [&] { r.getStateInformation(kept); };
        rv::Note a; a.startPpq = 4; a.lengthPpq = 1; a.lyric = "la"; rv::Note z = a; z.startPpq = 12;
        r.notes.place({a, z});
        r.setLoop({4, 8, true}); sync();

        head.playing = true; head.ppq = 0; play(1.0);
        check(std::abs(r.shownPpq - 5.98) < 0.01, "with the host before the loop, only the loop is played");
        head.ppq = 0; check(play(0.4) > 0.1f, "and is heard at once");
        head.ppq = 4.5; play(0.02); check(std::abs(r.shownPpq - 4.52) < 0.01, "inside the loop, the host's bars are heard as written");
        head.ppq = 8; check(play(0.4) > 0.1f && r.shownPpq > 4 && r.shownPpq < 5, "then the loop repeats while the host plays on");
        head.ppq = 12.6; play(0.02); check(std::abs(r.shownPpq - 4.02) < 0.01, "a jump of the host outside the loop begins the loop again");
        play(6); check(std::abs(r.shownPpq - 4.02) < 0.05, "three passes later it is still in time");
        head.playing = false; play(0.05); r.setLoop({4, 24, true}); sync();
        head.ppq = 0; play(0.02); check(std::abs(r.shownPpq - 4) < 1e-9, "stopped, the playhead shows where it will begin");
        head.playing = true; play(0.02); check(std::abs(r.shownPpq - 4.02) < 0.01, "bars 2 to 6 begin at bar 2 when the host is at bar 1");
        r.setLoop({4, 12, true}); sync(); play(0.02); check(std::abs(r.shownPpq - 4.06) < 0.01, "moving the loop's end does not disturb playback inside it");
        r.setLoop({8, 12, true}); sync(); play(0.02); check(std::abs(r.shownPpq - 8.02) < 0.01, "a loop moved away from it is begun");
        r.setLoop({4, 8, true}); sync();
        head.ppq = 5.5; play(0.05); check(play(0.9) < 0.01f, "a rest in the loop is silent");
        r.setLoop({4, 8, false}); sync(); head.ppq = 12; check(play(0.4) > 0.1f && r.shownPpq > 12, "turning it off returns to the host's position");
        head.playing = false; play(0.5);

        r.setLoop({4, 8, true}); sync();
        r.marker = 3; r.preview = true; play(0.1); check(r.shownPpq >= 4 && r.shownPpq < 4.3, "Preview with a marker before the loop starts at the loop");
        play(10); check(r.preview && r.shownPpq >= 4 && r.shownPpq < 8, "and repeats until stopped");
        r.preview = false; play(0.1); r.marker = 10; r.preview = true; play(0.02);
        check(r.shownPpq >= 4 && r.shownPpq < 4.1, "a marker after the loop starts at the loop");
        r.preview = false; play(0.1); r.marker = 6; r.preview = true; play(0.02);
        check(r.shownPpq >= 6 && r.shownPpq < 6.1, "a marker inside the loop is where Preview starts");
        play(3); // on the second pass
        const double at = r.shownPpq;
        r.setLoop({4, 8, false}); sync(); play(0.02);
        check(std::abs(r.shownPpq - at - 0.04) < 0.03, "turning it off carries on from the same place");
        play(8); check(!r.preview, "to the end of the song");
        r.setLoop({4, 8, true}); sync(); r.marker = 7; r.preview = true; play(0.1);
        r.setLoop({4, 6, true}); sync(); play(0.02); check(r.shownPpq >= 4 && r.shownPpq < 4.1, "Preview left outside a changed loop returns to its start");
        r.preview = false; play(0.1);

        sync();
        RetroVoxProcessor s; s.setStateInformation(kept.getData(), int(kept.getSize()));
        check(s.loop() == rv::Loop{4, 6, true}, "the loop is saved");
        auto xml = juce::AudioProcessor::getXmlFromBinary(kept.getData(), int(kept.getSize()));
        auto load = [&] { juce::MemoryBlock d; juce::AudioProcessor::copyXmlToBinary(*xml, d); s.setStateInformation(d.getData(), int(d.getSize())); };
        xml->setAttribute("loopEnd", "nan"); load(); check(s.loop() == rv::Loop{}, "a damaged loop is ignored");
        for (const char* name : {"loop", "loopStart", "loopEnd"}) xml->removeAttribute(name);
        s.setLoop({1, 2, true}); load(); check(s.loop() == rv::Loop{}, "an older project opens without one");
        r.setPlayHead(nullptr);
    }

    // The scale.
    {
        RetroVoxProcessor r, s;
        const Scale want{9, Scale::find("Hirajoshi"), true};
        r.setScale(want);
        juce::MemoryBlock d; r.getStateInformation(d);
        s.setStateInformation(d.getData(), int(d.getSize())); check(s.scale() == want, "the scale is saved");
        auto xml = juce::AudioProcessor::getXmlFromBinary(d.getData(), int(d.getSize()));
        auto load = [&] { juce::MemoryBlock x; juce::AudioProcessor::copyXmlToBinary(*xml, x); s.setStateInformation(x.getData(), int(x.getSize())); };
        xml->setAttribute("scaleRoot", 99); load(); check(s.scale().root == 11, "a damaged key stays in range");
        xml->setAttribute("scale", "Nonsense"); load(); check(s.scale() == Scale{}, "an unknown scale means none");
        for (const char* name : {"scale", "scaleRoot", "scaleHide"}) xml->removeAttribute(name);
        s.setScale(want); load(); check(s.scale() == Scale{}, "an older project opens without one");
    }

    // The voice knobs: heard, saved, and neutral when a project from before them is opened.
    auto sing = [&](RetroVoxProcessor& r) {
        r.setPlayHead(&head); r.setPlayConfigDetails(0, 2, 48000, 480); r.prepareToPlay(48000, 480);
        std::vector<float> x; head.playing = true;
        for (int i = 0; i < 120; ++i) { head.ppq = 7.4 + i * 0.02; r.processBlock(b, m); x.insert(x.end(), b.getReadPointer(0), b.getReadPointer(0) + 480); }
        head.playing = false; r.setPlayHead(nullptr); return x;
    };
    auto turn = [](RetroVoxProcessor& r, const char* id, float v) { auto* a = r.params.getParameter(id); a->setValueNotifyingHost(a->convertTo0to1(v)); };
    const auto before = sing(q);
    auto old = juce::AudioProcessor::getXmlFromBinary(state.getData(), int(state.getSize()));
    for (const char* id : {"size", "gender", "brightness", "breath", "consonants", "intonation", "vibrato", "glide"}) old->removeChildElement(old->getChildByAttribute("id", id), true);
    juce::MemoryBlock oldState; juce::AudioProcessor::copyXmlToBinary(*old, oldState);
    for (auto [id, v] : std::initializer_list<std::pair<const char*, float>>{{"size", 60}, {"gender", 100}, {"brightness", -80}, {"breath", 100}, {"consonants", 100}, {"vibrato", 150}}) {
        RetroVoxProcessor r; r.setStateInformation(state.getData(), int(state.getSize()));
        turn(r, id, v);
        const auto changed = sing(r);
        check(changed != before, juce::String(id) + " changes the sound");
        r.showKnobs = false;
        juce::MemoryBlock kept; r.getStateInformation(kept);
        RetroVoxProcessor s; s.setStateInformation(kept.getData(), int(kept.getSize()));
        check(sing(s) == changed && !s.showKnobs, "and is saved, with the row hidden");
        r.setStateInformation(oldState.getData(), int(oldState.getSize()));
        check(sing(r) == before && r.showKnobs, "and an older project opened afterwards sounds as it did");
    }
    check(p.params.getParameter("breath")->getText(1, 0) == "Whisper" && p.params.getParameter("gender")->getText(0.75f, 0) == "+50", "knobs show readable values");
    check(p.params.getParameter("breath")->getValueForText("Whisper") > 0.99f, "Whisper can be typed");
    for (const char* id : {"size", "breath", "intonation", "vibrato", "glide", "gain"}) {
        auto* a = p.params.getParameter(id);
        check(std::abs(a->getValueForText(a->getText(0.75f, 0)) - 0.75f) < 0.01f, juce::String(id) + " accepts typed values as shown");
    }

    // Presets.
    const auto dir = juce::File::createTempFile("presets");
    {
        RetroVoxProcessor r;
        PresetBank bank(r.params, dir);
        juce::StringArray names; for (auto& x : bank.all()) names.add(x.name);
        check(names.joinIntoString(",") == "Default,Clean,Giant,Tiny,Whisper,Monotone,Old Radio,Overexcited,Feminine,Androgynous", "ten built-in presets");
        r.setStateInformation(state.getData(), int(state.getSize()));
        turn(r, "gain", -6);
        std::vector<std::vector<float>> heard;
        for (auto& x : bank.all()) {
            bank.apply(x);
            int same = 0; for (auto& y : bank.all()) same += bank.matches(y);
            check(same == 1 && bank.matches(x) && bank.guess() == x.name, x.name + " sets the knobs, and is like no other");
            for (auto& [id, v] : x.values) {
                auto* a = r.params.getParameter(id);
                check(a != nullptr && std::abs(a->convertFrom0to1(a->getValue()) - v) < 0.51f, "  " + id + " is in range");
            }
            heard.push_back(sing(r));
        }
        check(std::abs(r.params.getRawParameterValue("gain")->load() + 6) < 0.05f && r.notes.count() == 1, "presets leave Output and the notes alone");
        bank.apply(*bank.find("default")); check(sing(r) == heard[0], "Default undoes the others");

        turn(r, "size", 33); check(!bank.matches(*bank.find("Default")), "a moved knob is noticed");
        check(bank.save("Giant").isNotEmpty() && bank.save(" .. ").isNotEmpty() && !dir.exists(), "refuses built-in and empty names");
        check(bank.save(" My: voice?. ").isEmpty() && bank.find("My voice") != nullptr, "saves under a name that Windows allows");
        bank.apply(*bank.find("Tiny")); bank.apply(*bank.find("My voice"));
        check(std::abs(r.params.getRawParameterValue("size")->load() - 33) < 0.01f && bank.matches(*bank.find("My voice")), "and loads it");
        turn(r, "size", -10); check(bank.save("My voice").isEmpty() && bank.matches(*bank.find("My voice")), "and replaces it");
        dir.getChildFile("broken.okcrooner").replaceWithText("<OKCROONER_PRE");
        dir.getChildFile("other.okcrooner").replaceWithText("<SOMETHING/>");
        dir.getChildFile("Tiny.okcrooner").replaceWithText("<OKCROONER_PRESET/>");
        dir.getChildFile("wild.okcrooner").replaceWithText("<OKCROONER_PRESET><PARAM id=\"size\" value=\"9e9\"/><PARAM id=\"gain\" value=\"6\"/><PARAM id=\"breath\" value=\"nan\"/></OKCROONER_PRESET>");
        bank.rescan();
        check(bank.all().size() == 12 && bank.find("wild"), "ignores files that are not presets");
        bank.apply(*bank.find("wild"));
        check(std::abs(r.params.getRawParameterValue("size")->load() - 100) < 0.01f && r.params.getRawParameterValue("gain")->load() < 0 && bank.matches(*bank.find("wild")), "keeps strange values in range");
        r.setPresetName("My voice");
        juce::MemoryBlock kept; r.getStateInformation(kept);
        RetroVoxProcessor s; s.setStateInformation(kept.getData(), int(kept.getSize()));
        check(s.presetName() == "My voice", "the preset's name is saved with the project");
        s.setStateInformation(oldState.getData(), int(oldState.getSize()));
        check(PresetBank(s.params, dir).guess() == "Default", "a project from before presets shows Default");
    }
    dir.deleteRecursively();
    std::cout << (fails ? "FAILED" : "all passed") << std::endl;
    return fails ? 1 : 0;
}
