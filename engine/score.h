// Notes -> immutable compiled score -> synthesis frame at any song position.
#pragma once
#include "lexicon.h"
#include "phonemes.h"
#include <functional>
#include <string>
#include <vector>

namespace rv {

enum class NoteMode { Sing, Speak };

struct Note {
    uint64_t id = 0;
    double startPpq = 0, lengthPpq = 1; // quarter notes
    int midiPitch = 48;
    float centsOffset = 0;
    NoteMode mode = NoteMode::Sing;
    std::string lyric;                  // word, "+" (next syllable) or "-" (hold vowel)
    std::vector<Phoneme> phonemeOverride;
    int pronunciationIndex = 0;
    float velocity = 0.8f;
    float vibratoDepth = 0;             // cents
    float vibratoRate = 5.5f;           // Hz
    float glideMs = 0;
};

struct VoiceParams {
    float formantShift = 1.0f;
    float gender = 0.0f;       // -1 masculine .. 1 feminine: moves each formant by a different amount
    float breath = 0.0f;       // extra aspiration while voiced
    float whisper = 0.0f;      // 0..1: replaces the voice with breath noise
    float voiceGain = 1.0f;    // level of the voice itself, without breath
    float tiltHz = 1900.0f;    // source low-pass; lower = darker
    float openQuotient = 0.70f;
    float buzz = 0.0f;         // puts back what tiltHz removes, and more above 1
    float intonation = 1.0f;   // Speak mode melody: 0 = monotone
    float consonants = 1.0f;   // consonant length
    float vibrato = 0.0f;      // cents, added to each sung note's own
    float glide = 0.0f;        // seconds, added to each sung note's own
    float outputGain = 1.0f;
    bool vintage = true;       // 11,025 Hz core with linear interpolation; false = 22,050 Hz
};

struct Event {                  // one syllable (or held vowel, or whole word) on one note
    double start = 0, end = 0;  // quarter notes
    float pitch = 48;           // semitones, including cents
    NoteMode mode = NoteMode::Sing;
    float gain = 1, vibDepth = 0, vibRate = 5.5f, glide = 0;
    std::vector<Seg> segs;      // onset | body | coda
    int nOnset = 0, nBody = 0;
    int mainVowel = -1;         // index in segs that takes the extra length
    float onsetDur = 0, codaDur = 0, bodyFixed = 0, bodyVowels = 0; // natural seconds
    std::vector<Phoneme> phones; // what is sung here, for display
    bool cut = false;           // too much text for one note: the rest is not sung
    bool holds = false;         // a "-" note: joined to the previous vowel
    double headCut = 0, tailCut = 0; // quarter notes of the note that lie outside the loop, before start and after end
    // Speak melody
    double phraseStart = 0, phraseEnd = 1;
    float accent = 0;           // semitones
    bool phraseLast = false, question = false;
};

// A section that repeats. While it is on, nothing else is heard. Positions inside it are heard as written, and it
// repeats in both directions from there.
struct Loop {
    double start = 0, end = 0; // quarter notes
    bool on = false;
    static constexpr double kMinLength = 0.125; // a 1/32 note
    bool valid() const { return start >= 0 && end - start >= kMinLength - 1e-9 && end < 1e9; } // false for NaN
    bool active() const { return on && valid(); }
    double position(double ppq) const;  // the place in the song that is heard at a position of the transport
    double enter(double ppq) const { return active() && !(ppq >= start && ppq < end) ? start : ppq; } // where to begin playing
    bool operator==(const Loop& o) const { const std::equal_to<double> eq; return eq(start, o.start) && eq(end, o.end) && on == o.on; }
    bool operator!=(const Loop& o) const { return !(*this == o); }
};

struct CompiledScore {
    std::vector<Event> events; // sorted, not overlapping
    double endPpq = 0;
    Loop loop;                 // if active, `events` holds only the section, three times in a row
};

struct Frame {
    Params p{};
    float f0 = 0; // Hz
};

// Pure function of its arguments; does not allocate or lock.
Frame evalFrame(const CompiledScore&, double ppq, double bpm, const VoiceParams&);

// Where each segment lands, for tests and for drawing phonemes in the UI.
struct Placed { int event; int seg; Ph ph; bool vowel; double t0, t1; };
std::vector<Placed> placeSegments(const CompiledScore&, double bpm, const VoiceParams&);

CompiledScore compileScore(std::vector<Note> notes, const Lexicon&);

// Writes out the repeats, so that the end of each pass leads into the next as if the notes had been copied.
// An inactive loop leaves the score as it is.
CompiledScore withLoop(CompiledScore, const Loop&);

// Lay a sentence out as Speak notes at a natural rate.
std::vector<Note> layoutSpeech(const std::string& text, const Lexicon&, double bpm, int midiPitch, double startPpq = 0);

} // namespace rv
