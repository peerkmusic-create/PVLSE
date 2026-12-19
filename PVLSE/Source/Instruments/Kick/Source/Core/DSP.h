#pragma once
#include "Parameters.h"
namespace peerk
{
struct Biquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    bool smoothing = false;
    double tb0 = 1, tb1 = 0, tb2 = 0, ta1 = 0, ta2 = 0, step = .001;
    void reset()
    {
        z1 = z2 = 0;
        b0 = tb0;
        b1 = tb1;
        b2 = tb2;
        a1 = ta1;
        a2 = ta2;
    }
    double tick(double x)
    {
        if (smoothing)
        {
            b0 += step * (tb0 - b0);
            b1 += step * (tb1 - b1);
            b2 += step * (tb2 - b2);
            a1 += step * (ta1 - a1);
            a2 += step * (ta2 - a2);
        }
        double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
    void setup(Band b, double sr)
    {
        auto old0 = b0, old1 = b1, old2 = b2, olda1 = a1, olda2 = a2;
        step = 1 - exp(-1 / (sr * .005));
        double w = 2 * pi * clamp(b.freq, 10, sr * .45) / sr, c = cos(w), sn = sin(w),
               a = sn / (2 * b.q), A = db(b.gain / 2), a0 = 1 + a;
        if (b.type == 0)
        {
            b0 = 1 + a * A;
            b1 = -2 * c;
            b2 = 1 - a * A;
            a0 = 1 + a / A;
            a1 = -2 * c;
            a2 = 1 - a / A;
        }
        else if (b.type == 1)
        {
            b0 = (1 + c) / 2;
            b1 = -(1 + c);
            b2 = b0;
            a1 = -2 * c;
            a2 = 1 - a;
        }
        else if (b.type == 2)
        {
            b0 = (1 - c) / 2;
            b1 = 1 - c;
            b2 = b0;
            a1 = -2 * c;
            a2 = 1 - a;
        }
        else if (b.type == 5)
        {
            b0 = 1;
            b1 = -2 * c;
            b2 = 1;
            a1 = -2 * c;
            a2 = 1 - a;
        }
        else
        {
            double k = 2 * sqrt(A) * a;
            if (b.type == 3)
            {
                b0 = A * ((A + 1) - (A - 1) * c + k);
                b1 = 2 * A * ((A - 1) - (A + 1) * c);
                b2 = A * ((A + 1) - (A - 1) * c - k);
                a0 = (A + 1) + (A - 1) * c + k;
                a1 = -2 * ((A - 1) + (A + 1) * c);
                a2 = (A + 1) + (A - 1) * c - k;
            }
            else
            {
                b0 = A * ((A + 1) + (A - 1) * c + k);
                b1 = -2 * A * ((A - 1) + (A + 1) * c);
                b2 = A * ((A + 1) + (A - 1) * c - k);
                a0 = (A + 1) - (A - 1) * c + k;
                a1 = 2 * ((A - 1) - (A + 1) * c);
                a2 = (A + 1) - (A - 1) * c - k;
            }
        }
        b0 /= a0;
        b1 /= a0;
        b2 /= a0;
        a1 /= a0;
        a2 /= a0;
        tb0 = b0;
        tb1 = b1;
        tb2 = b2;
        ta1 = a1;
        ta2 = a2;
        if (smoothing)
        {
            b0 = old0;
            b1 = old1;
            b2 = old2;
            a1 = olda1;
            a2 = olda2;
        }
    }
};
inline double blep(double t, double dt)
{
    if (t < dt)
    {
        t /= dt;
        return t + t - t * t - 1;
    }
    if (t > 1 - dt)
    {
        t = (t - 1) / dt;
        return t * t + t + t + 1;
    }
    return 0;
}
inline const std::array<double, 2049> &waveTable()
{
    static const auto t = []()
    {
        std::array<double, 2049> a{};
        for (int i = 0; i <= 2048; ++i)
        {
            double p = 2 * pi * i / 2048;
            a[i] = (sin(p) + .3 * sin(2 * p) + .12 * sin(3 * p)) / 1.42;
        }
        return a;
    }();
    return t;
}
inline double oscillator(int wave, double phase, double dt)
{
    switch (wave)
    {
    case 1:
    { // additive triangle, odd harmonics truncated at Nyquist
        double x = 0;
        for (int h = 1; h <= 31 && h * dt < .48; h += 2)
            x += ((h % 4 == 1) ? 1 : -1) * sin(2 * pi * phase * h) / (h * h);
        return x * 8 / (pi * pi);
    }
    case 2:
        return 2 * phase - 1 - blep(phase, dt);
    case 3:
        return (phase < .5 ? 1 : -1) + blep(phase, dt) - blep(fmod(phase + .5, 1), dt);
    case 4:
    { // original single-cycle table with linear interpolation and harmonic fallback near Nyquist
        if (dt < .15)
        {
            auto &t = waveTable();
            double index = phase * 2048;
            int k = int(index);
            return t[k] + (t[k + 1] - t[k]) * (index - k);
        }
        double v = sin(2 * pi * phase);
        if (dt * 2 < .48)
            v += .3 * sin(4 * pi * phase);
        if (dt * 3 < .48)
            v += .12 * sin(6 * pi * phase);
        return v / 1.42;
    }
    default:
        return sin(2 * pi * phase);
    }
}
struct Distortion
{
    double tape = 0, low = 0, mid = 0, hold = 0;
    int counter = 0;
    double process(double x, int type, double gain, double sr)
    {
        double v = x * gain;
        switch (type)
        {
        case 0:
            return clamp(v, -1, 1);
        case 1:
            return v / (1 + std::abs(v));
        case 2:
            return tanh(v);
        case 3:
            tape += (1 - exp(-2 * pi * 5000 / sr)) * (v - tape);
            return tanh(.8 * v + .2 * tape);
        case 4:
            return (tanh(v + .3) - tanh(.3)) / .92;
        case 5:
            return 2 / pi * asin(sin(v * pi / 2));
        case 6:
            if (++counter >= 4)
            {
                counter = 0;
                hold = std::round(clamp(v, -1, 1) * 63) / 63;
            }
            return hold;
        case 7:
            return std::copysign(1 - exp(-std::abs(v) * 1.7), v);
        case 8:
            return v >= 0 ? tanh(v) : .6 * tanh(v / .6);
        default:
            low += (1 - exp(-2 * pi * 160 / sr)) * (v - low);
            mid += (1 - exp(-2 * pi * 2200 / sr)) * (v - mid);
            return .5 * tanh(low * 1.2) + .35 * tanh((mid - low) * 3) + .15 * tanh((v - mid) * 5);
        }
    }
};
struct Compressor
{
    double detector = 0, gain = 1, reduction = 0;
    double process(double x, const Settings &s, double sr)
    {
        double value = s.detector ? x * x : std::abs(x);
        double a = exp(-1 / (sr * .001 * (value > detector ? s.compAttack : s.compRelease)));
        detector = a * detector + (1 - a) * value;
        double level = toDb(s.detector ? sqrt(detector) : detector), over = level - s.threshold,
               gr = 0;
        if (s.knee > 0 && over > -s.knee / 2 && over < s.knee / 2)
            gr = (1 - 1 / s.ratio) * std::pow(over + s.knee / 2, 2) / (2 * s.knee);
        else if (over >= s.knee / 2)
            gr = (1 - 1 / s.ratio) * over;
        reduction = std::max(0., gr);
        double target = db(-reduction),
               k = exp(-1 / (sr * .001 * (target < gain ? s.compAttack : s.compRelease)));
        gain = k * gain + (1 - k) * target;
        return x * (1 - s.compMix + s.compMix * gain * db(s.makeup));
    }
};
struct Meter
{
    double peak = 0, rms = 0, gainReduction = 0;
};
} // namespace peerk
