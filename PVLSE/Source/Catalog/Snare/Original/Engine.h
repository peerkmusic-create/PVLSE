#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>
namespace snare
{
enum Param { Tune, Body, BodyDecay, Ring, Bend, Stick, StickDecay, Edge, Rim, Velocity,
             Wires, WireDecay, Colour, Tension, Width, HighPass, Presence, Drive, Human, Output, Count
           };
struct Spec
{
    const char *id, *name, *unit;
    float lo, hi, step, def;
    bool logarithmic;
};
inline constexpr Spec specs[Count] =
{
    {"tune", "Afinación", "Hz", 85, 480, 1, 190, true}, {"body", "Nivel cuerpo", "%", 0, 100, 1, 77, false},
    {"bodyDecay", "Cola cuerpo", "ms", 35, 750, 1, 180, true}, {"ring", "Resonancia", "%", 0, 100, 1, 38, false},
    {"bend", "Caída tonal", "st", 0, 16, .1f, 4, false}, {"stick", "Nivel golpe", "%", 0, 100, 1, 62, false},
    {"stickDecay", "Duración", "ms", 2, 42, .1f, 12, true}, {"edge", "Brillo golpe", "Hz", 400, 10500, 1, 4600, true},
    {"rim", "Aro", "%", 0, 100, 1, 30, false}, {"velocity", "Velocidad MIDI", "%", 0, 100, 1, 84, false},
    {"wires", "Nivel bordón", "%", 0, 100, 1, 78, false}, {"wireDecay", "Cola bordón", "ms", 45, 1500, 1, 270, true},
    {"colour", "Brillo bordón", "Hz", 850, 15500, 1, 8900, true}, {"tension", "Tensión", "%", 0, 100, 1, 55, false},
    {"width", "Anchura", "%", 0, 100, 1, 18, false}, {"hp", "Paso alto", "Hz", 20, 650, 1, 45, true},
    {"presence", "Presencia", "dB", -12, 12, .1f, 1.5f, false}, {"drive", "Saturación", "dB", 0, 24, .1f, 3, false},
    {"human", "Variación MIDI", "%", 0, 100, 1, 0, false}, {"output", "Salida", "dB", -36, 0, .1f, -4, false}
};
using Patch = std::array<float, Count>;
inline Patch base()
{
    Patch p{};
    for (int i = 0; i < Count; ++i)
        p[i] = specs[i].def;
    return p;
}
struct Preset
{
    const char *name;
    Patch p;
};
inline const std::array<Preset, 8> bank {{
        {"Hardgroove seco", base()},
        {"Caja de máquina", {190, 85, 215, 24, 7, 63, 7, 6600, 7, 76, 91, 340, 9600, 71, 0, 36, 1, 3, 0, -4}},
        {"Acero industrial", {233, 86, 370, 88, 10, 73, 19, 7200, 86, 65, 62, 295, 9700, 79, 21, 62, 3, 11, 0, -6}},
        {"Fantasma de madera", {167, 83, 165, 57, 1, 44, 13, 2800, 62, 99, 40, 185, 5800, 23, 12, 42, -1, 1, 14, -5}},
        {"Piccolo tensa", {324, 75, 126, 69, 5.2f, 83, 9, 8100, 66, 88, 63, 162, 11300, 90, 5, 110, 2.4f, 2, 0, -4}},
        {"Bordón largo", {171, 56, 204, 30, 2, 47, 13, 3700, 20, 80, 98, 930, 8800, 33, 72, 58, 0, 2, 0, -5}},
        {"Aro corto", {276, 71, 106, 78, 1.5f, 98, 17, 4300, 100, 91, 14, 105, 5900, 68, 0, 88, 2, 3, 0, -4}},
        {"Cuerpo grave", {124, 100, 390, 38, 9, 50, 16, 3900, 28, 78, 59, 325, 7100, 38, 15, 30, -1, 5, 0, -5}}
    }};
inline float gain(float db)
{
    return std::pow(10.f, db * .05f);
}
constexpr double pi = 3.14159265358979323846;
struct Random
{
    uint32_t state = 1;
    float next()
    {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        return float(state >> 8) * (2.f / 16777216.f) - 1.f;
    }
};
struct Low
{
    float z = 0, a = 0;
    void set(float hz, double sr)
    {
        a = float(-std::expm1(-2 * pi * std::clamp(double(hz), 1., sr * .44) / sr));
    }
    float tick(float x)
    {
        z += a * (x - z);
        return z;
    }
};
struct Band
{
    Low lo, hi;
    void set(float low, float high, double sr)
    {
        lo.set(low, sr);
        hi.set(high, sr);
    }
    float tick(float x)
    {
        return hi.tick(x - lo.tick(x));
    }
};
struct Mode
{
    double phase = 0, step = 0;
    float env = 0, decay = 1;
    float tick(double pitch)
    {
        const auto sample = float(std::sin(phase)) * env;
        phase += step * pitch;
        if (phase >= 2 * pi)
            phase = std::fmod(phase, 2 * pi);
        env *= decay;
        return sample;
    }
};
struct Voice
{
    std::array<Mode, 5> modes{};
    Band strikeBand, wireMid, wireSide;
    Random strikeNoise, midNoise, sideNoise;
    int left = 0, age = 0, fadeSamples = 1;
    float bend = 0, bendRate = 0, stickEnv = 0, stickRate = 0, wireEnv = 0, wireRate = 0, rise = 1, riseRate = 0,
          midGain = 0, sideGain = 0, amp = 1;
    void start(const Patch &p, double sr, float velocity, uint32_t serial)
    {
        *this = Voice{};
        const float human = p[Human] * .01f;
        Random mod{0x8135689bu ^ (serial * 0x9e3779b9u)};
        if (!mod.state)
            mod.state = 1;
        const float humanTune = std::exp2(.055f * human * mod.next());
        float tune = p[Tune] * humanTune, rel = p[Velocity] * .01f;
        const float v = std::pow(std::clamp(velocity, .0001f, 1.f), rel);
        amp = std::pow(v, 1.22f) * (1.f + .075f * human * mod.next());
        const float timbre = .50f + .50f * v;
        auto dec = [sr](float ms)
        {
            return float(std::exp(-6.90775527898 / (.001 * sr * ms)));
        };
        const float bodyTime = p[BodyDecay] * (1 + .06f * human * mod.next());
        const float wireTime = p[WireDecay] * (1 + .10f * human * mod.next());
        auto seed = human > 0 ? (serial * 0x9e3779b9u) ^ 0x21ac671du : 0x21ac671du;
        strikeNoise.state = (seed ^ 0x2a84df63u) | 1;
        midNoise.state = (seed ^ 0x71d6b293u) | 1;
        sideNoise.state = (seed ^ 0xaac3165du) | 1;
        auto mode = [this, sr](int i, float frequency, float level, float rate)
        {
            modes[i].step = 2 * pi * std::min(double(frequency), sr * .18) / sr;
            modes[i].env = level;
            modes[i].decay = rate;
        };
        const float body = p[Body] * .0085f, ring = p[Ring] * .01f, rim = p[Rim] * .01f, stick = p[Stick] * .01f;
        mode(0, tune, body * .95f, dec(bodyTime));
        mode(1, tune * (1.52f + .18f * ring), body * (.13f + .61f * ring), dec(bodyTime * (.48f + .43f * ring)));
        mode(2, tune * (2.12f + .32f * ring), body * .40f * ring, dec(bodyTime * .49f));
        mode(3, tune * (2.91f + .41f * ring), body * .19f * ring, dec(bodyTime * .35f));
        mode(4, tune * 4.65f + 420, stick * rim * .75f * timbre, dec(6 + p[StickDecay] * 1.65f));
        bend = std::exp2(p[Bend] * timbre / 12.f) - 1;
        bendRate = dec(36);
        stickEnv = stick * (1.04f - .46f * rim) * timbre;
        stickRate = dec(p[StickDecay]);
        strikeBand.set(p[Edge]*.19f, p[Edge] * (.75f + .25f * v), sr);
        const auto tension = p[Tension] * .01f, width = p[Width] * .01f;
        wireMid.set(160 + 2450 * tension * tension, p[Colour] * (.72f + .28f * v), sr);
        wireSide = wireMid;
        wireEnv = p[Wires] * .024f;
        wireRate = dec(wireTime);
        riseRate = float(std::exp(-1. / (sr * (.00035 + .0032 * (1. - tension)))));
        midGain = 1 / std::sqrt(1 + .52f * width * width);
        sideGain = midGain * .72f * width;
        fadeSamples = std::max(1, int(.004 * sr));
        float tailMs = std::max({body > 0 ? bodyTime : 0.f, wireEnv > 0 ? wireTime : 0.f,
                                 stick > 0 ? 6 + p[StickDecay] * 1.65f : 0.f});
        left = int(std::ceil(sr * (.0015 * tailMs + .005)));
        age = 0;
    }
    std::array<float, 2> tick()
    {
        const double pitch = 1 + bend;
        bend *= bendRate;
        float tone = 0;
        for (int i = 0; i < 4; ++i)
            tone += modes[i].tick(pitch);
        tone += modes[4].tick(1) + strikeBand.tick(strikeNoise.next()) * stickEnv;
        stickEnv *= stickRate;
        const float env = wireEnv * (1 - rise);
        wireEnv *= wireRate;
        rise *= riseRate;
        const float mid = tone + wireMid.tick(midNoise.next()) * env * midGain;
        const float side = wireSide.tick(sideNoise.next()) * env * sideGain;
        const float a = amp * std::min(1.f, float(left) / fadeSamples);
        --left;
        ++age;
        return {(mid + side) *a, (mid - side) *a};
    }
};
struct Finish
{
    Low hp, presenceLow, presenceHigh;
    float process(float x, float lift, float saturation)
    {
        x -= hp.tick(x);
        const auto band = presenceHigh.tick(x - presenceLow.tick(x));
        x += lift * band;
        if (saturation > 1.0001f)
        {
            // Unity slope at the origin at zero drive; increasing drive adds density.
            const float z = x * saturation;
            const float clipped = z / std::sqrt(1 + z * z);
            const float mix = std::min(1.f, (saturation - 1) * .68f);
            x += (clipped / std::sqrt(saturation * .35f + .65f) - x) * mix;
        }
        return x;
    }
};
class Engine
{
    std::array<Voice, 16> voices{}, stolen{};
    std::array<Finish, 2> fx{};
    int stealFade = 1;
    double sr = 48000;
    uint32_t serial = 0;
    float lift = 0, drive = 1, level = .6f;
public:
    Patch patch = base();
    void prepare(double sampleRate)
    {
        sr = std::max(8000., sampleRate);
        voices = {};
        stolen = {};
        fx = {};
        serial = 0;
        stealFade = std::max(1, int(sr * .002));
        update(patch);
    }
    void update(const Patch &p)
    {
        patch = p;
        lift = gain(p[Presence]) - 1;
        drive = gain(p[Drive]);
        level = gain(p[Output]);
        for (auto &f : fx)
        {
            f.hp.set(p[HighPass], sr);
            f.presenceLow.set(1950, sr);
            f.presenceHigh.set(5700, sr);
        }
    }
    void trigger(float velocity)
    {
        size_t index = 0;
        for (size_t i = 0; i < voices.size(); ++i)
        {
            if (!voices[i].left)
            {
                index = i;
                break;
            }
            if (voices[i].age > voices[index].age)
                index = i;
        }
        if (voices[index].left)
        {
            stolen[index] = voices[index];
            stolen[index].left = std::min(stealFade, stolen[index].left);
            stolen[index].fadeSamples = stolen[index].left;
        }
        voices[index].start(patch, sr, velocity, ++serial);
    }
    void clear()
    {
        voices = {};
        stolen = {};
        fx = {};
        update(patch);
    }
    std::array<float, 2> tick()
    {
        std::array<float, 2> out{};
        auto mix = [&out](Voice & v)
        {
            if (v.left > 0)
            {
                auto x = v.tick();
                out[0] += x[0];
                out[1] += x[1];
            }
        };
        for (auto &v : voices)
            mix(v);
        for (auto &v : stolen)
            mix(v);
        for (int c = 0; c < 2; ++c)
        {
            float x = fx[c].process(out[c], lift, drive);
            const float a = std::abs(x);
            if (a > .88f)
                x = std::copysign(.88f + .12f * (1 - 1 / (1 + (a - .88f) / .12f)), x);
            out[c] = x * level;
        }
        return out;
    }
};
inline std::vector<std::array<float, 2>> render(const Patch &p, double sr, float velocity = 1.f)
{
    Engine e;
    e.prepare(sr);
    e.update(p);
    e.trigger(velocity);
    const double limit = 1.5 * .001 * std::max({p[Body] > 0 ? p[BodyDecay] : 0.f, p[Wires] > 0 ? p[WireDecay] : 0.f, 6 + p[StickDecay] * 1.65f}) + .09;
    std::vector<std::array<float, 2>> frames(size_t(std::ceil(limit * sr)));
    size_t last = 0;
    for (size_t i = 0; i < frames.size(); ++i)
    {
        frames[i] = e.tick();
        if (std::max(std::abs(frames[i][0]), std::abs(frames[i][1])) > .00003162f)
            last = i;
    }
    frames.resize(std::min(frames.size(), last + size_t(.005 * sr) + 1));
    const size_t fade = std::min(frames.size(), size_t(.003 * sr));
    for (size_t i = 0; i < fade; ++i)
    {
        float a = float(i) / float(std::max(size_t(1), fade - 1));
        auto &f = frames[frames.size() - 1 - i];
        f[0] *= a;
        f[1] *= a;
    }
    return frames;
}
}
