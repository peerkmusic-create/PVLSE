#pragma once
#include "DSP.h"
#include <complex>

namespace peerk {
inline bool isCut(const Band& b) { return b.type == 1 || b.type == 2; }
inline bool usesGain(const Band& b) { return b.type == 0 || b.type == 3 || b.type == 4; }
inline int eqStages(const Band& b) { return isCut(b) ? 1 << std::clamp(b.slope, 0, 2) : 1; }

// One definition drives both the audio filters and the displayed response.
inline Band eqSection(Band b, int section) {
    const int stages = eqStages(b);
    if (isCut(b) && stages > 1) {
        const int order = 2 * stages;
        section = std::clamp(section, 0, stages - 1);
        const double butterworthQ = 1.0 / (2.0 * std::cos(pi * (2 * section + 1) / (2.0 * order)));
        b.q = butterworthQ * std::clamp(b.q / .707, .15, 3.0);
    }
    return b;
}
inline double eqBandMagnitude(const Band& band, double frequency, double sampleRate) {
    if (!band.enabled) return 1.0;
    const auto z = std::exp(std::complex<double>(0, -2 * pi * frequency / sampleRate));
    double magnitude = 1.0;
    for (int i = 0; i < eqStages(band); ++i) {
        Biquad q; q.setup(eqSection(band, i), sampleRate);
        magnitude *= std::abs((q.b0 + q.b1 * z + q.b2 * z * z) /
                              (1.0 + q.a1 * z + q.a2 * z * z));
    }
    return magnitude;
}
inline double eqMagnitude(const Settings& s, double frequency, double sampleRate) {
    double magnitude = 1.0;
    if (s.eqOn) for (const auto& b : s.bands) magnitude *= eqBandMagnitude(b, frequency, sampleRate);
    return magnitude;
}

class Equalizer {
    struct Channel { std::array<std::array<Biquad, 4>, 6> filters; };
    std::array<Channel, 2> channels{};
    std::array<Band, 6> bands{};
    std::array<double, 6> wet{};
    double sr = 48000, step = .004, globalWet = 1.0;
    bool enabled = true;
    static void glide(double& value, double target, double step) {
        value += step * (target - value);
        if (std::abs(value - target) < 1.e-9) value = target;
    }
  public:
    void prepare(double sampleRate, const Settings& s) {
        sr = sampleRate; step = 1 - std::exp(-1 / (sr * .005));
        channels = {}; set(s); reset();
        for (auto& c : channels) for (auto& b : c.filters) for (auto& q : b) q.smoothing = true;
    }
    void set(const Settings& s) {
        bands = s.bands; enabled = s.eqOn;
        for (auto& c : channels) for (int b = 0; b < 6; ++b)
            for (int i = 0; i < 4; ++i) c.filters[b][i].setup(eqSection(bands[b], i), sr);
    }
    void reset() {
        globalWet = enabled ? 1.0 : 0.0;
        for (int b = 0; b < 6; ++b) wet[b] = bands[b].enabled ? 1.0 : 0.0;
        for (auto& c : channels) for (auto& b : c.filters) for (auto& q : b) q.reset();
    }
    std::array<double, 2> process(double left, double right) {
        std::array<double, 2> signal{left, right}, dry = signal;
        glide(globalWet, enabled ? 1.0 : 0.0, step);
        for (int b = 0; b < 6; ++b) {
            glide(wet[b], bands[b].enabled ? 1.0 : 0.0, step);
            for (int c = 0; c < 2; ++c) {
                double filtered = signal[c];
                for (int stage = 0; stage < eqStages(bands[b]); ++stage)
                    filtered = channels[c].filters[b][stage].tick(filtered);
                // Preserve exact dry / fully wet endpoints after a short bypass ramp.
                if (wet[b] == 1.0) signal[c] = filtered;
                else if (wet[b] != 0.0) signal[c] += wet[b] * (filtered - signal[c]);
            }
        }
        if (globalWet == 0.0) return dry;
        if (globalWet != 1.0) for (int c = 0; c < 2; ++c) signal[c] = dry[c] + globalWet * (signal[c] - dry[c]);
        return signal;
    }
};
} // namespace peerk
