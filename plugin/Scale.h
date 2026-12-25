// The key and scale of the piano roll. They guide the user's hand and never change what is sung.
#pragma once
#include <iterator>
#include <string>

struct Scale {
    struct Kind { const char* name; const char* steps; }; // steps: x for each semitone above the root that is in the scale
    // The names, order and notes of Live 12's own list. Projects store the name, so never rename one.
    static constexpr Kind kKinds[] = {
        {"Major",              "x-x-xx-x-x-x"}, {"Minor",              "x-xx-x-xx-x-"}, {"Dorian",             "x-xx-x-x-xx-"},
        {"Mixolydian",         "x-x-xx-x-xx-"}, {"Lydian",             "x-x-x-xx-x-x"}, {"Phrygian",           "xx-x-x-xx-x-"},
        {"Locrian",            "xx-x-xx-x-x-"}, {"Whole Tone",         "x-x-x-x-x-x-"}, {"Half-whole Dim.",    "xx-xx-xx-xx-"},
        {"Whole-half Dim.",    "x-xx-xx-xx-x"}, {"Minor Blues",        "x--x-xxx--x-"}, {"Minor Pentatonic",   "x--x-x-x--x-"},
        {"Major Pentatonic",   "x-x-x--x-x--"}, {"Harmonic Minor",     "x-xx-x-xx--x"}, {"Harmonic Major",     "x-x-xx-xx--x"},
        {"Dorian #4",          "x-xx--xx-xx-"}, {"Phrygian Dominant",  "xx--xx-xx-x-"}, {"Melodic Minor",      "x-xx-x-x-x-x"},
        {"Lydian Augmented",   "x-x-x-x-xx-x"}, {"Lydian Dominant",    "x-x-x-xx-xx-"}, {"Super Locrian",      "xx-xx-x-x-x-"},
        {"8-Tone Spanish",     "xx-xxxx-x-x-"}, {"Bhairav",            "xx--xx-xx--x"}, {"Hungarian Minor",    "x-xx--xxx--x"},
        {"Hirajoshi",          "x-xx---xx---"}, {"In-Sen",             "xx---x-x--x-"}, {"Iwato",              "xx---xx---x-"},
        {"Kumoi",              "x-xx---x-x--"}, {"Pelog Selisir",      "xx-x---xx---"}, {"Pelog Tembung",      "xx---x-xx---"},
        {"Messiaen 3",         "x-xxx-xxx-xx"}, {"Messiaen 4",         "xxx--xxxx--x"}, {"Messiaen 5",         "xx---xxx---x"},
        {"Messiaen 6",         "x-x-xxx-x-xx"}, {"Messiaen 7",         "xxxx-xxxxx-x"}};
    static constexpr int kCount = int(std::size(kKinds));

    int root = 0;       // 0 = C
    int kind = -1;      // index into kKinds; -1 = no scale
    bool hide = false;  // leave out the rows outside the scale

    bool set() const { return kind >= 0; }
    bool hiding() const { return set() && hide; }
    bool has(int pitch) const { return !set() || kKinds[kind].steps[(pitch - root + 12) % 12] == 'x'; }
    bool isRoot(int pitch) const { return set() && pitch % 12 == root; }
    std::string name() const { return set() ? kKinds[kind].name : ""; }
    static int find(const std::string& name) { for (int i = 0; i < kCount; ++i) if (name == kKinds[i].name) return i; return -1; }

    // `by` notes of the scale up or down. From outside the scale, the first step joins it. -1 = beyond the MIDI range.
    int step(int pitch, int by) const {
        const int way = by < 0 ? -1 : 1;
        for (; by != 0; by -= way) {
            do pitch += way; while (pitch >= 0 && pitch <= 127 && !has(pitch));
            if (pitch < 0 || pitch > 127) return -1;
        }
        return pitch;
    }
    // How many steps lead from one pitch to another, or past as many notes of the scale if `to` is outside it.
    int stepsBetween(int from, int to) const {
        int n = 0;
        for (int p = from; p < to;) n += has(++p);
        for (int p = from; p > to;) n -= has(--p);
        return n;
    }
    int nearest(int pitch) const { // the lower of two equally near
        for (int d = 0; d < 12; ++d) {
            if (pitch - d >= 0 && has(pitch - d)) return pitch - d;
            if (pitch + d <= 127 && has(pitch + d)) return pitch + d;
        }
        return pitch;
    }
    bool operator==(const Scale& o) const { return root == o.root && kind == o.kind && hide == o.hide; }
    bool operator!=(const Scale& o) const { return !(*this == o); }
};
