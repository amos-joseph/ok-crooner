# Retro Speech/Singing VST: Findings and Build Plan

> **All four milestones are done, and 1.1.0 is released. Start with [HANDOFF-M4.md](HANDOFF-M4.md)**. It and [HANDOFF-M3.md](HANDOFF-M3.md) record what has changed since this plan was written.

Original handoff for a build agent, written 2026-12-23 before any code existed.

Status labels used below:

- **[User]**: the user asked for this.
- **[Proposed]**: a recommendation. Follow it unless the user says otherwise or you find a good reason not to.
- **[Verified]**: checked against the source repository or site on 2026-12-23.
- **[Unverified]**: from general knowledge. Check it before relying on it.

## 1. What to build

A VST plugin that speaks and sings typed words in a robotic voice like Apple's vintage "Fred".

- **[User]** The voice is in the style of Fred.
- **[User]** The user types words, places them on a piano roll, and the plugin speaks or sings them.
- **[Proposed]** The piano roll is built into the plugin, so each word stays attached to its note. The alternative, taking notes from the DAW's piano roll, can come later as a live mode.

**Version 1 is done when** the user can load the plugin in their DAW on Windows, draw notes, type words on them, switch notes between Sing and Speak, press play in the DAW and hear intelligible words in time and in tune, then save and reopen the project with everything intact.

**Not in version 1:** multiple simultaneous voices, languages other than English, neural voices, live MIDI input, macOS builds, ARA.

### Questions for the user

None of these block milestone 1.

| Question | Default until answered | Needed by |
|---|---|---|
| Is the built-in piano roll right? | Yes | M3 |
| Which DAW do they use? | Test in the JUCE AudioPluginHost, then REAPER | M2 |
| Will it be sold or closed-source? | Keep all dependencies compatible with closed-source | M2 |
| Can they supply recordings of Fred to compare against? | Tune by ear from public descriptions and demos | M1 tuning |
| Product name? | **OK Crooner** (chosen 2026-12-24; `RetroVox` was the working name); do not use "Fred", "MacinTalk" or "Apple" in the name | Release |

### Decisions made with the user, 2026-12-23

- Open source under AGPLv3. The user releases it; it is mainly for their own music.
- Fred-inspired: intelligibility first, then tuning, then resemblance. Singing and speaking matter equally.
- Ableton Live, Arrangement View, VST3. Clip-triggered lyrics wait for the live MIDI mode.
- Built-in piano roll, one voice per instance, simple MIDI melody import in M3.
- Notes jump straight to pitch by default. Clarity is tuned for MIDI 36 to 76.
- The user runs a Windows build script that we provide from M2 on.
- No plugin work until the user approves the voice. Final name to be settled before M2.
- Commit locally; push to GitHub only when asked.

## 2. Findings

### Engine choice

Fred is a rule-based robotic voice, so use **formant (Klatt) synthesis**. Neural engines such as Piper and Kokoro sound too human and offer less direct control of pitch and phonemes.

| Project | License | Verdict |
|---|---|---|
| [SoLoud speech module](https://github.com/jarikomppa/soloud/tree/master/src/audiosource/speech) | Public domain/CC0 for the synth, zlib for its `soloud_speech.*` wrapper **[Verified]** | **Use its phoneme data** as a starting point. Do not use the synth as is; see below |
| [chdh/klatt-syn](https://github.com/chdh/klatt-syn) | MIT, TypeScript **[Verified]** | **Use as the design reference** for the cascade/parallel synth. Its README links Klatt's 1980 and 1990 papers |
| [CMUdict](https://github.com/cmusphinx/cmudict) | BSD-style; binaries must include the notice **[Verified]** | **Use for pronunciation.** 135,166 entries, 39 phonemes, 3.6 MB as text |
| [Flite](https://github.com/festvox/flite) | BSD-style **[Verified]** | **Use only its letter-to-sound model** (`lang/cmulex/cmu_lts_*`) for words not in CMUdict. Its voices are built from recordings and are wrong for this |
| [eSpeak NG](https://github.com/espeak-ng/espeak-ng) | GPLv3, active **[Verified]** | Rejected: GPL, and designed around whole phrases |
| [NV Speech Player](https://github.com/nvaccess/NVSpeechPlayer) | GPLv2, archived **[Verified]** | Rejected: GPL and unmaintained |
| [SAM](https://github.com/s-macke/SAM) | None; the author calls it abandonware and says they cannot license it **[Verified]** | Rejected: do not copy code or tables |
| [DECtalk](https://github.com/dectalk/dectalk) | Proprietary; its license file requires written permission from FONIX **[Verified]** | Rejected: do not copy code or tables |

Revisions inspected: SoLoud `e82fd32c`, CMUdict `74790861`. Pin these.

### Why SoLoud's synth needs replacing

These come from reading `klatt.cpp`, `klatt.h` and `soloud_speech.cpp` **[Verified]**:

1. **Pitch is too coarse for singing.** The pitch period is a whole number of samples at 44.1 kHz (4 x 11,025). Rounding error can reach about 9 cents at 440 Hz and 17 cents at 880 Hz. Use a fractional phase accumulator.
2. **Parallel branch only.** The cascade branch was removed. A cascade branch for vowels generally gives more natural formant balance.
3. **Crude voice source.** The glottal pulse was replaced with basic waveforms that have a hard-coded 200-step cycle, unrelated to pitch.
4. **Notes have a maximum length.** Durations are stored in one byte of 10 ms frames, so nothing over 2.55 s fits.
5. **State resets on every audio callback.** `getAudio` calls `init`, which zeroes the pitch phase and filter history values. Do not copy this pattern.
6. **Fixed at 11,025 Hz, 16-bit.** Write the new core in float with a configurable rate.
7. **British vowels.** The "ER" vowel has F3 at 2500 Hz, with no American R color. The "R" consonant has F3 at 1600 Hz, which is a useful starting value for an American ER.

Worth keeping: the `Elements.def` table (formants, bandwidths, amplitudes, durations and transition rules per phoneme), and its rank-based blending, in which the higher-ranked of two neighboring sounds shapes the transition.

### Plugin framework

**[Proposed] JUCE 9**, pinned to tag `9.0.7` (latest release when checked).

- Dual-licensed: AGPLv3 or commercial. The commercial Starter tier is free up to $20,000 annual revenue or funding, then Indie is $40/month or $800 once **[Verified]**. The user must accept the license themselves.
- Needs CMake 3.22+ and C++17 **[Verified]**.
- [iPlug2](https://github.com/iPlug2/iPlug2) is the fallback if the user wants no revenue limit. It is zlib-style **[Verified]**, but expect more UI work.
- Steinberg's VST3 SDK is now MIT **[Verified]**.

### The user's machine **[Verified]**

- Windows 11, Visual Studio 18 Community, MSVC 14.52 and Git are installed.
- CMake 4.3.1 and Ninja come with Visual Studio but are **not on PATH**. Use a Developer PowerShell, or call CMake directly:
  `C:\Program Files\Microsoft Visual Studio\18\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe`
- No compile has been tried yet.

## 3. Architecture

```
typed words -> pronunciation -> syllables -> notes (saved in the project)
                                               |
                                        score compiler        (message/background thread)
                                               |
                                      immutable compiled score
                                               |  atomic hand-off
DAW transport -> frame at song position -> Klatt core -> resampler -> output   (audio thread)
```

Keep `engine/` free of JUCE, so it can be built and tested from the command line.

```
engine/    klatt core, phoneme table, pronunciation, syllables, score compiler
cli/       words + notes -> WAV
plugin/    JUCE processor, state, parameters
ui/        piano roll and controls
data/      CMUdict source and the script that packs it
tests/
third_party/  pinned sources and their license files
```

### Data model

```cpp
enum class NoteMode { Sing, Speak };

struct Note {
    uint64_t id;
    double   startPpq, lengthPpq;   // quarter notes, so they follow tempo
    int      midiPitch;
    float    centsOffset;
    NoteMode mode;
    std::string lyric;              // word, "+" or "-"
    std::vector<Phoneme> phonemeOverride;  // empty = use the dictionary
    int      pronunciationIndex;    // CMUdict alternates, e.g. "read"
    float    velocity, vibratoDepth, vibratoRate, glideMs;
};
```

Lyric rules:

- A word on one note puts all its syllables in that note.
- `+` on the following note takes the word's next syllable.
- `-` on the following note continues the current vowel at the new pitch.
- A **Split into syllables** command turns one word-note into several.
- Pasting a line of text assigns its words to the selected notes in order.

Notes do not overlap in version 1. If the user overlaps two, shorten the earlier one.

### Pronunciation

1. Normalize case and punctuation; expand numbers.
2. Use the phoneme override if there is one, then CMUdict, then the Flite letter-to-sound model.
3. Split into syllables. CMUdict does not mark boundaries, so give each vowel its own syllable and assign consonants between vowels to the later syllable where that forms a legal English onset (maximal onset).
4. Keep stress marks (0, 1, 2). Speak mode needs them.

Expected results **[Verified dictionary entries]**: `hello` = `HH AH0 | L OW1`; `world` = `W ER1 L D`; `computer` = `K AH0 M | P Y UW1 | T ER0`.

Starting map from CMUdict phonemes to SoLoud's symbols:

| Group | Mapping (CMUdict = SoLoud) |
|---|---|
| Vowels | AA=A, AE=&, AH=V (unstressed AH=@), AO=O, EH=e, ER=3 (retune for American R), IH=I, IY=i, UH=U, UW=u |
| Diphthongs | AW=aU, AY=aI, EY=eI, OW=oU, OY=oI |
| Stops, affricates | B=b, D=d, G=g, K=k, P=p, T=t, CH=tS, JH=dZ |
| Fricatives | DH=D, F=f, HH=h, S=s, SH=S, TH=T, V=v, Z=z, ZH=Z |
| Others | L=l, M=m, N=n, NG=N, R=r, W=w, Y=j |

### Timing

- **The vowel starts on the note's start.** Consonants before it are placed earlier, borrowing time from the previous note or from silence.
- **Vowels stretch; consonants keep roughly their natural length.** Ending consonants fit inside the end of the note.
- For a diphthong, hold the first vowel and glide to the second near the end.
- If a note is too short, shorten the vowel to a minimum first, then compress consonants proportionally. Never drop a phoneme silently.
- Consonant lengths are in seconds and notes are in quarter notes. Convert using the current tempo at each control frame.
- If playback starts at a note whose opening consonants fall before the start point, those consonants are cut off. Accept this in version 1 and document it.

### Pitch

- **Sing:** lock to the note, plus optional glide, vibrato and cents offset. All must be adjustable to zero.
- **Speak:** treat the note as the base pitch, then add a phrase-level fall, small rises on stressed syllables, and a final fall or a rise for `?`. An **Intonation** control scales this from flat to exaggerated.

### Synth core

- Cascade branch for vowels and other voiced sounds; parallel branch for fricatives and stop bursts.
- Glottal pulse (for example, a KLGLOTT88-style source) with fractional phase, anti-aliased or oversampled, with spectral tilt and breathiness controls.
- Update parameters about every 5 ms and interpolate between updates. SoLoud uses 10 ms steps.
- Run at an internal 22,050 Hz, with an 11,025 Hz "lo-fi" option, and resample to the host rate. Correction: Fred is synthesized at 11,025 Hz and linearly interpolated to 22,050 Hz **[Verified from recordings]**, so the 11,025 Hz mode is the default. See `docs/voice-notes.md`.
- Scale or limit formants so they stay below the internal Nyquist frequency. At high pitches, stop F1 falling below the fundamental.

### Real-time rules

- The audio thread must not allocate, lock, log, do file access or run dictionary lookups.
- Compile an edited score on another thread, then swap it in atomically. Free the old score off the audio thread.
- Make the frame calculation a pure function of the compiled score, song position and tempo. Only the oscillator, filters and resampler hold state. This makes seeking and looping straightforward.
- On a seek or loop, fade briefly and reset the state to avoid a click.
- Seed noise from the song position so repeated bounces match.
- Report resampler latency to the host.
- Keep no mutable global state: several instances must run at once.
- If the host gives no playhead position, stay silent when stopped and use the plugin's own preview transport.

## 4. Milestones

Do them in order. Commit at the end of each.

### M1: Voice prototype (highest risk)

Build `engine/` and a command-line tool:

```
retrovox-cli --score demo.json --out demo.wav
```

Produce three WAVs for the user:

1. Speaking: "Hello, I am a computer. It sure is great to get out of that bag."
2. Singing: "hello world" over at least four notes.
3. One word on a long note (over 3 seconds) and on a very short note (under 150 ms).

Acceptance:

- [ ] All 39 CMUdict phonemes render without NaNs, clipping or clicks.
- [ ] Sustained sung notes measure within 3 cents of target from MIDI 36 to 76, with vibrato and glide off.
- [ ] Vowel onsets land within 5 ms of note starts.
- [ ] The same score renders identically twice.
- [ ] Tests cover dictionary lookup, syllables, timing and pitch.
- [ ] **The user has listened and approved the voice.** Stop here for this. Automated checks cannot judge intelligibility or resemblance.

### M2: Minimal plugin

VST3 and standalone builds playing a hard-coded score in time with the host.

- [ ] Passes [pluginval](https://github.com/Tracktion/pluginval) at strictness 5 or higher.
- [ ] Play, stop, seek, loop and tempo changes work.
- [ ] Correct at 44.1, 48 and 96 kHz with buffers from 32 to 2048 samples.
- [ ] Two instances play different scores at once.
- [ ] Offline bounce matches real-time playback, allowing for floating-point tolerance.

### M3: Piano roll

- [ ] Draw, select, move, resize, delete, copy and paste notes, with snap and zoom.
- [ ] Type a lyric on a note; Tab moves to the next note.
- [ ] `+`, `-`, split and paste-a-line work.
- [ ] Phonemes are shown under each note and can be edited; alternate pronunciations can be chosen.
- [ ] Sing/Speak can be switched per note or for a selection.
- [ ] Undo and redo cover every edit.
- [ ] The playhead follows the host, and editing during playback causes no dropouts.
- [ ] Saving and reopening the project restores everything. State is versioned.

### M4: Voice controls and release

- [ ] Automatable controls: formant shift, breathiness, spectral tilt, intonation, vibrato, glide, consonant length, lo-fi and output level.
- [ ] Presets, including the default Fred-style voice.
- [ ] A third-party notices file covering CMUdict, Flite, JUCE and anything else shipped.
- [ ] Tested in the user's DAW.
- [ ] Short user guide.

Later: live MIDI mode (each note takes the next syllable), WAV/MIDI export, macOS and AU, harmonies.

## 5. Tuning toward Fred

Use these as listening targets, not measured facts **[Unverified]**:

- Adult male, low and fairly narrow pitch range, with predictable sentence melody.
- Buzzy, very regular voicing: no random jitter and little breathiness by default.
- Clear, slightly clipped consonants and quick formant transitions.
- Limited high-frequency content.

Work in this order: vowel formants, voice source and tilt, consonant bursts and noise, transition speed, durations, then intonation. Compare spectrograms and listen at matched loudness. Change one group at a time.

On a Mac, a reference can usually be made with `say -v Fred -o fred.aiff "text"`. The user is on Windows, so ask them for a recording. Use references for comparison only: do not ship them, and do not extract Apple's code or data. Check Apple's license terms first. This is not legal advice.

## 6. Main risks

| Risk | Response |
|---|---|
| The voice is unintelligible or not Fred-like | M1 comes first, with user approval before any plugin work |
| Stops and fricatives sound weak | Budget most of the tuning time here; test with minimal pairs such as pat/bat and sip/ship |
| High notes lose vowel identity | Raise F1 to follow pitch; tell the user the useful range |
| Dense consonants on short notes | Use the compression rules above and test with "strengths" |
| License contamination | Take no code or tables from eSpeak NG, NV Speech Player, SAM or DECtalk |

## 7. First steps for the build agent

1. Read this file and ask the user where the project folder should go.
2. Create the repository, pin dependencies and confirm that a trivial CMake target builds.
3. Render one steady vowel at a fixed pitch and check its tuning.
4. Add all vowels, then "hello world", then the remaining phonemes.
5. Complete the M1 checklist and give the user the WAVs before starting M2.
