#include "../src/StudioEditor.h"
#include <iostream>
#include <set>
#include <iomanip>
using namespace pk;
void need(bool x, const char *s) {
    if (!x)
        throw std::runtime_error(s);
}
struct Scores {
    double rho, snr, attack, corrSide;
};
Scores compare(const Wave &original, const Wave &generated, int offset, double rate) {
    double xx = 0, yy = 0, xy = 0, err = 0, xEarly = 0, yEarly = 0, xyEarly = 0, sx = 0, sy = 0, sxy = 0;
    for (size_t i = 0; i < original.size(); i++) {
        const auto src = original[i];
        const auto out = i + offset < generated.size() ? generated[i + offset] : Stereo{};
        for (int ch = 0; ch < 2; ch++) {
            double a = src[ch], b = out[ch];
            xx += a * a;
            yy += b * b;
            xy += a * b;
            err += (a - b) * (a - b);
            if (i < rate * .025) {
                xEarly += a * a;
                yEarly += b * b;
                xyEarly += a * b;
            }
        }
        double a = src[0] - src[1], b = out[0] - out[1];
        sx += a * a;
        sy += b * b;
        sxy += a * b;
    }
    return {xy / std::sqrt(std::max(1e-30, xx * yy)),
            10 * std::log10(std::max(1e-30, xx) / std::max(1e-30, err)),
            xyEarly / std::sqrt(std::max(1e-30, xEarly * yEarly)),
            sx > 1.e-7 ? sxy / std::sqrt(std::max(1e-30, sx * sy)) : 1.};
}
Wave hostRender(Studio &p, int samples, int note, bool trigger = true) {
    Wave audio(samples);
    AudioBuffer<float> block(2, 128);
    MidiBuffer midi;
    if (trigger)
        midi.addEvent(MidiMessage::noteOn(1, note, (uint8)127), 0);
    for (int i = 0; i < samples; i += 128) {
        block.clear();
        p.processBlock(block, midi);
        for (int j = 0; j < std::min(128, samples - i); ++j)
            audio[i + j] = {block.getSample(0, j), block.getSample(1, j)};
    }
    return audio;
}
void png(AudioProcessorEditor &ed, File f) {
    std::unique_ptr<FileOutputStream> out(f.createOutputStream());
    out->setPosition(0);
    out->truncate();
    need(PNGImageFormat().writeImageToStream(ed.createComponentSnapshot(ed.getLocalBounds()), *out), "png");
}
int main(int argc, char **argv) {
    ScopedJuceInitialiser_GUI gui;
    need(argc >= 2, "directory");
    File dir(String::fromUTF8(argv[1]));
    dir.createDirectory();
    Studio p;
    int count = 0;
    std::vector<double> overall, attackRatios, snr;
    std::cout << std::setprecision(7);
    StringArray styles{"Hardgroove",   "Industrial",  "Rumble", "Schranz", "Rawstyle",
                       "Zaag",         "909",         "Tonal",  "Raw",     "Hardcore",
                       "Reverse Bass", "Hard Techno", "Gated",  "Punch",   "Regular"};
    for (auto style : styles) {
        std::set<int> used;
        for (int j = 0; used.size() < 4 && j < 500; ++j) {
            uint32_t seed = 1423 + 1441 * j;
            String ref;
            auto selection = chooseMorph(p.profiles, style, seed, ref);
            int i = int(selection & 2047) - 1;
            if (i < 0 || !used.insert(i).second)
                continue;
            need(p.auditionBank(p.profiles[i].id, false, false), "source");
            auto original = std::atomic_load(&p.original);
            const auto &x = original->audio;
            p.prepareToPlay(original->rate, 128);
            p.generate(style, seed);
            need(p.anchorIndex == i && p.patch().spectral, "correct primary");
            int n = (int)x.size() + 128;
            auto y = hostRender(p, n, 41);
            double sr;
            int ch;
            auto offline = p.exportAudio(sr, ch);
            auto result = compare(x, y, 16, original->rate);
            overall.push_back(result.rho);
            attackRatios.push_back(result.attack);
            snr.push_back(result.snr);
            std::cout << style << " " << p.profiles[i].name << " rho=" << result.rho << " snr=" << result.snr
                      << " attack=" << result.attack << " side=" << result.corrSide << std::endl;
            if (used.size() == 1 &&
                (style == "Hardgroove" || style == "Industrial" || style == "Schranz" || style == "Rumble")) {
                writeWave(dir.getChildFile(style + "-original.wav"), x, sr);
                writeWave(dir.getChildFile(style + "-generated.wav"),
                          Wave(y.begin() + 16, y.begin() + 16 + x.size()), sr);
            }
            need(result.rho > .85, "waveform correlation below threshold");
            if (count == 0) {
                need(compare(x, offline, 16, sr).rho > .95, "offline tone");
                MemoryBlock state;
                p.getStateInformation(state);
                p.fittedPreset(0);
                p.setStateInformation(state.getData(), int(state.getSize()));
                need(p.anchorIndex == i && compare(offline, p.exportAudio(sr, ch), 0, sr).rho > .99999,
                     "recall");
                auto bankID = p.profiles[i].id;
                need(p.generateSelected(bankID) && p.pinned, "pin");
                p.value(p.coreCount + Variation, 90);
                auto one = p.exportAudio(sr, ch);
                p.vary();
                auto two = p.exportAudio(sr, ch);
                auto change = compare(one, two, 0, sr);
                need(change.rho < .99999 && p.anchorIndex == i, "distinct variations while pinned");
                p.value(p.coreCount + Variation, 0);
                auto base = p.exportAudio(sr, ch);
                p.value(p.coreCount + Variation, 100);
                need(compare(base, p.exportAudio(sr, ch), 0, sr).rho < .9999, "variation dial");
                p.value(p.coreCount + Variation, 22);
                auto tmp = dir.getChildFile("import-temp.wav");
                writeWave(tmp, x, sr);
                need(p.importReference(tmp), "import");
                tmp.deleteFile();
                auto exact = p.exportAudio(sr, ch);
                need(exact == x, "exact copy");
                p.generateFromReference();
                p.fire = false;
                need(p.anchorIndex == -2 && compare(x, p.exportAudio(sr, ch), 16, sr).rho > .95,
                     "imported spectrum after deletion");
                MemoryBlock imported;
                p.getStateInformation(imported);
                Studio fresh;
                fresh.prepareToPlay(sr, 128);
                fresh.setStateInformation(imported.getData(), int(imported.getSize()));
                need(fresh.anchorIndex == -2 && compare(x, fresh.exportAudio(sr, ch), 16, sr).rho > .95,
                     "reopen imported source");
                need(p.auditionAnchor(), "audition reference");
                auto direct = hostRender(p, n, 41, false);
                need(compare(x, direct, 0, sr).rho > .99999, "A/B button");
                p.generateSelected(bankID);
                std::unique_ptr<AudioProcessorEditor> editor(p.createEditor());
                editor->setSize(1160, 740);
                png(*editor, dir.getChildFile("Generador.png"));
                // Neutral controls should also act on the spectral synthesis path.
                auto dry = p.exportAudio(sr, ch);
                for (auto id : {"tune", "decay", "pitchDepth", "l3gain", "l1gain", "rumble", "drive",
                                "variation", "l1tune", "l2length"}) {
                    int k = p.index(id);
                    auto &d = p.defs[k];
                    float old = p.controls[k]->get();
                    p.value(k,
                            std::abs(old - d.lo) > .65 * (d.hi - d.lo) ? d.lo : d.lo + .85 * (d.hi - d.lo));
                    auto a = p.exportAudio(sr, ch);
                    auto delta = compare(dry, a, 0, sr);
                    need(delta.snr < 115, "control has no signal effect");
                    p.value(k, old);
                }
            }
            count++;
        }
    }
    p.generateOscillator("Hardgroove", 991);
    double sampleRate;
    int channels;
    auto pure = p.exportAudio(sampleRate, channels);
    need(p.freeMode && !p.patch().spectral && p.patch().sound.body && !pure.empty(),
         "independent oscillator");
    p.vary();
    auto different = p.exportAudio(sampleRate, channels);
    need(compare(pure, different, 0, sampleRate).rho < .99999, "fresh oscillator kick");
    need(count == 60, "60 distinct factory kicks");
    auto stats = [](std::vector<double> x) {
        std::sort(x.begin(), x.end());
        return std::make_pair(x.front(), (x[29] + x[30]) * .5);
    };
    auto a = stats(overall), b = stats(attackRatios), c = stats(snr);
    std::cout << "60 distinct references / 15 styles. Correlation min/median " << a.first << "/" << a.second
              << "; first 25 ms " << b.first << "/" << b.second << "; SNR dB " << c.first << "/" << c.second
              << std::endl;
}
