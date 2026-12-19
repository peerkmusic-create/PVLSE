#pragma once
#include "../Engine/Core/SpectralVoice.h"
namespace pk {
namespace spectrum {
constexpr int N = 1024, H = N / 2, bands = 7;
using Complex = std::complex<float>;
using Bins = std::array<Complex, N>;
struct Atom {
    uint16_t bin;
    Complex value;
};
struct Frame {
    std::vector<Atom> atoms;
    std::array<float, bands> energy{};
};
struct Source {
    double rate = 0;
    int samples = 0, channels = 0;
    std::array<std::vector<Frame>, 2> track;
};
inline int band(double hz) {
    constexpr double cuts[] = {72, 160, 360, 950, 2600, 7000};
    return int(std::upper_bound(std::begin(cuts), std::end(cuts), hz) - std::begin(cuts));
}
inline const std::array<float, N> &window() {
    static const auto w = [] {
        std::array<float, N> z{};
        for (int i = 0; i < N; i++)
            z[i] = std::sin(peerk::pi * (i + .5) / N);
        return z;
    }();
    return w;
}
inline void add(Frame &frame, int k, Complex v, double sr) {
    frame.atoms.push_back({(uint16_t)k, v});
    frame.energy[band(k * sr / N)] += std::norm(v);
}
inline std::shared_ptr<Source> read(String id) {
    auto input = factoryStream("Spectra/" + id + ".pks");
    if (!input || input->readInt() != 0x32534b50)
        return {};
    auto result = std::make_shared<Source>();
    auto &s = *result;
    s.rate = input->readInt();
    s.samples = input->readInt();
    s.channels = input->readInt();
    int size = input->readInt(), frames = input->readInt();
    if (s.rate < 8000 || s.rate > 192000 || s.samples < 1 || s.samples > s.rate * 12 || s.channels < 1 ||
        s.channels > 2 || size != N || frames != 1 + (s.samples + H - 1) / H)
        return {};
    for (int c = 0; c < s.channels; c++) {
        s.track[c].resize(frames);
        for (auto &frame : s.track[c]) {
            auto count = (uint16_t)input->readShort();
            float scale = input->readFloat();
            if (count > 240 || !std::isfinite(scale))
                return {};
            frame.atoms.reserve(count);
            for (int j = 0; j < count; j++) {
                auto k = (uint16_t)input->readShort();
                int re = input->readShort(), im = input->readShort();
                if (k > H)
                    return {};
                add(frame, k, Complex(scale * re, scale * im), s.rate);
            }
        }
    }
    return result;
}
inline std::shared_ptr<Source> analyse(const Material &m) {
    auto result = std::make_shared<Source>();
    auto &s = *result;
    s.rate = m.rate;
    s.samples = int(m.audio.size());
    s.channels = m.channels;
    if (s.channels == 2 &&
        std::none_of(m.audio.begin(), m.audio.end(), [](auto p) { return std::abs(p[0] - p[1]) > 1.e-7; }))
        s.channels = 1;
    dsp::FFT fft(10);
    Bins input{}, bins{};
    std::array<int, H + 1> rank{};
    for (int c = 0; c < s.channels; c++) {
        s.track[c].resize(1 + (s.samples + H - 1) / H);
        for (int i = 0; i < (int)s.track[c].size(); ++i) {
            auto &frame = s.track[c][i];
            int start = (i - 1) * H;
            for (int j = 0; j < N; ++j) {
                int pos = start + j;
                float v = 0;
                if (pos >= 0 && pos < s.samples) {
                    auto a = m.audio[pos];
                    v = (c == 0 ? a[0] + a[1] : a[0] - a[1]) * .5f;
                }
                input[j] = v * window()[j];
            }
            fft.perform(input.data(), bins.data(), false);
            double total = 0;
            for (int j = 0; j <= H; j++) {
                rank[j] = j;
                total += std::norm(bins[j]);
            }
            if (total < 1.e-14)
                continue;
            std::partial_sort(rank.begin(), rank.begin() + 240, rank.end(),
                              [&](int a, int b) { return std::norm(bins[a]) > std::norm(bins[b]); });
            double sum = 0;
            for (int j = 0; j < 240 && sum < total * .9998; ++j) {
                int k = rank[j];
                add(frame, k, bins[k], s.rate);
                sum += std::norm(bins[k]);
            }
        }
    }
    return result;
}
inline MemoryBlock pack(const Source &s) {
    MemoryBlock data;
    MemoryOutputStream out(data, false);
    out.writeInt(0x324d5350);
    out.writeInt(int(s.rate));
    out.writeInt(s.samples);
    out.writeInt(s.channels);
    for (int c = 0; c < s.channels; c++)
        for (auto &frame : s.track[c]) {
            out.writeShort((short)frame.atoms.size());
            for (auto &atom : frame.atoms) {
                out.writeShort((short)atom.bin);
                out.writeFloat(atom.value.real());
                out.writeFloat(atom.value.imag());
            }
        }
    out.flush();
    return data;
}
inline std::shared_ptr<Source> unpack(const MemoryBlock &data) {
    MemoryInputStream in(data, false);
    if (in.readInt() != 0x324d5350)
        return {};
    auto result = std::make_shared<Source>();
    auto &s = *result;
    s.rate = in.readInt();
    s.samples = in.readInt();
    s.channels = in.readInt();
    if (s.rate < 8000 || s.rate > 192000 || s.samples < 1 || s.samples > s.rate * 12 || s.channels < 1 ||
        s.channels > 2)
        return {};
    const int frames = 1 + (s.samples + H - 1) / H;
    if (in.getNumBytesRemaining() < 2LL * frames * s.channels)
        return {};
    for (int c = 0; c < s.channels; c++) {
        s.track[c].resize(frames);
        for (auto &frame : s.track[c]) {
            if (in.getNumBytesRemaining() < 2)
                return {};
            int count = (uint16_t)in.readShort();
            if (count > 240 || in.getNumBytesRemaining() < count * 10)
                return {};
            frame.atoms.reserve(count);
            for (int j = 0; j < count; j++) {
                auto k = (uint16_t)in.readShort();
                float re = in.readFloat(), im = in.readFloat();
                if (k > H || !std::isfinite(re) || !std::isfinite(im) || std::abs(re) > 1e8f ||
                    std::abs(im) > 1e8f)
                    return {};
                add(frame, k, {re, im}, s.rate);
            }
        }
    }
    return result;
}
struct SpectralVariation {
    std::array<double, bands> gain{}, phase{}, motion{};
    explicit SpectralVariation(uint32_t seed) {
        std::mt19937 rand(seed);
        auto bipolar = [&] { return 2. * rand() / double(std::mt19937::max()) - 1; };
        for (int j = 0; j < bands; j++) {
            gain[j] = bipolar() * .60;
            phase[j] = bipolar();
            motion[j] = bipolar();
        }
    }
    Complex multiplier(int k, int group, double hz, double time, double relativeEnergy) const {
        const double evolution = std::sin(time * (3.3 + 1.6 * group) + motion[group] * 3.);
        double db = std::clamp(2.0 * std::log2(std::max(.01, relativeEnergy)), -6., 6.) + gain[group] * 5 +
                    evolution * 2;
        double phi = phase[group] * std::min(1.25, hz * .0025) + motion[group] * evolution * .23;
        if (k == 0 || k == H)
            phi = 0;
        return std::polar((float)std::exp2(db / 6.0206), (float)phi);
    }
};
inline std::shared_ptr<peerk::SpectralKit> synthesize(const Source &base, const Source &colour,
                                                      uint32_t seed) {
    auto kit = std::make_shared<peerk::SpectralKit>();
    kit->rate = base.rate;
    for (auto &layer : kit->layers)
        layer.resize(base.samples);
    const SpectralVariation morph(seed);
    dsp::FFT fft(10);
    Bins bins{}, change{}, out{}, alt{};
    for (int ch = 0; ch < base.channels; ch++) {
        std::vector<std::array<float, 2>> sum(base.samples);
        const auto &track = base.track[ch];
        const auto &other = colour.track[std::min(ch, colour.channels - 1)];
        for (size_t i = 0; i < track.size(); i++) {
            const auto &frame = track[i];
            auto &donor = other[std::min(other.size() - 1, i * other.size() / track.size())];
            std::array<double, bands> ratios{};
            double eb = 1.e-10, ed = 1.e-10;
            for (int j = 0; j < bands; j++) {
                eb += frame.energy[j];
                ed += donor.energy[j];
            }
            for (int j = 0; j < bands; j++)
                ratios[j] = std::sqrt((donor.energy[j] / ed + .0001) / (frame.energy[j] / eb + .0001));
            bins.fill({});
            change.fill({});
            for (auto &atom : frame.atoms) {
                const int k = atom.bin;
                double hz = k * base.rate / N;
                int g = band(hz);
                bins[k] = atom.value;
                change[k] = atom.value *
                            (morph.multiplier(k, g, hz, i * H / base.rate, ratios[g]) - Complex(1.f, 0.f));
                if (k > 0 && k < H) {
                    bins[N - k] = std::conj(bins[k]);
                    change[N - k] = std::conj(change[k]);
                }
            }
            fft.perform(bins.data(), out.data(), true);
            fft.perform(change.data(), alt.data(), true);
            int start = (int(i) - 1) * H;
            for (int j = std::max(0, -start); j < std::min(N, base.samples - start); ++j) {
                sum[start + j][0] += window()[j] * out[j].real();
                sum[start + j][1] += window()[j] * alt[j].real();
            }
        }
        // Complementary bands add back to the generated signal at unity, including the attack.
        for (int v = 0; v < 2; v++) {
            double low = 0, body = 0, air = 0;
            const double k0 = -std::expm1(-2 * peerk::pi * 80 / base.rate),
                         k1 = -std::expm1(-2 * peerk::pi * 325 / base.rate),
                         k2 = -std::expm1(-2 * peerk::pi * 2200 / base.rate);
            for (int i = 0; i < base.samples; i++) {
                double x = sum[i][v], time = i / base.rate;
                low += k0 * (x - low);
                body += k1 * (x - body);
                air += k2 * (x - air);
                double fast = std::exp(-time / .021), punch = (air - body) * std::exp(-time / .055);
                double click = (x - body) * fast;
                double split[5] = {low, body - low + (air - body - punch) * (1 - fast), punch * (1 - fast),
                                   click, (x - air) * (1 - fast)};
                for (int l = 0; l < 5; l++) {
                    auto &f = kit->layers[l][i];
                    (v == 0 ? f.base : f.change)[ch] = float(split[l]);
                }
            }
        }
    }
    return kit;
}
} // namespace spectrum
} // namespace pk
