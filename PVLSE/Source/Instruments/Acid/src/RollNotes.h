#pragma once
#include "Engine.h"

namespace pae::roll {
constexpr int base = 48;
constexpr int octave(int midi) { return midi / 12 - base / 12; }
constexpr int pitch(int key, int oct) { return base + key + oct * 12; }
inline int start(const Pattern& pat, int i) {
    while (i > 0 && pat[i].gate == 2) --i;
    return i;
}
inline int end(const Pattern& pat, int i, int length) {
    int j = i + 1;
    while (j < length && pat[j].gate == 2) ++j;
    return j;
}
inline void erase(Pattern& pat, int i, int length) {
    const auto stop = end(pat, i, length);
    for (; i < stop; ++i) pat[i].gate = 0;
}
inline void transpose(Pattern& pat, int i, int length, int delta) {
    i = start(pat, i);
    const int old = pat[i].note;
    const int midi = pitch(old % 12, clamp(octave(old) + delta, -4, 4));
    for (int j=i, stop=end(pat,i,length); j<stop; ++j) pat[j].note = midi;
}
inline void resize(Pattern& pat, int i, int last, int length) {
    int originalEnd = end(pat, i, length);
    int targetEnd = clamp(last + 1, i + 1, length);
    for (int j=targetEnd; j<originalEnd; ++j) pat[j].gate=0;
    for (int j=originalEnd; j<targetEnd && !pat[j].gate; ++j) {
        pat[j].gate=2;
        pat[j].note=pat[i].note;
    }
}
}
