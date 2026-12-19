#pragma once
#include "Engine.h"

namespace pae {
// The caller supplies its interactive RNG; no transport state or previous notes
// determine the new motif. The previous loop is used only to reject duplicates.
template<class Random>
Pattern makeAcidPhrase(const Params& p, const Pattern& previous, Random& rng) {
    const int mask = p.scaleEnabled ? resolvedScaleMask(p.scaleMask, p.genScale) : 4095;
    const int tonic = 36 + p.genRoot;
    const int length = clamp(p.length, 1, 64);
    auto pitch = [&](int interval) {
        return nearestScaleNote(tonic + interval, p.genRoot, mask);
    };
    const int third = (mask & (1 << 3)) ? 3 : 4;
    const int tones[] = {0, 0, third, 5, 7, 7, 12};
    auto chordTone = [&] { return pitch(tones[rng.nextInt(7)]); };
    auto chance = [&](float amount) { return rng.nextFloat() < amount; };
    // Two cells form a call and a response. Each has a downbeat and a distinct
    // offbeat shape; the second half of a longer phrase can answer differently.
    constexpr int rhythms[] = {0b0101, 0b1011, 0b1101, 0b0111, 0b1111, 0b1001};
    const int motifSize = chance(.45f) ? 4 : 8;
    const float variation = .13f + .18f * rng.nextFloat();
    Pattern result{};
    for (auto& step : result) step.gate = 0;
    for (int i = 0; i < length; ++i) {
        auto& step = result[i];
        if (i < motifSize) {
            if (i % 4 == 0) {
                const int rhythm = rhythms[rng.nextInt(6)];
                for (int k = 0; k < 4 && i+k < length; ++k)
                    result[i+k].gate = (rhythm >> k) & 1;
            }
            step.note = i == 0 && chance(.62f) ? tonic : chordTone();
        } else {
            step = result[i % motifSize];
            if (i % 4 != 0 && chance(variation)) step.gate = 1 - step.gate;
            if (chance(variation)) step.note = chordTone();
        }
        // A passing tone approaches a nearby degree, never an arbitrary octave.
        if (i % 4 == 3 && chance(.55f)) {
            const int offset = chance(.5f) ? 2 : -2;
            step.note = pitch(clamp(step.note - tonic + offset, 0, 12));
        }
        step.scaleGenerated = p.scaleEnabled != 0;
    }
    auto same = [&](bool reversed) {
        for (int i = 0; i < length; ++i) {
            const auto& a = result[i];
            const auto& b = previous[reversed ? length-1-i : i];
            if (a.gate != b.gate || (a.gate && a.note != b.note)) return false;
        }
        return true;
    };
    if (same(false) || same(true)) {
        // With a one-note custom scale, octaves still give usable alternatives.
        for (int interval : {0, 12, 7, 3, 24}) {
            int alternative = pitch(interval);
            if (alternative != previous[0].note && alternative != previous[length-1].note) {
                result[0].note = alternative;
                break;
            }
        }
    }
    const float accentChance = .18f + .22f*rng.nextFloat();
    const float slideChance = .12f + .20f*rng.nextFloat();
    for (int i = 0; i < length; ++i) {
        auto& step = result[i];
        const auto& next = result[(i+1) % length];
        step.accent = step.gate && chance(accentChance + (i % 4 == 0 ? .25f : 0.f));
        step.slide = step.gate && next.gate && step.note != next.note && chance(slideChance);
    }
    return result;
}
}
