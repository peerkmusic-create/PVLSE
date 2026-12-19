#pragma once
#include "Render.h"
#include <cstring>
namespace pk {
struct Material {
    Wave audio, click, tail;
    MemoryBlock coefficients;
    int channels = 2;
    double rate = 48000;
    String label;
    std::array<float, 256> minima{}, maxima{};
    void overview() {
        for (size_t j = 0; j < 256; j++)
            for (size_t i = j * audio.size() / 256; i < (j + 1) * audio.size() / 256; i++) {
                float v = .5f * (audio[i][0] + audio[i][1]);
                minima[j] = std::min(minima[j], v);
                maxima[j] = std::max(maxima[j], v);
            }
    }
    static constexpr int block = 512;
    static constexpr int maxFrames = 192000 * 12;
    static void transform(std::array<double, block> &a, bool inverse) {
        std::array<double, block> tmp{};
        for (int n = inverse ? 2 : block; inverse ? n <= block : n >= 2; inverse ? n *= 2 : n /= 2) {
            const int half = n / 2;
            for (int i = 0; i < half; ++i) {
                if (inverse) {
                    double b = a[i] - .5 * a[half + i];
                    tmp[2 * i] = b + a[half + i];
                    tmp[2 * i + 1] = b;
                } else {
                    double d = a[2 * i] - a[2 * i + 1];
                    tmp[i] = a[2 * i + 1] + .5 * d;
                    tmp[half + i] = d;
                }
            }
            std::copy_n(tmp.begin(), n, a.begin());
        }
    }
    void split() {
        click.resize(audio.size());
        tail.resize(audio.size());
        Stereo low{}, mid{};
        double slow = 1. - std::exp(-2. * peerk::pi * 175. / rate),
               fast = 1. - std::exp(-2. * peerk::pi * 1700. / rate);
        for (size_t i = 0; i < audio.size(); ++i) {
            auto t = i / rate;
            float transient = float(std::exp(-t / .033)), growth = float(1. - std::exp(-t / .068));
            for (int ch = 0; ch < 2; ch++) {
                float x = audio[i][ch];
                low[ch] += slow * (x - low[ch]);
                mid[ch] += fast * (x - mid[ch]);
                click[i][ch] = (x - mid[ch]) * transient;
                tail[i][ch] = low[ch] * growth;
            }
        }
    }
    static std::shared_ptr<Material> fromReader(std::unique_ptr<AudioFormatReader> reader, String name,
                                                bool model) {
        if (!reader || reader->numChannels < 1 || reader->numChannels > 2 || reader->bitsPerSample > 32 ||
            !std::isfinite(reader->sampleRate) || reader->sampleRate < 8000 || reader->sampleRate > 192000 ||
            reader->lengthInSamples <= 0 ||
            reader->lengthInSamples > std::min<double>(maxFrames, reader->sampleRate * 12))
            return {};
        const int n = (int)reader->lengthInSamples;
        AudioBuffer<float> sample((int)reader->numChannels, n);
        if (!reader->read(&sample, 0, n, 0, true, true))
            return {};
        auto m = std::make_shared<Material>();
        m->rate = reader->sampleRate;
        m->channels = (int)reader->numChannels;
        m->label = name;
        if (!model) {
            m->audio.resize(n);
            for (int i = 0; i < n; ++i)
                m->audio[i] = {sample.getSample(0, i), sample.getSample(m->channels - 1, i)};
            m->overview();
            return m;
        }
        MemoryOutputStream packed;
        packed.writeInt(0x48524b32);
        packed.writeInt(n);
        packed.writeInt(m->channels);
        packed.writeDouble(m->rate);
        for (int ch = 0; ch < m->channels; ch++)
            for (int pos = 0; pos < n; pos += block) {
                int count = std::min(block, n - pos);
                std::array<double, block> a{};
                for (int j = 0; j < count; j++) {
                    float v = sample.getSample(ch, pos + j);
                    if (!std::isfinite(v))
                        return {};
                    a[j] = v;
                }
                transform(a, false);
                for (double coefficient : a)
                    packed.writeDouble(coefficient);
                transform(a, true);
                // A sparse correction preserves signed zero and tiny float values lost in a lifting sum.
                std::array<int, block> exceptions{};
                int total = 0;
                for (int j = 0; j < count; j++) {
                    float x = (float)a[j], y = sample.getSample(ch, pos + j);
                    if (std::memcmp(&x, &y, 4) != 0)
                        exceptions[total++] = j;
                }
                packed.writeShort((short)total);
                for (int j = 0; j < total; j++) {
                    int k = exceptions[j];
                    packed.writeShort((short)k);
                    packed.writeFloat(sample.getSample(ch, pos + k));
                }
            }
        m->coefficients = packed.getMemoryBlock();
        return decode(m->coefficients, name);
    }
    static std::shared_ptr<Material> decode(const MemoryBlock &data, String name) {
        if (data.getSize() < 20)
            return {};
        MemoryInputStream in(data, false);
        if (in.readInt() != 0x48524b32)
            return {};
        int n = in.readInt(), chs = in.readInt();
        double sr = in.readDouble();
        if (n < 1 || n > maxFrames || (chs != 1 && chs != 2) || !std::isfinite(sr) || sr < 8000 ||
            sr > 192000 || n > 12 * sr)
            return {};
        const size_t blocks = ((n + block - 1) / block) * chs;
        if (data.getSize() < 20 + blocks * (block * 8 + 2))
            return {};
        auto m = std::make_shared<Material>();
        m->coefficients = data;
        m->rate = sr;
        m->channels = chs;
        m->label = name;
        m->audio.resize(n);
        for (int ch = 0; ch < chs; ch++)
            for (int pos = 0; pos < n; pos += block) {
                int count = std::min(block, n - pos);
                if (in.getNumBytesRemaining() < block * 8 + 2)
                    return {};
                std::array<double, block> a{};
                for (auto &x : a)
                    x = in.readDouble();
                transform(a, true);
                for (int j = 0; j < count; j++) {
                    float x = (float)a[j];
                    if (!std::isfinite(x))
                        return {};
                    m->audio[pos + j][ch] = x;
                }
                int total = (unsigned short)in.readShort();
                if (total > count || in.getNumBytesRemaining() < total * 6)
                    return {};
                for (int j = 0; j < total; j++) {
                    int k = (unsigned short)in.readShort();
                    float x = in.readFloat();
                    if (k >= count || !std::isfinite(x))
                        return {};
                    m->audio[pos + k][ch] = x;
                }
            }
        if (!in.isExhausted())
            return {};
        if (chs == 1)
            for (auto &x : m->audio)
                x[1] = x[0];
        m->split();
        m->overview();
        return m;
    }
    Stereo frame(double pos, float clickDb, float bodyDb, float tailDb, float width) const {
        auto x = at(audio, pos);
        if (click.empty() || (clickDb == 1.f && bodyDb == 1.f && tailDb == 1.f && width == 1.f))
            return x;
        auto a = at(click, pos), b = at(tail, pos);
        for (int c = 0; c < 2; ++c)
            x[c] = x[c] * bodyDb + a[c] * (clickDb - bodyDb) + b[c] * (tailDb - bodyDb);
        float mid = (x[0] + x[1]) * .5f, side = (x[0] - x[1]) * .5f * width;
        return {mid + side, mid - side};
    }
};
} // namespace pk
