#pragma once
#include "Editor.h"
namespace pk {
inline void Editor::layers(Graphics &g) {
    auto ls = slots(t);
    auto l = ls.getChild(sel);
    int style = (int)val(t, "style");
    btn(
        g, styleName(t).toUpperCase() + juce::String::fromUTF8("  ▾"), 18, 126, 185, 39,
        [this] { chooseStyle(); }, 1);
    btn(
        g, "RANDOM", 209, 126, 130, 39,
        [this] {
            p.random();
            auditionAfter();
        },
        2);
    btn(g, tr("VARIAR CAPA", "ROLL LAYER"), 345, 126, 133, 39, [this] {
        p.random(sel);
        auditionAfter();
    });
    btn(g, "SEED " + String((int)val(t, "seed")), 484, 126, 176, 39, [this] {
        input("SEED", String((int)val(t, "seed")), [this](String s) {
            p.edit([&](Tree v) { reroll(v, p.bank, s.getIntValue()); });
            auditionAfter();
        });
    });
    btn(g, juce::String::fromUTF8("VIEW ▾"), 852, 126, 102, 39, [this] { waveMenu(); });
    btn(g, juce::String::fromUTF8("M / S ▾"), 960, 126, 140, 39, [this] {
        menu({"L / Stereo", "MID", "SIDE", "SUB < 120 Hz", "> 120 Hz"}, [=](int j) {
            channelView = j < 3 ? j : 1;
            zoomView = j < 3 ? 0 : j - 2;
        });
    });
    btn(g, "A / B", 752, 126, 94, 39, [this] { compare(); });
    wave(g, 18, 177, 1082, 151);
    int count = (int)val(t, "nslots", 6);
    for (int i = 6; i < 12; i++)
        if (str(ls.getChild(i), "id").isNotEmpty())
            count = 12;
    int rows = count == 12 ? 2 : 1, hh = rows == 2 ? 38 : 61;
    for (int i = 0; i < count; i++) {
        auto a = ls.getChild(i);
        float x = 18 + (i % 6) * 181, y = 342 + (i / 6) * (hh + 3);
        rect(g, x, y, 176, hh, i == sel ? paper : surface);
        rect(g, x, y, 4, hh, colour[i % 6]);
        auto fg = i == sel ? ink : paper;
        String name = str(a, "name");
        text(g,
             String(i + 1).paddedLeft('0', 2) + " / " + str(a, "role").toUpperCase() +
                 (val(a, "lock") ? "  [L]" : ""),
             x + 10, y + 3, 159, 16, 12, fg, true, true);
        text(g, name.isEmpty() ? "+" : name, x + 10, y + 16, 158, hh - 15, rows == 2 ? 12 : 14, fg, false);
        hits.push_back({{x, y, 176.f, (float)hh},
                        [=] {
                            sel = i;
                            sourceView = 1;
                        },
                        {},
                        [=] {
                            sel = i;
                            page = 4;
                            first = 0;
                        }});
    }
    int y = rows == 2 ? 427 : 413;
    btn(g, str(l, "role").toUpperCase() + juce::String::fromUTF8(" ▾"), 18, y, 125, 28, [=] {
        menu(roles, [=](int n) {
            p.edit([&](Tree s) {
                auto a = slots(s).getChild(sel);
                put(a, "role", roles[n]);
                put(a, "id", "");
                put(a, "name", "");
                reroll(s, p.bank, p.newSeed(), sel);
            });
            auditionAfter();
        });
    });
    toggle(g, "LOCK", 149, y, 65, layerAt(), "lock");
    toggle(g, "MUTE", 219, y, 67, layerAt(), "mute");
    toggle(g, "SOLO", 291, y, 65, layerAt(), "solo");
    toggle(g, "MIDI", 361, y, 63, layerAt(), "track");
    toggle(g, juce::String::fromUTF8("Ø"), 429, y, 47, layerAt(), "flip");
    btn(g, tr(juce::String::fromUTF8("BANCO ▸"), juce::String::fromUTF8("BANK ▸")), 482, y, 87, 28, [this] {
        page = 4;
        filter.clear();
        first = 0;
    });
    btn(g, "ALIGN", 575, y, 74, 28, [this] {
        comparison = p.copy();
        p.align(sel, false);
    });
    btn(g, "PHASE", 654, y, 75, 28, [this] {
        comparison = p.copy();
        p.align(sel, true);
    });
    toggle(g, tr("FIJAR POS.", "FIX POS."), 735, y, 100, layerAt(), "hand");
    btn(g, "6 / 12", 841, y, 75, 28, [=] { p.edit([&](Tree s) { put(s, "nslots", count == 6 ? 12 : 6); }); });
    btn(g, tr("VACIAR CAPA", "CLEAR SLOT"), 923, y, 177, 28, [this] {
        p.edit([&](Tree s) {
            auto a = slots(s).getChild(sel);
            if (!val(a, "lock")) {
                put(a, "id", "");
                put(a, "name", "");
            }
        });
    });
    float by = y + 38;
    prop(g, tr("NIVEL", "LEVEL"), 18, by, 210, layerAt(), "gain", -48, 10, 0, " dB");
    prop(g, "PITCH", 236, by, 210, layerAt(), "pitch", -24, 24, 0, " st");
    prop(g, "STRETCH", 454, by, 210, layerAt(), "stretch", .25, 8, 1, "x", 2);
    prop(g, "OFFSET", 672, by, 210, layerAt(), "offset", -100, 500, 0, " ms");
    prop(g, "CURVE", 890, by, 210, layerAt(), "curve", -2, 2, 0);
    by += 40;
    prop(g, "FADE IN", 18, by, 210, layerAt(), "in", 0, 180, .35, " ms");
    prop(g, "FADE OUT", 236, by, 210, layerAt(), "out", 0, 400, 5, " ms");
    prop(g, "TRIM IN", 454, by, 210, layerAt(), "start", 0, .99, 0, "", 3);
    prop(g, "TRIM OUT", 672, by, 210, layerAt(), "end", .01, 1, 1, "", 3);
    bar(
        g, tr(juce::String::fromUTF8("RAÍZ MIDI"), "ROOT MIDI"), 890, by, 210, -1, 96, val(l, "root", -1), {},
        [=](double v, bool h) { p.edit([=](Tree s) { put(layerAt()(s), "root", (int)std::round(v)); }, h); },
        0);
    by += 43;
    toggle(g, "MELODIC", 18, by, 106, root(), "melodic");
    toggle(g, "KEEP FADES", 130, by, 126, root(), "keep", true);
    toggle(g, "REPITCH", 262, by, 105, root(), "repitch");
    toggle(g, "FULL", 373, by, 73, root(), "full");
    btn(g, tr("IMPORTAR AUDIO", "IMPORT AUDIO"), 453, by, 160, 28, [this] {
        pick(tr("Seleccionar audio", "Choose audio"), "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3",
             FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, userDir(),
             [this](File f) {
                 if (p.importFile(f, sel, str(slots(t).getChild(sel), "role")))
                     auditionAfter();
             });
    });
    int note = (int)val(l, "note", -1);
    text(g,
         note < 0 ? tr(juce::String::fromUTF8("Raíz sin determinar"), "Root undetermined")
                  : "F0  " + MidiMessage::getMidiNoteName(note, true, true, 4) + "   " +
                        String((int)(val(l, "confidence") * 100)) + " %",
         635, by, 286, 28, 13, muted, false, true);
    if (str(l, "id") == "synth")
        btn(
            g, "ENGINE " + String(1 + (int)val(l, "synth")), 903, by, 197, 28,
            [this] {
                StringArray names;
                for (int i = 1; i <= 20; i++)
                    names.add("Peerk Kicks " + String(i).paddedLeft('0', 2));
                menu(names, [=](int n) {
                    p.edit([&](Tree s) { put(slots(s).getChild(sel), "synth", n); });
                    auditionAfter();
                });
            },
            1);
}
inline void Editor::rumble(Graphics &g) {
    text(g, "RUMBLE", 18, 119, 330, 51, 43, paper, true);
    toggle(g, tr("BLOQUEAR CADENAS", "LOCK CHAINS"), 772, 130, 165, [](Tree s) { return chains(s); }, "lock");
    btn(g, juce::String::fromUTF8("PRESET ▾"), 946, 130, 154, 28, [=] {
        menu({tr("Guardar cadenas", "Save chains"), tr("Cargar cadenas", "Load chains")},
             [=](int i) { preset(i == 0, "chains"); });
    });
    for (int j = 0; j < 3; j++) {
        auto c = chains(t).getChild(j);
        float x = 18 + j * 363;
        rect(g, x, 184, 355, 152, j == lane ? paper : surface);
        auto fg = j == lane ? ink : paper;
        rect(g, x, 184, 355, 5, colour[j]);
        text(g, "R" + String(j + 1), x + 11, 191, 94, 58, 50, fg, true);
        text(g, val(c, "on") ? "ON" : "OFF", x + 230, 202, 105, 26, 19, fg, true, true,
             Justification::centredRight);
        text(g, "TONE " + String(val(c, "tone"), 2) + "   DRIVE " + String(val(c, "drive"), 2), x + 12, 267,
             329, 25, 15, fg, false, true);
        text(g, "SPACE " + String(val(c, "space"), 2) + "   " + String(val(c, "volume"), 1) + " dB", x + 12,
             294, 329, 26, 15, fg, false, true);
        hits.push_back({{x, 184, 355, 152}, [=] { lane = j; }, {}, {}});
    }
    auto c = chains(t).getChild(lane);
    auto cl = chainAt();
    toggle(g, "ON", 18, 353, 64, cl, "on");
    toggle(g, "LOCK", 90, 353, 81, cl, "lock");
    btn(
        g, "RANDOM R" + String(lane + 1), 180, 353, 143, 28,
        [=] {
            p.edit([&](Tree s) {
                auto a = cl(s);
                if (val(chains(s), "lock") || val(a, "lock"))
                    return;
                RNG rng(p.newSeed());
                put(a, "on", true);
                for (auto key : {"tone", "space", "drive"})
                    put(a, key, .12 + .76 * rand01(rng));
                put(a, "order", rng() % 2 ? "0,1,2,3" : "1,0,3,2");
                put(a, "mode", (int)(rng() % 3));
            });
            auditionAfter();
        },
        2);
    btn(g, tr(juce::String::fromUTF8("FORMA DRIVE ▾"), juce::String::fromUTF8("DRIVE SHAPE ▾")), 330, 353,
        157, 28, [=] {
            menu({"Soft", "Hard", "Fold"}, [=](int n) { p.edit([&](Tree s) { put(cl(s), "mode", n); }); });
        });
    prop(g, tr("VOLUMEN", "VOLUME"), 18, 397, 262, cl, "volume", -48, 6, -7, " dB");
    prop(g, "TONE", 289, 397, 262, cl, "tone", 0, 1, .42);
    prop(g, "DRIVE", 560, 397, 262, cl, "drive", 0, 1, .2);
    prop(g, "SPACE", 831, 397, 269, cl, "space", 0, 1, .36);
    text(g, tr("ORDEN DE PROCESADO", "PROCESSING ORDER"), 18, 456, 450, 28, 16, muted, true, true);
    StringArray labels = {"ROOM", "FILTER", "DRIVE", "PULSE"};
    auto order = StringArray::fromTokens(str(c, "order"), ",", "");
    for (int j = 0; j < order.size(); j++) {
        int col = j % 6, row = j / 6;
        btn(g, String(j + 1) + "  /  " + labels[order[j].getIntValue()], 18 + col * 181, 492 + row * 35, 172,
            29, [=] {
                menu({tr("Mover antes", "Move earlier"),
                      tr(juce::String::fromUTF8("Mover después"), "Move later"), tr("Quitar", "Remove")},
                     [=](int n) {
                         auto arr = order;
                         if (n < 2)
                             arr.move(j, jlimit(0, arr.size() - 1, j + (n == 0 ? -1 : 1)));
                         else
                             arr.remove(j);
                         p.edit([&](Tree s) { put(cl(s), "order", arr.joinIntoString(",")); });
                     });
            });
    }
    btn(g, "+ MODULE", 18, 575, 147, 31, [=] {
        menu(labels, [=](int n) {
            auto a = order;
            if (a.size() < 12) {
                a.add(String(n));
                p.edit([&](Tree s) { put(cl(s), "order", a.joinIntoString(",")); });
            }
        });
    });
    btn(g, tr(juce::String::fromUTF8("MEZCLAR ▸"), juce::String::fromUTF8("BLEND ▸")), 171, 575, 155, 31,
        [this] {
            page = 2;
            sourceView = 3;
        });
}
inline void Editor::blendPage(Graphics &g) {
    auto b = mixAt();
    text(g, "BLEND", 18, 120, 326, 47, 39, paper, true);
    toggle(g, "LOCK BLEND", 648, 130, 139, b, "lock");
    btn(g, juce::String::fromUTF8("PRESET ▾"), 797, 130, 135, 28, [=] {
        menu({tr("Guardar blend", "Save blend"), tr("Cargar blend", "Load blend")},
             [=](int i) { preset(i == 0, "blend"); });
    });
    btn(g, juce::String::fromUTF8("VIEW ▾"), 941, 130, 159, 28, [this] { waveMenu(); });
    wave(g, 18, 175, 1082, 155);
    float y = 346;
    prop(g, "PUNCH", 18, y, 260, b, "dry", -48, 8, 0, " dB");
    prop(g, "RUMBLE", 289, y, 260, b, "wet", -48, 8, -4, " dB");
    prop(g, "PHASE", 560, y, 260, b, "phase", -180, 180, 0, juce::String::fromUTF8("°"), 0);
    prop(g, "MONO BASS", 831, y, 269, b, "mono", 0, 500, 130, " Hz", 0);
    y += 49;
    prop(g, "DUCK / LOW", 18, y, 260, b, "low", 0, 380, 95, " ms");
    prop(g, "DUCK / MID", 289, y, 260, b, "mid", 0, 380, 48, " ms");
    prop(g, "DUCK / HIGH", 560, y, 260, b, "high", 0, 380, 12, " ms");
    prop(g, "DUCK / CURVE", 831, y, 269, b, "curve", .25, 4, 1, "", 2);
    y += 49;
    prop(g, "LOW PASS", 18, y, 260, b, "cut", 60, 12000, 720, " Hz", 0);
    prop(g, "WIDTH", 289, y, 260, b, "width", 0, 2, 1, "x", 2);
    prop(g, "LOW SHELF", 560, y, 260, b, "tone", -12, 12, 0, " dB");
    prop(g, "CLIP GAIN", 831, y, 269, b, "pregain", -12, 18, 0, " dB");
    y += 50;
    toggle(g, "CLIP", 18, y, 92, b, "clipOn", true);
    toggle(g, "HARD CLIP", 117, y, 119, b, "hard");
    prop(g, "CEILING", 249, y, 256, b, "clip", -18, 0, -.6, " dB");
    toggle(g, "BYPASS BLEND", 545, 576, 165, b, "bypass");
    toggle(g, "3 BANDS", 715, 576, 113, b, "multi", true);
    toggle(g, "LINEAR PHASE", 835, 576, 156, b, "linear");
    prop(g, "LOW CROSS", 539, 501, 250, b, "split1", 45, 400, 135, " Hz", 0);
    prop(g, "HIGH CROSS", 799, 501, 301, b, "split2", 500, 6000, 1100, " Hz", 0);
    btn(g, "PUNCH", 18, 576, 113, 28, [this] { sourceView = 2; });
    btn(g, "RUMBLE", 139, 576, 116, 28, [this] { sourceView = 3; });
    btn(g, "SPECTRUM", 263, 576, 135, 28, [this] { sourceView = 5; });
    btn(g, "MASTER", 405, 576, 115, 28, [this] { sourceView = 0; });
}
inline void Editor::rackPage(Graphics &g) {
    auto r = rack(t);
    int total = r.getNumChildren();
    mod = jlimit(0, std::max(0, total - 1), mod);
    text(g, "FX RACK", 18, 120, 350, 49, 38, paper, true);
    btn(
        g, "+ MODULE", 539, 131, 129, 28,
        [=] {
            menu(effects, [this](int kind) {
                p.edit([&](Tree s) {
                    rack(s).addChild(module(kind), -1, nullptr);
                    mod = rack(s).getNumChildren() - 1;
                });
            });
        },
        2);
    toggle(g, "BYPASS", 674, 131, 104, [](Tree s) { return rack(s); }, "bypass");
    toggle(g, "LOCK", 784, 131, 80, [](Tree s) { return rack(s); }, "lock");
    btn(g, juce::String::fromUTF8("PRESET ▾"), 870, 131, 230, 28, [=] {
        menu({tr("Guardar rack", "Save rack"), tr("Cargar rack", "Load rack"),
              tr(juce::String::fromUTF8("Guardar módulo"), "Save module"),
              tr(juce::String::fromUTF8("Cargar módulo"), "Load module")},
             [=](int n) {
                 if (n < 2) {
                     preset(n == 0, "rack");
                     return;
                 }
                 pick("Module preset", "*.pkm",
                      n == 2 ? FileBrowserComponent::saveMode
                             : FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles,
                      userDir(), [=](File f) {
                          if (n == 2)
                              saveTree(rack(p.copy()).getChild(mod), f.withFileExtension("pkm"));
                          else {
                              auto m = readTree(f);
                              if (m.hasType("module"))
                                  p.edit([&](Tree s) {
                                      rack(s).addChild(m, -1, nullptr);
                                      mod = rack(s).getNumChildren() - 1;
                                  });
                          }
                      });
             });
    });
    for (int j = 0; j < std::min(9, total); j++) {
        int i = std::max(0, mod - 8) + j;
        if (i >= total)
            break;
        auto m = r.getChild(i);
        btn(
            g, String(i + 1).paddedLeft('0', 2) + "  /  " + effects[(int)val(m, "kind")], 18, 183 + j * 43,
            270, 37,
            [=] {
                mod = i;
                band = 0;
            },
            mod == i ? 1 : 0);
    }
    if (!total)
        return;
    auto m = r.getChild(mod);
    auto loc = fxAt();
    int kind = (int)val(m, "kind");
    text(g, effects[kind].toUpperCase(), 320, 180, 640, 45, 36, signal, true);
    toggle(g, "BYPASS", 321, 236, 99, loc, "bypass");
    btn(g, juce::String::fromUTF8("↑"), 427, 236, 54, 28, [=] {
        p.edit([&](Tree s) {
            int to = std::max(0, mod - 1);
            rack(s).moveChild(mod, to, nullptr);
            mod = to;
        });
    });
    btn(g, juce::String::fromUTF8("↓"), 486, 236, 54, 28, [=] {
        p.edit([&](Tree s) {
            int to = std::min(total - 1, mod + 1);
            rack(s).moveChild(mod, to, nullptr);
            mod = to;
        });
    });
    btn(g, "DUP", 547, 236, 77, 28, [=] {
        p.edit([&](Tree s) {
            rack(s).addChild(rack(s).getChild(mod).createCopy(), mod + 1, nullptr);
            ++mod;
        });
    });
    btn(g, juce::String::fromUTF8("−"), 632, 236, 60, 28,
        [=] { p.edit([&](Tree s) { rack(s).removeChild(mod, nullptr); }); });
    prop(g, "MIX", 321, 284, 250, loc, "mix", 0, 1, 1, "", 2);
    prop(g, "OUTPUT", 580, 284, 250, loc, "gain", -30, 12, 0, " dB");
    prop(g, "AMOUNT", 840, 284, 260, loc, "amount", 0, 1, .48, "", 2);
    if (kind == 1 || kind == 2) {
        if (kind == 2)
            btn(g, juce::String::fromUTF8("M / S ▾"), 322, 334, 132, 28, [=] {
                menu({"MID", "SIDE", "MID + SIDE"},
                     [=](int k) { p.edit([&](Tree s) { put(loc(s), "mode", k); }); });
            });
        int bands = m.getNumChildren();
        band = jlimit(0, std::max(0, bands - 1), band);
        btn(g, "BAND " + String(band + 1) + juce::String::fromUTF8(" ▾"), 466, 334, 154, 28, [=] {
            StringArray names;
            for (int j = 0; j < bands; j++)
                names.add("BAND " + String(j + 1));
            menu(names, [this](int j) { band = j; });
        });
        btn(g, "+ BAND", 633, 334, 120, 28, [=] {
            p.edit([&](Tree s) {
                auto a = loc(s);
                if (a.getNumChildren() < 12) {
                    a.addChild(module(1).getChild(0).createCopy(), -1, nullptr);
                    band = a.getNumChildren() - 1;
                }
            });
        });
        Locate bl = [=](Tree s) { return loc(s).getChild(band); };
        prop(g, "Hz", 322, 383, 250, bl, "hz", 20, 18000, 220, " Hz", 0);
        prop(g, "dB", 581, 383, 250, bl, "db", -24, 24, 0, " dB");
        prop(g, "Q", 840, 383, 260, bl, "q", .15, 15, .707, "", 2);
        btn(g, juce::String::fromUTF8("TYPE ▾"), 322, 434, 155, 28, [=] {
            menu({"Bell", "High pass", "Low pass", "Low shelf", "High shelf", "Notch"},
                 [=](int n) { p.edit([&](Tree s) { put(bl(s), "type", n); }); });
        });
    } else if (kind == 0 || kind == 7) {
        btn(g, juce::String::fromUTF8("MODE ▾"), 321, 341, 146, 28, [=] {
            menu(kind == 0 ? StringArray{"Soft", "Hard", "Fold", "Rectify", "Asymmetric", "Rational",
                                         "Draw symmetric", "Draw asymmetric"}
                           : StringArray{"Low pass", "High pass", "Band pass", "Notch", "Comb", "Phaser"},
                 [=](int n) { p.edit([&](Tree s) { put(loc(s), "mode", n); }); });
        });
        prop(g, kind == 0 ? "ASYM" : "CUTOFF", 322, 387, 350, loc, kind == 0 ? "curve" : "freq",
             kind == 0 ? -1 : 20, kind == 0 ? 1 : 18000, kind == 0 ? 0 : 2500, kind == 0 ? "" : " Hz");
        if (kind == 0 && (int)val(m, "mode") >= 6) {
            editCurve(g, {530, 438, 568, 159}, "transfer");
            btn(g, tr("PUNTOS X,Y", "X,Y POINTS"), 322, 448, 180, 28, [=] {
                input("Waveshaper x,y  [-1,1]", "-1,-1  -0.5,-0.75  0,0  0.5,0.75  1,1", [=](String raw) {
                    Tree list("transfer");
                    double prev = -2;
                    for (auto s : StringArray::fromTokens(raw, " ;", "")) {
                        if (!s.contains(","))
                            continue;
                        double x = s.upToFirstOccurrenceOf(",", false, false).getDoubleValue();
                        if (x <= prev || x < -1 || x > 1)
                            continue;
                        prev = x;
                        Tree pt("p");
                        put(pt, "x", x);
                        put(pt, "y",
                            jlimit(-1., 1., s.fromFirstOccurrenceOf(",", false, false).getDoubleValue()));
                        list.addChild(pt, -1, nullptr);
                    }
                    if (list.getNumChildren() > 1)
                        p.edit([&](Tree s) {
                            auto a = loc(s);
                            a.removeChild(a.getChildWithName("transfer"), nullptr);
                            a.addChild(list, -1, nullptr);
                        });
                });
            });
        }
    } else if (kind == 8) {
        btn(g, "LOAD IR", 321, 341, 155, 28, [=] {
            pick("Impulse response", "*.wav;*.aif;*.flac",
                 FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, userDir(),
                 [=](File f) { p.edit([&](Tree s) { put(loc(s), "ir", f.getFullPathName()); }); });
        });
        prop(g, "IR SPEED", 322, 391, 260, loc, "speed", .25, 4, 1, "x", 2);
        prop(g, "WIDTH", 590, 391, 249, loc, "width", 0, 2, 1);
        prop(g, "TONE", 847, 391, 253, loc, "tone", 100, 20000, 15000, " Hz");
        prop(g, "ENV / BEATS", 322, 443, 260, loc, "beats", .125, 8, 1, "", 3);
    } else if (kind == 6 || kind == 5) {
        prop(g, kind == 5 ? "MONO BASS" : "LOW CROSS", 322, 345, 300, loc, "freq", 20, kind == 5 ? 500 : 1000,
             120, " Hz", 0);
        if (kind == 6)
            prop(g, "HIGH CROSS", 635, 345, 300, loc, "cut2", 1200, 12000, 2600, " Hz", 0);
        if (kind == 6) {
            toggle(g, "LINEAR PHASE", 322, 400, 165, loc, "linear");
            prop(g, "TIME", 497, 396, 201, loc, "time", .2, 6, 1, "x", 2);
            for (int j = 0; j < 3; j++) {
                float x = 321 + j * 261;
                prop(g, StringArray{"LOW", "MID", "HIGH"}[j] + " / GAIN", x, 455, 250, loc, "bg" + String(j),
                     -18, 18, 0, " dB");
                prop(g, "UP", x, 501, 250, loc, "up" + String(j), 0, 1, .28);
                prop(g, "DOWN", x, 546, 250, loc, "down" + String(j), 0, 1, .68);
            }
        }
    } else if (kind == 3) {
        editCurve(g, {322, 392, 776, 190}, "points");
        btn(g, tr("DIBUJAR ENVOLVENTE", "DRAW ENVELOPE"), 321, 342, 270, 31, [=] {
            input("x,y  /  0..1", "0,1  0.15,0.8  0.5,0.3  1,0", [=](String s) {
                Tree points("points");
                double last = -1;
                for (auto pair : StringArray::fromTokens(s, " ;", "")) {
                    if (!pair.contains(","))
                        continue;
                    double x = pair.upToFirstOccurrenceOf(",", false, false).getDoubleValue(),
                           y = pair.fromFirstOccurrenceOf(",", false, false).getDoubleValue();
                    if (x <= last || x > 1 || x < 0)
                        continue;
                    last = x;
                    Tree n("p");
                    put(n, "x", x);
                    put(n, "y", jlimit(0., 2., y));
                    points.addChild(n, -1, nullptr);
                }
                if (points.getNumChildren() > 1)
                    p.edit([&](Tree s) {
                        auto a = loc(s);
                        a.removeAllChildren(nullptr);
                        a.addChild(points, -1, nullptr);
                    });
            });
        });
    }
}
inline void Editor::library(Graphics &g) {
    text(g, tr("BANCO", "BANK"), 18, 120, 270, 53, 40, paper, true);
    btn(g, filter.isEmpty() ? tr(juce::String::fromUTF8("TODAS ▾"), juce::String::fromUTF8("ALL ▾")) : filter,
        284, 132, 143, 29, [=] {
            auto f = roles;
            f.insert(0, "ALL");
            menu(f, [=](int j) {
                filter = j ? roles[j - 1] : String();
                first = 0;
            });
        });
    btn(g,
        search.isEmpty() ? tr(juce::String::fromUTF8("BUSCAR…"), juce::String::fromUTF8("SEARCH…")) : search,
        435, 132, 240, 29, [=] {
            input(tr("Buscar muestra", "Search sample"), search, [=](String s) {
                search = s;
                first = 0;
            });
        });
    btn(g, "+ FOLDER", 682, 132, 135, 29, [=] {
        pick(tr("Carpeta de muestras", "Sample folder"), {},
             FileBrowserComponent::openMode | FileBrowserComponent::canSelectDirectories, userDir(),
             [=](File folder) {
                 auto l = slots(t).getChild(sel);
                 auto files = folder.findChildFiles(File::findFiles, true, "*");
                 int added = 0;
                 for (auto f : files)
                     if (f.hasFileExtension("wav;aif;aiff;flac;mp3;ogg") &&
                         p.importFile(f, -1, str(l, "role", "Punch"), false))
                         ++added;
                 p.saveUserIndex();
                 message(String(added) + " WAV");
             });
    });
    btn(g, juce::String::fromUTF8("‹"), 825, 132, 52, 29, [=] { first = std::max(0, first - 11); });
    btn(g, juce::String::fromUTF8("›"), 883, 132, 52, 29, [=] { first += 11; });
    btn(g, "SLOT " + String(sel + 1), 940, 132, 160, 29, [=] {
        StringArray a;
        for (int i = 1; i <= 12; i++)
            a.add("SLOT " + String(i));
        menu(a, [=](int i) { sel = i; });
    });
    btn(
        g, "FAV", 835, 174, 88, 26,
        [=] {
            favoritesOnly = !favoritesOnly;
            first = 0;
        },
        favoritesOnly ? 1 : 0);
    auto fav = t.getChildWithName("favorites");
    auto selected = str(slots(t).getChild(sel), "id");
    btn(g, "+ / - FAV", 928, 174, 172, 26, [=] {
        if (selected.isEmpty())
            return;
        p.edit([&](Tree s) {
            auto f = s.getOrCreateChildWithName("favorites", nullptr);
            auto k = Identifier("s" + selected.replace("-", "_"));
            if (f.hasProperty(k))
                f.removeProperty(k, nullptr);
            else
                put(f, k, 1);
        });
    });
    btn(g, (bankGroup.isEmpty() ? tr("TODOS LOS ESTILOS", "ALL STYLES") : bankGroup.toUpperCase()) + String::fromUTF8(" ▾"),
        284, 172, 300, 30, [this] {
            StringArray groups;
            {
                const ScopedLock lock(p.mutex);
                for (const auto& item : p.bank.items) {
                    const auto name = item.group.isNotEmpty() ? item.group : tr("Usuario", "User");
                    groups.addIfNotAlreadyThere(name);
                }
            }
            groups.sort(true);
            groups.insert(0, tr("Todos los estilos", "All styles"));
            menu(groups, [this, groups](int i) {
                bankGroup = i ? groups[i] : String();
                first = 0;
            });
        });
    std::vector<Item> items;
    {
        ScopedLock guard(p.mutex);
        for (auto &it : p.bank.items)
            if ((!favoritesOnly || fav.hasProperty(Identifier("s" + it.id.replace("-", "_")))) &&
                (filter.isEmpty() || it.role == filter) &&
                (bankGroup.isEmpty() || bankGroup == (it.group.isNotEmpty() ? it.group : tr("Usuario", "User"))) &&
                (search.isEmpty() || (it.name + " " + it.group).containsIgnoreCase(search)))
                items.push_back(it);
    }
    std::stable_sort(items.begin(), items.end(), [](const Item& a, const Item& b) {
        const int groupOrder = a.group.compareIgnoreCase(b.group);
        if (groupOrder) return groupOrder < 0;
        return a.name.compareNatural(b.name) < 0;
    });
    first = jlimit(0, std::max(0, (int)items.size() - 11), first);
    text(g, String(items.size()) + " WAV", 18, 176, 250, 25, 15, acid, true, true);
    for (int j = 0; j < 11 && j + first < (int)items.size(); j++) {
        auto item = items[j + first];
        float y = 210 + j * 37;
        rect(g, 18, y, 1082, 33, j % 2 ? surface : ink);
        text(g, item.role.toUpperCase(), 27, y, 130, 33, 12, muted, true, true);
        text(g, item.name, 172, y, 606, 33, 15, paper, true);
        text(g, item.group.isNotEmpty() ? item.group : tr("Usuario", "User"), 790, y, 230, 33, 13, muted, false, true);
        text(g,
             item.note < 0 ? juce::String::fromUTF8("—")
                           : MidiMessage::getMidiNoteName(item.note, true, true, 4),
             1025, y, 65, 33, 13, acid, false, true);
        hits.push_back({{18, y, 1082, 33},
                        [=] {
                            p.selectItem(sel, item);
                            auditionAfter();
                            message(item.name);
                        },
                        {},
                        [=] { page = 0; }});
    }
}
inline void Editor::settings(Graphics &g) {
    text(g, tr("AJUSTES", "SETTINGS"), 18, 120, 540, 53, 40, paper, true);
    toggle(g, "ENGLISH", 929, 131, 171, root(), "lang");
    prop(g, "BPM", 18, 195, 255, root(), "bpm", 40, 300, 140, "", 1);
    toggle(g, "FOLLOW DAW", 283, 198, 150, root(), "follow", true);
    prop(g, "MASTER", 448, 195, 264, root(), "out", -30, 0, -1, " dB");
    toggle(g, "AUTO GAIN", 723, 198, 142, root(), "autoGain", true);
    prop(g, "ENGINE / SUB", 18, 253, 254, root(), "sub", 0, 2, 1, "x");
    prop(g, "ENGINE / DECAY", 283, 253, 254, root(), "synthDecay", .2, 3, 1, "x");
    prop(g, "ENGINE / ATTACK", 548, 253, 254, root(), "attack", 0, 2, 1, "x");
    prop(g, "ENGINE / DRIVE", 813, 253, 287, root(), "engineDrive", -12, 18, 0, " dB");
    prop(g, "ENGINE / RUMBLE", 18, 303, 254, root(), "engineRumble", 0, 1, 0, "", 2);
    prop(g, "PHASE BAND", 283, 303, 254, root(), "phaseHz", 45, 300, 120, " Hz", 0);
    bar(
        g, "MIDI ROOT", 548, 303, 254, 24, 72, val(t, "root", 41), {},
        [=](double v, bool h) { p.edit([=](Tree s) { put(s, "root", (int)std::round(v)); }, h); }, 0);
    btn(g, juce::String::fromUTF8("OVERSAMPLING ▾"), 813, 305, 287, 29, [=] {
        menu({"1x", "2x", "4x"}, [=](int i) { p.edit([&](Tree s) { put(s, "oversampling", i); }); });
    });
    text(g, tr(juce::String::fromUTF8("VARIACIÓN"), "VARIATION"), 18, 365, 440, 34, 22, muted, true);
    toggle(g, juce::String::fromUTF8("PITCH ±3"), 18, 408, 145, root(), "chaosPitch");
    toggle(g, "STRETCH", 173, 408, 142, root(), "chaosTime");
    toggle(g, "FX CHAIN", 325, 408, 144, root(), "chaosRack");
    toggle(g, "FX PRESETS", 479, 408, 152, root(), "chaosFX");
    btn(g, "FREE BUILD / ALL", 641, 408, 208, 28, [=] {
        p.edit([&](Tree s) {
            put(s, "style", styles.size() - 1);
            put(s, "nslots", 12);
            reroll(s, p.bank, p.newSeed(), -1, true);
        });
        auditionAfter();
    });
    btn(g, tr("VACIAR FREE BUILD", "EMPTY FREE BUILD"), 859, 408, 241, 28, [=] {
        p.edit([&](Tree s) {
            put(s, "style", styles.size() - 1);
            for (auto l : slots(s))
                if (!val(l, "lock")) {
                    put(l, "id", "");
                    put(l, "name", "");
                }
        });
    });
    bar(
        g, tr("HISTORIAL", "HISTORY"), 18, 465, 255, 25, 100, val(t, "history", 50), {},
        [=](double v, bool h) { p.edit([=](Tree s) { put(s, "history", (int)v); }, h); }, 0);
    btn(g, tr("RELOCALIZAR WAV", "RELINK WAV"), 285, 465, 212, 34, [=] {
        pick("Relink WAV", "*.wav;*.aif;*.flac",
             FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, userDir(),
             [=](File f) { p.importFile(f, sel, str(slots(t).getChild(sel), "role")); });
    });
    btn(g, tr("CARPETA DE ESTILO", "STYLE FOLDER"), 506, 465, 236, 34, [=] {
        selectPool([this](String name) { p.edit([&](Tree s) { put(s, "folderFilter", name); }); });
    });
    btn(g, tr("TODOS LOS BANCOS", "ALL BANKS"), 750, 465, 215, 34,
        [=] { p.edit([&](Tree s) { put(s, "folderFilter", ""); }); });
    btn(g, "ENGINE / EDIT", 18, 524, 180, 31, [this] { advancedEngine(); });
    btn(g, tr("GUARDAR ESTILO", "SAVE STYLE"), 207, 524, 191, 31, [this] { storeStyle(); });
    btn(g, "SLOT / POOL", 409, 524, 174, 31, [this] {
        selectPool([this](String name) { p.edit([&](Tree s) { put(slots(s).getChild(sel), "pool", name); }); });
    });
    prop(g, "SLOT / PROB", 598, 521, 231, layerAt(), "chance", 0, 1, 1, "", 2);
    text(g, "Peerk Kick Engine 2.3.1  /  " + String((int)p.bank.items.size()) + " WAV", 18, 583, 1020, 28, 15,
         muted, false, true);
}
} // namespace pk
