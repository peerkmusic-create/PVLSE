#pragma once
#include "Processor.h"
#include "../assets/FontData.h"
namespace pk {
class Editor : public AudioProcessorEditor, public FileDragAndDropTarget, private Timer {
    Processor &p;
    const bool embedded;
    Tree t, comparison;
    std::shared_ptr<Set> set;
    bool en = false;
    int page = 0, sel = 0, lane = 0, mod = 0, band = 0, sourceView = 0, channelView = 0, zoomView = 0,
        first = 0;
    String search, filter, notice, bankGroup;
    bool favoritesOnly = false;
    int noticeLife = 0;
    uint64_t playWhen = 0;
    Rectangle<float> plot;
    Rectangle<float> curvePlot;
    String curveTag;
    int curveIndex = -1, selectedPoint = 0;
    Point<float> press;
    bool dragged = false;
    double startValue = 0;
    Colour paper{0xffe6e5dc}, ink{0xff151615}, surface{0xff232523}, muted{0xffaaa99d}, line{0xff444740},
        signal{0xffff5937}, acid{0xffd9ee7a};
    std::array<Colour, 6> colour{Colour(0xffff5937), Colour(0xffefd0a0), Colour(0xffd9ee7a),
                                 Colour(0xff96c2ce), Colour(0xffae9acd), Colour(0xffddddcf)};
    struct Hit {
        Rectangle<float> r;
        std::function<void()> click;
        std::function<void(float, bool)> change;
        std::function<void()> dbl;
        float initial=0;
    };
    std::vector<Hit> hits;
    Hit active{};
    std::unique_ptr<FileChooser> chooser;
    String tr(String es, String eng) const {
        return en ? eng : es;
    }
    void message(String s) {
        notice = s;
        noticeLife = 100;
        repaint();
    }
    Point<float> point(const MouseEvent &e) const {
        return {e.position.x * 1120 / getWidth(), e.position.y * (embedded ? 638 : 710) / getHeight() + (embedded ? 72 : 0)};
    }
    static Font font(float size, bool bold = false, bool mono = false) {
        static auto headline =
            Typeface::createSystemTypefaceFor(fontdata::headline, sizeof(fontdata::headline));
        static auto normal = Typeface::createSystemTypefaceFor(fontdata::normal, sizeof(fontdata::normal));
        static auto heavy = Typeface::createSystemTypefaceFor(fontdata::bold, sizeof(fontdata::bold));
        static auto tech = Typeface::createSystemTypefaceFor(fontdata::mono, sizeof(fontdata::mono));
        Font f(size >= 27 ? headline : mono ? tech : bold ? heavy : normal);
        f.setHeight(size);
        return f;
    }
    void text(Graphics &g, String s, float x, float y, float w, float h, float size, Colour c,
              bool bold = false, bool mono = false, Justification align = Justification::centredLeft) {
        g.setColour(c);
        g.setFont(font(size, bold, mono));
        g.drawFittedText(s, Rectangle<float>(x, y, w, h).toNearestInt(), align, 1, .70f);
    }
    void rect(Graphics &g, float x, float y, float w, float h, Colour c) {
        g.setColour(c);
        g.fillRect(Rectangle<float>(x, y, w, h));
    }
    void rule(Graphics &g, float x, float y, float w) {
        rect(g, x, y, w, 1, line);
    }
    void btn(Graphics &g, String label, float x, float y, float w, float h, std::function<void()> fn,
             int style = 0) {
        auto bg = style == 2   ? signal
                  : style == 1 ? paper
                               : surface,
             fg = style == 1 || style == 2 ? ink : paper;
        rect(g, x, y, w, h, bg);
        g.setColour(style ? bg : line);
        g.drawRect(Rectangle<float>(x + .5f, y + .5f, w - 1, h - 1), 1);
        const auto mark = label.getLastCharacter();
        const bool menuArrow = mark == 0x25be || mark == 0x25b8;
        if (menuArrow) {
            label = label.dropLastCharacters(1).trimEnd();
            const auto ax = x + w - 13, ay = y + h * .5f;
            Path caret;
            if (mark == 0x25be)
                caret.addTriangle(ax - 4, ay - 2, ax + 4, ay - 2, ax, ay + 2.5f);
            else
                caret.addTriangle(ax - 2, ay - 4, ax - 2, ay + 4, ax + 2.5f, ay);
            g.setColour(fg);
            g.fillPath(caret);
        }
        text(g, label, x + 6, y, w - (menuArrow ? 24 : 12), h, h > 38 ? 18 : 13, fg, true, false, Justification::centred);
        hits.push_back({{x, y, w, h}, std::move(fn), {}, {}});
    }
    using Locate = std::function<Tree(Tree)>;
    Locate root() {
        return [](Tree s) { return s; };
    }
    Locate layerAt() {
        int i = sel;
        return [i](Tree s) { return slots(s).getChild(i); };
    }
    Locate chainAt() {
        int i = lane;
        return [i](Tree s) { return chains(s).getChild(i); };
    }
    Locate mixAt() {
        return [](Tree s) { return blend(s); };
    }
    Locate fxAt() {
        int i = mod;
        return [i](Tree s) { return rack(s).getChild(i); };
    }
    void toggle(Graphics &g, String label, float x, float y, float w, Locate loc, String key,
                bool def = false) {
        bool cur = val(loc(t), key, def);
        btn(g, label, x, y, w, 28, [=] { p.edit([=](Tree s) { put(loc(s), key, !cur); }); }, cur ? 1 : 0);
    }
    void input(String title, String value, std::function<void(String)> fn) {
        auto *a = new AlertWindow(title, {}, MessageBoxIconType::NoIcon);
        a->addTextEditor("v", value);
        a->addButton("OK", 1, KeyPress(KeyPress::returnKey));
        a->addButton(tr("Cancelar", "Cancel"), 0, KeyPress(KeyPress::escapeKey));
        a->enterModalState(
            true, ModalCallbackFunction::create([safe = Component::SafePointer<Editor>(this), a, fn](int id) {
                if (safe && id)
                    fn(a->getTextEditorContents("v"));
            }),
            true);
    }
    void bar(Graphics &g, String label, float x, float y, float w, double lo, double hi, double value,
             String unit, std::function<void(double, bool)> setter, int precision = 1) {
        int h = 34;
        rect(g, x, y, w, h, surface);
        float f = (float)jlimit(0., 1., (value - lo) / (hi - lo));
        const float cx=x+20,cy=y+h*.5f,r=12,angle=-2.38f+4.76f*f;
        Path track;track.addCentredArc(cx,cy,r,r,0,-2.38f,2.38f,true);
        g.setColour(line);g.strokePath(track,PathStrokeType(2.4f));
        track.clear();track.addCentredArc(cx,cy,r,r,0,-2.38f,angle,true);
        g.setColour(signal);g.strokePath(track,PathStrokeType(2.4f));
        g.setColour(paper);g.drawLine(cx+sin(angle)*2,cy-cos(angle)*2,cx+sin(angle)*(r-2),cy-cos(angle)*(r-2),2);
        text(g,label,x+39,y,w*.55f-7,h-1,12,paper,true);
        text(g,String(value,precision)+unit,x+w*.60f,y,w*.38f,h-1,12,acid,false,true,Justification::centredRight);
        hits.push_back({{x, y, w, (float)h},
                        {},
                        [=](float u, bool commit) { setter(lo + (hi - lo) * u, commit); },
                        [=] {
                            input(label, String(value, precision),
                                  [=](String s) { setter(jlimit(lo, hi, s.replaceCharacter(',','.').getDoubleValue()), true); });
                        },f});
    }
    void prop(Graphics &g, String label, float x, float y, float w, Locate loc, String key, double lo,
              double hi, double def, String unit = {}, int precision = 1) {
        bar(
            g, label, x, y, w, lo, hi, val(loc(t), key, def), unit,
            [=](double v, bool hist) { p.edit([=](Tree s) { put(loc(s), key, v); }, hist); }, precision);
    }
    void menu(StringArray names, std::function<void(int)> f) {
        PopupMenu m;
        int i = 0;
        for (auto a : names)
            m.addItem(++i, a);
        m.showMenuAsync(PopupMenu::Options().withTargetComponent(this),
                        [safe = Component::SafePointer<Editor>(this), f](int n) {
                            if (safe && n > 0)
                                f(n - 1);
                        });
    }
    void pick(String title, String type, int flags, File start, std::function<void(File)> f) {
        chooser = std::make_unique<FileChooser>(title, start, type);
        chooser->launchAsync(flags, [safe = Component::SafePointer<Editor>(this), f](const FileChooser &c) {
            if (safe) {
                auto file = c.getResult();
                if (file != File{})
                    f(file);
            }
        });
    }
    void selectPool(std::function<void(String)> setPool) {
        StringArray names;
        {
            const ScopedLock lock(p.mutex);
            for (const auto& e : p.bank.items)
                if (e.group.isNotEmpty()) names.addIfNotAlreadyThere(e.group);
        }
        names.sort(true);
        names.insert(0,tr("Todos los estilos","All styles"));
        names.add(tr("Carpeta externa...","External folder..."));
        menu(names,[this,names,setPool](int i) {
            if (i == names.size()-1)
                pick(tr("Carpeta","Folder"),{},FileBrowserComponent::openMode | FileBrowserComponent::canSelectDirectories,userDir(),
                     [setPool](File f) { setPool(f.getFullPathName()); });
            else setPool(i ? "@factory/" + names[i] : String());
        });
    }
    void auditionAfter() {
        if (!p.fx)
            playWhen = p.revision.load();
    }
    void chooseStyle() {
        auto dir = userDir().getChildFile("Styles");
        auto files = dir.findChildFiles(File::findFiles, false, "*.pkstyle");
        files.sort();
        StringArray names = styles;
        for (auto f : files)
            names.add("USER / " + f.getFileNameWithoutExtension());
        menu(names, [=](int i) {
            p.edit([&](Tree s) {
                s.removeChild(s.getChildWithName("recipe"), nullptr);
                if (i >= styles.size()) {
                    auto recipe = readTree(files[i - styles.size()]);
                    if (recipe.hasType("recipe")) {
                        s.addChild(recipe, -1, nullptr);
                        put(s, "style", (int)val(recipe, "style"));
                        if (!val(s, "follow"))
                            put(s, "bpm", val(recipe, "bpm", 140));
                    }
                } else {
                    put(s, "style", i);
                    if (i == styles.size() - 1)
                        return;
                }
                if (!val(rack(s), "lock"))
                    rack(s).removeAllChildren(nullptr);
                reroll(s, p.bank, i < styles.size() ? 6100 + i : p.newSeed());
            });
            auditionAfter();
        });
    }
    void storeStyle() {
        input(tr("Nombre del estilo", "Style name"), styleName(t), [this](String n) {
            n = File::createLegalFileName(n.trim());
            if (n.isEmpty())
                return;
            auto s = p.copy();
            Tree recipe("recipe");
            put(recipe, "name", n);
            put(recipe, "active", 1);
            put(recipe, "style", (int)val(s, "style"));
            put(recipe, "bpm", val(s, "bpm", 140));
            for (auto l : slots(s)) {
                Tree row("group");
                put(row, "role", str(l, "id").isEmpty() ? String() : str(l, "role"));
                put(row, "chance", val(l, "chance", 1));
                put(row, "folder", str(l, "pool", str(s, "folderFilter")));
                for (auto k : {"gain", "offset", "track"})
                    put(row, k, val(l, k));
                recipe.addChild(row, -1, nullptr);
            }
            saveTree(recipe, userDir().getChildFile("Styles").getChildFile(n + ".pkstyle"));
            p.edit([&](Tree t) {
                t.removeChild(t.getChildWithName("recipe"), nullptr);
                t.addChild(recipe, -1, nullptr);
            });
            message(n);
        });
    }
    void advancedEngine() {
        int slot = -1;
        auto ls = slots(t);
        if (str(ls.getChild(sel), "id") == "synth")
            slot = sel;
        else
            for (int i = 0; i < 12; i++)
                if (str(ls.getChild(i), "id") == "synth") {
                    slot = i;
                    break;
                }
        if (slot < 0) {
            message(tr(juce::String::fromUTF8("Añade una capa Synth"), "Add a synth layer"));
            return;
        }
        auto pars = peerk::parameterList();
        PopupMenu m;
        int base = 0;
        for (int which = 0; which < 8; which++) {
            PopupMenu group;
            for (int i = 0; i < (int)pars.size(); i++) {
                auto id = String(pars[i].id);
                int cat = id.startsWith("eq")                                                   ? 6
                          : id.startsWith("l") && id.substring(1, 2).containsOnly("0123456789") ? 5
                          : id.startsWith("amp") || id.startsWith("pitch0") || id.startsWith("pitch1") ||
                                  id.startsWith("pitch2") || id.startsWith("pitch3") ||
                                  id.startsWith("pitch4") || id.startsWith("pitch5") ||
                                  id.startsWith("pitch6") || id.startsWith("pitch7")
                              ? 4
                          : i < 17 ? 0
                          : i < 31 ? 1
                          : i < 45 ? 2
                                   : 3;
                if (cat == which) {
                    group.addItem(i + 1, String(pars[i].name) + " / " + id);
                    ++base;
                }
            }
            if (group.getNumItems())
                m.addSubMenu(StringArray{"OSC", "DYNAMICS", "DRIVE / RUMBLE", "MOD", "ENVELOPES", "LAYERS",
                                         "EQ", "OTHER"}[which],
                             group);
        }
        m.showMenuAsync(
            PopupMenu::Options().withTargetComponent(this),
            [safe = Component::SafePointer<Editor>(this), pars, slot](int id) {
                if (!safe || !id)
                    return;
                auto desc = pars[id - 1];
                auto ly = slots(safe->p.copy()).getChild(slot);
                auto base = peerk::generate((int)val(ly, "synth"), 1);
                auto key = String(desc.id);
                double cur = val(ly.getChildWithName("engine"), key, base[desc.id]);
                auto dial=std::make_unique<Slider>();
                dial->setSliderStyle(Slider::RotaryVerticalDrag);
                dial->setTextBoxStyle(Slider::TextBoxBelow,false,95,24);
                dial->setColour(Slider::rotarySliderFillColourId,safe->signal);
                dial->setColour(Slider::rotarySliderOutlineColourId,safe->line);
                dial->setName(desc.name);dial->setRange(desc.lo,desc.hi,desc.integral?1.:0.);
                dial->setValue(cur,dontSendNotification);dial->setSize(168,155);
                auto* raw=dial.get();
                dial->onValueChange=[safe,slot,key,raw]{
                    if(!safe)return;
                    auto v=raw->getValue();
                    safe->p.edit([&](Tree s){put(slots(s).getChild(slot).getOrCreateChildWithName("engine",nullptr),key,v);},false);
                };
                dial->onDragStart=[safe]{if(safe)safe->p.edit([](Tree){},true);};
                dial->onDragEnd=[safe]{if(safe)safe->auditionAfter();};
                CallOutBox::launchAsynchronously(std::move(dial),safe->getScreenBounds().withSizeKeepingCentre(1,1),nullptr);
            });
    }
    void preset(bool save, String part = {}) {
        File dir = userDir().getChildFile(part.isEmpty() ? "Presets" : part);
        dir.createDirectory();
        pick(save ? tr("Guardar preset", "Save preset") : tr("Cargar preset", "Load preset"), "*.pkb",
             save ? FileBrowserComponent::saveMode | FileBrowserComponent::warnAboutOverwriting
                  : FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles,
             dir, [=](File f) {
                 if (save) {
                     auto s = p.copy();
                     saveTree(part.isEmpty() ? s : s.getChildWithName(part), f.withFileExtension("pkb"));
                     message(tr("Preset guardado", "Preset saved"));
                 } else {
                     auto v = readTree(f);
                     if (part.isEmpty() && Processor::valid(v))
                         p.restore(v, true);
                     else if (part.isNotEmpty() && v.hasType(Identifier(part))) {
                         p.edit([&](Tree s) {
                             s.removeChild(s.getChildWithName(part), nullptr);
                             s.addChild(v.createCopy(), -1, nullptr);
                         });
                     } else {
                         message(tr("Preset incompatible", "Incompatible preset"));
                         return;
                     }
                     auditionAfter();
                 }
             });
    }
    File exportDir() {
        return File::getSpecialLocation(File::userDocumentsDirectory)
            .getChildFile("PEERK/Kick Builder/Exports");
    }
    StringArray exportFiles(File dir, int type) {
        StringArray files;
        if (!set || p.progress.load() || set->revision != p.revision.load())
            return files;
        auto shot = set->root;
        auto snap = set->state;
        auto stem =
            File::createLegalFileName(styles[(int)val(snap, "style")] + "_" + String((int)val(snap, "seed")));
        File folder = dir.getNonexistentChildFile(stem, "", false);
        if (folder.createDirectory().failed())
            return files;
        auto save = [&](String label, const Wave &w) {
            auto f = folder.getChildFile(label + ".wav");
            if (writeWave(f, w, shot->sr, amp(p.trim->get())))
                files.add(f.getFullPathName());
        };
        if (type == 0)
            save(stem, shot->master);
        else if (type == 1) {
            save("01_Punch", shot->punch);
            save("02_Rumble", shot->rumble);
            for (int i = 0; i < 3; i++)
                if (val(chains(snap).getChild(i), "on") || i == 0)
                    save("Rumble_" + String(i + 1), shot->lanes[i]);
        } else {
            AudioFormatManager fm;
            fm.registerBasicFormats();
            for (int i = 0; i < 12; i++)
                if (!shot->parts[i].empty()) {
                    auto audio = shot->parts[i];
                    if (type == 3) {
                        for (auto &x : audio)
                            for (auto &c : x)
                                c /= std::max(.000001f, shot->gain);
                        runRack(audio, rack(snap), shot->sr, shot->bpm, fm);
                        for (auto &x : audio)
                            for (auto &c : x)
                                c *= shot->gain;
                    }
                    save(String(i + 1).paddedLeft('0', 2) + "_" +
                             File::createLegalFileName(str(slots(snap).getChild(i), "name")),
                         audio);
                }
        }
        return files;
    }
    void exportAs() {
        menu({tr(juce::String::fromUTF8("Máster WAV"), "Master WAV"), "Punch + Rumble 1/2/3",
              tr("Capas secas", "Dry layers"), tr("FX por capa", "Layer FX")},
             [this](int type) {
                 pick(tr(juce::String::fromUTF8("Carpeta de exportación"), "Export folder"), {},
                      FileBrowserComponent::openMode | FileBrowserComponent::canSelectDirectories,
                      exportDir(), [=](File d) {
                          auto a = exportFiles(d, type);
                          message(a.isEmpty() ? tr("Render pendiente", "Render pending")
                                              : String(a.size()) + " WAV / " + d.getFullPathName());
                      });
             });
    }
    void wave(Graphics &g, float x, float y, float w, float h) {
        plot = {x, y, w, h};
        rect(g, x, y, w, h, Colour(0xff111311));
        for (int j = 0; j <= 16; j++) {
            rect(g, x + j * w / 16, y, 1, h, j % 4 == 0 ? line : Colour(0xff292d28));
        }
        rect(g, x, y + h * .5f, w, 1, line);
        if (!set || !set->root)
            return;
        auto sh = set->root;
        auto draw = [&](const Wave &a, Colour col, bool peaks = true) {
            if (a.empty())
                return;
            int width = (int)w;
            Path hi, lo;
            float cy = y + h * .5f;
            float lp = 0;
            int last = 0;
            for (int k = 0; k < width; k++) {
                int end =
                    std::min((int)a.size(), std::max(last + 1, (int)((int64_t)(k + 1) * a.size() / width)));
                float mx = -2, mn = 2;
                for (int j = last; j < end; j++) {
                    float v = channelView == 1   ? (a[j][0] + a[j][1]) * .5f
                              : channelView == 2 ? (a[j][0] - a[j][1]) * .5f
                                                 : a[j][0];
                    if (zoomView) {
                        float low = damp(v, lp, coeff(120, sh->sr));
                        v = zoomView == 1 ? low : v - low;
                    }
                    mx = std::max(mx, v);
                    mn = std::min(mn, v);
                }
                last = end;
                if (mx < mn)
                    mx = mn = 0;
                float top = cy - jlimit(-1.2f, 1.2f, mx) * h * .4f,
                      bt = cy - jlimit(-1.2f, 1.2f, mn) * h * .4f;
                g.setColour(col);
                g.drawVerticalLine((int)x + k, top, std::max(top + .9f, bt));
                g.setColour(col.withMultipliedAlpha(.29f));
                g.drawVerticalLine((int)x + k, std::min(top, cy), std::max(bt, cy));
            }
        };
        if (sourceView == 5) {
            auto &a = sh->master;
            constexpr int n = 2048;
            std::array<float, n * 2> b{};
            for (int i = 0; i < n && i < (int)a.size(); i++)
                b[i] = (a[i][0] + a[i][1]) * .5f *
                       (.5f - .5f * std::cos(float(i) * 2 * MathConstants<float>::pi / (n - 1)));
            dsp::FFT fft(11);
            fft.performFrequencyOnlyForwardTransform(b.data());
            Path path;
            for (int j = 0; j < (int)w; j++) {
                float hz = 28 * std::pow(650.f, j / w);
                int i = jlimit(1, n / 2 - 1, (int)(hz * n / sh->sr));
                float d = jlimit(0.f, 1.f, (Decibels::gainToDecibels(b[i] / n, -96.f) + 85) / 85);
                if (!j)
                    path.startNewSubPath(x, y + h - 4 - h * .9f * d);
                else
                    path.lineTo(x + j, y + h - 4 - h * .9f * d);
            }
            g.setColour(acid);
            g.strokePath(path, PathStrokeType(2));
        } else if (sourceView == 1) {
            draw(sh->master, Colour(0xff454842));
            for (int j = 0; j < 12; j++)
                if (j != sel && !sh->parts[j].empty())
                    draw(sh->parts[j], colour[j % 6].withAlpha(.35f));
            draw(sh->parts[sel], acid);
        } else if (sourceView == 2)
            draw(sh->punch, paper);
        else if (sourceView == 3)
            draw(sh->rumble, signal);
        else if (sourceView == 4)
            draw(sh->pre, muted);
        else if (sourceView >= 6)
            draw(sh->lanes[(sourceView - 6) % 3], acid);
        else
            draw(sh->master, paper);
        for (int q = 1; q < 4; q++)
            text(g, String(q) + "/4", x + w * q / 4 + 4, y + h - 17, 44, 16, 10, muted, false, true);
        text(g, "0", x + 5, y + h - 17, 35, 16, 10, muted, false, true);
        text(g, String(1000. * sh->master.size() / sh->sr, 1) + " ms", x + w - 100, y + h - 17, 94, 16, 10,
             muted, false, true, Justification::centredRight);
    }
    void compare() {
        if (!comparison.isValid()) {
            comparison = p.copy();
            message("A");
            return;
        }
        auto current = p.copy();
        p.restore(comparison, false);
        comparison = current;
        auditionAfter();
    }
    void editCurve(Graphics &g, Rectangle<float> area, String tag) {
        auto controls=area.removeFromBottom(38);
        area.removeFromBottom(3);
        curvePlot = area;
        curveTag = tag;
        auto m = rack(t).getChild(mod);
        auto pts = m.getChildWithName(tag);
        g.setColour(ink);
        g.fillRect(area);
        g.setColour(line);
        g.drawRect(area);
        for (int j = 1; j < 4; j++) {
            g.drawVerticalLine((int)(area.getX() + area.getWidth() * j / 4), area.getY(), area.getBottom());
            g.drawHorizontalLine((int)(area.getY() + area.getHeight() * j / 4), area.getX(), area.getRight());
        }
        bool bipolar = tag == "transfer";
        Path path;
        int n = 0;
        for (auto pt : pts) {
            float xx = val(pt, "x"), yy = val(pt, "y");
            if (bipolar) {
                xx = (xx + 1) * .5f;
                yy = (yy + 1) * .5f;
            }
            float x = area.getX() + xx * area.getWidth(), y = area.getBottom() - yy * area.getHeight();
            if (n++)
                path.lineTo(x, y);
            else
                path.startNewSubPath(x, y);
            g.setColour(signal);
            g.fillRect(x - 3, y - 3, 6.f, 6.f);
        }
        g.setColour(acid);
        if (!n) {
            path.startNewSubPath(area.getX(), bipolar ? area.getBottom() : area.getY());
            path.lineTo(area.getRight(), bipolar ? area.getY() : area.getBottom());
        }
        g.strokePath(path, PathStrokeType(1.7f));
        const int count=std::max(2,pts.getNumChildren());
        selectedPoint=jlimit(0,count-1,selectedPoint);
        const int selected=selectedPoint;
        const double left=bipolar?-1.:0.,right=1.;
        auto node=pts.getChild(selected);
        double xx=val(node,"x",selected?right:left), yy=val(node,"y",bipolar?xx:1.-xx);
        auto apply=[=](String key,double value,bool undo){
            p.edit([=](Tree root){
                auto list=rack(root).getChild(mod).getOrCreateChildWithName(tag,nullptr);
                initialiseCurve(list,bipolar);
                if(selected<list.getNumChildren())put(list.getChild(selected),key,value);
            },undo);
        };
        float wide=(controls.getWidth()-12)/3.f;
        bar(g,"NODO",controls.getX(),controls.getY(),wide,1,count,selected+1,{},
            [this,count](double v,bool){selectedPoint=jlimit(0,count-1,roundToInt(v)-1);repaint();},0);
        if(selected>0 && selected<count-1){
            auto low=val(pts.getChild(selected-1),"x")+.0001,high=val(pts.getChild(selected+1),"x")-.0001;
            if(high>low)bar(g,"X",controls.getX()+wide+6,controls.getY(),wide,low,high,xx,{},
                [apply](double v,bool h){apply("x",v,h);},3);
        }
        bar(g,"Y",controls.getX()+2*(wide+6),controls.getY(),wide,left,1,yy,{},
            [apply](double v,bool h){apply("y",v,h);},3);
    }
    static void initialiseCurve(Tree points,bool bipolar) {
        if(points.getNumChildren())return;
        for(int i=0;i<2;i++){
            Tree pt("p");
            put(pt,"x",bipolar?2.*i-1.:double(i));put(pt,"y",bipolar?2.*i-1.:1.-double(i));
            points.addChild(pt,-1,nullptr);
        }
    }
    void curveGesture(Point<float> pos, bool begin, bool remove = false) {
        if (curvePlot.isEmpty())
            return;
        bool bi = curveTag == "transfer";
        double x = jlimit(0.f, 1.f, (pos.x - curvePlot.getX()) / curvePlot.getWidth()),
               y = jlimit(0.f, 1.f, (curvePlot.getBottom() - pos.y) / curvePlot.getHeight());
        if (bi) {
            x = 2 * x - 1;
            y = 2 * y - 1;
        }
        p.edit(
            [&](Tree s) {
                auto a = rack(s).getChild(mod);
                auto pts = a.getOrCreateChildWithName(curveTag, nullptr);
                initialiseCurve(pts,bi);
                if (begin) {
                    curveIndex = -1;
                    double closest = .045 * (bi ? 2 : 1);
                    for (int j = 0; j < pts.getNumChildren(); j++) {
                        double d = std::abs(val(pts.getChild(j), "x") - x);
                        if (d < closest) {
                            closest = d;
                            curveIndex = j;
                        }
                    }
                    if (remove) {
                        if (curveIndex > 0 && curveIndex < pts.getNumChildren() - 1)
                            pts.removeChild(curveIndex, nullptr);
                        curveIndex = -1;
                        return;
                    }
                    if (curveIndex < 0) {
                        curveIndex = 0;
                        while (curveIndex < pts.getNumChildren() && val(pts.getChild(curveIndex), "x") < x)
                            ++curveIndex;
                        Tree pt("p");
                        put(pt, "x", x);
                        put(pt, "y", y);
                        pts.addChild(pt, curveIndex, nullptr);
                    }
                }
                if (curveIndex >= 0 && curveIndex < pts.getNumChildren()) {
                    selectedPoint=curveIndex;
                    auto pt = pts.getChild(curveIndex);
                    if (curveIndex > 0 && curveIndex < pts.getNumChildren() - 1)
                        put(pt, "x",
                            jlimit(val(pts.getChild(curveIndex - 1), "x") + .0001,
                                   val(pts.getChild(curveIndex + 1), "x") - .0001, x));
                    put(pt, "y", y);
                }
            },
            begin);
    }
    void waveMenu() {
        menu(
            {"MASTER", "LAYERS", "PUNCH", "RUMBLE", "PRE FX", "SPECTRUM", "RUMBLE 1", "RUMBLE 2", "RUMBLE 3"},
            [this](int i) {
                sourceView = i;
                repaint();
            });
    }
    void layers(Graphics &g);
    void rumble(Graphics &g);
    void blendPage(Graphics &g);
    void rackPage(Graphics &g);
    void library(Graphics &g);
    void settings(Graphics &g);

  public:
    Editor(Processor &proc, bool nested = false) : AudioProcessorEditor(proc), p(proc), embedded(nested) {
        p.editorOpen = true;
        page = p.fx ? 1 : 0;
        setWantsKeyboardFocus(true);
        setResizable(!embedded, !embedded);
        setResizeLimits(720, 456, 1680, 1065);
        if (auto *c = getConstrainer())
            c->setFixedAspectRatio(1120. / 710.);
        setSize(1058, 671);
        startTimerHz(16);
    }
    ~Editor() override {
        p.editorOpen = false;
    }
    void paint(Graphics &g) override {
        hits.clear();
        plot = {};
        curvePlot = {};
        t = p.copy();
        set = std::atomic_load(&p.published);
        en = val(t, "lang");
        g.addTransform(AffineTransform::translation(0, embedded ? -72.f : 0.f).scaled(getWidth() / 1120.f, getHeight() / (embedded ? 638.f : 710.f)));
        g.fillAll(ink);
        rect(g, 0, 0, 1120, 66, paper);
        rect(g, 0, 0, 15, 66, signal);
        text(g, "PEERK", 26, -5, 142, 76, 69, ink, true);
        rect(g, 165, 8, 2, 49, ink);
        text(g, p.fx ? "RUMBLE FX" : "KICK BUILDER", 177, -9, 570, 74, 65, ink, true);
        text(g, p.fx ? "PARALLEL RETURN  /  03" : "SAMPLE + SYNTHESIS", 179, 50, 370, 13, 10, ink, true,
             true);
        Path arrow;
        arrow.startNewSubPath(685, 51);
        arrow.lineTo(726, 13);
        arrow.lineTo(705, 13);
        arrow.lineTo(711, 7);
        arrow.lineTo(746, 7);
        arrow.lineTo(743, 40);
        arrow.lineTo(736, 47);
        arrow.lineTo(738, 23);
        arrow.lineTo(706, 55);
        arrow.closeSubPath();
        g.setColour(signal);
        g.fillPath(arrow);
        text(g, p.fx ? "STEREO / FX" : "STEREO / MIDI", 802, 10, 280, 19, 13, ink, true, true,
             Justification::centredRight);
        text(g,
             styleName(t).toUpperCase() + "   /   " + String((int)(set ? set->root->bpm : val(t, "bpm"))) +
                 " BPM",
             735, 32, 347, 22, 17, ink, true, true, Justification::centredRight);
        StringArray pages = {tr("CAPAS", "LAYERS"),    "RUMBLE", "BLEND", "FX RACK", tr("BANCO", "BANK"),
                             tr("AJUSTES", "SETTINGS")};
        int px = 18;
        for (int j = 0; j < pages.size(); j++) {
            if (p.fx && (j == 0 || j == 3 || j == 4))
                continue;
            btn(
                g, pages[j], px, 80, 112, 30,
                [=] {
                    page = j;
                    repaint();
                },
                page == j ? 2 : 0);
            px += 117;
        }
        btn(g, "UNDO", 928, 80, 78, 30, [this] { p.back(false); });
        btn(g, "REDO", 1011, 80, 89, 30, [this] { p.back(true); });
        switch (page) {
        case 0:
            layers(g);
            break;
        case 1:
            rumble(g);
            break;
        case 2:
            blendPage(g);
            break;
        case 3:
            rackPage(g);
            break;
        case 4:
            library(g);
            break;
        default:
            settings(g);
        }
        rule(g, 18, 638, 1082);
        if (!p.fx) {
            btn(g, tr("ESCUCHAR", "AUDITION"), 18, 650, 126, 37, [this] { p.preview = true; }, 1);
            btn(g, "LOOP", 149, 650, 72, 37, [this] { p.loop = !p.loop.load(); }, p.loop ? 2 : 0);
        }
        btn(g, juce::String::fromUTF8("WAV  ↗"), p.fx ? 18 : 238, 650, 108, 37, [this] { exportAs(); }, 1);
        btn(g, "DRAG MASTER", p.fx ? 132 : 352, 650, 127, 37, [this] {
            auto files = exportFiles(exportDir(), 0);
            if (!files.isEmpty())
                message(files[0]);
        });
        btn(g, "DRAG STEMS", p.fx ? 266 : 485, 650, 125, 37, [this] {
            auto files = exportFiles(exportDir(), p.fx ? 1 : 2);
            if (!files.isEmpty())
                message(files[0]);
        });
        bar(g,"SALIDA",622,651,185,p.trim->getNormalisableRange().start,p.trim->getNormalisableRange().end,p.trim->get()," dB",
            [this](double v,bool){p.trim->beginChangeGesture();p.trim->setValueNotifyingHost(p.trim->convertTo0to1((float)v));p.trim->endChangeGesture();});
        btn(g, tr("CARGAR", "LOAD"), 820, 650, 80, 37, [this] { preset(false); });
        btn(g, tr("GUARDAR", "SAVE"), 906, 650, 88, 37, [this] { preset(true); });
        float pk = p.peak.load();
        text(g, String(Decibels::gainToDecibels(pk, -90.f), 1) + " dB", 1002, 647, 97, 26, 13, acid, true,
             true, Justification::centredRight);
        rect(g, 1005, 675, 94, 5, line);
        rect(g, 1005, 675, jlimit(0.f, 1.f, pk) * 94, 5, signal);
        String msg =
            noticeLife
                ? notice
                : (p.progress ? tr(juce::String::fromUTF8("Calculando audio…"),
                                   juce::String::fromUTF8("Rendering audio…"))
                              : (set && !set->root->missing.isEmpty()
                                     ? tr("Muestra ausente: ", "Missing sample: ") + set->root->missing[0]
                                     : String()));
        text(g, msg, 18, 690, 1080, 17, 11, muted, false, true);
    }
    void timerCallback() override {
        if (noticeLife > 0)
            --noticeLife;
        auto s = std::atomic_load(&p.published);
        if (playWhen && s && s->revision >= playWhen) {
            p.preview = true;
            playWhen = 0;
        }
        repaint();
    }
    void mouseDown(const MouseEvent &e) override {
        press = point(e);
        dragged = false;
        active = {};
        curveIndex = -1;
        if (curvePlot.contains(press)) {
            curveGesture(press, true, e.mods.isRightButtonDown());
            return;
        }
        for (auto i = hits.rbegin(); i != hits.rend(); i++)
            if (i->r.contains(press)) {
                active = *i;
                break;
            }
        if (!active.r.isEmpty())
            return;
        if (plot.contains(press) && page == 0) {
            auto l = slots(t).getChild(sel);
            startValue = e.mods.isShiftDown() ? val(l, "out", 5)
                         : e.mods.isAltDown() ? val(l, "in", .35)
                                              : val(l, "offset");
        }
    }
    void mouseDrag(const MouseEvent &e) override {
        auto pos = point(e);
        if (press.getDistanceFrom(pos) < 3 && !dragged)
            return;
        bool firstDrag = !dragged;
        dragged = true;
        if (curvePlot.contains(press) && curveIndex >= 0) {
            curveGesture(pos, false);
            return;
        }
        if (active.change) {
            active.change(jlimit(0.f, 1.f, active.initial + (press.y-pos.y)/(e.mods.isShiftDown()?1300.f:160.f)), firstDrag);
            return;
        }
        if (press.y >= 650 && press.y <= 687) {
            float x = p.fx ? 132 : 352;
            if (press.x >= x && press.x < x + 258 && firstDrag) {
                int type = press.x < x + 130
                               ? 0
                               : (p.fx ? (e.mods.isShiftDown() ? 2 : 1) : (e.mods.isShiftDown() ? 1 : 2));
                auto files = exportFiles(exportDir(), type);
                if (!files.isEmpty())
                    DragAndDropContainer::performExternalDragDropOfFiles(files, false, this);
            }
            return;
        }
        if (plot.contains(press) && page == 0 && set && !val(slots(t).getChild(sel), "lock")) {
            double dx = (pos.x - press.x) / plot.getWidth() * 1000 * set->root->master.size() / set->root->sr;
            p.edit(
                [&](Tree s) {
                    auto l = slots(s).getChild(sel);
                    if (e.mods.isShiftDown())
                        put(l, "out", jlimit(0., 900., startValue - dx));
                    else if (e.mods.isAltDown())
                        put(l, "in", jlimit(0., 500., startValue + dx));
                    else {
                        put(l, "offset", jlimit(-500., 1500., startValue + dx));
                        put(l, "hand", true);
                    }
                },
                firstDrag);
        }
    }
    void mouseUp(const MouseEvent &e) override {
        auto pos = point(e);
        if (!dragged && active.r.contains(pos)) {
            if (active.click)
                active.click();

        }
        active = {};
        repaint();
    }
    void mouseDoubleClick(const MouseEvent &) override {
        if (active.dbl)
            active.dbl();
    }
    void mouseWheelMove(const MouseEvent& e, const MouseWheelDetails &w) override {
        for(auto it=hits.rbegin();it!=hits.rend();++it)if(it->change && it->r.contains(point(e))){
            it->change(jlimit(0.f,1.f,it->initial+std::copysign(e.mods.isShiftDown()?.002f:.015f,w.deltaY)),true);
            repaint();return;
        }
        if (page == 4) {
            first = std::max(0, first + (w.deltaY > 0 ? -7 : 7));
            repaint();
        }
    }
    bool keyPressed(const KeyPress &k) override {
        if (k == KeyPress::spaceKey) {
            p.preview = true;
            return true;
        }
        if (k.getModifiers().isCommandDown() && k.getKeyCode() == 'Z') {
            p.back(k.getModifiers().isShiftDown());
            return true;
        }
        return false;
    }
    bool isInterestedInFileDrag(const StringArray &) override {
        return !p.fx;
    }
    void filesDropped(const StringArray &f, int, int) override {
        int j = sel;
        for (auto file : f) {
            if (j >= 12)
                break;
            if (p.importFile(File(file), j, str(slots(t).getChild(j), "role", "Punch")))
                ++j;
        }
        if (j > sel) {
            auditionAfter();
            message(String(j - sel) + " / WAV");
        }
    }
};
} // namespace pk
