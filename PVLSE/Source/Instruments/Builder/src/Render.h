#pragma once
#include "Rumble.h"
namespace pk {
inline Stereo at(const Wave &w, double pos) {
    if (pos < 0 || pos >= w.size() || w.empty())
        return {0, 0};
    size_t a = (size_t)pos, b = std::min(a + 1, w.size() - 1);
    float f = pos - a;
    if (f == 0) return w[a];
    return {w[a][0] + f * (w[b][0] - w[a][0]), w[a][1] + f * (w[b][1] - w[a][1])};
}
inline Wave changeRate(const Wave &src, double step) {
    if (src.empty())
        return {};
    if (std::abs(step - 1) < 1e-8)
        return src;
    Wave result((size_t)std::min(4000000., std::ceil(src.size() / step)));
    for (size_t i = 0; i < result.size(); i++)
        result[i] = at(src, i * step);
    return result;
}
inline Wave stretchTime(const Wave &x, double factor, double sr) {
    if (x.empty() || std::abs(factor - 1) < .0001)
        return x;
    int len = jlimit(1, 4000000, (int)std::round(x.size() * factor));
    Wave out(len);
    if (x.size() < 80) {
        for (int i = 0; i < len; i++)
            out[i] = at(x, i / factor);
        return out;
    }
    // A kick's fundamental may take 30 ms to complete a cycle. Match the overlapping
    // stereo frames across a time-scaled window before placing each grain.
    const int grain = std::min((int)std::round(sr * .050), (int)x.size() / 2);
    const int hop = grain / 2, radius = (int)std::ceil(sr * .040);
    const int coarse = std::max(1, (int)std::round(sr * .00025));
    std::vector<float> weight(len), window(grain);
    for (int j = 0; j < grain; ++j)
        window[j] = float(.5 - .5 * std::cos(2 * MathConstants<double>::pi * (j + .5) / grain));
    for (int dst = 0; dst < len; dst += hop) {
        const int maxStart = (int)x.size() - grain;
        const int guess = jlimit(0, maxStart, (int)(dst / factor));
        int best = guess;
        if (dst) {
            const int lo = std::max(0, guess - radius), hi = std::min(maxStart, guess + radius);
            const int overlap = std::min(hop, len - dst);
            const int stride = std::max(1, overlap / 80);
            std::vector<Stereo> reference;
            reference.reserve(1 + overlap / stride);
            double refPower = 1e-15;
            for (int j = 0; j < overlap; j += stride) {
                const auto old = out[dst + j];
                const auto scale = 1.f / std::max(.0001f, weight[dst + j]);
                Stereo v{old[0] * scale, old[1] * scale};
                reference.push_back(v);
                refPower += v[0] * v[0] + v[1] * v[1];
            }
            double bestScore = -2.;
            auto tryPosition = [&](int pos) {
                double cross = 0., power = 1e-15;
                int j = pos;
                for (auto v : reference) {
                    const auto u = x[j];
                    cross += v[0] * u[0] + v[1] * u[1];
                    power += u[0] * u[0] + u[1] * u[1];
                    j += stride;
                }
                const auto score = cross / std::sqrt(power * refPower)
                                   - .0003 * std::abs(pos - guess) / radius;
                if (score > bestScore) {
                    bestScore = score;
                    best = pos;
                }
            };
            tryPosition(guess);
            for (int pos = lo; pos <= hi; pos += coarse)
                tryPosition(pos);
            const int coarseBest = best;
            for (int pos = std::max(lo, coarseBest - coarse); pos <= std::min(hi, coarseBest + coarse); ++pos)
                tryPosition(pos);
        }
        for (int j = 0; j < grain && dst + j < len && best + j < (int)x.size(); j++) {
            const float w = dst == 0 && j < hop ? 1.f : window[j];
            weight[dst + j] += w;
            for (int ch = 0; ch < 2; ch++)
                out[dst + j][ch] += w * x[best + j][ch];
        }
    }
    for (int i = 0; i < len; i++)
        if (weight[i] > 1e-6f)
            for (auto &v : out[i])
                v /= weight[i];
    return out;
}
inline Wave decodeAudio(std::unique_ptr<AudioFormatReader> reader, double target) {
    if (!reader || reader->sampleRate < 1000 || reader->lengthInSamples <= 0)
        return {};
    int n = (int)std::min<int64>(reader->lengthInSamples, (int64)(reader->sampleRate * 8.0));
    AudioBuffer<float> buf((int)jlimit<unsigned>(1, 2, reader->numChannels), n);
    if (!reader->read(&buf, 0, n, 0, true, true))
        return {};
    Wave x(n);
    for (int i = 0; i < n; i++)
        x[i] = {buf.getSample(0, i), buf.getSample(buf.getNumChannels() - 1, i)};
    return changeRate(x, reader->sampleRate / target);
}
inline Wave readAudio(File file, double target, AudioFormatManager &fm) {
    return decodeAudio(std::unique_ptr<AudioFormatReader>(fm.createReaderFor(file)),target);
}
inline Wave factoryAudio(const String& name, double target, AudioFormatManager& fm) {
    auto entry = factoryStream(name);
    if (!entry) return {};
    MemoryBlock data;
    if (!entry->readIntoMemoryBlock(data)) return {};
    auto stream = std::make_unique<MemoryInputStream>(std::move(data));
    return decodeAudio(std::unique_ptr<AudioFormatReader>(fm.createReaderFor(std::move(stream))),target);
}
inline Wave synth(Tree t, Tree l, double sr, int key) {
    auto vals = peerk::generate(jlimit(0, 19, (int)val(l, "synth")), 140);
    auto overrides = l.getChildWithName("engine");
    if (overrides.isValid())
        for (int k = 0; k < overrides.getNumProperties(); k++) {
            auto name = overrides.getPropertyName(k);
            auto found = vals.find(name.toString().toStdString());
            if (found != vals.end())
                found->second = (float)(double)overrides[name];
        }
    auto p = peerk::settingsOf(vals);
    p.bpm = val(t, "bpm", 140);
    p.oneShot = true;
    p.tracking = false;
    p.oversample = jlimit(0, 2, (int)val(t, "oversampling", 1));
    p.tune = (overrides.hasProperty("tune") ? p.tune : 440. * std::exp2((key - 69) / 12.));
    p.decay *= val(t, "synthDecay", 1);
    p.sub *= val(t, "sub", 1);
    p.transient *= val(t, "attack", 1);
    p.rumble = val(t, "engineRumble", 0);
    p.drive += val(t, "engineDrive", 0);
    p.bassMono = val(blend(t), "mono", 130);
    peerk::AudioEngine e;
    e.settings = p;
    e.prepare(sr);
    e.noteOn(36, 1);
    int length = jlimit(1024, (int)sr * 4, (int)std::ceil(sr * (p.decay * .001 * 1.5 + .12)));
    Wave out(length);
    for (int i = 0; i < length + e.latency(); i++) {
        auto a = e.tick();
        if (i >= e.latency())
            out[i - e.latency()] = a;
    }
    return out;
}
inline void fftConvolve(Wave &w, Wave h, double mix) {
    if (w.empty() || h.empty() || mix <= 0)
        return;
    int n = 1, order = 0;
    while (n < (int)(w.size() + h.size() - 1)) {
        n *= 2;
        ++order;
    }
    dsp::FFT fft(order);
    std::vector<std::complex<float>> a(n), b(n), fa(n), fb(n);
    for (int ch = 0; ch < 2; ch++) {
        std::fill(a.begin(), a.end(), 0);
        std::fill(b.begin(), b.end(), 0);
        for (size_t i = 0; i < w.size(); i++)
            a[i] = w[i][ch];
        for (size_t i = 0; i < h.size(); i++)
            b[i] = h[i][ch];
        fft.perform(a.data(), fa.data(), false);
        fft.perform(b.data(), fb.data(), false);
        for (int i = 0; i < n; i++)
            fa[i] *= fb[i];
        fft.perform(fa.data(), a.data(), true);
        for (size_t i = 0; i < w.size(); i++)
            w[i][ch] = (1 - mix) * w[i][ch] + mix * a[i].real();
    }
}
inline Wave linearLow(const Wave &w, double freq, double sr) {
    Wave low(w.size());
    constexpr int half = 96;
    std::array<double, half * 2 + 1> h{};
    double fc = jlimit(.0001, .48, freq / sr), sum = 0;
    for (int k = -half; k <= half; k++) {
        double a =
            k ? std::sin(2 * MathConstants<double>::pi * fc * k) / (MathConstants<double>::pi * k) : 2 * fc;
        double win = .42 + .5 * std::cos(MathConstants<double>::pi * k / half) +
                     .08 * std::cos(2 * MathConstants<double>::pi * k / half);
        sum += (h[k + half] = a * win);
    }
    for (size_t i = 0; i < w.size(); i++) {
        double l = 0, r = 0;
        for (int k = -half; k <= half; k++) {
            int j = (int)i + k;
            if (j >= 0 && j < (int)w.size()) {
                l += h[k + half] * w[j][0];
                r += h[k + half] * w[j][1];
            }
        }
        low[i] = {(float)(l / sum), (float)(r / sum)};
    }
    return low;
}
inline void runRack(Wave &wave, Tree r, double sr, double bpm, AudioFormatManager &fm) {
    if (val(r, "bypass") || wave.empty())
        return;
    for (auto m : r) {
        if (val(m, "bypass"))
            continue;
        double mix = val(m, "mix", 1), amount = val(m, "amount", .48), hz = val(m, "freq", 640),
               q = val(m, "q", .707), shape = val(m, "curve"), out = amp(val(m, "gain"));
        int kind = (int)val(m, "kind"), mode = (int)val(m, "mode");
        if (kind == 8) {
            Wave ir;
            String path = str(m, "ir");
            if (path.isNotEmpty())
                ir = readAudio(File(path), sr, fm);
            if (ir.empty()) {
                int n = (int)(sr * (.06 + .45 * amount));
                ir.resize(n);
                RNG rng(177);
                for (int i = 0; i < n; i++)
                    for (int ch = 0; ch < 2; ch++)
                        ir[i][ch] = (rand01(rng) * 2 - 1) * std::exp(-5. * i / n) * .022f;
                ir[std::min(n - 1, (int)(sr * .015))] = {.3, .25};
            }
            auto speed = val(m, "speed", 1);
            if (speed != 1)
                ir = changeRate(ir, speed);
            float k = coeff(val(m, "tone", 15000), sr), a = 0, b = 0;
            double width = val(m, "width", 1), beats = val(m, "beats", 1);
            for (size_t i = 0; i < ir.size(); i++) {
                float l = damp(ir[i][0], a, k), r = damp(ir[i][1], b, k);
                float mid = (l + r) * .5f, side = (l - r) * .5f * width;
                float env = jlimit(0., 1., 1. - i / (sr * 60. / bpm * beats));
                ir[i] = {(mid + side) * env, (mid - side) * env};
            }
            fftConvolve(wave, std::move(ir), mix);
            for (auto &a : wave)
                for (auto &x : a)
                    x *= out;
            continue;
        }
        peerk::Biquad eq[2][12];
        int bands = 0;
        for (auto band : m) {
            if (!band.hasType("band") || bands == 12)
                continue;
            peerk::Band b;
            b.type = (int)val(band, "type");
            b.freq = val(band, "hz", 220);
            b.gain = val(band, "db");
            b.q = val(band, "q", .707);
            for (auto &channel : eq)
                channel[bands].setup(b, sr);
            ++bands;
        }
        peerk::StereoControl mono;
        mono.prepare(sr, false, hz);
        float lo[2]{}, hi[2]{}, fast[2]{}, slow[2]{}, env[2][3]{}, previous[2]{}, filtered[2]{}, ap[2]{};
        float k1 = coeff(kind == 6 ? hz : std::max(35., hz), sr), k2 = coeff(val(m, "cut2", 2600), sr);
        float ca = coeff(65 + amount * 240, sr), cb = coeff(4 + amount * 25, sr);
        int delayN = jlimit(2, 8192, (int)(sr / std::max(30., hz)));
        Wave delay(delayN);
        int dpos = 0;
        bool linear = kind == 6 && val(m, "linear");
        Wave linearL, linearH;
        if (linear) {
            linearL = linearLow(wave, hz, sr);
            linearH = linearLow(wave, val(m, "cut2", 2600), sr);
        }
        double up[3]{}, down[3]{}, bandGain[3]{};
        for (int j = 0; j < 3; j++) {
            up[j] = val(m, "up" + String(j), .28);
            down[j] = val(m, "down" + String(j), .68);
            bandGain[j] = amp(val(m, "bg" + String(j)));
        }
        if (kind == 6) {
            double time = val(m, "time", 1);
            ca = coeff(125. / time, sr);
            cb = coeff(12. / time, sr);
        }
        float look[257]{};
        auto transfer = m.getChildWithName("transfer");
        if (kind == 0 && mode >= 6) {
            for (int j = 0; j <= 256; j++) {
                double x = j / 128. - 1.;
                float last = -1, previous = -1;
                look[j] = (float)x;
                for (auto pt : transfer) {
                    double next = val(pt, "x"), v = val(pt, "y");
                    if (x <= next) {
                        look[j] = (float)(previous +
                                          (v - previous) *
                                              jlimit(0., 1., (x - last) / std::max(.000001, next - last)));
                        break;
                    }
                    last = next;
                    previous = v;
                }
            }
        }
        auto shapePoint = [&](double u) {
            auto points = m.getChildWithName("points");
            if (!points.isValid() || points.getNumChildren() < 2)
                return 1. - amount * std::pow(u, 1. + 3 * shape);
            double lastT = 0, lastV = 1;
            for (auto p : points) {
                double end = val(p, "x"), v = val(p, "y", 1);
                if (u <= end) {
                    double f = jlimit(0., 1., (u - lastT) / std::max(.000001, end - lastT));
                    return lastV + (v - lastV) * std::pow(f, std::exp(val(p, "bend")));
                }
                lastT = end;
                lastV = v;
            }
            return lastV;
        };
        for (size_t i = 0; i < wave.size(); i++) {
            auto dry = wave[i], y = dry;
            if (kind == 2) {
                float mid = (y[0] + y[1]) * .5f, side = (y[0] - y[1]) * .5f;
                y = {mid, side};
            }
            if (kind == 5) {
                float mid = (y[0] + y[1]) * .5f, side = (float)mono.processSide((y[0] - y[1]) * .5f);
                y = {mid + side, mid - side};
            }
            double point = kind == 3 ? shapePoint(std::min(1., i / (sr * 60. / bpm))) : 1.;
            for (int ch = 0; ch < 2; ch++) {
                float x = y[ch];
                switch (kind) {
                case 0: {
                    auto clip = [&](float v) -> float {
                        v *= 1 + 10 * amount;
                        if (mode >= 6) {
                            float u = jlimit(-1.f, 1.f, v);
                            if (mode == 6)
                                u = std::abs(u);
                            float z = (u + 1) * 128;
                            int k = jlimit(0, 255, (int)z);
                            float y = look[k] + (look[k + 1] - look[k]) * (z - k);
                            return mode == 6 ? std::copysign(std::abs(y), v) : y;
                        }
                        switch (mode % 6) {
                        case 1:
                            return jlimit(-1.f, 1.f, v);
                        case 2:
                            return (float)std::asin(std::sin(v)) * .63662f;
                        case 3:
                            return std::abs(v) - .22f;
                        case 4:
                            return std::tanh(v * (v >= 0 ? 1 + .7 * shape : 1 - .7 * shape));
                        case 5:
                            return v / (1 + std::abs(v));
                        default:
                            return std::tanh(v);
                        }
                    };
                    float mid = (previous[ch] + x) * .5f;
                    float z = .25f * filtered[ch] + .5f * clip(mid) + .25f * clip(x);
                    filtered[ch] = clip(x);
                    previous[ch] = x;
                    x = z;
                    break;
                }
                case 1:
                case 2:
                    if (kind != 2 || mode == 2 || ch == mode)
                        for (int j = 0; j < bands; j++)
                            x = eq[ch][j].tick(x);
                    break;
                case 3:
                    x *= point;
                    break;
                case 4: {
                    float f = damp(std::abs(x), fast[ch], ca), s = damp(std::abs(x), slow[ch], cb);
                    x *= 1 + amount * 2 * jlimit(-.5f, 1.f, (f - s) / (s + .019f));
                    break;
                }
                case 5: {
                    float low = damp(x, lo[ch], k1);
                    x += low * (amp(amount * 4) - 1);
                    x = jlimit(-.98f, .98f, x);
                    break;
                }
                case 6: {
                    float a = linear ? linearL[i][ch] : damp(x, lo[ch], k1),
                          b = linear ? linearH[i][ch] : damp(x, hi[ch], k2);
                    float part[3] = {a, b - a, x - b};
                    x = 0;
                    for (int j = 0; j < 3; j++) {
                        float mag = std::abs(part[j]);
                        float e = damp(mag, env[ch][j], mag > env[ch][j] ? ca : cb);
                        float g = e > .32f ? std::pow(.32f / e, float(amount * down[j]))
                                           : 1 + float(amount * up[j]) * jlimit(0.f, 1.f, (.22f - e) / .22f);
                        x += part[j] * g * bandGain[j];
                    }
                    break;
                }
                case 7: {
                    float low = damp(x, lo[ch], k1), bp = damp(x - low, hi[ch], k1);
                    float apOut = ap[ch] - .72f * x;
                    ap[ch] = x + .72f * apOut;
                    float echo = delay[dpos][ch];
                    delay[dpos][ch] = x + echo * .4f;
                    switch (mode % 6) {
                    case 1:
                        x -= low;
                        break;
                    case 2:
                        x = bp;
                        break;
                    case 3:
                        x -= bp;
                        break;
                    case 4:
                        x += echo * .65f;
                        break;
                    case 5:
                        x = (x + apOut) * .5f;
                        break;
                    default:
                        x = low;
                    }
                    break;
                }
                }
                y[ch] = x;
            }
            if (kind == 2)
                y = {y[0] + y[1], y[0] - y[1]};
            for (int ch = 0; ch < 2; ch++)
                wave[i][ch] = (float)((dry[ch] + (y[ch] - dry[ch]) * mix) * out);
            if (++dpos == delayN)
                dpos = 0;
        }
    }
}
inline float reconstructedPeak(const Wave &w) {
    // Four-phase bandlimited interpolation; the zero phase is the original sample.
    constexpr int radius = 24;
    using Kernel = std::array<std::array<float, 2 * radius>, 3>;
    static const Kernel kernel = []() {
        Kernel k{};
        for (int ph = 1; ph < 4; ph++) {
            double sum = 0;
            for (int n = -radius + 1; n <= radius; n++) {
                double x = ph * .25 - n, win = .42 + .5 * std::cos(MathConstants<double>::pi * x / radius) +
                                               .08 * std::cos(2 * MathConstants<double>::pi * x / radius);
                sum += (k[ph - 1][n + radius - 1] =
                            std::sin(MathConstants<double>::pi * x) / (MathConstants<double>::pi * x) * win);
            }
            for (auto &a : k[ph - 1])
                a /= sum;
        }
        return k;
    }();
    float mx = 0;
    for (size_t i = 0; i < w.size(); i++) {
        mx = std::max({mx, std::abs(w[i][0]), std::abs(w[i][1])});
        for (const auto &row : kernel) {
            float l = 0, r = 0;
            for (int j = 0; j < 2 * radius; j++) {
                int n = (int)i + j - radius + 1;
                if (n < 0 || n >= (int)w.size())
                    continue;
                l += row[j] * w[n][0];
                r += row[j] * w[n][1];
            }
            mx = std::max({mx, std::abs(l), std::abs(r)});
        }
    }
    return mx;
}
struct Shot {
    Wave master, pre, punch, rumble;
    std::array<Wave, 3> lanes;
    std::array<Wave, 12> parts;
    StringArray missing;
    float gain = 1;
    int note = 41;
    double sr = 48000, bpm = 140;
};
inline void calibrate(Shot &s, float target) {
    float factor = target / s.gain;
    auto apply = [&](Wave &w) {
        for (auto &a : w)
            for (auto &v : a)
                v *= factor;
    };
    for (auto *w : {&s.master, &s.pre, &s.punch, &s.rumble})
        apply(*w);
    for (auto &w : s.parts)
        apply(w);
    for (auto &w : s.lanes)
        apply(w);
    s.gain = target;
}
struct RenderCache {
    std::map<String, Wave> files;
    AudioFormatManager fm;
    RenderCache() {
        fm.registerBasicFormats();
    }
};
inline Wave source(Tree t, Tree l, const Bank &b, RenderCache &cache, double sr) {
    auto id = str(l, "id");
    if (id == "synth")
        return synth(t, l, sr, (int)val(t, "root", 41));
    auto *e = b.get(id);
    String path = e ? e->path : str(l, "file");
    if (path.isEmpty())
        return {};
    String k = path + String(sr);
    auto it = cache.files.find(k);
    if (it == cache.files.end()) {
        auto a = e && e->group.isNotEmpty() ? factoryAudio(path, sr, cache.fm)
                                            : readAudio(File(path), sr, cache.fm);
        if (a.empty())
            return {};
        if (cache.files.size() > 42)
            cache.files.clear();
        it = cache.files.emplace(k, std::move(a)).first;
    }
    return it->second;
}
inline std::shared_ptr<Shot> render(Tree t, const Bank &bank, RenderCache &cache, double sr, int note,
                                    bool detail = true) {
    auto result = std::make_shared<Shot>();
    Shot &s = *result;
    s.sr = sr;
    s.note = note;
    s.bpm = jlimit(30., 400., val(t, "bpm", 140));
    auto ls = slots(t);
    bool solo = false;
    for (auto l : ls)
        solo |= (bool)val(l, "solo");
    size_t n = (size_t)std::round(sr * 60. / s.bpm);
    bool full = val(t, "full");
    size_t maxlen = n;
    std::array<bool, 12> tails{};
    for (int j = 0; j < std::min(12, ls.getNumChildren()); j++) {
        auto l = ls.getChild(j);
        auto id = str(l, "id");
        if (id.isEmpty() || val(l, "mute") || (solo && !val(l, "solo")))
            continue;
        auto x = source(t, l, bank, cache, sr);
        if (x.empty()) {
            s.missing.add(str(l, "name", id));
            continue;
        }
        size_t first = std::min(x.size() - 1, (size_t)(jlimit(0., .999, val(l, "start")) * x.size())),
               end = std::min(x.size(), (size_t)std::ceil(jlimit(.001, 1., val(l, "end", 1)) * x.size()));
        if (end <= first)
            continue;
        if (val(l, "cropMs") > 0)
            end = std::min(end, first + (size_t)(sr * val(l, "cropMs") * .001));
        Wave trim(x.begin() + first, x.begin() + end);
        double semis = val(l, "pitch");
        if (val(t, "melodic") && val(l, "track")) {
            int root = (int)val(l, "root", -1);
            if (root < 0)
                root = (int)val(l, "note", -1);
            if (root < 0)
                root = (int)val(t, "root", 41);
            semis += ((note % 12 + 12) % 12) - ((root % 12 + 12) % 12);
        }
        auto factor = std::exp2(semis / 12.);
        double time = jlimit(.25, 8., val(l, "stretch", 1));
        auto tuned = changeRate(trim, factor);
        if (val(t, "repitch"))
            tuned = changeRate(tuned, 1. / time);
        else
            tuned = stretchTime(tuned, time * factor, sr);
        int offset = (int)std::round(sr * .001 * val(l, "offset"));
        int length = jlimit(0, (int)sr * 8, (int)tuned.size() + offset);
        if (!full)
            length = std::min((int)n, length);
        s.parts[j].resize(length);
        float gain = amp(val(l, "gain")) * (val(l, "flip") ? -1 : 1);
        double fi = std::max(1., sr * .001 * val(l, "in", .35)),
               fo = std::max(1., sr * .001 * val(l, "out", 5)), curve = std::exp(val(l, "curve"));
        int articulation = (int)val(l, "articulation");
        for (int i = std::max(0, offset); i < length; i++) {
            int k = i - offset;
            if (k >= (int)tuned.size())
                break;
            double f = jlimit(0., 1., std::min(k / fi, (length - 1. - i) / fo));
            float g = gain * std::pow(f, curve);
            double beat = (i / sr) * s.bpm / 60.;
            if (articulation == 1)
                g *= jlimit(0., 1., beat * 2.7);
            else if (articulation == 2) {
                double u = std::fmod(beat * 4., 1.);
                g *= std::min(1., u * 18.) * std::exp(-2.2 * u);
            } else if (articulation == 3)
                g *= .28 + .72 * std::exp(-6 * std::fmod(beat * 4., 1.));
            s.parts[j][i] = {tuned[k][0] * g, tuned[k][1] * g};
        }
        maxlen = std::max(maxlen, (size_t)length);
        tails[j] = str(l, "role") == "Rumble";
    }
    if (full) {
        double tail = 0;
        for (auto c : chains(t))
            if (val(c, "on"))
                tail = std::max(tail, .65 + val(c, "space", .4) * 1.5);
        for (auto m : rack(t))
            if ((int)val(m, "kind") == 8 && !val(m, "bypass")) {
                double irTail = .6;
                auto file = str(m, "ir");
                if (file.isNotEmpty())
                    if (std::unique_ptr<AudioFormatReader> rd{cache.fm.createReaderFor(File(file))})
                        irTail = std::min(8., rd->lengthInSamples / rd->sampleRate);
                tail += irTail;
            }
        n = std::min((size_t)(sr * 12), maxlen + (size_t)(sr * tail));
    }
    RumbleGraph graph;
    graph.prepare(sr);
    BlendSpec cfg;
    cfg.read(t);
    graph.configure(cfg);
    graph.trigger();
    bool skipBlend = val(blend(t), "bypass");
    s.master.resize(n);
    if (detail) {
        s.pre.resize(n);
        s.punch.resize(n);
        s.rumble.resize(n);
        for (auto &a : s.lanes)
            a.resize(n);
    }
    int latency = cfg.linear && !skipBlend ? RumbleGraph::H : 0;
    for (size_t i = 0; i < n + latency; i++) {
        Stereo p{}, tail{};
        for (int j = 0; j < 12; j++)
            if (i < s.parts[j].size())
                for (int c = 0; c < 2; c++)
                    (tails[j] ? tail : p)[c] += s.parts[j][i][c];
        auto f = graph.tick(p, tail);
        if (skipBlend) {
            f.punch = p;
            f.tail = tail;
            f.stems = {};
            f.stems[0] = tail;
            for (int ch = 0; ch < 2; ch++)
                f.mix[ch] = p[ch] + tail[ch];
        }
        if (i < (size_t)latency)
            continue;
        size_t nout = i - latency;
        s.master[nout] = f.mix;
        if (detail) {
            s.pre[nout] = f.mix;
            s.punch[nout] = f.punch;
            s.rumble[nout] = f.tail;
            for (int j = 0; j < 3; j++)
                s.lanes[j][nout] = f.stems[j];
        }
    }
    runRack(s.master, rack(t), sr, s.bpm, cache.fm);
    float peak = 0;
    for (auto a : s.master)
        peak = std::max({peak, std::abs(a[0]), std::abs(a[1])});
    if (val(t, "autoGain"))
        peak = std::max(peak, reconstructedPeak(s.master) * 1.012f);
    s.gain = amp(val(t, "out", -1)) * (val(t, "autoGain") && peak > .0001f ? 1.f / peak : 1.f);
    auto finish = [&](Wave &w) {
        for (size_t i = 0; i < w.size(); i++) {
            float a = s.gain * (float)jlimit(0., 1., (double(n) - 1. - i) / std::max(1., sr * .002));
            for (auto &y : w[i])
                y *= a;
        }
    };
    finish(s.master);
    if (detail) {
        for (auto *w : {&s.pre, &s.punch, &s.rumble})
            finish(*w);
        for (auto &w : s.lanes)
            finish(w);
        for (auto &w : s.parts)
            if (!w.empty()) {
                w.resize(n);
                finish(w);
            }
    } else
        for (auto &w : s.parts)
            Wave().swap(w);
    return result;
}
inline bool writeWave(File f, const Wave &w, double sr, float trim = 1) {
    if (w.empty())
        return false;
    f.getParentDirectory().createDirectory();
    TemporaryFile temp(f);
    std::unique_ptr<FileOutputStream> o(temp.getFile().createOutputStream());
    if (!o || !o->openedOk())
        return false;
    // IEEE float stereo, little-endian RIFF.
    size_t bytes = w.size() * 8;
    o->write("RIFF", 4);
    o->writeInt((int)bytes + 36);
    o->write("WAVEfmt ", 8);
    o->writeInt(16);
    o->writeShort(3);
    o->writeShort(2);
    o->writeInt((int)sr);
    o->writeInt((int)sr * 8);
    o->writeShort(8);
    o->writeShort(32);
    o->write("data", 4);
    o->writeInt((int)bytes);
    if (trim == 1)
        o->write(w.data(), bytes);
    else {
        std::array<Stereo, 1024> block;
        for (size_t i = 0; i < w.size(); i += block.size()) {
            size_t n = std::min(block.size(), w.size() - i);
            for (size_t k = 0; k < n; k++)
                block[k] = {w[i + k][0] * trim, w[i + k][1] * trim};
            o->write(block.data(), n * sizeof(Stereo));
        }
    }
    o->flush();
    bool ok = o->getStatus().wasOk();
    o.reset();
    return ok && temp.overwriteTargetFileWithTemporary();
}
} // namespace pk
