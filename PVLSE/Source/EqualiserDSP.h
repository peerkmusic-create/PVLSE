#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <complex>

namespace pvlseEq {
constexpr double pi = 3.14159265358979323846;
enum Shape { bell, highPass12, highPass48, lowShelf, notch, highShelf, lowPass12, lowPass48 };
inline bool hasGain(int shape) { return shape == bell || shape == lowShelf || shape == highShelf; }
struct Band {
    int shape = bell;
    bool enabled = true;
    double hz = 1000, gain = 0, q = 0.707;
    bool operator==(const Band&) const = default;
};

struct Coeff {
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
    double magnitude(std::complex<double> z) const {
        return std::abs((b0 + z * (b1 + z * b2)) / (1.0 + z * (a1 + z * a2)));
    }
};
struct Design {
    std::array<Coeff, 4> stage {};
    int count = 0;
    double magnitude(std::complex<double> z) const {
        double g = 1;
        for (int i = 0; i < count; ++i) g *= stage[i].magnitude(z);
        return g;
    }
};
inline Design design(Band band, double rate) {
    Design d;
    if (!band.enabled || (hasGain(band.shape) && std::abs(band.gain) < 1.e-7)) return d;
    const auto angle = 2 * pi * std::clamp(band.hz, 1., rate * .495) / rate;
    const auto co = std::cos(angle), si = std::sin(angle);
    const auto A = std::pow(10., band.gain / 40.);
    const auto q = std::clamp(band.q, .1, 24.);
    d.count = (band.shape == highPass48 || band.shape == lowPass48) ? 4 : 1;
    for (int i = 0; i < d.count; ++i) {
        // Eighth-order Butterworth poles. Adjust the last pair for user resonance.
        double stageQ = d.count == 1 ? q : .5 / std::cos((2 * i + 1) * pi / 16.);
        if (d.count == 4 && i == 3) stageQ *= q * std::sqrt(2.);
        const auto alpha = si / (2 * stageQ);
        double b0 = 1, b1 = -2 * co, b2 = 1, a0 = 1 + alpha, a1 = b1, a2 = 1 - alpha;
        switch (band.shape) {
            case highPass12: case highPass48:
                b0 = b2 = (1 + co) * .5; b1 = -2 * b0; break;
            case lowPass12: case lowPass48:
                b0 = b2 = (1 - co) * .5; b1 = 2 * b0; break;
            case notch: break;
            case lowShelf: case highShelf: {
                const double sign = band.shape == highShelf ? 1 : -1;
                const double slope = 2 * std::sqrt(A) * alpha;
                b0 = A * ((A+1) + sign*(A-1)*co + slope);
                b1 = -2*A * ((A+1)*co + sign*(A-1));
                b2 = A * ((A+1) + sign*(A-1)*co - slope);
                a0 = (A+1) - sign*(A-1)*co + slope;
                a1 = -2 * ((A+1)*co - sign*(A-1));
                a2 = (A+1) - sign*(A-1)*co - slope;
                break;
            }
            default:
                b0 = 1 + alpha*A; b2 = 1 - alpha*A; a0 = 1 + alpha/A; a2 = 1 - alpha/A;
        }
        d.stage[i] = {b0/a0, b1/a0, b2/a0, a1/a0, a2/a0};
    }
    return d;
}
struct History {
    double x1 = 0, x2 = 0, y1 = 0, y2 = 0;
    double tick(double x, const Coeff& c) {
        const double y = x*c.b0 + x1*c.b1 + x2*c.b2 - y1*c.a1 - y2*c.a2;
        x2=x1; x1=x; y2=y1; y1=y;
        return y;
    }
};
struct Cascade {
    Design curve;
    std::array<History,4> history {};
    double tick(double x) {
        for (int i=0; i<curve.count; ++i) x=history[i].tick(x,curve.stage[i]);
        return x;
    }
};
struct Voice {
    Band last;
    Cascade current, old;
    int remaining = 0, fade = 1;
    bool ready = false;
    void configure(const Band& band, double rate) {
        if (ready && band == last) return;
        old = current;
        if (!ready || last.shape != band.shape || last.enabled != band.enabled) current = {};
        current.curve = design(band,rate);
        fade = std::max(1,int(rate * .004));
        remaining = ready ? fade : 0;
        last = band; ready = true;
    }
    double tick(double x) {
        const auto next = current.tick(x);
        if (!remaining) return next;
        const auto previous = old.tick(x);
        return next + (previous-next) * (double(remaining--)/fade);
    }
};
}
