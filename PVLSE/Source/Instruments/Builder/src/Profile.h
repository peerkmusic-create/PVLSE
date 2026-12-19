#pragma once
#include "Resynthesis.h"
namespace pk {
struct Profile {
    String id, group, role, name;
    std::array<double, 55> v{};
};
inline std::vector<Profile> loadProfiles() {
    std::vector<Profile> profiles;
    auto data = factoryStream("profiles.tsv");
    if (!data)
        return profiles;
    for (auto line : StringArray::fromLines(data->readEntireStreamAsString())) {
        auto a = StringArray::fromTokens(line, "\t", "");
        if (a.size() != 59)
            continue;
        Profile p{a[0], a[1], a[2], a[3]};
        for (int i = 0; i < 55; i++)
            p.v[i] = a[4 + i].getDoubleValue();
        profiles.push_back(p);
    }
    return profiles;
}
inline peerk::Values compose(const std::vector<Profile> &profiles, String group, uint32_t seed,
                             String *sources = nullptr) {
    std::vector<const Profile *> body, click, all;
    for (auto &p : profiles)
        if (group.isEmpty() || p.group == group ||
            (group == "Rumble Clean" && (p.group == "909" || p.group == "Rumble")) ||
            (group == "Psy Techno" && (p.group == "Tonal" || p.group == "Punch")) ||
            (group == "Newstyle" && (p.group == "Hardcore" || p.group == "Gated"))) {
            all.push_back(&p);
            if (p.role == "Full" || p.role == "Punch")
                body.push_back(&p);
            if (p.role == "Transient" || p.role == "Full")
                click.push_back(&p);
        }
    std::mt19937 rng(seed);
    auto unit = [&] { return rng() / (double)std::mt19937::max(); };
    auto values = peerk::defaults();
    if (all.empty())
        return values;
    if (body.empty())
        body = all;
    if (click.empty())
        click = all;
    auto &a = *body[rng() % body.size()];
    auto &b = *all[rng() % all.size()];
    auto &c = *click[rng() % click.size()];
    double blend = .22 + .40 * unit();
    auto feature = [&](int i) { return a.v[i] * (1 - blend) + b.v[i] * blend; };
    double dur = jlimit(
        .10, 1.8,
        std::exp(std::log(std::max(.08, a.v[0])) * (1 - blend) + std::log(std::max(.08, b.v[0])) * blend) *
            (.87 + .25 * unit()));
    double fundamental = jlimit(29., 117., feature(1) * std::exp2((unit() - .5) * .11)),
           grit = jlimit(0., 1., feature(5)), late = feature(6), bright = jlimit(.03, 1., c.v[4]);
    values["tune"] = fundamental;
    values["decay"] = dur * 1000;
    values["attack"] = .18 + unit() * .75;
    values["pitchTime"] = jlimit(10., 125., dur * 110 * (.68 + unit()));
    values["pitchDepth"] =
        jlimit(9., 53., 12 * std::log2(std::max(1.05, feature(2) / fundamental)) + 10 + unit() * 11);
    values["sub"] = jlimit(.14, 1., feature(3));
    values["l0gain"] = .2 + .65 * values["sub"];
    values["l1gain"] = .55 + .36 * unit();
    values["l2gain"] = .24 + .52 * grit;
    values["l3gain"] = jlimit(.12, .95, .17 + .75 * bright);
    values["l4gain"] = .015 + .25 * grit;
    values["l3tune"] = int(unit() * 15) - 7;
    values["l3length"] = .32 + unit() * 1.36;
    values["l3phase"] = unit();
    values["transient"] = .4 + .55 * bright;
    values["drive"] = 2 + 23 * grit;
    values["driveMix"] = .1 + .75 * grit;
    values["algorithm"] = grit > .57 ? int(2 + rng() % 5) : 2;
    values["wave"] = grit > .53 ? (rng() % 3) + 1 : 0;
    values["l1drive"] = grit * 6;
    values["pitch0c"] = .13 + unit() * .37;
    values["ampCount"] = 8;
    values["pitchCount"] = 4;
    double peak = .05;
    for (int i = 0; i < 24; i++)
        peak = std::max(peak, feature(i + 7));
    const double times[] = {0, .024, .065, .14, .29, .51, .76, 1};
    for (int i = 0; i < 8; i++) {
        std::string prefix = "amp" + std::to_string(i);
        double x = times[i] * 23;
        int j = int(x);
        double env = feature(7 + j) * (1 - x + j) + feature(7 + std::min(23, j + 1)) * (x - j);
        values[prefix + "t"] = times[i];
        values[prefix + "v"] = i == 7 ? 0 : jlimit(.08, 1., env / peak);
        values[prefix + "c"] = .03;
        values[prefix + "m"] = 1;
    }
    values["l2length"] = .3 + unit() * .65;
    values["l0length"] = .78 + late * .38;
    values["l1phase"] = unit() * .18;
    values["rumble"] = jlimit(.01, .66, late * (group == "Rumble" ? .88 : .38));
    values["rumbleFeedback"] = .13 + .44 * late;
    values["rumbleTime"] = .25 + .36 * late;
    values["output"] = -3;
    values["limit"] = -1;
    values["ratio"] = 2.2;
    values["threshold"] = -12;
    values["compMix"] = .42;
    values["tracking"] = 1;
    values["root"] = 41;
    values["oversample"] = 1;
    values["bassMono"] = 120;
    if (group == "Rumble Clean") {
        values["wave"] = 0;
        values["driveMix"] *= .33f;
        values["rumble"] += .14f;
    }
    if (group == "Psy Techno") {
        values["rumble"] = .025f;
        values["pitchTime"] = 22 + unit() * 19;
        values["transient"] = .8f;
        values["decay"] = std::min(values["decay"], 320.f);
    }
    if (group == "Newstyle") {
        values["l2gain"] = .8f;
        values["driveMix"] = .68f;
        values["drive"] = 14 + unit() * 6;
        values["rumble"] *= .48f;
    }
    if (sources)
        *sources = a.group + " / " + a.name + "  +  " + b.name + "  +  " + c.name;
    return values;
}
} // namespace pk
namespace pk {
inline Profile measureReference(const Material &m) {
    Profile result{};
    result.id = "reference";
    result.group = "Referencia";
    result.name = "Kick 1";
    result.role = "Full";
    auto &v = result.v;
    size_t n = m.audio.size();
    if (!n)
        return result;
    std::array<double, 24> energy{}, top{};
    std::array<int, 24> counts{};
    double lp = 0, mid = 0, power = 0, bass = 0, grain = 0, attack = 0, topAttack = 0, early = 0, late = 0;
    const int stride = std::max(1, (int)(m.rate / 4000));
    std::vector<double> samples;
    for (size_t i = 0; i < n; ++i) {
        double x = .5 * (m.audio[i][0] + m.audio[i][1]);
        lp += (1 - std::exp(-2 * peerk::pi * 160 / m.rate)) * (x - lp);
        mid += (1 - std::exp(-2 * peerk::pi * 1400 / m.rate)) * (x - mid);
        int j = (int)std::min<size_t>(23, i * 24 / n);
        energy[j] += x * x;
        top[j] += (x - mid) * (x - mid);
        counts[j]++;
        power += x * x;
        bass += lp * lp;
        grain += (mid - lp) * (mid - lp);
        (i < n / 2 ? early : late) += x * x;
        if (i < m.rate * .030) {
            attack += x * x;
            topAttack += (x - mid) * (x - mid);
        }
        if (i % stride == 0)
            samples.push_back(lp);
    }
    const double sr = m.rate / stride;
    auto f0 = [&](double begin, double end, double fallback) {
        int a = int(sr * begin), b = std::min((int)samples.size(), int(sr * end));
        double best = .35;
        int selected = 0;
        for (int lag = std::max(2, (int)(sr / 190)); lag <= sr / 29 && lag < (b - a) / 2; lag++) {
            double xy = 0, xx = 1e-14, yy = 1e-14;
            for (int i = a; i + lag < b; i += 2) {
                auto x = samples[i], y = samples[i + lag];
                xy += x * y;
                xx += x * x;
                yy += y * y;
            }
            double score = xy / std::sqrt(xx * yy) - .02 * lag / sr;
            if (score > best + .0003) {
                best = score;
                selected = lag;
            }
        }
        return selected ? sr / selected : fallback;
    };
    v[0] = n / m.rate;
    v[1] = f0(.055, .32, 48);
    v[2] = f0(.002, .09, 2 * v[1]);
    v[3] = std::sqrt(bass / (1e-12 + power));
    v[4] = std::sqrt(topAttack / (1e-12 + attack));
    v[5] = std::sqrt(grain / (1e-12 + power));
    v[6] = std::min(1., std::sqrt(late / (early + 1e-12)));
    for (int j = 0; j < 24; ++j) {
        energy[j] = std::sqrt(energy[j] / std::max(1, counts[j]));
        top[j] = std::sqrt(top[j] / std::max(1, counts[j]));
    }
    double mx = *std::max_element(energy.begin(), energy.end()) + 1e-12,
           hx = *std::max_element(top.begin(), top.end()) + 1e-12;
    for (int j = 0; j < 24; j++) {
        v[7 + j] = energy[j] / mx;
        v[31 + j] = top[j] / hx;
    }
    return result;
}
} // namespace pk
