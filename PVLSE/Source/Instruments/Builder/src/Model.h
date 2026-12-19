#pragma once
#if PK_HEADLESS
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_data_structures/juce_data_structures.h>
#else
#include <juce_audio_utils/juce_audio_utils.h>
#endif
#include <juce_dsp/juce_dsp.h>
#include "../Engine/Core/Generator.h"
#include "../Engine/Core/AudioEngine.h"
#include "Factory.h"
#include <map>
#include <random>
namespace pk {
using namespace juce;
using Tree = ValueTree;
using Stereo = std::array<float, 2>;
using Wave = std::vector<Stereo>;
inline double val(Tree t, Identifier k, double d = 0) {
    return (double)t.getProperty(k, d);
}
inline String str(Tree t, Identifier k, String d = {}) {
    return t.getProperty(k, d).toString();
}
template <class V> void put(Tree t, const Identifier &k, V v) {
    t.setProperty(k, var(v), nullptr);
}
inline const StringArray styles = {"Rumble",     "Rumble Clean", "Industrial", "Reverse Bass",
                                   "Psy Techno", "Schranz",      "Newstyle",   "Rawstyle",
                                   "Zaag",       "Hardgroove",   "Free Build"};
inline const StringArray roles = {"Punch", "Crunch", "Transient", "Enhancer", "Rumble", "Full", "Synth"};
inline const StringArray effects = {"Drive",     "Equalizer", "Mid/Side EQ", "Kick Shape", "Transient",
                                    "Finalizer", "Multiband", "Filter",      "Convolver"};
inline File userDir() {
    return File::getSpecialLocation(File::userApplicationDataDirectory).getChildFile("PEERK/Kick Builder");
}
inline File bankDir() {
    auto override = SystemStats::getEnvironmentVariable("PEERK_KICK_BANK", "");
    if (override.isNotEmpty())
        return File(override);
    auto adjacent = File::getSpecialLocation(File::currentExecutableFile).getSiblingFile("Bank");
    if (adjacent.getChildFile("catalog.tsv").existsAsFile())
        return adjacent;
    return File::getSpecialLocation(File::commonApplicationDataDirectory)
        .getChildFile("PEERK/Kick Builder/Bank");
}
struct Item {
    String id, role, tags, name, path;
    int note = -1;
    float confidence = 0;
    String group;
};
struct Bank {
    std::vector<Item> items;
    std::map<String, int> index;
    File dir;
    int userSampleNumber = 0;
    void add(Item e) {
        if (index.count(e.id))
            return;
        if (e.id.startsWith("user-")) e.name = "Kick " + String(++userSampleNumber);
        index[e.id] = int(items.size());
        items.push_back(std::move(e));
    }
    void load(File root) {
        dir = root;
        items.clear();
        index.clear();
        userSampleNumber = 0;
        auto manifest = factoryStream("catalog.tsv");
        if (!manifest) return;
        for (auto line : StringArray::fromLines(manifest->readEntireStreamAsString())) {
            auto f = StringArray::fromTokens(line, "\t", "");
            if (f.size() != 12) continue;
            add({f[0], f[1], f[2], f[3], f[4], f[5].getIntValue(), f[6].getFloatValue(), f[11]});
        }
    }
    void refreshSampleLabels(Tree node) {
        if (node.hasType("layer")) {
            auto id = str(node, "id");
            if (id.startsWith("user-") && !get(id))
                add({id, str(node,"role"), "User", {}, str(node,"file"), (int)val(node,"note",-1), (float)val(node,"confidence")});
            if (auto* e = get(id)) {
                put(node, "name", e->name);
                put(node, "file", e->path);
            }
        }
        for (auto child : node) refreshSampleLabels(child);
    }
    const Item *get(String id) const {
        auto i = index.find(id);
        return i == index.end() ? nullptr : &items[(size_t)i->second];
    }
};
inline Tree layer(int i) {
    Tree l("layer");
    put(l, "i", i);
    put(l, "role", i == 0 ? "Punch" : "Transient");
    put(l, "gain", 0.0);
    put(l, "stretch", 1.0);
    put(l, "end", 1.0);
    put(l, "out", 5.0);
    put(l, "in", .35);
    put(l, "root", -1);
    return l;
}
inline Tree module(int kind) {
    Tree t("module");
    put(t, "kind", kind);
    put(t, "mix", 1.);
    put(t, "amount", .48);
    put(t, "freq", kind == 5 ? 120. : kind == 7 ? 2500. : 640.);
    put(t, "q", .707);
    put(t, "gain", 0.);
    put(t, "curve", 0.);
    put(t, "cut2", 2600.);
    if (kind == 1 || kind == 2) {
        Tree b("band");
        put(b, "hz", 220.);
        put(b, "db", 0.);
        put(b, "q", .707);
        put(b, "type", 0);
        t.addChild(b, -1, nullptr);
    }
    return t;
}
inline void factoryRack(Tree rack, int style) {
    static constexpr int recipes[10][3] = {{1, 8, 5}, {1, 4, 5}, {7, 0, 5}, {3, 0, 5}, {3, 1, 5},
                                           {4, 6, 5}, {0, 4, 5}, {6, 0, 5}, {0, 2, 5}, {4, 1, 5}};
    rack.removeAllChildren(nullptr);
    for (int j = 0; j < 3; j++) {
        int k = recipes[jlimit(0, 9, style)][j];
        auto m = module(k);
        put(m, "amount", k == 5 ? .16 : style == 8 ? .72 : .34);
        if (k == 8)
            put(m, "mix", .09);
        if (k == 0) {
            put(m, "mix", style == 8 ? .62 : .28);
            put(m, "mode", style == 8 ? 2 : 0);
        }
        if (k == 7)
            put(m, "freq", 8200.);
        if (k == 6)
            put(m, "freq", 145.);
        if (k == 1 || k == 2) {
            auto b = m.getChild(0);
            put(b, "hz", style == 9 ? 95. : 310.);
            put(b, "db", style == 9 ? 1.4 : -1.6);
            if (k == 2)
                put(m, "mode", 1);
        }
        rack.addChild(m, -1, nullptr);
    }
}
inline Tree chain(int i) {
    Tree c("chain");
    put(c, "on", i == 0);
    put(c, "volume", -7. - i * 3);
    put(c, "tone", .42 + .1 * i);
    put(c, "space", .36 + .13 * i);
    put(c, "drive", .20 + .12 * i);
    put(c, "order", "0,1,2,3");
    put(c, "mode", i);
    return c;
}
inline Tree initial() {
    Tree t("PeerkKickBuilder");
    put(t, "version", 1);
    put(t, "style", 0);
    put(t, "seed", 140);
    put(t, "bpm", 140.);
    put(t, "follow", 1);
    put(t, "root", 41);
    put(t, "out", -1.);
    put(t, "autoGain", 1);
    put(t, "keep", 1);
    put(t, "nslots", 6);
    put(t, "preset", 0);
    put(t, "history", 50);
    put(t, "lang", 0);
    Tree ls("layers"), cs("chains"), fx("rack"), blend("blend");
    for (int i = 0; i < 12; i++)
        ls.addChild(layer(i), -1, nullptr);
    for (int i = 0; i < 3; i++)
        cs.addChild(chain(i), -1, nullptr);
    put(blend, "wet", -4.);
    put(blend, "dry", 0.);
    put(blend, "low", 95.);
    put(blend, "mid", 48.);
    put(blend, "high", 12.);
    put(blend, "cut", 720.);
    put(blend, "mono", 130.);
    put(blend, "width", 1.);
    put(blend, "clip", -0.6);
    put(blend, "clipOn", 1);
    put(blend, "tone", 0.);
    put(blend, "pregain", 0.);
    put(blend, "curve", 1.);
    for (auto k : {ls, cs, fx, blend})
        t.addChild(k, -1, nullptr);
    return t;
}
inline Tree slots(Tree t) {
    return t.getChildWithName("layers");
}
inline Tree chains(Tree t) {
    return t.getChildWithName("chains");
}
inline Tree rack(Tree t) {
    return t.getChildWithName("rack");
}
inline Tree blend(Tree t) {
    return t.getChildWithName("blend");
}
using RNG = std::mt19937;
inline double rand01(RNG &r) {
    return (double)r() / 4294967296.;
}
inline void assign(Tree l, const Item &e) {
    put(l, "id", e.id);
    put(l, "name", e.name);
    put(l, "file", e.path);
    put(l, "note", e.note);
    put(l, "confidence", e.confidence);
    put(l, "role", e.role);
}
inline const Item *choose(const Bank &b, String role, String style, String avoid, RNG &rng,
                          bool primary = false, String folder = {}) {
    std::vector<const Item *> pool;
    std::vector<double> weights;
    double total = 0;
    for (auto &e : b.items) {
        if (e.id == avoid || (e.role != role && !(primary && e.role == "Full")))
            continue;
        if (folder.isNotEmpty()) {
            const bool factory = e.group.isNotEmpty();
            const auto groupPrefix = "@factory/";
            const bool matches = folder.startsWith(groupPrefix) ? factory && e.group == folder.substring(9)
                : e.path.startsWithIgnoreCase(folder) || (factory && folder.replaceCharacter((juce_wchar)92, '/').endsWithIgnoreCase("/Bank"));
            if (!matches) continue;
        }
        double w = e.tags.containsIgnoreCase(style) ? 10. : 1.;
        if (primary && e.role == "Full")
            w *= e.tags.containsIgnoreCase(style) ? 2. : .22;
        pool.push_back(&e);
        weights.push_back(total += w);
    }
    if (pool.empty())
        return b.get(avoid);
    auto idx = std::upper_bound(weights.begin(), weights.end(), rand01(rng) * total) - weights.begin();
    return pool[std::min((size_t)idx, pool.size() - 1)];
}
inline void reroll(Tree t, const Bank &b, int seed, int only = -1, bool fill = false) {
    RNG r((uint32_t)seed);
    int style = (int)val(t, "style");
    auto ls = slots(t);
    int free = styles.size() - 1;
    put(t, "seed", seed);
    auto recipe = t.getChildWithName("recipe");
    bool custom = recipe.isValid() && val(recipe, "active");
    const std::array<double, 10> tails = {.14, .20, .09, .38, .16, .12, .19, .16, .10, .24};
    for (int i = 0; i < ls.getNumChildren(); i++) {
        auto l = ls.getChild(i);
        if ((only >= 0 && i != only) || val(l, "lock"))
            continue;
        auto row = recipe.getChild(i);
        auto old = str(l, "id");
        if (only >= 0 && !val(t, "keep") && !val(l, "hand")) {
            put(l, "start", 0.);
            put(l, "end", 1.);
            put(l, "offset", 0.);
            put(l, "in", .35);
            put(l, "out", 5.);
            put(l, "curve", 0.);
        }
        bool sameSlot = only >= 0 || (style == free && !fill && !custom);
        String role;
        if (sameSlot) {
            role = str(l, "role");
            if (old.isEmpty() && only < 0)
                continue;
        } else if (custom) {
            if (!row.isValid() || str(row, "role").isEmpty() || rand01(r) > val(row, "chance", 1.)) {
                put(l, "id", "");
                put(l, "name", "");
                continue;
            }
            role = str(row, "role");
        } else if (style == free)
            role = roles[(int)(r() % roles.size())];
        else if (i == 0)
            role = "Punch";
        else if (i == 1)
            role = (style == 0 || style == 1 || style == 5 || style == 9) ? "Rumble" : "Crunch";
        else if (i == 2)
            role = "Transient";
        else if (i == 3)
            role = "Synth";
        else if (i == 4 && (style == 2 || style == 5 || style == 8 || rand01(r) < .28))
            role = "Enhancer";
        else {
            put(l, "id", "");
            put(l, "name", "");
            continue;
        }
        if (role == "Synth" || (b.items.empty() && i == 0)) {
            put(l, "id", "synth");
            put(l, "name", "PEERK ENGINE");
            put(l, "role", "Synth");
            put(l, "synth", (int)(r() % 20));
            put(l, "note", (int)val(t, "root"));
            if (!sameSlot)
                put(l, "gain", b.items.empty() && i == 0 ? -1. : -13.);
        } else {
            bool fullTail = !sameSlot && i == 1 && (style == 3 || style == 8);
            const Item *e =
                choose(b, fullTail ? String("Full") : role, styles[style], old, r, (!sameSlot && i == 0),
                       custom && row.isValid() ? str(row, "folder", str(t, "folderFilter"))
                                               : str(t, "folderFilter"));
            if (!e)
                continue;
            assign(l, *e);
            if (!sameSlot) {
                if (fullTail) {
                    put(l, "role", "Crunch");
                    put(l, "start", .26);
                    put(l, "in", 14.);
                } else if (!val(l, "hand") && (old.isEmpty() || !val(t, "keep"))) {
                    put(l, "start", 0.);
                    put(l, "in", .35);
                }
                put(l, "articulation",
                    i == 1 && style == 3   ? 1
                    : i == 1 && style == 4 ? 2
                    : i == 4 && style == 5 ? 3
                                           : 0);
                put(l, "gain", i == 0 ? -1. : i == 1 ? -6. : i == 2 ? -12. : i == 4 ? -13. : -7.);
                if (!l.hasProperty("track"))
                    put(l, "track", i == 1);
                if (!val(l, "hand") && (old.isEmpty() || !val(t, "keep")))
                    put(l, "offset",
                        i == 1 && style != free ? tails[style] * 60000. / val(t, "bpm", 140) : 0.);
                if (i == 0 && e->role == "Full" && style != free)
                    put(l, "cropMs", style == 3 ? 90. : style == 9 ? 155. : 120.);
                else
                    put(l, "cropMs", 0.);
            }
        }
        if (custom && row.isValid() && !sameSlot) {
            put(l, "gain", val(row, "gain", 0));
            put(l, "offset", val(row, "offset"));
            put(l, "track", (bool)val(row, "track"));
        }
        if (val(t, "chaosPitch"))
            put(l, "pitch", int(r() % 7) - 3);
        if (val(t, "chaosTime"))
            put(l, "stretch", .85 + .30 * rand01(r));
    }
    if (only < 0) {
        if (!val(chains(t), "lock"))
            for (int i = 0; i < 3; i++) {
                auto c = chains(t).getChild(i);
                if (val(c, "lock"))
                    continue;
                put(c, "space", .25 + .46 * rand01(r));
                put(c, "tone", .20 + .52 * rand01(r));
                put(c, "drive", .08 + .43 * rand01(r));
            }
        if (!val(rack(t), "lock")) {
            if (val(t, "chaosRack") || rack(t).getNumChildren() == 0) {
                factoryRack(rack(t), val(t, "chaosRack") ? (int)(r() % 10) : style);
            }
            if (val(t, "chaosFX"))
                for (auto m : rack(t))
                    put(m, "amount", .12 + .72 * rand01(r));
        }
    }
}
inline String styleName(Tree t) {
    auto recipe = t.getChildWithName("recipe");
    return val(recipe, "active") ? str(recipe, "name", "User") : styles[(int)val(t, "style")];
}
inline void saveTree(Tree t, File f) {
    f.getParentDirectory().createDirectory();
    if (auto xml = t.createXml())
        xml->writeTo(f);
}
inline Tree readTree(File f) {
    if (auto x = parseXML(f))
        return Tree::fromXml(*x);
    return {};
}
} // namespace pk
