#pragma once
#include "../Engine/Core/HarmonicModel.h"
namespace pk {
inline const std::vector<peerk::HarmonicShape> &harmonicShapes() {
    static const auto bank = [] {
        std::vector<peerk::HarmonicShape> result;
        auto stream = factoryStream("harmonics.bin");
        if (!stream || stream->readInt() != 0x53484b50)
            return result;
        int n = stream->readInt();
        if (n < 1 || n > 10000 || stream->readInt() != 32 || stream->readInt() != 128)
            return result;
        static_assert(sizeof(peerk::HarmonicShape) == 4 + 32 * (16 + 256));
        result.resize(n);
        int bytes = n * int(sizeof(peerk::HarmonicShape));
        if (stream->read(result.data(), bytes) != bytes)
            result.clear();
        return result;
    }();
    return bank;
}
inline peerk::HarmonicMorph unpackMorph(uint64_t code, const std::vector<peerk::HarmonicShape> &bank) {
    auto part = [&](int bit) { return int((code >> bit) & 2047) - 1; };
    int a = part(0), b = part(11), c = part(22);
    if (std::min({a, b, c}) < 0 || std::max({a, b, c}) >= int(bank.size()))
        return {};
    return {&bank[a], &bank[b], &bank[c], double((code >> 33) & 255) / 255.};
}
inline uint64_t chooseMorph(const std::vector<Profile> &profiles, String group, uint32_t seed,
                            String &label) {
    std::vector<int> full, punch, colour, click, other;
    for (int i = 0; i < int(profiles.size()); ++i) {
        auto &p = profiles[i];
        if (!(p.group == group || (group == "Rumble Clean" && (p.group == "909" || p.group == "Rumble")) ||
              (group == "Psy Techno" && (p.group == "Tonal" || p.group == "Punch")) ||
              (group == "Newstyle" && (p.group == "Hardcore" || p.group == "Gated"))))
            continue;
        other.push_back(i);
        if (p.role == "Full")
            full.push_back(i);
        if (p.role == "Punch")
            punch.push_back(i);
        if (p.role == "Crunch" || p.role == "Enhancer")
            colour.push_back(i);
        if (p.role == "Transient")
            click.push_back(i);
    }
    if (other.empty())
        return 0;
    auto &sources = full.empty() ? (punch.empty() ? other : punch) : full;
    std::mt19937 rng(seed);
    auto pick = [&](const auto &items) { return items[rng() % items.size()]; };
    int a = pick(sources), b = pick(full.empty() && !colour.empty() ? colour : sources);
    if (a == b && sources.size() > 1)
        b = sources[(std::find(sources.begin(), sources.end(), a) - sources.begin() + 1) % sources.size()];
    int c = pick(click.empty() ? sources : click);
    label = profiles[a].group + " / " + profiles[a].name + "  +  " + profiles[b].name + "  +  " +
            profiles[c].name;
    return uint64_t(a + 1) | (uint64_t(b + 1) << 11) | (uint64_t(c + 1) << 22) |
           (uint64_t(28 + rng() % 52) << 33);
}
inline peerk::Values fitHarmonics(const peerk::HarmonicMorph &m, String group, uint32_t seed) {
    auto v = peerk::defaults();
    auto blend = [&](double a, double b) { return peerk::HarmonicMorph::blend(a, b, m.mix); };
    std::mt19937 rng(seed + 119);
    auto unit = [&] { return rng() / double(std::mt19937::max()); };
    std::array<double, 32> amplitude{}, pitch{};
    for (int i = 0; i < 32; ++i) {
        auto &a = m.body->frames[i];
        auto &b = m.colour->frames[i];
        amplitude[i] = blend(a.energy, b.energy);
        pitch[i] = std::exp(blend(std::log(a.pitch), std::log(b.pitch)));
    }
    auto bass = pitch;
    std::sort(bass.begin() + 16, bass.end());
    double root = jlimit(29., 125., bass[21]);
    double duration = jlimit(.085, 2.1, blend(m.body->duration, m.colour->duration) * (.95 + .11 * unit()));
    double peak = std::max(.02, *std::max_element(amplitude.begin(), amplitude.end()));
    // A very fast impact may contain less than one measurable cycle. Keep the synthetic sweep short.
    double impact = std::max({pitch[1], pitch[2], pitch[3], root * 1.35});
    pitch[0] = std::max(pitch[0], impact * (1.12 + .30 * unit()));
    double depth = jlimit(4., 54., 12 * std::log2(*std::max_element(pitch.begin(), pitch.end()) / root));
    auto reduce = [&](const std::string &prefix, const auto &curve, double relativeEnd) {
        std::vector<int> keep{0, 31};
        while (keep.size() < 8) {
            double best = -1.;
            int selected = 0;
            for (size_t j = 1; j < keep.size(); ++j) {
                int lo = keep[j - 1], hi = keep[j];
                for (int k = lo + 1; k < hi; ++k) {
                    double u = double(k * k - lo * lo) / (hi * hi - lo * lo);
                    double err =
                        std::abs(curve[k] - ((1 - u) * curve[lo] + u * curve[hi])) + .00001 * (hi - lo);
                    if (err > best) {
                        best = err;
                        selected = k;
                    }
                }
            }
            keep.insert(std::lower_bound(keep.begin(), keep.end(), selected), selected);
        }
        v[prefix + "Count"] = 8;
        for (int i = 0; i < 8; i++) {
            int k = keep[i];
            std::string key = prefix + std::to_string(i);
            v[key + "t"] = k * k / 961.;
            v[key + "v"] = i == 7 ? relativeEnd : curve[k];
            v[key + "c"] = 0;
            v[key + "m"] = 0;
        }
    };
    for (auto &x : amplitude)
        x = jlimit(0., 1., x / peak);
    amplitude[0] = std::max(amplitude[0], .22);
    amplitude[31] = 0;
    reduce("amp", amplitude, 0);
    double sweepLen = std::min(.28, duration);
    std::array<double, 32> sweep{};
    for (int i = 0; i < 32; i++) {
        auto t = m.position((i * i / 961.) * sweepLen / duration);
        double hz = peerk::HarmonicMorph::blend(pitch[t.a], pitch[t.b], t.mix);
        sweep[i] = jlimit(0., 1., 12 * std::log2(hz / root) / depth);
    }
    reduce("pitch", sweep, sweep.back());
    v["tune"] = root * std::exp2((unit() - .5) * .045);
    v["pitchDepth"] = depth;
    v["decay"] = duration * 1000;
    v["pitchTime"] = sweepLen * 1000;
    v["sub"] = .66;
    v["l0gain"] = .11 + .045 * unit();
    v["l1gain"] = .83 + .10 * unit();
    v["l2gain"] = .055 + .06 * unit();
    v["l3gain"] = .55 + .24 * unit();
    v["l4gain"] = .35;
    v["attack"] = .12 + .2 * unit();
    v["l3length"] = .80 + .42 * unit();
    v["transient"] = .83;
    v["wave"] = 0;
    v["l1length"] = 1;
    v["l0length"] = .96;
    v["l1phase"] = 0;
    v["algorithm"] = 2;
    v["drive"] = 2.0 + 2.8 * unit();
    v["driveMix"] = .08 + .07 * unit();
    v["compMix"] = .07;
    v["clip"] = 0;
    v["limit"] = -.7;
    v["output"] = -1.1;
    v["ratio"] = 1.6;
    v["tracking"] = 1;
    v["root"] = 41;
    v["bassMono"] = 120;
    v["rumble"] = (group == "Rumble" || group == "Rumble Clean") ? .15 + .08 * unit() : .025 + .025 * unit();
    v["rumbleFeedback"] = .22;
    v["rumbleTime"] = .33;
    if (group == "Psy Techno") {
        v["rumble"] = .012;
        v["decay"] = std::min(310.f, v["decay"]);
    }
    if (group == "Rumble Clean")
        v["driveMix"] = .035;
    if (group == "Newstyle") {
        v["drive"] += 3;
        v["driveMix"] += .10f;
    }
    return v;
}
} // namespace pk
