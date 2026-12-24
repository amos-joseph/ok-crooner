// retrovox-cli: render a score or a sentence to a WAV file.
#include "../engine/synth.h"
#include "../engine/voice.h"
#include "../third_party/nlohmann/json.hpp"
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iostream>
#include <map>

using namespace rv;
using nlohmann::json;

static void writeWav(const std::string& path, const std::vector<float>& x, int rate) {
    std::ofstream f(path, std::ios::binary);
    if (!f) throw std::runtime_error("cannot write " + path);
    auto u32 = [&](uint32_t v) { char b[4] = {char(v), char(v >> 8), char(v >> 16), char(v >> 24)}; f.write(b, 4); };
    auto u16 = [&](uint32_t v) { char b[2] = {char(v), char(v >> 8)}; f.write(b, 2); };
    const uint32_t bytes = uint32_t(x.size() * 2);
    f.write("RIFF", 4); u32(36 + bytes); f.write("WAVEfmt ", 8); u32(16); u16(1); u16(1);
    u32(uint32_t(rate)); u32(uint32_t(rate) * 2); u16(2); u16(16); f.write("data", 4); u32(bytes);
    for (float s : x) u16(uint16_t(int16_t(std::lround(std::max(-1.0f, std::min(1.0f, s)) * 32767))));
}

static int parsePitch(const json& j) { // 60 or "C4" (C4 = 60)
    if (j.is_number()) return j.get<int>();
    const std::string s = j.get<std::string>();
    static const int semis[] = {9, 11, 0, 2, 4, 5, 7};
    size_t i = 1;
    int n = semis[(toupper(s.at(0)) - 'A') % 7];
    if (i < s.size() && s[i] == '#') { ++n; ++i; } else if (i < s.size() && s[i] == 'b') { --n; ++i; }
    return n + 12 * (std::stoi(s.substr(i)) + 1);
}

int main(int argc, char** argv) try {
    std::string score, out, say, dict = RV_DICT_PATH, phonemes;
    int rate = 44100, pitch = 43;
    double bpm = 120;
    bool clean = false, dump = false;
    Controls controls;
    const std::map<std::string, float Controls::*> knobs = {{"--size", &Controls::size}, {"--gender", &Controls::gender},
        {"--brightness", &Controls::brightness}, {"--breath", &Controls::breath}, {"--consonants", &Controls::consonants},
        {"--intonation", &Controls::intonation}, {"--vibrato", &Controls::vibrato}, {"--glide", &Controls::glideMs}};
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        auto next = [&]() -> std::string { if (++i >= argc) throw std::runtime_error(a + " needs a value"); return argv[i]; };
        if (a == "--score") score = next();
        else if (a == "--out") out = next();
        else if (a == "--say") say = next();
        else if (a == "--dict") dict = next();
        else if (a == "--rate") rate = std::stoi(next());
        else if (a == "--pitch") pitch = std::stoi(next());
        else if (a == "--clean") clean = true;
        else if (auto k = knobs.find(a); k != knobs.end()) controls.*(k->second) = std::stof(next());
        else if (a == "--segments") dump = true;
        else if (a == "--phonemes") phonemes = next();
        else throw std::runtime_error("unknown option " + a);
    }
    if ((score.empty() && say.empty() && phonemes.empty()) || (out.empty() && phonemes.empty())) {
        std::cerr << "usage: retrovox-cli (--score file.json | --say \"text\" [--pitch 43]) --out file.wav\n"
                     "                    [--rate 44100] [--clean] [--segments] [--dict cmudict.dict]\n"
                     "                    [--size, --gender, --brightness, --consonants -1..1] [--breath 0..1]\n"
                     "                    [--intonation 0..3] [--vibrato cents] [--glide ms]\n"
                     "       retrovox-cli --phonemes \"text\"\n";
        return 2;
    }
    Lexicon lex;
    if (!lex.loadFile(dict)) throw std::runtime_error("cannot load dictionary " + dict);
    if (!phonemes.empty()) { std::cout << toString(syllabify(lex.pronounce(phonemes))) << "\n"; return 0; }

    VoiceParams v = shape(controls);
    std::vector<Note> notes;
    if (!say.empty()) notes = layoutSpeech(say, lex, bpm, pitch);
    else {
        std::ifstream f(score);
        if (!f) throw std::runtime_error("cannot open " + score);
        const json j = json::parse(f);
        bpm = j.value("bpm", 120.0);
        if (j.contains("voice")) {
            const json& p = j["voice"];
            v.formantShift = p.value("formantShift", v.formantShift);
            v.breath = p.value("breath", v.breath);
            v.tiltHz = p.value("tiltHz", v.tiltHz);
            v.openQuotient = p.value("openQuotient", v.openQuotient);
            v.intonation = p.value("intonation", v.intonation);
            v.consonants = p.value("consonants", v.consonants);
            v.outputGain = p.value("outputGain", v.outputGain);
            v.vintage = p.value("vintage", v.vintage);
        }
        double at = 0;
        for (auto& n : j.at("notes")) {
            Note x;
            x.id = notes.size() + 1;
            x.startPpq = n.value("start", at); // default: straight after the previous note
            x.lengthPpq = n.at("length").get<double>();
            at = x.startPpq + x.lengthPpq;
            x.midiPitch = n.contains("pitch") ? parsePitch(n["pitch"]) : pitch;
            x.lyric = n.value("lyric", "");
            if (x.lyric.empty() && !n.contains("phonemes")) continue; // a rest
            x.mode = n.value("mode", "sing") == "speak" ? NoteMode::Speak : NoteMode::Sing;
            if (n.contains("phonemes")) x.phonemeOverride = parsePhonemes(n["phonemes"].get<std::string>());
            x.pronunciationIndex = n.value("pronunciation", 0);
            x.centsOffset = n.value("cents", 0.0f);
            x.velocity = n.value("velocity", 0.8f);
            x.vibratoDepth = n.value("vibratoDepth", 0.0f);
            x.vibratoRate = n.value("vibratoRate", 5.5f);
            x.glideMs = n.value("glideMs", 0.0f);
            notes.push_back(x);
        }
    }
    if (clean) v.vintage = false;
    const CompiledScore cs = compileScore(notes, lex);
    if (dump)
        for (auto& s : placeSegments(cs, bpm, v)) std::printf("%8.3f %8.3f  %s\n", s.t0, s.t1, phName(s.ph));
    const auto x = renderScore(cs, bpm, v, rate);
    writeWav(out, x, rate);
    float peak = 0;
    for (float s : x) peak = std::max(peak, std::abs(s));
    std::cerr << out << ": " << double(x.size()) / rate << " s, peak " << peak << "\n";
    return 0;
} catch (const std::exception& e) {
    std::cerr << "error: " << e.what() << "\n";
    return 1;
}
