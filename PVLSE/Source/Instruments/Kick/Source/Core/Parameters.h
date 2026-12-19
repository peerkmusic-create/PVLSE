#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <vector>
namespace peerk
{
constexpr double pi = 3.14159265358979323846;
inline double clamp(double x, double a, double b)
{
    return std::clamp(x, a, b);
}
inline double db(double x)
{
    return std::pow(10.0, x / 20.0);
}
inline double toDb(double x)
{
    return 20 * std::log10(std::max(1.e-9, x));
}
struct Param
{
    std::string id, name;
    float lo, hi, def;
    bool integral = false;
};
inline std::vector<Param> parameterList()
{
    std::vector<Param> p = {{"sub", "SUB", 0, 1, .55f},
                            {"tune", "TUNE Hz", 25, 150, 50},
                            {"decay", "DECAY ms", 50, 2500, 480},
                            {"transient", "TRANSIENT", 0, 1, .4f},
                            {"wave", "Waveform", 0, 4, 0, true},
                            {"phase", "Phase", 0, 1, 0},
                            {"drift", "Drift cents", 0, 30, 0},
                            {"pitchDepth", "PITCH st", 0, 60, 32},
                            {"pitchTime", "PITCH ms", 1, 300, 35},
                            {"attack", "Attack ms", .1f, 100, 1},
                            {"sustain", "Sustain", 0, 1, 0},
                            {"release", "Release ms", 2, 1000, 40},
                            {"oneShot", "One shot", 0, 1, 1, true},
                            {"poly", "Voices", 1, 16, 4, true},
                            {"tracking", "MIDI pitch", 0, 1, 0, true},
                            {"root", "Root note", 0, 127, 36, true},
                            {"oversample", "OVERSAMPLE", 0, 3, 1, true},
                            {"input", "Input dB", -24, 24, 0},
                            {"output", "OUTPUT dB", -36, 24, 0},
                            {"polarity", "Invert polarity", 0, 1, 0, true},
                            {"threshold", "Threshold dB", -60, 0, -12},
                            {"ratio", "Ratio", 1, 20, 3},
                            {"compAttack", "ATTACK ms", .1f, 100, 10},
                            {"compRelease", "RELEASE ms", 5, 1000, 100},
                            {"knee", "Knee dB", 0, 24, 6},
                            {"makeup", "Makeup dB", -12, 24, 0},
                            {"detector", "Detector RMS", 0, 1, 0, true},
                            {"compMix", "Compressor mix", 0, 1, 1},
                            {"algorithm", "TYPE", 0, 9, 2, true},
                            {"drive", "Drive dB", 0, 36, 6},
                            {"driveMix", "Drive mix", 0, 1, .25f},
                            {"driveHP", "Drive HP Hz", 20, 2000, 20},
                            {"driveLP", "Drive LP Hz", 1000, 20000, 18000},
                            {"gate", "Gate dB", -90, -6, -90},
                            {"expander", "Expander ratio", 1, 8, 1},
                            {"snap", "Transient shape dB", -12, 12, 0},
                            {"clip", "Clip ceiling dB", -12, 0, 0},
                            {"limit", "Safety clip dB", -12, 0, -1},
                            {"rumble", "Rumble mix", 0, 1, 0},
                            {"bpm", "Tempo fallback", 60, 200, 140},
                            {"sync", "Host sync", 0, 1, 1, true},
                            {"rumbleTime", "Rumble beats", .25f, 2, .75f},
                            {"rumbleFeedback", "Rumble feedback", 0, .85f, .45f},
                            {"modDepth", "Pitch LFO cents", 0, 100, 0},
                            {"modRate", "LFO Hz", .1f, 30, 2},
                            {"width", "Texture stereo width", 0, 1, 0},
                            {"multiComp", "Multiband comp", 0, 1, 0},
                            {"ampCount", "Amplitude nodes", 2, 8, 4, true},
                            {"pitchCount", "Pitch nodes", 2, 8, 4, true},
                            {"followDrive", "Follower to drive dB", -24, 24, 0},
                            {"eqOn", "EQ enabled", 0, 1, 1, true}};
    for (auto prefix : {std::string("amp"), std::string("pitch")})
        for (int i = 0; i < 8; ++i)
        {
            auto n = prefix + std::to_string(i);
            float times[] = {0, .08f, .5f, 1, 1, 1, 1, 1};
            float av[] = {1, .8f, .3f, 0, 0, 0, 0, 0};
            float pv[] = {1, .25f, .03f, 0, 0, 0, 0, 0};
            p.push_back({n + "t", n + " time", 0, 1, times[i]});
            p.push_back({n + "v", n + " value", 0, 1, prefix == "amp" ? av[i] : pv[i]});
            p.push_back({n + "c", n + " curve", -1, 1, 0});
            p.push_back({n + "m", n + " mode", 0, 2, 1, true});
        }
    const char *names[] = {"SUB", "BODY", "PUNCH", "CLICK", "TEXTURE"};
    for (int i = 0; i < 5; ++i)
    {
        auto n = "l" + std::to_string(i);
        p.push_back({n + "gain", std::string(names[i]) + " level", 0, 1,
                     i == 1   ? .8f
                     : i == 0 ? .5f
                     : i == 2 ? .3f
                     : i == 4 ? 0.f
                              : .15f});
        p.push_back({n + "tune", std::string(names[i]) + " semitones", -24, 24, 0});
        p.push_back({n + "length", std::string(names[i]) + " length", .05f, 2, 1});
        p.push_back({n + "phase", std::string(names[i]) + " phase", 0, 1, 0});
        p.push_back({n + "mute", std::string(names[i]) + " mute", 0, 1, 0, true});
        p.push_back({n + "solo", std::string(names[i]) + " solo", 0, 1, 0, true});
        p.push_back({n + "drive", std::string(names[i]) + " saturation", 0, 18, 0});
        p.push_back({n + "attack", std::string(names[i]) + " attack ms", .1f, 100, .1f});
        p.push_back({n + "curve", std::string(names[i]) + " envelope curve", -2, 2, 0});
    }
    for (int i = 0; i < 6; ++i)
    {
        auto n = "eq" + std::to_string(i);
        p.push_back({n + "freq", n + " Hz", 20, 20000, float(40 * std::pow(3.0, i))});
        p.push_back({n + "gain", n + " dB", -18, 18, 0});
        p.push_back({n + "q", n + " Q", .1f, 12, .707f});
        p.push_back({n + "type", n + " type", 0, 5, 0, true});
        p.push_back({n + "slope", n + " slope 12/24/48", 0, 2, 0, true});
    }
    p.push_back({"mono", "Full mono", 0, 1, 0, true});
    p.push_back({"bassMono", "Bass mono Hz", 0, 500, 0});
    // Append new parameters to preserve the existing host parameter order.
    for (int i = 0; i < 6; ++i)
        p.push_back({"eq" + std::to_string(i) + "on", "EQ " + std::to_string(i + 1) + " enabled", 0, 1, 1, true});
    return p;
}
struct Node
{
    double t = 0, v = 0, curve = 0;
    int mode = 1;
};
struct Envelope
{
    std::array<Node, 8> points{};
    int count = 4;
    double value(double t) const
    {
        if (t <= points[0].t)
            return points[0].v;
        for (int i = 1; i < count; ++i)
            if (t <= points[i].t)
            {
                auto a = points[i - 1];
                auto b = points[i];
                double u = clamp((t - a.t) / std::max(1.e-6, b.t - a.t), 0, 1);
                if (a.mode == 1)
                    u = std::pow(u, std::exp(a.curve * 3));
                if (a.mode == 2)
                {
                    double c1 = clamp(1.0 / 3 + a.curve * .33, 0, 1),
                           c2 = clamp(2.0 / 3 + a.curve * .33, 0, 1);
                    u = 3 * (1 - u) * (1 - u) * u * c1 + 3 * (1 - u) * u * u * c2 + u * u * u;
                }
                return a.v + (b.v - a.v) * u;
            }
        return points[count - 1].v;
    }
};
struct Layer
{
    double gain = 0, tune = 0, length = 1, phase = 0, drive = 0;
    bool mute = false, solo = false, sample = false;
    double attack = .1, curve = 0;
};
struct Band
{
    double freq = 100, gain = 0, q = .707;
    int type = 0, slope = 0;
    bool enabled = true;
};
struct Settings
{
    double sub = .55, tune = 50, decay = 480, transient = .4, phase = 0, drift = 0, pitchDepth = 32,
           pitchTime = 35, attack = 1, sustain = 0, release = 40, input = 0, output = -9;
    int wave = 0, poly = 4, root = 36, oversample = 1;
    bool oneShot = true, tracking = false, polarity = false;
    double threshold = -12, ratio = 3, compAttack = 10, compRelease = 100, knee = 6, makeup = 0,
           compMix = 1;
    bool detector = false;
    int algorithm = 2;
    double drive = 6, driveMix = .25, driveHP = 20, driveLP = 18000, gate = -90, expander = 1,
           snap = 0, clip = 0, limit = -1;
    double rumble = 0, bpm = 140, rumbleTime = .75, rumbleFeedback = .45, modDepth = 0, modRate = 2,
           width = 0, multiComp = 0, followDrive = 0;
    bool sync = true, eqOn = true, mono = false;
    double bassMono = 0;
    Envelope amp, pitch;
    std::array<Layer, 5> layers{};
    std::array<Band, 6> bands{};
    template <class Get> static Settings read(Get get)
    {
        Settings s;
#define P(x) s.x = static_cast<decltype(s.x)>(get(#x));
        P(sub)
        P(tune)
        P(decay) P(transient) P(phase) P(drift) P(pitchDepth) P(pitchTime) P(attack) P(sustain)
            P(release) P(input) P(output) P(wave) P(poly) P(root) P(oversample) P(oneShot)
                P(tracking) P(polarity) P(threshold) P(ratio) P(compAttack) P(compRelease) P(knee)
                    P(makeup) P(compMix) P(detector) P(algorithm) P(drive) P(driveMix) P(driveHP)
                        P(driveLP) P(gate) P(expander) P(snap) P(clip) P(limit) P(rumble) P(bpm)
                            P(rumbleTime) P(rumbleFeedback) P(modDepth) P(modRate) P(width)
                                P(multiComp) P(sync) P(eqOn) P(followDrive) P(mono) P(bassMono)
#undef P
                                    for (int j = 0; j < 2; ++j)
        {
            auto prefix = j ? std::string("pitch") : std::string("amp");
            auto &e = j ? s.pitch : s.amp;
            e.count = int(get(prefix + "Count"));
            for (int i = 0; i < 8; ++i)
            {
                auto n = prefix + std::to_string(i);
                e.points[i] = {get(n + "t"), get(n + "v"), get(n + "c"), int(get(n + "m"))};
                if (i)
                    e.points[i].t = std::max(e.points[i].t, e.points[i - 1].t);
            }
        }
        for (int i = 0; i < 5; ++i)
        {
            auto n = "l" + std::to_string(i);
            auto &l = s.layers[i];
            l = {get(n + "gain"),      get(n + "tune"),       get(n + "length"),
                 get(n + "phase"),     get(n + "drive"),      get(n + "mute") > .5,
                 get(n + "solo") > .5, false};
            l.attack = get(n + "attack");
            l.curve = get(n + "curve");
        }
        for (int i = 0; i < 6; ++i)
        {
            auto n = "eq" + std::to_string(i);
            s.bands[i] = {get(n + "freq"), get(n + "gain"), get(n + "q"), int(get(n + "type")),
                          int(get(n + "slope")), get(n + "on") > .5};
        }
        return s;
    }
};
} // namespace peerk
