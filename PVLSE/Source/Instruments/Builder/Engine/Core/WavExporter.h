#pragma once
#include "AudioEngine.h"
#include <cstring>
#include <filesystem>
#include <fstream>
#include <stdexcept>
namespace peerk
{
inline void little(std::ostream &o, uint32_t v, int bytes)
{
    for (int i = 0; i < bytes; ++i)
        o.put(char((v >> (i * 8)) & 255));
}
inline void writeWav(const std::string &path, const std::vector<std::array<float, 2>> &audio,
                     int sr, int bits)
{
    if (bits != 16 && bits != 24 && bits != 32)
        throw std::runtime_error("Unsupported WAV format");
    std::ofstream f(std::filesystem::u8path(path), std::ios::binary);
    if (!f)
        throw std::runtime_error("Cannot create WAV: " + path);
    uint32_t size = uint32_t(audio.size() * 2 * bits / 8);
    f.write("RIFF", 4);
    little(f, size + (bits == 32 ? 48 : 36), 4);
    f.write("WAVEfmt ", 8);
    little(f, 16, 4);
    little(f, bits == 32 ? 3 : 1, 2);
    little(f, 2, 2);
    little(f, uint32_t(sr), 4);
    little(f, uint32_t(sr * 2 * bits / 8), 4);
    little(f, uint32_t(2 * bits / 8), 2);
    little(f, uint32_t(bits), 2);
    if (bits == 32)
    {
        f.write("fact", 4);
        little(f, 4, 4);
        little(f, uint32_t(audio.size()), 4);
    }
    f.write("data", 4);
    little(f, size, 4);
    uint32_t seed = 43;
    auto rand = [&]()
    {
        seed = 1664525 * seed + 1013904223;
        return double(seed) / 4294967296.;
    };
    for (auto &frame : audio)
        for (float x : frame)
        {
            if (!std::isfinite(x))
                throw std::runtime_error("Nonfinite audio");
            if (bits == 32)
            {
                uint32_t b;
                std::memcpy(&b, &x, 4);
                little(f, b, 4);
            }
            else
            {
                double scale = double((1u << (bits - 1)) - 1);
                int32_t q =
                    int32_t(std::llround(clamp(x + (rand() - rand()) / scale, -1, 1) * scale));
                little(f, uint32_t(q), bits / 8);
            }
        }
    if (!f)
        throw std::runtime_error("WAV write failed");
}
inline std::vector<std::array<float, 2>> render(Settings s, int sr, double seconds,
                                                bool normalize = false, double headroom = -1,
                                                const std::array<const Sample *, 5> &samples = {})
{
    AudioEngine engine;
    engine.settings = s;
    engine.samples = samples;
    engine.prepare(sr);
    engine.noteOn(s.root, 1);
    std::vector<std::array<float, 2>> audio(size_t(std::ceil(seconds * sr)));
    for (int i = 0; i < engine.latency(); ++i)
        engine.tick();
    size_t releaseAt = size_t(s.decay * .001 * sr);
    for (size_t i = 0; i < audio.size(); ++i)
    {
        if (i == releaseAt)
            engine.noteOff(s.root);
        audio[i] = engine.tick();
    } // end fade only to protect user-selected truncation
    size_t fade = std::min(audio.size(), size_t(sr * .005));
    for (size_t i = 0; i < fade; ++i)
    {
        float gain = float(i) / float(std::max(size_t(1), fade - 1));
        for (auto &x : audio[audio.size() - 1 - i])
            x *= gain;
    }
    if (normalize)
    {
        double peak = 0;
        for (auto &f : audio)
            for (float x : f)
                peak = std::max(peak, double(std::abs(x)));
        if (peak > 0)
        {
            float gain = float(db(headroom) / peak);
            for (auto &f : audio)
                for (auto &x : f)
                    x *= gain;
        }
    }
    return audio;
}
} // namespace peerk
