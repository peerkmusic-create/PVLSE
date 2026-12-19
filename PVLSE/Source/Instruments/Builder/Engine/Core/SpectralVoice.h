#pragma once
#include "Parameters.h"
#include <memory>
namespace peerk {
struct SpectralLayerFrame {
    std::array<float, 2> base{}, change{};
};
struct SpectralKit {
    using LayerData = std::vector<SpectralLayerFrame>;
    std::array<LayerData, 5> layers;
    Settings anchor;
    double rate = 48000;
    double duration() const {
        return layers[0].size() / rate;
    }
};
struct SpectralVoice {
    std::shared_ptr<const SpectralKit> kit;
    std::array<double, 5> cursor{}, grainPhase{};
    double side = 0;
    void reset() {
        cursor.fill(0);
        grainPhase.fill(0);
        side = 0;
    }
    double tick(const Settings &s, double sr, double age, bool releasing, double released, double velocity,
                double frequency, double variation, bool &active) {
        side = 0;
        const auto &original = kit->anchor;
        const double stretch = s.decay / original.decay;
        const double pitch = s.pitch.value(age / (s.pitchTime * .001)) * s.pitchDepth;
        const double basePitch =
            original.pitch.value(age / (original.pitchTime * .001)) * original.pitchDepth;
        const double lfo = s.modDepth * .01 * std::sin(2 * pi * s.modRate * age);
        const double speed =
            kit->rate / sr * (frequency / original.tune) * std::exp2((pitch - basePitch + lfo) / 12.);
        bool solo = false;
        for (auto &layer : s.layers)
            solo |= layer.solo;
        double mid = 0;
        bool finished = true;
        for (int i = 0; i < 5; ++i) {
            const auto &layer = s.layers[i];
            const auto &data = kit->layers[i];
            const double scale = std::max(.001, stretch * layer.length);
            double offset = (s.phase + layer.phase) * kit->rate / std::max(28., frequency);
            const double pos = std::max(0., cursor[i] + offset);
            const double clock = kit->rate / (sr * scale);
            const double tuned = speed * std::exp2(layer.tune / 12.);
            const double period =
                std::clamp(2. * kit->rate / original.tune, kit->rate * .015, kit->rate * .055);
            const double gp = grainPhase[i];
            cursor[i] += clock;
            grainPhase[i] += (tuned - clock) / period;
            grainPhase[i] -= std::floor(grainPhase[i]);
            if (pos >= data.size())
                continue;
            finished = false;
            if (layer.mute || (solo && !layer.solo) || layer.gain <= 0)
                continue;
            const size_t a = (size_t)pos, b = std::min(data.size() - 1, a + 1);
            const double local = pos / std::max<size_t>(1, data.size() - 1);
            const double ref = original.amp.value(local);
            const double env = s.amp.value(local);
            double gain = std::exp2(std::clamp((env - ref) * 3.5, -9., 4.));
            if (env == 0 && ref > .005)
                gain = 0;
            gain *= std::exp(-std::max(-2., layer.curve) * local * 2.);
            const double fade = std::max(s.attack, layer.attack) - .1;
            if (fade > .001)
                gain *= std::min(1., age / (fade * .001));
            if (!s.oneShot)
                gain *= 1 + s.sustain * local;
            gain *= layer.gain / .78;
            if (i == 0)
                gain *= s.sub / .78;
            if (i == 3)
                gain *= s.transient / .78;
            if (releasing)
                gain *= std::max(0., 1. - released / (s.release * .001));
            const double f = pos - a;
            const bool stretchGrains = std::abs(tuned - clock) > 1.e-5 || (gp > 1.e-6 && gp < .999999);
            for (int ch = 0; ch < 2; ch++) {
                auto read = [&](double index) {
                    if (index < 0 || index >= data.size())
                        return 0.;
                    size_t lo = (size_t)index, hi = std::min(data.size() - 1, lo + 1);
                    double u = data[lo].base[ch] + variation * data[lo].change[ch];
                    double v = data[hi].base[ch] + variation * data[hi].change[ch];
                    return u + (index - lo) * (v - u);
                };
                double sample;
                if (!stretchGrains) {
                    const auto &aa = data[a];
                    const auto &bb = data[b];
                    double u = aa.base[ch] + variation * aa.change[ch],
                           v = bb.base[ch] + variation * bb.change[ch];
                    sample = u + f * (v - u);
                } else {
                    // Two phase-aligned grains move independently of the timeline that sets the decay.
                    double aPhase = gp < .5 ? gp : gp - 1.;
                    double bPhase = gp - .5;
                    double w = .5 + .5 * std::cos(2 * pi * gp);
                    sample = w * read(pos + aPhase * period) + (1 - w) * read(pos + bPhase * period);
                }
                if (i == 1 && s.wave != 0) {
                    const double fold = s.wave == 1   ? sample * std::abs(sample)
                                        : s.wave == 2 ? std::sin(2.4 * sample)
                                        : s.wave == 3 ? std::tanh(3.8 * sample)
                                                      : std::sin(4.4 * sample) * .85;
                    sample = .28 * sample + .72 * fold;
                }
                if (layer.drive > .001)
                    sample = std::tanh(sample * db(layer.drive)) / std::tanh(db(layer.drive));
                if (ch == 0)
                    mid += sample * gain;
                else
                    side += sample * gain;
            }
        }
        if (finished || (releasing && released >= s.release * .001))
            active = false;
        side *= velocity;
        return mid * velocity;
    }
};
} // namespace peerk
