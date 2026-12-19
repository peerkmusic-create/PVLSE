#pragma once
#include "Model.h"
namespace pk {
inline float amp(double d) {
    return (float)std::pow(10., d / 20);
}
inline float coeff(double hz, double sr) {
    return float(1 - std::exp(-2. * juce::MathConstants<double>::pi * hz / sr));
}
inline float damp(float x, float &st, float k) {
    st += k * (x - st);
    return st;
}
struct ChainSpec {
    bool on = false;
    float gain = 0, colour = .4f, space = .4f, drive = .2f;
    int mode = 0, n = 0;
    std::array<int, 12> nodes{};
    void read(Tree t) {
        on = val(t, "on");
        gain = amp(val(t, "volume", -7));
        colour = val(t, "tone", .4);
        space = val(t, "space", .4);
        drive = val(t, "drive", .2);
        mode = (int)val(t, "mode");
        n = 0;
        for (auto s : StringArray::fromTokens(str(t, "order", "0,1,2,3"), ",", ""))
            if (n < 12)
                nodes[n++] = jlimit(0, 3, s.getIntValue());
    }
};
struct BlendSpec {
    std::array<ChainSpec, 3> c;
    float wet, dry, width, ceiling, inputGain, phase, colour, power, cut, mono, duck[3];
    bool hard, clip, bypass, linear, multi;
    float split1, split2;
    void read(Tree t) {
        for (int i = 0; i < 3; i++)
            c[i].read(chains(t).getChild(i));
        auto b = blend(t);
        bypass = val(b, "bypass");
        linear = val(b, "linear");
        multi = val(b, "multi", 1);
        split1 = val(b, "split1", 135);
        split2 = val(b, "split2", 1100);
        wet = amp(val(b, "wet", -4));
        dry = amp(val(b, "dry"));
        width = val(b, "width", 1);
        ceiling = amp(val(b, "clip", -.6));
        inputGain = amp(val(b, "pregain"));
        phase = val(b, "phase");
        colour = amp(val(b, "tone"));
        power = val(b, "curve", 1);
        cut = val(b, "cut", 720);
        mono = val(b, "mono", 130);
        hard = val(b, "hard");
        clip = val(b, "clipOn", 1);
        duck[0] = val(b, "low", 95);
        duck[1] = val(b, "mid", 48);
        duck[2] = val(b, "high", 12);
    }
};
struct Delay {
    std::vector<float> data;
    int p = 0;
    float low = 0;
    void prepare(double sr) {
        data.assign((size_t)std::ceil(sr * .32) + 16, 0.f);
        p = 0;
        low = 0;
    }
    float tap(int delay) const {
        int n = p - delay;
        if (n < 0)
            n += (int)data.size();
        return data[(size_t)n];
    }
    void write(float x) {
        data[(size_t)p] = x;
        if (++p == (int)data.size())
            p = 0;
    }
};
struct RumbleGraph {
    static constexpr int H = 128, N = H * 2 + 1;
    struct Channel {
        std::array<float, N> hist{};
        Delay a, b;
        float tone = 0, hp = 0, splitL = 0, splitH = 0, filter = 0, ap = 0;
    };
    struct Lane {
        Channel side[2];
        peerk::StereoControl stereo;
    };
    std::array<Lane, 3> lanes;
    std::array<float, N> firL{}, firH{};
    std::array<Stereo, N> dryHistory{};
    int historyPos = 0;
    BlendSpec spec{};
    double rate = 48000;
    float highCut = .1f, lowSplit = .02f, highSplit = .13f, rot = 0, elapsed = 20;
    int timeA[3][2]{}, timeB[3][2]{};
    float kTone[3]{}, feedback[3]{}, drv[3]{};
    void prepare(double sr) {
        rate = sr;
        elapsed = 20;
        historyPos = 0;
        dryHistory.fill({});
        for (auto &l : lanes) {
            for (auto &a : l.side) {
                a = {};
                a.a.prepare(sr);
                a.b.prepare(sr);
            }
            l.stereo.prepare(sr, false, 0);
        }
    }
    void configure(const BlendSpec &s) {
        if (s.linear && (!spec.linear || spec.split1 != s.split1 || spec.split2 != s.split2)) {
            auto design = [&](auto &h, float hz) {
                double fc = hz / rate, norm = 0;
                for (int j = 0; j < N; j++) {
                    int k = j - H;
                    double win = .42 + .5 * std::cos(MathConstants<double>::pi * k / H) +
                                 .08 * std::cos(2 * MathConstants<double>::pi * k / H);
                    norm += (h[j] = win * (k ? std::sin(2 * MathConstants<double>::pi * k * fc) /
                                                   (MathConstants<double>::pi * k)
                                             : 2 * fc));
                }
                for (auto &x : h)
                    x /= norm;
            };
            design(firL, s.split1);
            design(firH, s.split2);
        }
        spec = s;
        highCut = coeff(s.cut, rate);
        lowSplit = coeff(s.split1, rate);
        highSplit = coeff(s.split2, rate);
        float tangent = std::tan(float(MathConstants<double>::pi * 72 / rate));
        rot = (1 - tangent) / (1 + tangent);
        for (int i = 0; i < 3; i++) {
            auto &c = s.c[i];
            lanes[i].stereo.set(false, s.mono);
            kTone[i] = coeff(100 + std::pow(c.colour, 2.f) * 4200, rate);
            feedback[i] = .25f + c.space * .55f;
            drv[i] = 1 + c.drive * 9;
            for (int ch = 0; ch < 2; ch++) {
                timeA[i][ch] = int(rate * (.013 + .011 * i + .057 * c.space + .0031 * ch));
                timeB[i][ch] = int(rate * (.025 + .007 * i + .073 * c.space + .0022 * ch));
            }
        }
    }
    void trigger() {
        elapsed = 0;
    }
    struct Frame {
        Stereo punch{}, tail{}, mix{};
        std::array<Stereo, 3> stems{};
    };
    Frame tick(Stereo in, Stereo supplied = {0, 0}) {
        Frame f;
        dryHistory[historyPos] = in;
        auto dryIn = spec.linear ? dryHistory[(historyPos + N - H) % N] : in;
        float envelopeAge = std::max(0.f, elapsed - (spec.linear ? float(H / rate) : 0.f));
        float env[3];
        for (int j = 0; j < 3; j++) {
            float x = spec.duck[j] > 0 ? jlimit(0.f, 1.f, envelopeAge * 1000.f / spec.duck[j]) : 1.f;
            env[j] = spec.power == 1 ? x : std::pow(x, spec.power);
        }
        for (int i = 0; i < 3; i++) {
            auto &c = spec.c[i];
            if (!c.on && i != 0)
                continue;
            Stereo z{};
            for (int ch = 0; ch < 2; ch++) {
                auto &a = lanes[i].side[ch];
                float x = c.on ? in[ch] : 0;
                if (c.on)
                    for (int j = 0; j < c.n; j++) {
                        switch (c.nodes[j]) {
                        case 0: {
                            float early = a.a.tap(timeA[i][ch]), late = a.b.tap(timeB[i][ch]);
                            float reflection = .59f * early + .41f * late;
                            a.a.write(x + feedback[i] * late);
                            a.b.write(x * .76f + feedback[i] * early);
                            x = reflection;
                            break;
                        }
                        case 1:
                            x = damp(x, a.tone, kTone[i]);
                            x -= damp(x, a.hp, .0024f * 48000.f / (float)rate) * .7f;
                            break;
                        case 2: {
                            float v = x * drv[i];
                            x = c.mode == 1   ? jlimit(-1.f, 1.f, v)
                                : c.mode == 2 ? std::sin(jlimit(-3.1f, 3.1f, v))
                                              : std::tanh(v);
                            break;
                        }
                        case 3:
                            x *= .72f +
                                 .28f * std::sin(float(2 * MathConstants<double>::pi * elapsed * (4 + i)));
                            break;
                        }
                    }
                x = x * c.gain + (i == 0 ? supplied[ch] : 0.f);
                float lp = damp(x, a.splitL, lowSplit), hiCut = damp(x, a.splitH, highSplit);
                a.hist[historyPos] = x;
                if (spec.linear) {
                    lp = hiCut = 0;
                    int pos = historyPos;
                    for (int k = 0; k < N; k++) {
                        float v = a.hist[pos];
                        lp += v * firL[k];
                        hiCut += v * firH[k];
                        if (--pos < 0)
                            pos = N - 1;
                    }
                    x = a.hist[(historyPos + N - H) % N];
                }
                x = lp * env[0] * spec.colour + (hiCut - lp) * env[spec.multi ? 1 : 0] +
                    (x - hiCut) * env[spec.multi ? 2 : 0];
                x = damp(x, a.filter, highCut);
                float ap = a.ap - rot * x;
                a.ap = x + rot * ap;
                if (spec.phase != 0) {
                    float angle = spec.phase * float(MathConstants<double>::pi / 180.);
                    x = x * std::cos(angle) + ap * std::sin(angle);
                }
                z[ch] = x;
            }
            float mid = (z[0] + z[1]) * .5f,
                  side = (float)lanes[i].stereo.processSide((z[0] - z[1]) * .5f) * spec.width;
            f.stems[i] = {(mid + side) * spec.wet, (mid - side) * spec.wet};
            for (int ch = 0; ch < 2; ch++)
                f.tail[ch] += f.stems[i][ch];
        }
        for (int ch = 0; ch < 2; ch++) {
            f.punch[ch] = dryIn[ch] * spec.dry;
            float x = (f.punch[ch] + f.tail[ch]) * spec.inputGain;
            if (spec.clip) {
                if (spec.hard)
                    x = jlimit(-spec.ceiling, spec.ceiling, x);
                else {
                    float u = std::abs(x) / spec.ceiling;
                    if (u > .72f)
                        x = std::copysign(spec.ceiling * (.72f + .28f * std::tanh((u - .72f) / .28f)), x);
                }
            }
            f.mix[ch] = x;
        }
        if (++historyPos == N)
            historyPos = 0;
        elapsed = std::min(30.f, elapsed + float(1 / rate));
        return f;
    }
};
} // namespace pk
