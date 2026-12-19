#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
namespace peerk {
struct HarmonicFrame {
    float pitch, energy, mid, air;
    std::array<int16_t, 128> cycle;
    double sample(double phase) const {
        double x = phase * cycle.size();
        int i = int(x) & 127;
        return (cycle[i] + (x - std::floor(x)) * (int(cycle[(i + 1) & 127]) - cycle[i])) / 11000.;
    }
};
struct HarmonicShape {
    float duration;
    std::array<HarmonicFrame, 32> frames;
};
struct HarmonicMorph {
    const HarmonicShape *body = nullptr, *colour = nullptr, *attack = nullptr;
    double mix = 0;
    struct Position {
        int a, b;
        double mix;
    };
    static Position position(double fraction) {
        double x = std::sqrt(std::clamp(fraction, 0., 1.)) * 31.;
        int i = int(x);
        return {i, std::min(i + 1, 31), x - i};
    }
    static double blend(double a, double b, double mix) {
        return a + (b - a) * mix;
    }
    double oscillator(Position t, double phase) const {
        auto wave = [&](const HarmonicShape &shape) {
            return blend(shape.frames[t.a].sample(phase), shape.frames[t.b].sample(phase), t.mix);
        };
        return blend(wave(*body), wave(*colour), mix);
    }
    static double level(const HarmonicShape &s, Position t, float HarmonicFrame::*v) {
        return blend(s.frames[t.a].*v, s.frames[t.b].*v, t.mix);
    }
};
} // namespace peerk
