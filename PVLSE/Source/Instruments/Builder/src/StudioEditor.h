#pragma once
#include "Pages.h"
#include "Studio.h"
namespace pk {
namespace desk {
inline Colour paper{0xffe6e5dc}, ink{0xff141615}, coal{0xff242725}, line{0xff565a53}, gray{0xffa5aa9d},
    signal{0xfffc542e}, green{0xffd0e79c};
inline Font face(float h, int style = 0) {
    static auto title = Typeface::createSystemTypefaceFor(fontdata::headline, sizeof(fontdata::headline));
    static auto bold = Typeface::createSystemTypefaceFor(fontdata::bold, sizeof(fontdata::bold));
    static auto mono = Typeface::createSystemTypefaceFor(fontdata::mono, sizeof(fontdata::mono));
    Font f(style == 2 ? title : style == 1 ? mono : bold);
    f.setHeight(h);
    return f;
}
inline String u(const char *x) { return String::fromUTF8(x); }
inline void type(Graphics &g, String s, Rectangle<int> r, float h, Colour c, int style = 0,
                 Justification align = Justification::centredLeft) {
    g.setColour(c);
    g.setFont(face(h, style));
    g.drawFittedText(s, r, align, 1, .75f);
}
inline String section(String id) {
    if(id=="variation")return "Variacion";
    if (id.startsWith("ref"))
        return "Copia";
    if (id.startsWith("eq"))
        return "EQ";
    if (id.length() > 2 && id[0] == 'l' && CharacterFunctions::isDigit(id[1])) {
        StringArray a{"Sub", "Cuerpo", "Punch", "Click", "Textura"};
        return a[jlimit(0, 4, (int)(id[1] - '0'))];
    }
    if (id.startsWith("amp") || (id.startsWith("pitch") && id != "pitchDepth" && id != "pitchTime"))
        return "Envolventes";
    if (id.startsWith("rumble") || id.startsWith("tail") || id == "monitor")
        return "Rumble";
    if (StringArray{"threshold", "ratio", "compAttack", "compRelease", "knee", "makeup", "detector",
                    "compMix", "multiComp", "gate", "expander", "snap"}
            .contains(id))
        return "Dinamica";
    if (StringArray{"algorithm", "drive", "driveMix", "driveHP", "driveLP", "clip", "limit", "followDrive"}
            .contains(id))
        return "Distorsion";
    return "Oscilador";
}
inline String name(const peerk::Param &d) {
    String id(d.id);
    if (id=="variation")return u("VARIACIÓN");
    if (id == "l3gain")
        return "CLICK";
    if (id == "l1gain")
        return "CUERPO";
    if (id == "decay")
        return "DECAY";
    if (id == "tune")
        return "FUNDAMENTAL";
    if (id == "rumble")
        return "RUMBLE";
    if (id == "pitchDepth")
        return "BARRIDO";
    if (id == "rumbleFeedback")
        return "FEEDBACK";
    return String(d.name).toUpperCase();
}
inline String number(const peerk::Param &d, float v) {
    String id(d.id), n(d.name), unit;
    if (id == "tune" || n.containsIgnoreCase(" Hz") || id == "tailTone")
        unit = " Hz";
    else if (n.containsIgnoreCase(" ms"))
        unit = " ms";
    else if (n.containsIgnoreCase(" dB"))
        unit = " dB";
    else if (n.containsIgnoreCase(" st"))
        unit = " st";
    if (d.integral && d.lo == 0 && d.hi == 1)
        return v > .5 ? "ON" : "OFF";
    if (id == "wave") {
        StringArray w{"SINE", "TRI", "SAW", "PULSE", "TABLE"};
        return w[jlimit(0, 4, (int)v)];
    }
    if (id == "monitor") {
        StringArray w{"MEZCLA", "CLICK", "CUERPO", "RUMBLE"};
        return w[jlimit(0, 3, (int)v)];
    }
    if (d.integral || std::abs(v) >= 100.f)
        return String(roundToInt(v)) + unit;
    return String(v, d.hi - d.lo <= 4 ? 2 : 1) + unit;
}
class Dial : public Component {
  public:
    Studio &p;
    int idx = 0;
    Colour accent = signal;
    std::function<void()> assign, editNumber;
    AudioParameterFloat *parameter() const { return idx == -1 ? p.trim : idx < -1 ? p.macros[-idx-2] : p.controls[idx]; }
    const peerk::Param& descriptor() const {
        static const peerk::Param output{"outputTrim","SALIDA dB",-36,6,0};
        static const std::array<peerk::Param,7> routes{{
            {"punchTrim","Punch trim dB",-24,24,0},{"tailTrim","Rumble trim dB",-24,24,0},
            {"toneOffset","Tono rumble",-1,1,0},{"driveOffset","Drive rumble",-1,1,0},
            {"spaceOffset","Espacio rumble",-1,1,0},{"wetPhase","Fase rumble",-180,180,0},
            {"duckOffset","Duck rumble",-2,2,0}}};
        return idx==-1 ? output : idx<-1 ? routes[-idx-2] : p.defs[idx];
    }
    bool moving = false;
    float start = 0;
    Dial(Studio &s) : p(s) { setMouseCursor(MouseCursor::UpDownResizeCursor); }
    void paint(Graphics &g) override {
        auto w = getWidth(), h = getHeight();
        auto *param = parameter();
        float n = param->convertTo0to1(param->get()), v = param->get();
        auto &d = descriptor();
        g.fillAll(coal);
        g.setColour(line);
        g.fillRect(0, 0, w, 1);
        if (idx==-1 && getHeight()<getWidth()*.48f) {
            float cx=21.f, cy=h/2.f, r=13;const float angle=-2.38f+4.76f*n;
            Path path;path.addCentredArc(cx,cy,r,r,0,-2.38f,2.38f,true);g.setColour(line);g.strokePath(path,PathStrokeType(2));
            path.clear();path.addCentredArc(cx,cy,r,r,0,-2.38f,angle,true);g.setColour(signal);g.strokePath(path,PathStrokeType(2));
            g.setColour(paper);g.drawLine(cx,cy,cx+sin(angle)*(r-2),cy-cos(angle)*(r-2),2);
            type(g,"SALIDA",{42,2,w-45,h/2},13,paper);
            type(g,String(v,1)+" dB",{42,h/2,w-45,h/2},13,green,1);
            return;
        }
        type(g, name(d), {8, 4, w - 16, 18}, jlimit(10.f, 17.f, w * .095f), paper);
        float r = std::min(w * .225f, h * .26f), cx = w * .50f, cy = h * .50f + 2;
        float startAngle = -2.38f, endAngle = 2.38f;
        auto arc = [&](float a, float b, float size, Colour colour) {
            Path path;
            path.addCentredArc(cx, cy, r, r, 0, a, b, true);
            g.setColour(colour);
            g.strokePath(path, PathStrokeType(size));
        };
        arc(startAngle, endAngle, 3.8f, line);
        arc(startAngle, startAngle + (endAngle - startAngle) * n, 4.1f, accent);
        for (int j = 0; j <= 10; j++) {
            float a = startAngle + (endAngle - startAngle) * j / 10;
            g.setColour(j == 5 ? paper : line);
            g.drawLine(cx + sin(a) * (r + 4), cy - cos(a) * (r + 4), cx + sin(a) * (r + 7),
                       cy - cos(a) * (r + 7), 1);
        }
        g.setColour(ink);
        g.fillEllipse(cx - r + 5, cy - r + 5, 2 * r - 10, 2 * r - 10);
        float a = startAngle + (endAngle - startAngle) * n;
        g.setColour(paper);
        g.drawLine(cx + sin(a) * 2, cy - cos(a) * 2, cx + sin(a) * (r - 5), cy - cos(a) * (r - 5), 2.7f);
        type(g, d.id=="wave" && (p.anchorIndex!=-1 || p.modelCode.load()!=0) && v<.5f ? String("PERFIL") : number(d, v), {3, h - 23, w - 6, 21}, 15, accent, 1, Justification::centred);
    }
    void mouseDown(const MouseEvent &e) override {
        if (e.mods.isPopupMenu()) {
            if (assign)
                assign();
            return;
        }
        start = parameter()->convertTo0to1(parameter()->get());
        moving = true;
        parameter()->beginChangeGesture();
    }
    void mouseDrag(const MouseEvent &e) override {
        if (moving)
            parameter()->setValueNotifyingHost(jlimit(
                0.f, 1.f, start - e.getDistanceFromDragStartY() / (e.mods.isShiftDown() ? 1300.f : 160.f)));
        repaint();
    }
    void mouseUp(const MouseEvent &) override {
        if (moving) {
            parameter()->endChangeGesture();
            moving = false;
        }
    }
    void mouseDoubleClick(const MouseEvent &) override {
        if (editNumber)
            editNumber();
    }
    void mouseWheelMove(const MouseEvent &e, const MouseWheelDetails &d) override {
        auto *v = parameter();
        float step = descriptor().integral   ? 1.f / std::max(1.f, descriptor().hi - descriptor().lo)
                     : e.mods.isShiftDown() ? .002f
                                            : .015f;
        v->beginChangeGesture();
        v->setValueNotifyingHost(
            jlimit(0.f, 1.f, v->convertTo0to1(v->get()) + (d.deltaY >= 0 ? step : -step)));
        v->endChangeGesture();
        repaint();
    }
};
} // namespace desk
class StudioEditor : public AudioProcessorEditor, public FileDragAndDropTarget, private Timer {
    Studio &p;
    std::array<std::unique_ptr<desk::Dial>, 8> dials;
    std::array<std::unique_ptr<desk::Dial>,9> sectionDials;
    std::unique_ptr<desk::Dial> outputDial;
    std::unique_ptr<Editor> layered;
    int sectionPages=1;
    void layoutSection() {
        bool graph = groupPage == "EQ" || groupPage == "Envolventes";
        int perPage = graph ? 6 : 9;
        std::vector<int> indices;
        for(int i=0;i<p.coreCount+ClickRef;++i)
            if(desk::section(p.defs[i].id)==groupPage)indices.push_back(i);
        if(groupPage=="Variacion")indices.push_back(p.coreCount+Variation);
        if(groupPage=="Mezcla")for(int i=1;i<=8;i++)indices.push_back(-i);
        sectionPages=std::max(1,(int(indices.size())+perPage-1)/perPage);
        paramPage=jlimit(0,sectionPages-1,paramPage);
        for(int i=0;i<9;++i) {
            auto& d=*sectionDials[i];
            int k=paramPage*perPage+i;
            bool show=p.route==Synth && i<perPage && k<int(indices.size());
            d.setVisible(show);
            if(!show)continue;
            d.idx=indices[k]; d.accent=desk::green;
            d.setBounds(real(754+(i%3)*129,(graph?371:251)+(i/3)*(graph?90:101),124,graph?85:95));
        }
    }
    struct Button {
        Rectangle<int> area;
        std::function<void()> action;
    };
    std::vector<Button> buttons;
    String groupPage = "Oscilador", bankGroup, info;
    bool pitchEnv = false;
    Rectangle<int> editPlot;
    int dragTime = -1, dragValue = -1;
    int paramPage = 0, bankPage = 0, oldRoute = -1;
    uint32_t seen = 0;
    std::unique_ptr<FileChooser> chooser;
    std::vector<Item> browser;
    Rectangle<int> real(int x, int y, int w, int h) const {
        return Rectangle<float>((float)x * getWidth() / 1160.f, (float)y * getHeight() / 740.f,
                                (float)w * getWidth() / 1160.f, (float)h * getHeight() / 740.f)
            .toNearestInt();
    }
    void btn(Graphics &g, int x, int y, int w, int h, String s, std::function<void()> f,
             Colour bg = desk::coal, Colour fg = desk::paper) {
        Rectangle<int> r(x, y, w, h);
        g.setColour(bg);
        g.fillRect(r);
        desk::type(g, s, r.reduced(7, 0), h > 38 ? 20 : 14, fg, 0, Justification::centred);
        buttons.push_back({real(x, y, w, h), std::move(f)});
    }
    void pop(StringArray choices, std::function<void(int)> callback) {
        PopupMenu menu;
        for (int i = 0; i < choices.size(); i++)
            menu.addItem(i + 1, choices[i]);
        menu.showMenuAsync(PopupMenu::Options().withTargetComponent(this),
                           [s = Component::SafePointer<StudioEditor>(this), callback](int n) {
                               if (s && n)
                                   callback(n - 1);
                           });
    }
    void input(String title, String initial, std::function<void(String)> cb) {
        auto *a = new AlertWindow(title, {}, MessageBoxIconType::NoIcon);
        a->addTextEditor("v", initial);
        a->addButton("OK", 1, KeyPress(KeyPress::returnKey));
        a->addButton("Cancelar", 0, KeyPress(KeyPress::escapeKey));
        a->enterModalState(
            true,
            ModalCallbackFunction::create([s = Component::SafePointer<StudioEditor>(this), a, cb](int k) {
                if (s && k)
                    cb(a->getTextEditorContents("v"));
            }),
            true);
    }
    void exactValue(int idx) {
        auto &d = p.defs[idx];
        input(d.name, String(p.controls[idx]->get(), 4), [this, idx](String v) {
            auto *a = p.controls[idx];
            a->beginChangeGesture();
            p.value(idx, (float)v.replaceCharacter(',', '.').getDoubleValue());
            a->endChangeGesture();
        });
    }
    void mapping(int slot) {
        PopupMenu m, list;
        std::map<String, PopupMenu> groups;
        for (int i = 0; i < p.coreCount + ClickRef; i++)
            groups[desk::section(p.defs[i].id)].addItem(i + 1, p.defs[i].name, true, p.slotsMap[slot] == i);
        groups["Variacion"].addItem(p.coreCount+Variation+1,"Variación");
        for (auto &q : groups)
            list.addSubMenu(q.first, q.second);
        m.addSubMenu("Asignar destino", list);
        m.addItem(500, "Aprender MIDI CC");
        m.addItem(501, "Quitar MIDI CC");
        m.showMenuAsync(PopupMenu::Options().withTargetComponent(dials[slot].get()),
                        [s = Component::SafePointer<StudioEditor>(this), slot](int k) {
                            if (!s || !k)
                                return;
                            if (k == 500) {
                                s->p.learning = slot;
                                s->info = "Mueve el control MIDI";
                            } else if (k == 501) {
                                s->p.cc[slot] = -1;
                                s->p.learning = -1;
                            } else {
                                s->p.slotsMap[slot] = k - 1;
                                s->layout();
                            }
                            s->repaint();
                        });
    }
    void chooseFile(String title, String glob, int flags, std::function<void(File)> done) {
        chooser = std::make_unique<FileChooser>(title, File{}, glob);
        chooser->launchAsync(flags,
                             [s = Component::SafePointer<StudioEditor>(this), done](const FileChooser &a) {
                                 if (s && a.getResult() != File{})
                                     done(a.getResult());
                             });
    }
    void takeReference(File f) {
        if (p.importReference(f)) {
            info = desk::u("Referencia analizada");
            layout();
        } else
            info = desk::u("Usa un WAV mono o estéreo de hasta 12 s, 8–192 kHz y hasta 32 bits.");
        repaint();
    }
    void chooseRef() {
        chooseFile("Analizar referencia", "*.wav;*.wave;*.aif;*.aiff;*.flac",
                   FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles,
                   [this](File f) { takeReference(f); });
    }
    void saveWave() {
        double sr;
        int ch;
        auto w = std::make_shared<Wave>(p.exportAudio(sr, ch));
        if (w->empty()) {
            info = "Selecciona un sonido primero";
            return;
        }
        chooseFile("Exportar WAV", "*.wav",
                   FileBrowserComponent::saveMode | FileBrowserComponent::canSelectFiles |
                       FileBrowserComponent::warnAboutOverwriting,
                   [this, w, sr, ch](File f) {
                       info = writeNative(f.withFileExtension("wav"), *w, sr, ch) ? "WAV guardado"
                                                                                  : "Error al escribir WAV";
                       repaint();
                   });
    }
    void session(bool save) {
        chooseFile(save ? "Guardar instrumento" : "Abrir instrumento", "*.pk2;*.pkb",
                   (save ? FileBrowserComponent::saveMode | FileBrowserComponent::warnAboutOverwriting
                         : FileBrowserComponent::openMode) |
                       FileBrowserComponent::canSelectFiles,
                   [this, save](File f) {
                       if (save) {
                           MemoryBlock data;
                           p.getStateInformation(data);
                           info = f.withFileExtension("pk2").replaceWithData(data.getData(), data.getSize())
                                      ? "Preset guardado"
                                      : "Error al guardar";
                       } else if (f.hasFileExtension("pkb")) {
                           auto old = readTree(f);
                           if (p.valid(old)) {
                               p.restore(old, false);
                               p.setRoute(Layers);
                           } else
                               info = "Preset incompatible";
                       } else {
                           MemoryBlock data;
                           if (f.getSize() < 96 * 1024 * 1024 && f.loadFileAsData(data))
                               p.setStateInformation(data.getData(), (int)data.getSize());
                       }
                       layout();
                       repaint();
                   });
    }
    void toLayers() {
        double sr;
        int ch;
        auto w = p.exportAudio(sr, ch);
        if (w.empty())
            return;
        auto dir = userDir().getChildFile("Renders");
        dir.createDirectory();
        auto f = dir.getNonexistentChildFile("Kick", ".wav", false);
        if (!writeNative(f, w, sr, ch))
            return;
        p.edit([](Tree t) {
            for (auto l : slots(t))
                put(l, "id", "");
            put(rack(t), "bypass", 1);
            put(blend(t), "bypass", 1);
            put(t, "autoGain", 0);
            put(t, "out", 0.);
            put(t, "full", 1);
        });
        if (p.importFile(f, 0, "Full")) {
            p.setRoute(Layers);
            layout();
        }
    }
    void refreshBrowser() {
        browser.clear();
        {
            ScopedLock guard(p.mutex);
            for (auto &it : p.bank.items)
                if (it.group.isNotEmpty() && (bankGroup.isEmpty() || it.group == bankGroup))
                    browser.push_back(it);
        }
        std::sort(browser.begin(), browser.end(), [](auto &a, auto &b) {
            if (a.group != b.group)
                return a.group < b.group;
            return a.name.compareNatural(b.name) < 0;
        });
        bankPage = jlimit(0, std::max(0, ((int)browser.size() - 1) / 10), bankPage);
    }
    void change(int mode) {
        p.repeat = false;
        p.fire = false;
        p.setRoute(mode);
        if (mode == BankWav && !std::atomic_load(&p.original) && !browser.empty())
            p.auditionBank(browser[0].id, false, false);
        info = {};
        layout();
        repaint();
    }
    void layout() {
        int mode = p.route.load();
        if (mode == BankWav && oldRoute != BankWav) {
            String id;
            {
                ScopedLock guard(p.mutex);
                id = p.waveID;
            }
            for (auto &it : browser)
                if (it.id == id) {
                    bankGroup = it.group;
                    break;
                }
            refreshBrowser();
            for (int j = 0; j < (int)browser.size(); j++)
                if (browser[j].id == id) {
                    bankPage = j / 10;
                    break;
                }
        }
        for (int i = 0; i < 8; i++) {
            auto &d = *dials[i];
            bool visible = mode == Synth || (mode == Reference && i < 5);
            d.setVisible(visible);
            if (!visible)
                continue;
            d.idx = mode == Synth ? p.slotsMap[i].load() : p.coreCount + ClickRef + i;
            d.accent = mode == Reference ? desk::green : i == 3 || i == 5 ? desk::signal : desk::paper;
            int wide = mode == Reference ? 137 : 170;
            int n = mode == Reference ? 5 : 4;
            d.setBounds(real(22 + (i % n) * (wide + 7), mode == Reference ? 424 : 355 + (i / 4) * 131, wide,
                             mode == Reference ? 170 : 121));
        }
        if (mode == Layers && !layered) {
            layered = std::make_unique<Editor>(p, true);
            addAndMakeVisible(*layered);
        }
        if (layered) {
            layered->setVisible(mode == Layers);
            layered->setBounds(real(0, 137, 1160, 603));
        }
        layoutSection();
        outputDial->setBounds(real(714,678,128,47));
        outputDial->setVisible(mode!=Layers);
        oldRoute = mode;
    }

  public:
    void showSection(const String &name) {
        groupPage = name;
        paramPage = 0;
        layoutSection();
        repaint();
    }
    StudioEditor(Studio &parent) : AudioProcessorEditor(&parent), p(parent) {
        for (int i = 0; i < 8; i++) {
            dials[i] = std::make_unique<desk::Dial>(p);
            addAndMakeVisible(*dials[i]);
            dials[i]->assign = [this, i] {
                if (p.route == Synth)
                    mapping(i);
            };
            dials[i]->editNumber = [this, i] { exactValue(dials[i]->idx); };
        }
        for(int i=0;i<9;++i){
            sectionDials[i]=std::make_unique<desk::Dial>(p);
            addAndMakeVisible(*sectionDials[i]);
            sectionDials[i]->editNumber=[this,i]{
                auto& d=*sectionDials[i];if(d.idx>=0){exactValue(d.idx);return;}
                auto* par=d.parameter();input(d.descriptor().name,String(par->get(),3),[par](String text){
                    par->beginChangeGesture();par->setValueNotifyingHost(par->convertTo0to1(text.replaceCharacter(',', '.').getFloatValue()));par->endChangeGesture();
                });
            };
            sectionDials[i]->assign=[this,i] {
                const int idx=sectionDials[i]->idx;
                if(idx<0)return;
                StringArray items;for(int slot=1;slot<=8;slot++)items.add("Asignar a macro "+String(slot));
                pop(items,[this,idx](int slot){p.slotsMap[slot]=idx;layout();});
            };
        }
        outputDial=std::make_unique<desk::Dial>(p);outputDial->idx=-1;
        outputDial->editNumber=[this]{
            input("Salida dB",String(p.trim->get(),1),[this](String text){
                p.trim->beginChangeGesture();p.trim->setValueNotifyingHost(p.trim->convertTo0to1(text.replaceCharacter(',', '.').getFloatValue()));p.trim->endChangeGesture();
            });
        };
        addAndMakeVisible(*outputDial);
        setResizable(true, true);
        setResizeLimits(850, 542, 1800, 1148);
        if (auto *c = getConstrainer())
            c->setFixedAspectRatio(1160. / 740.);
        setSize(1100, 702);
        refreshBrowser();
        layout();
        if (p.route == Synth) {
            double sr;
            int ch;
            p.plot(p.exportAudio(sr, ch));
        }
        startTimerHz(16);
    }
    void resized() override {
        if (outputDial)
            layout();
    }
    void waveform(Graphics &g, int y, int h, const Material *material = nullptr) {
        using namespace desk;
        Rectangle<int> r(22, y, 701, h);
        g.setColour(paper);
        g.fillRect(r);
        int cy = y + h / 2;
        g.setColour(Colour(0xffc7c9be));
        for (int j = 1; j < 8; j++)
            g.drawVerticalLine(22 + 701 * j / 8, (float)y, (float)(y + h));
        g.drawHorizontalLine(cy, 22, 723);
        Path shape;
        float scale = h * .43f;
        shape.startNewSubPath(22, cy);
        for (int i = 0; i < 256; i++)
            shape.lineTo(22 + i * 700.f / 255,
                         cy - jlimit(-1.f, 1.f, (material ? material->maxima[i] : p.scopeMax[i].load())) *
                                  scale);
        for (int i = 255; i >= 0; i--)
            shape.lineTo(22 + i * 700.f / 255,
                         cy - jlimit(-1.f, 1.f, (material ? material->minima[i] : p.scopeMin[i].load())) *
                                  scale);
        shape.closeSubPath();
        g.setColour(ink);
        g.fillPath(shape);
        g.setColour(signal);
        g.fillRect(22, y, 4, h);
        type(g, "L+R", {33, y + 3, 65, 16}, 11, ink, 1);
    }
    void paint(Graphics &g) override {
        using namespace desk;
        buttons.clear();
        editPlot = {};
        g.addTransform(AffineTransform::scale(getWidth() / 1160.f, getHeight() / 740.f));
        g.fillAll(ink);
        g.setColour(paper);
        g.fillRect(0, 0, 1160, 84);
        g.setColour(signal);
        g.fillRect(0, 0, 14, 84);
        type(g, "PEERK", {25, -5, 154, 89}, 73, ink, 2);
        g.setColour(ink);
        g.fillRect(183, 13, 2, 57);
        type(g, "KICK BUILDER", {196, -8, 478, 94}, 80, ink, 2);
        Path mark;
        mark.startNewSubPath(610, 60);
        mark.lineTo(642, 24);
        mark.lineTo(628, 24);
        mark.lineTo(635, 15);
        mark.lineTo(665, 15);
        mark.lineTo(662, 45);
        mark.lineTo(652, 55);
        mark.lineTo(654, 35);
        mark.lineTo(631, 62);
        mark.closeSubPath();
        g.setColour(signal);
        g.fillPath(mark);
        type(g, "PVLSE   /   2.2", {700, 8, 198, 26}, 15, ink, 1);
        type(g, String(p.hostRate.load() / 1000., 1) + " kHz   /   " + String(p.patch().s.bpm, 1) + " BPM",
             {700, 37, 220, 28}, 17, ink, 1);
        btn(g, 937, 24, 94, 34, "ABRIR", [this] { session(false); });
        btn(g, 1038, 24, 100, 34, "GUARDAR", [this] { session(true); });
        String savedGroup, usedRefs, loadedWave;
        {
            ScopedLock guard(p.mutex);
            savedGroup = p.selectedGroup;
            usedRefs = p.donors;
            loadedWave = p.waveID;
        }
        int mode = p.route;
        StringArray pages{"GENERADOR", "COPIA", "BANCO WAV", "CAPAS / FX"};
        for (int i = 0; i < 4; i++)
            btn(
                g, 22 + i * 182, 97, 175, 35, pages[i], [this, i] { change(i); }, i == mode ? signal : coal,
                i == mode ? ink : paper);
        if (mode == Layers)
            return;
        auto play = [this] { p.fire = true; };
        btn(g, 813, 97, 109, 35, mode==Synth && p.anchorIndex!=-1 ? "B / GENERADO" : "ESCUCHAR", play, paper, ink);
        btn(
            g, 928, 97, 88, 35, "LOOP", [this] { p.repeat = !p.repeat.load(); }, p.repeat ? signal : coal,
            p.repeat ? ink : paper);
        btn(g, 1023, 97, 115, 35, "WAV  /  OUT", [this] { saveWave(); });
        if (mode == Synth) {
            btn(g, 22, 154, 235, 48, savedGroup.toUpperCase() + "  +", [this] {
                auto groups = p.generationStyles();
                pop(groups, [this, groups](int i) {
                    if(p.freeMode)p.generateOscillator(groups[i],(uint32_t)p.newSeed());
                    else p.generate(groups[i], (uint32_t)p.newSeed());
                    p.fire = true;
                });
            });
            btn(
                g, 265, 154, 221, 48, "GENERAR",
                [this, savedGroup] {
                    p.vary();
                    p.fire = true;
                },
                signal, ink);
            btn(g,494,154,123,48,p.freeMode?u("RESÍNTESIS"):"OSC. LIBRE",[this,savedGroup]{
                if(p.freeMode)p.generate(savedGroup,(uint32_t)p.newSeed());
                else p.generateOscillator(savedGroup,(uint32_t)p.newSeed());
                p.fire=true;layout();
            });
            btn(g,624,154,99,48,"PRESETS",[this] {
                StringArray names;
                for (int i = 0; i < 20; i++)
                    names.add( "Peerk Kick Builder / " + String(i + 1));
                pop(names, [this](int i) {
                    p.fittedPreset(i);
                    p.fire = true;
                });
            });
            waveform(g, 214, 105);
            type(g, "MACROS ASIGNABLES", {22, 320, 350, 34}, 20, paper);
            type(g, "CC / CLIC DERECHO", {370, 321, 353, 32}, 12, gray, 1, Justification::centredRight);
            type(g, "ENGINE / " + groupPage.toUpperCase(), {754, 150, 380, 46}, 34, paper, 2);
            btn(g, 754, 205, 213, 36, u("SECCIÓN") + "   /   " + groupPage.toUpperCase(), [this] {
                StringArray s;
                for (int i = 0; i < p.coreCount + ClickRef; i++)
                    s.addIfNotAlreadyThere(section(p.defs[i].id));
                s.add("Variacion");s.add("Mezcla");
                pop(s, [this, s](int k) { showSection(s[k]); });
            });
            btn(
                g, 974, 205, 76, 36, "ENV", [this] { showSection("Envolventes"); },
                groupPage == "Envolventes" ? paper : coal, groupPage == "Envolventes" ? ink : paper);
            btn(
                g, 1057, 205, 78, 36, "EQ", [this] { showSection("EQ"); }, groupPage == "EQ" ? paper : coal,
                groupPage == "EQ" ? ink : paper);
            editPlot = {};
            if (groupPage == "Envolventes" || groupPage == "EQ") {
                Rectangle<int> r(754, 251, 381, 115);
                g.setColour(coal);
                g.fillRect(r);
                g.setColour(line);
                for (int j = 1; j < 8; ++j)
                    g.drawVerticalLine(r.getX() + r.getWidth() * j / 8, (float)r.getY(),
                                       (float)r.getBottom());
                for (int j = 1; j < 4; ++j)
                    g.drawHorizontalLine(r.getY() + r.getHeight() * j / 4, r.getX(), r.getRight());
                Path curve;
                auto patch = p.patch();
                if (groupPage == "Envolventes") {
                    auto env = pitchEnv ? patch.s.pitch : patch.s.amp;
                    editPlot = real(760, 277, 366, 81);
                    btn(
                        g, 761, 254, 64, 20, "AMP", [this] { pitchEnv = false; }, pitchEnv ? coal : paper,
                        pitchEnv ? paper : ink);
                    btn(
                        g, 829, 254, 67, 20, "PITCH", [this] { pitchEnv = true; }, pitchEnv ? paper : coal,
                        pitchEnv ? ink : paper);
                    for (int j = 0; j <= 366; j++) {
                        float x = 760.f + j, y = 358.f - float(81 * env.value(j / 366.));
                        if (j == 0)
                            curve.startNewSubPath(x, y);
                        else
                            curve.lineTo(x, y);
                    }
                    g.setColour(signal);
                    g.strokePath(curve, PathStrokeType(2));
                    for (int j = 0; j < env.count; j++) {
                        auto n = env.points[j];
                        g.setColour(paper);
                        g.fillRect((int)(760 + n.t * 366) - 3, (int)(358 - n.v * 81) - 3, 7, 7);
                    }
                } else {
                    // Measure the actual six-band filter impulse, with the current coefficients, in the
                    // editor.
                    peerk::Equalizer eq;
                    double plotRate = p.hostRate.load();
                    eq.prepare(plotRate, patch.s);
                    std::array<float, 8192> spectrum{};
                    for (int k = 0; k < 4096; k++)
                        spectrum[k] = eq.process(k == 0 ? 1. : 0., 0)[0];
                    static const dsp::FFT fft(12);
                    fft.performFrequencyOnlyForwardTransform(spectrum.data());
                    for (int k = 0; k <= 365; k++) {
                        double hz = 22 * std::pow(850., k / 365.);
                        int bin = jlimit(1, 2046, (int)std::round(hz * 4096. / plotRate));
                        float db = Decibels::gainToDecibels(std::max(.0001f, spectrum[bin]));
                        float y = 311 - jlimit(-20.f, 20.f, db) * 2.1f;
                        if (k == 0)
                            curve.startNewSubPath(761, y);
                        else
                            curve.lineTo(761 + k, y);
                    }
                    g.setColour(green);
                    g.strokePath(curve, PathStrokeType(2));
                    type(g, "20 Hz                                       20 kHz", {761, 340, 365, 20}, 11,
                         gray, 1);
                }
            }
            btn(g,754,561,74,34,"<",[this]{paramPage=(paramPage+sectionPages-1)%sectionPages;layoutSection();});
            btn(g,1061,561,74,34,">",[this]{paramPage=(paramPage+1)%sectionPages;layoutSection();});
            type(g,String(paramPage+1)+" / "+String(sectionPages),{845,561,200,34},14,gray,1,Justification::centred);
            if(p.anchorIndex!=-1)btn(g,22,618,154,34,"A / ORIGINAL",[this]{if(!p.auditionAnchor())info="Selecciona una referencia";});
            if(p.anchorIndex>=0)btn(g,184,618,177,34,p.pinned ? "REFERENCIA FIJA" : "FIJAR ESTE KICK",[this]{if(p.anchorIndex>=0)p.pinned=!p.pinned.load();},p.pinned?paper:coal,p.pinned?ink:paper);
            type(g,usedRefs,{371,618,352,34},17,paper,1,Justification::centredRight);
            btn(g, 754, 618, 381, 34, "ENVIAR A CAPAS / FX", [this] { toLayers(); });
        } else if (mode == Reference) {
            auto m = std::atomic_load(&p.reference);
            type(g, "COPIA DE ONDA", {22, 147, 690, 64}, 59, paper, 2);
            btn(g, 22, 219, 270, 42, "IMPORTAR WAV", [this] { chooseRef(); }, signal, ink);
            btn(g, 301, 219, 206, 42, "AJUSTE NEUTRO", [this] {
                p.resetReferenceControls();
                p.value(p.index("monitor"), 0);
                p.trim->setValueNotifyingHost(p.trim->convertTo0to1(0));
                p.fire = true;
            });
            btn(g, 516, 219, 207, 42, "GENERAR AFIN", [this] {
                if (!std::atomic_load(&p.reference)) {
                    chooseRef();
                    return;
                }
                p.generateFromReference();
                layout();
            });
            waveform(g, 277, 110, m.get());
            type(g, "MEZCLA DE LA RECONSTRUCCION", {22, 391, 680, 27}, 17, paper);
            g.setColour(coal);
            g.fillRect(754, 160, 382, 435);
            type(g, "REFERENCIA", {772, 175, 340, 43}, 36, paper, 2);
            type(g, m ? m->label : "Arrastra un WAV", {772, 235, 335, 35}, 19, green);
            if (m) {
                type(g, String(m->rate / 1000., 1) + " kHz  /  " + String(m->channels) + " CH",
                     {772, 279, 350, 35}, 16, paper, 1);
                type(g, String((int64)m->audio.size()) + " muestras", {772, 314, 350, 35}, 15, paper, 1);
                type(g, String(1000. * m->audio.size() / m->rate, 2) + " ms", {772, 351, 344, 35}, 16, paper,
                     1);
            }
            type(g, "WAV a frecuencia original", {772, 461, 335, 32}, 17, gray);
            btn(g, 772, 509, 345, 47, "EXPORTAR COPIA", [this] { saveWave(); }, paper, ink);
            btn(g, 754, 618, 381, 34, "ENVIAR A CAPAS / FX", [this] { toLayers(); });
        } else {
            type(g, "BANCO WAV", {22, 146, 690, 62}, 57, paper, 2);
            btn(g, 754, 160, 382, 40, bankGroup.isEmpty() ? "TODOS LOS ESTILOS" : bankGroup.toUpperCase(),
                [this] {
                    auto groups = p.groups;
                    groups.insert(0, "Todos");
                    pop(groups, [this, groups](int j) {
                        bankGroup = j ? groups[j] : String();
                        bankPage = 0;
                        refreshBrowser();
                    });
                });
            for (int j = 0; j < 10 && bankPage * 10 + j < (int)browser.size(); j++) {
                auto item = browser[bankPage * 10 + j];
                int y = 215 + j * 37;
                bool selected = item.id == loadedWave;
                g.setColour(selected ? paper : j % 2 ? coal : ink);
                g.fillRect(22, y, 701, 34);
                type(g, item.name, {36, y, 245, 34}, 18, selected ? ink : paper);
                type(g, item.group, {310, y, 274, 34}, 15, selected ? ink : gray, 1);
                type(g, item.role, {565, y, 145, 34}, 15, selected ? ink : gray, 1);
                buttons.push_back({real(22, y, 701, 34), [this, item] {
                                       if (p.auditionBank(item.id)) {
                                           info = item.group + " / " + item.name;
                                       }
                                       repaint();
                                   }});
            }
            btn(g, 22, 593, 67, 31, "<", [this] { bankPage = std::max(0, bankPage - 1); });
            btn(g, 655, 593, 68, 31, ">",
                [this] { bankPage = std::min(std::max(0, ((int)browser.size() - 1) / 10), bankPage + 1); });
            type(g, String(bankPage + 1) + " / " + String(std::max(1, ((int)browser.size() + 9) / 10)),
                 {134, 593, 475, 31}, 14, gray, 1, Justification::centred);
            auto m = std::atomic_load(&p.original);
            type(g, m ? m->label : "Elige un WAV", {754, 226, 380, 54}, 25, paper);
            type(g, m ? String(m->rate / 1000., 1) + " kHz   /   " + String(m->channels) + " CH" : "",
                 {754, 284, 380, 30}, 16, gray, 1);
            if (m) {
                Rectangle<int> r(754, 328, 382, 100);
                g.setColour(paper);
                g.fillRect(r);
                Path sh;
                sh.startNewSubPath(754, 378);
                for (int i = 0; i < 256; i++)
                    sh.lineTo(754 + i * 381.f / 255, 378 - m->maxima[i] * 43);
                for (int i = 255; i >= 0; i--)
                    sh.lineTo(754 + i * 381.f / 255, 378 - m->minima[i] * 43);
                sh.closeSubPath();
                g.setColour(ink);
                g.fillPath(sh);
                g.setColour(signal);
                g.fillRect(754, 328, 3, 100);
                type(g, String(roundToInt(1000. * m->audio.size() / m->rate)) + " ms", {1020, 334, 103, 17},
                     12, ink, 1, Justification::centredRight);
            }
            btn(g, 754, 445, 382, 45, "ESCUCHAR ORIGINAL", play, paper, ink);
            btn(
                g, 754, 500, 382, 45, "COPIAR ONDA",
                [this, loadedWave] {
                    if (loadedWave.isNotEmpty() && p.auditionBank(loadedWave, true)) {
                        info = "Referencia analizada";
                        layout();
                    }
                },
                signal, ink);
            btn(g,754,551,382,43,"GENERAR DESDE ESTE KICK",[this,loadedWave]{
                if(p.generateSelected(loadedWave)){p.fire=true;layout();}else info="Selecciona un kick del banco";
            },signal,ink);
            btn(g,754,605,382,39,"ENVIAR A CAPAS / FX",[this]{toLayers();});
        }
        g.setColour(line);
        g.fillRect(22, 674, 1114, 1);
        String note = info;
        if (note.isEmpty())
            note = mode == Synth       ? "Arrastra una ruleta. Doble clic para escribir el valor."
                   : mode == Reference ? "Arrastra una referencia al editor."
                                       : "Pulsa un kick para escuchar el WAV original.";
        type(g, note, {22, 682, 675, 38}, 15, gray);
        float level = p.peak.load();
        type(g, String(Decibels::gainToDecibels(level, -90.f), 1) + " dB", {858, 682, 117, 30}, 15, green, 1,
             Justification::centredRight);
        g.setColour(coal);
        g.fillRect(989, 691, 147, 9);
        g.setColour(signal);
        g.fillRect(989, 691, int(147 * jlimit(0.f, 1.f, level)), 9);
    }
    void mouseDown(const MouseEvent &e) override {
        if (!editPlot.contains(e.getPosition()) || p.route != Synth)
            return;
        auto settings = p.patch().s;
        auto env = pitchEnv ? settings.pitch : settings.amp;
        int best = -1;
        float limit = 17;
        for (int i = 0; i < env.count; i++) {
            Point<float> pt(editPlot.getX() + float(env.points[i].t * editPlot.getWidth()),
                            editPlot.getBottom() - float(env.points[i].v * editPlot.getHeight()));
            auto distance = pt.getDistanceFrom(e.position);
            if (distance < limit) {
                best = i;
                limit = distance;
            }
        }
        if (best < 0)
            return;
        String id = (pitchEnv ? "pitch" : "amp") + String(best);
        dragTime = p.index(id + "t");
        dragValue = p.index(id + "v");
        p.controls[dragTime]->beginChangeGesture();
        p.controls[dragValue]->beginChangeGesture();
    }
    void mouseDrag(const MouseEvent &e) override {
        if (dragTime < 0 || editPlot.isEmpty())
            return;
        p.value(dragTime, jlimit(0.f, 1.f, (e.position.x - editPlot.getX()) / editPlot.getWidth()));
        p.value(dragValue, jlimit(0.f, 1.f, (editPlot.getBottom() - e.position.y) / editPlot.getHeight()));
        repaint();
    }
    void mouseUp(const MouseEvent &e) override {
        if (dragTime >= 0) {
            p.controls[dragTime]->endChangeGesture();
            p.controls[dragValue]->endChangeGesture();
            dragTime = dragValue = -1;
            return;
        }
        auto position = e.getPosition();
        for (auto &b : buttons)
            if (b.area.contains(position)) {
                auto call = b.action;
                call();
                repaint();
                break;
            }
    }
    void timerCallback() override {
        if (oldRoute != p.route || seen != p.serial) {
            seen = p.serial;
            layout();
        }
        for(auto& d:sectionDials)if(d->isVisible())d->repaint();
        outputDial->repaint();
        for (auto &d : dials)
            if (d->isVisible())
                d->repaint();
        repaint();
    }
    bool isInterestedInFileDrag(const StringArray &a) override {
        return !a.isEmpty() && File(a[0]).hasFileExtension("wav;wave;aif;aiff;flac");
    }
    void filesDropped(const StringArray &a, int, int) override {
        if (!a.isEmpty())
            takeReference(File(a[0]));
    }
};
inline AudioProcessorEditor *Studio::createEditor() { return new StudioEditor(*this); }
} // namespace pk
