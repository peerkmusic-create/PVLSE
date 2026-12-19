#pragma once
#include "Circuit.h"
namespace peerk338 {
using namespace juce;
class Panel final : public AudioProcessorEditor, private Timer {
    static constexpr int designW = 960, designH = 640;
    enum Action {
        tab,
        preview,
        switchMode,
        bank,
        length,
        shuffle,
        loadFile,
        saveFile,
        knob,
        seqCell,
        songBar,
        pagePrev,
        pageNext,
        copyPattern,
        pastePattern,
        midiTarget,
        chooseKit
    };
    struct Hit {
        Rectangle<int> r;
        Action action;
        int a, b;
    };
    Processor &p;
    std::vector<Hit> hits;
    int page = 0, voicePage = 0, songPage = 0, focusStep = 0;
    int dragDev = -1, dragCtrl = 0, dragStart = 0, dragValue = 0;
    String status;
    Pattern clip{};
    int clipDevice = 0;
    std::unique_ptr<FileChooser> chooser;
    Colour base{0xff151918}, panel{0xff222826}, rail{0xff353c39}, sub{0xffa6b0a7}, paper{0xffe6e9dc},
        lime{0xffc7ee57}, orange{0xfff29b6a};
    Colour accent() const { return page == 1 || page == 3 ? orange : lime; }
    static Font font(float px, bool bold = false) {
        return Font(Font::getDefaultSansSerifFontName(), px, bold ? Font::bold : Font::plain);
    }
    static String pad(int n) { return String(n).paddedLeft('0', 2); }
    String patName(int n) const {
        return String::charToString((juce_wchar)('A' + n / 8)) + String(n % 8 + 1);
    }
    int dev() const { return jlimit(1, 4, page + 1); }
    int pat() { return p.get(dev(), 1); }
    Point<int> local(Point<int> v) const {
        return {roundToInt(v.x * designW / (float)getWidth()),
                roundToInt(v.y * designH / (float)getHeight())};
    }
    void type(Graphics &g, Rectangle<int> r, const String &s, float px, Colour col, bool heavy = false,
              Justification j = Justification::centredLeft) {
        g.setColour(col);
        g.setFont(font(px, heavy));
        g.drawFittedText(s, r, j, 1, 0.82f);
    }
    void hit(Rectangle<int> r, Action a, int x = 0, int y = 0) { hits.push_back({r, a, x, y}); }
    void button(Graphics &g, Rectangle<int> r, const String &s, Action a, int x = 0, int y = 0,
                bool active = false) {
        g.setColour(active ? accent() : panel);
        g.fillRect(r);
        g.setColour(active ? accent() : rail);
        g.drawRect(r);
        type(g, r.reduced(3), s, 14, active ? base : paper, true, Justification::centred);
        hit(r, a, x, y);
    }
    String valueText(const Parameter &q) const {
        int v = q.value->get();
        if (q.device <= 2 && q.device >= 1 && q.control == 8)
            return v ? "SQR" : "SAW";
        if (q.device == 0 && q.control == 2)
            return StringArray{"OFF", "303 A", "303 B", "808", "909"}[v];
        if (q.device == 0 && q.control == 1)
            return StringArray{"OFF", "MASTER", "303 A", "303 B", "808", "909"}[v];
        if (q.value->getNormalisableRange().end == 1)
            return v ? "ON" : "OFF";
        if (q.device == 0 && q.control >= 5 && (q.control - 5) % 6 == 2)
            return v == 64 ? "C" : String(v > 64 ? "R" : "L") + String(std::abs(v - 64));
        return String(v);
    }
    void control(Graphics &g, Rectangle<int> r, int d, int c, String label = {}) {
        auto *q = p.find(d, c);
        if (!q)
            return;
        g.setColour(panel);
        g.fillRect(r);
        g.setColour(rail);
        g.drawRect(r);
        type(g, r.withTrimmedLeft(9).withHeight(20), label.isEmpty() ? q->label.toUpperCase() : label, 12,
             sub, true);
        type(g, r.withTrimmedLeft(9).withTrimmedTop(18).withTrimmedBottom(5), valueText(*q), 22, paper, true);
        auto scale = r.reduced(8, 0).withY(r.getBottom() - 5).withHeight(2);
        g.setColour(rail);
        g.fillRect(scale);
        g.setColour(accent());
        g.fillRect(
            scale.withWidth(roundToInt(scale.getWidth() * q->value->convertTo0to1((float)q->value->get()))));
        hit(r, knob, d, c);
    }
    void title(Graphics &g, int y, const String &s, const String &right = {}) {
        type(g, {20, y, 650, 23}, s, 15, paper, true);
        type(g, {670, y, 270, 23}, right, 12, sub, false, Justification::centredRight);
    }
    void patternBar(Graphics &g, int d, int k) {
        title(g, 148, String::fromUTF8("PATRÓN   /   ") + patName(k),
              p.running.load() && !p.get(10, 0)
                  ? "EN REPRODUCCION   /   " + patName(p.activePattern[d - 1].load())
                  : String::fromUTF8("32 PATRONES POR MÁQUINA"));
        for (int i = 0; i < 4; ++i)
            button(g, {20 + i * 34, 176, 31, 26}, String::charToString((juce_wchar)('A' + i)), bank,
                   i * 8 + k % 8, 0, k / 8 == i);
        for (int i = 0; i < 8; ++i)
            button(g, {167 + i * 36, 176, 33, 26}, String(i + 1), bank, k / 8 * 8 + i, 0, k % 8 == i);
        auto data = p.pattern(d, k);
        button(g, {474, 176, 104, 26}, String(data[1]) + " PASOS", length);
        button(g, {584, 176, 85, 26}, "SHUFFLE", shuffle, 0, 0, data[0] != 0);
        button(g, {729, 176, 83, 26}, "COPIAR", copyPattern);
        button(g, {817, 176, 77, 26}, "PEGAR", pastePattern);
    }
    void seq(Graphics &g, int d, int k) {
        auto patData = p.pattern(d, k);
        auto playing = p.running.load();
        int step = p.head[(size_t)d - 1].load();
        StringArray labels;
        bool bass = d <= 2;
        if (bass)
            labels = {"NOTA", "GATE", "SLIDE", "ACCENT", "OCT +", "OCT -"};
        else if (d == 3)
            labels = {"ACC",     "BD",      "SD", "LT / LC", "MT / MC", "HT / HC",
                      "RS / CL", "CP / MA", "CB", "CY",      "OH",      "CH"};
        else
            labels = {"ACC", "BD", "SD", "LT", "MT", "HT", "RS", "CP", "CH", "OH", "CRASH", "RIDE"};
        int y0 = 329, rowH = bass ? 38 : 20;
        for (int i = 0; i < 16; ++i) {
            auto r = Rectangle<int>(119 + i * 51, y0 - 24, 48, 20);
            type(g, r, pad(i + 1), 13, playing && i == step ? accent() : sub, true, Justification::centred);
            if (playing && i == step) {
                g.setColour(accent());
                g.fillRect(r.withY(r.getBottom() - 2).withHeight(2));
            }
        }
        for (int j = 0; j < labels.size(); ++j) {
            int y = y0 + j * rowH;
            type(g, {22, y, 93, rowH - 2}, labels[j], bass ? 14 : 12, paper, true);

            for (int i = 0; i < 16; ++i) {
                Rectangle<int> r(119 + i * 51, y, 48, rowH - 3);
                auto *src = patData.data() + 2 + i * (bass ? 6 : 12);
                bool on = bass ? j == 0 || j == 1 ? !src[5]
                                                  : src[j == 2   ? 1
                                                        : j == 3 ? 2
                                                        : j == 4 ? 3
                                                                 : 4] != 0
                               : src[j] != 0;
                Colour off = (i / 4) % 2 ? Colour(0xff303733) : Colour(0xff252c29);
                g.setColour(i >= patData[1] ? base
                            : on ? accent().withMultipliedBrightness((!bass && src[j] > 1) ? 1.0f : 0.87f)
                                 : off);
                g.fillRect(r);
                if (i == focusStep && j == 0) {
                    g.setColour(paper);
                    g.drawRect(r);
                }
                String t;
                if (bass && j == 0) {
                    int note = 36 + (int)src[0] + 12 * src[3] - 12 * src[4];
                    t = MidiMessage::getMidiNoteName(note, true, true, 3);
                } else if (on)
                    t = (!bass && src[j] > 1) ? String(src[j]) : String::fromUTF8("•");
                type(g, r, t, (bass && j == 0) ? 17 : 13, on ? base : sub, bass, Justification::centred);
                hit(r, seqCell, i, j);
            }
        }
        type(g, {21, 577, 910, 22},
             bass ? "NOTA   Arrastra o usa la rueda para afinar. Clic derecho para elegir la nota."
                  : "PASOS   Clic para activar. En la 909, clic derecho para elegir intensidad o flam.",
             13, sub);
    }
    void devicePage(Graphics &g) {
        int d = dev(), k = pat();
        patternBar(g, d, k);
        if (d <= 2) {
            for (int j = 0; j < 7; ++j)
                control(g, {20 + j * 132, 215, 126, 60}, d, 2 + j);
        } else {
            int n = d == 3 ? 27 : 28, offset = voicePage * 8;
            for (int j = 0; j < 8 && offset + j < n; ++j)
                control(g, {20 + j * 107, 215, 102, 60}, d, 2 + offset + j);
            button(g, {880, 215, 27, 60}, "<", pagePrev);
            button(g, {912, 215, 28, 60}, ">", pageNext);
        }
        type(g, {20, 281, 915, 21}, d <= 2 ? "SECUENCIADOR   /   BASSLINE" : "SECUENCIADOR   /   DRUM MATRIX",
             14, paper, true);
        seq(g, d, k);
    }
    void mixPage(Graphics &g) {
        title(g, 147, "MEZCLADOR", String::fromUTF8("INSERCIÓN Y ENVÍO POR CANAL"));
        StringArray groups = {"303 A", "303 B", "808", "909"};
        for (int i = 0; i < 4; ++i) {
            int y = 180 + 61 * i;
            type(g, {20, y, 109, 54}, groups[i], 21, paper, true);
            for (int j = 0; j < 5; ++j)
                control(g, {138 + 161 * j, y, 155, 53}, 0, 5 + i * 6 + j);
        }
        title(g, 432, "MASTER");
        control(g, {20, 462, 172, 70}, 0, 0);
        control(g, {198, 462, 172, 70}, 0, 1);
        control(g, {376, 462, 172, 70}, 0, 2);
        control(g, {554, 462, 172, 70}, 9, 0);
        control(g, {732, 462, 208, 70}, 9, 1);
        type(g, {20, 565, 918, 24},
             "Las cuatro salidas auxiliares del VST3 se toman antes del nivel y del panorama de canal.", 14,
             sub);
    }
    void fxPage(Graphics &g) {
        StringArray groups = {"DELAY", "DISTORTION", "PCF", "COMPRESSOR"};
        int n[] = {5, 3, 7, 3};
        for (int i = 0; i < 4; ++i) {
            int y = 147 + 107 * i;
            title(g, y, groups[i]);
            for (int c = 0; c < n[i]; ++c)
                control(g, {20 + c * 132, y + 25, 125, 65}, i + 5, c);
        }
    }
    void songPageView(Graphics &g) {
        title(g, 150, String::fromUTF8("CANCIÓN   /   PATRONES POR COMPÁS"));
        button(g, {20, 184, 39, 34}, "<", pagePrev);
        button(g, {65, 184, 39, 34}, ">", pageNext);
        type(g, {116, 185, 550, 33},
             "COMPASES   " + String(songPage * 8 + 1) + String::fromUTF8(" — ") + String(songPage * 8 + 8),
             18, paper, true);
        for (int j = 0; j < 8; ++j)
            type(g, {130 + j * 101, 243, 96, 26}, pad(songPage * 8 + j + 1), 16, sub, true,
                 Justification::centred);
        for (int i = 0; i < 4; ++i) {
            int y = 276 + i * 59;
            type(g, {21, y, 103, 50}, StringArray{"303 A", "303 B", "808", "909"}[i], 18, paper, true);
            for (int j = 0; j < 8; ++j) {
                int k = p.bar(i + 1, songPage * 8 + j);
                button(g, {130 + j * 101, y, 96, 49}, k < 0 ? String::fromUTF8("—") : patName(k), songBar,
                       i + 1, songPage * 8 + j, k >= 0);
            }
        }
        type(g, {20, 540, 910, 28},
             String::fromUTF8("Asignar un patrón cambia esa máquina al llegar al compás. Una casilla vacía "
                              "conserva el patrón anterior."),
             15, sub);
    }
    void chooseFile(bool save) {
        chooser = std::make_unique<FileChooser>(save ? String::fromUTF8("Guardar canción RBS")
                                                     : String::fromUTF8("Abrir canción RBS"),
                                                File{}, "*.rbs", true);
        Component::SafePointer<Panel> self(this);
        chooser->launchAsync(
            save ? (FileBrowserComponent::saveMode | FileBrowserComponent::warnAboutOverwriting)
                 : FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles,
            [self, save](const FileChooser &fc) {
                if (!self)
                    return;
                auto file = fc.getResult();
                if (file == File{})
                    return;
                if (save) {
                    file = file.withFileExtension("rbs");
                    auto b = self->p.rbs();
                    self->status = b.getSize() > 0 && file.replaceWithData(b.getData(), b.getSize())
                                       ? file.getFileName()
                                       : "Error de escritura";
                } else {
                    MemoryBlock b;
                    bool ok =
                        file.getSize() <= 16 * 1024 * 1024 && file.loadFileAsData(b) && self->p.openRbs(b);
                    self->status = ok ? file.getFileName() : String::fromUTF8("RBS no compatible o dañado");
                    if (ok)
                        self->p.updateHostDisplay(
                            AudioProcessor::ChangeDetails().withNonParameterStateChanged(true));
                }
                self->repaint();
            });
    }
    template <class Callback> void menu(const StringArray &labels, int selected, Callback fn) {
        PopupMenu m;
        for (int i = 0; i < labels.size(); ++i)
            m.addItem(i + 1, labels[i], true, i == selected);
        Component::SafePointer<Panel> self(this);
        m.showMenuAsync(PopupMenu::Options().withTargetComponent(this), [self, fn](int id) {
            if (self && id > 0) {
                fn(id - 1);
                self->repaint();
            }
        });
    }
    StringArray patternNames() const {
        StringArray a;
        for (int i = 0; i < 32; ++i)
            a.add(patName(i));
        return a;
    }
    void setPitch(Pattern &data, int s, int value) {
        auto *n = data.data() + 2 + 6 * s;
        int pitch = jlimit(-12, 24, value);
        n[0] = (uint8)(pitch < 0 ? pitch + 12 : pitch > 12 ? pitch - 12 : pitch);
        n[3] = (uint8)(pitch > 12);
        n[4] = (uint8)(pitch < 0);
    }
    void startParam(int d, int c, int y) {
        if (auto *q = p.find(d, c)) {
            if (q->value->getNormalisableRange().end == 1) {
                p.change(d, c, !p.get(d, c));
                return;
            }
            dragDev = d;
            dragCtrl = c;
            dragStart = y;
            dragValue = q->value->get();
            q->value->beginChangeGesture();
        }
    }

  public:
    explicit Panel(Processor &processor) : AudioProcessorEditor(processor), p(processor) {
        setOpaque(true);
        setWantsKeyboardFocus(true);
        setResizable(true, true);
        setResizeLimits(720, 480, 1440, 960);
        getConstrainer()->setFixedAspectRatio(1.5);
        setSize(designW, designH);
        startTimerHz(20);
    }
    ~Panel() override {
        if (dragDev >= 0)
            if (auto *q = p.find(dragDev, dragCtrl))
                q->value->endChangeGesture();
    }
    void paint(Graphics &g) override {
        g.fillAll(base);
        g.addTransform(AffineTransform::scale(getWidth() / (float)designW, getHeight() / (float)designH));
        hits.clear();
        g.setColour(paper);
        g.fillRect(0, 0, designW, 64);
        g.setColour(base);
        g.fillRect(20, 14, 36, 36);
        g.setColour(lime);
        Path mark;
        mark.startNewSubPath(26, 42);
        mark.lineTo(34, 22);
        mark.lineTo(43, 22);
        mark.lineTo(37, 34);
        mark.lineTo(49, 34);
        mark.lineTo(43, 42);
        mark.closeSubPath();
        g.fillPath(mark);
        type(g, {69, 4, 270, 56}, "CIRCUIT 338", 36, base, true);
        type(g, {363, 12, 256, 37}, "PVLSE  /  PEERK", 17, base, true);
        button(g, {579, 16, 110, 32}, "KIT", chooseKit);
        button(g, {697, 16, 112, 32}, "ABRIR RBS", loadFile);
        button(g, {815, 16, 125, 32}, "GUARDAR RBS", saveFile);
        int mode = p.get(10, 0) ? 2 : p.get(9, 2);
        for (int i = 0; i < 3; ++i)
            button(g, {20 + 98 * i, 72, 93, 26},
                   StringArray{String::fromUTF8("PATRÓN"), String::fromUTF8("CANCIÓN"), "MIDI"}[i],
                   switchMode, i, 0, mode == i);
        button(g, {326, 72, 106, 26}, p.preview.load() ? "DETENER" : "ESCUCHA", preview, 0, 0,
               p.preview.load());
        if (mode == 2)
            button(g, {545, 72, 105, 26},
                   StringArray{"POR CANAL", "303 A", "303 B", "808", "909"}[p.get(10, 2)], midiTarget);
        auto *bpm = p.find(10, 1);
        button(g, {441, 72, 95, 26}, String(bpm->value->get()) + " BPM", knob, 10, 1);
        type(g, {578, 72, 150, 26}, p.running.load() ? "EN MARCHA" : "EN REPOSO", 13, sub, true,
             Justification::centredRight);
        g.setColour(rail);
        g.fillRect(743, 82, 197, 6);
        g.setColour(accent());
        g.fillRect(743, 82, roundToInt(197 * jlimit(0.f, 1.f, p.peak.load())), 6);
        StringArray tabs = {"303 / A", "303 / B", "808", "909", "MIX", "FX", "SONG"};
        for (int i = 0; i < 7; ++i)
            button(g, {20 + 132 * i, 108, 127, 33}, tabs[i], tab, i, 0, i == page);
        if (page <= 3)
            devicePage(g);
        else if (page == 4)
            mixPage(g);
        else if (page == 5)
            fxPage(g);
        else
            songPageView(g);
        g.setColour(rail);
        g.fillRect(20, 607, 920, 1);
        type(g, {20, 614, 500, 18}, status.isEmpty() ? "OpenRB-338 DSP   /   Kit " + p.kitName() : status, 12,
             sub);
        type(g, {566, 614, 374, 18},
             String::fromUTF8("MIDI   1 · 303 A     2 · 303 B     3 · 808     4 / 10 · 909"), 12, sub, true,
             Justification::centredRight);
    }
    void mouseDown(const MouseEvent &e) override {
        auto pos = local(e.getPosition());
        auto it = std::find_if(hits.rbegin(), hits.rend(), [&](const Hit &h) { return h.r.contains(pos); });
        if (it == hits.rend())
            return;
        auto h = *it;
        int d = dev(), k = pat();
        switch (h.action) {
        case tab:
            page = h.a;
            voicePage = 0;
            break;
        case preview:
            p.preview.store(!p.preview.load());
            break;
        case switchMode:
            p.change(10, 0, h.a == 2);
            p.change(9, 2, h.a == 1);
            break;
        case bank:
            p.change(d, 1, h.a);
            break;
        case loadFile:
            chooseFile(false);
            break;
        case saveFile:
            chooseFile(true);
            break;
        case knob:
            startParam(h.a, h.b, pos.y);
            break;
        case length: {
            StringArray a;
            for (int i = 1; i <= 16; ++i)
                a.add(String(i));
            auto q = p.pattern(d, k);
            menu(a, q[1] - 1, [this, d, k](int v) {
                auto q = p.pattern(d, k);
                q[1] = (uint8)(v + 1);
                p.editPattern(d, k, q);
            });
            break;
        }
        case shuffle: {
            auto q = p.pattern(d, k);
            q[0] = !q[0];
            p.editPattern(d, k, q);
            break;
        }
        case copyPattern:
            clip = p.pattern(d, k);
            clipDevice = d;
            status = String::fromUTF8("Patrón ") + patName(k) + " copiado";
            break;
        case pastePattern:
            if (clipDevice && (d == clipDevice || (d <= 2 && clipDevice <= 2)))
                p.editPattern(d, k, clip);
            else
                status = String::fromUTF8("Copia primero un patrón del mismo tipo");
            break;
        case pagePrev:
            if (page == 6)
                songPage = jmax(0, songPage - 1);
            else
                voicePage = jmax(0, voicePage - 1);
            break;
        case pageNext:
            if (page == 6)
                songPage = jmin(124, songPage + 1);
            else
                voicePage = jmin(3, voicePage + 1);
            break;
        case songBar: {
            auto names = patternNames();
            names.insert(0, "Continuar");
            menu(names, p.bar(h.a, h.b) + 1, [this, h](int v) { p.assignBar(h.a, h.b, v - 1); });
            break;
        }
        case seqCell: {
            focusStep = h.a;
            auto q = p.pattern(d, k);
            int off = 2 + h.a * (d <= 2 ? 6 : 12);
            if (d <= 2 && h.b == 0) {
                if (e.mods.isPopupMenu()) {
                    StringArray names;
                    for (int n = -12; n <= 24; ++n)
                        names.add(MidiMessage::getMidiNoteName(36 + n, true, true, 3));
                    menu(names, q[off] + 12 * q[off + 3] - 12 * q[off + 4] + 12, [this, d, k, h](int v) {
                        auto q = p.pattern(d, k);
                        setPitch(q, h.a, v - 12);
                        p.editPattern(d, k, q);
                    });
                } else {
                    dragDev = -2;
                    dragCtrl = h.a;
                    dragStart = pos.y;
                    dragValue = q[off] + 12 * q[off + 3] - 12 * q[off + 4];
                }
            } else if (d == 4 && e.mods.isPopupMenu() && h.b > 0) {
                menu({"Silencio", "Normal", "Acento", "Flam", "Flam + acento"}, q[off + h.b],
                     [this, d, k, h](int v) {
                         auto q = p.pattern(d, k);
                         q[2 + 12 * h.a + h.b] = (uint8)v;
                         p.editPattern(d, k, q);
                     });
            } else {
                int f = d <= 2 ? std::array<int, 6>{0, 5, 1, 2, 3, 4}[h.b] : h.b;
                q[off + f] = !q[off + f];
                if (d <= 2 && f >= 3 && f <= 4 && q[off + f])
                    q[off + (7 - f)] = 0;
                p.editPattern(d, k, q);
            }
            break;
        }
        case chooseKit:
            menu({"Kit Peerk", "Cargar mi ReBirth.dll..."}, -1, [this](int v) {
                if (v == 0) {
                    p.selectKit(File{});
                    p.updateHostDisplay(AudioProcessor::ChangeDetails().withNonParameterStateChanged(true));
                    return;
                }
                chooser = std::make_unique<FileChooser>(
                    String::fromUTF8("Seleccionar ReBirth.dll de tu instalación"), File{}, "*.dll", true);
                Component::SafePointer<Panel> self(this);
                chooser->launchAsync(
                    FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles,
                    [self](const FileChooser &fc) {
                        if (!self || fc.getResult() == File{})
                            return;
                        if (self->p.selectKit(fc.getResult())) {
                            self->status = "Kit local cargado";
                            self->p.updateHostDisplay(
                                AudioProcessor::ChangeDetails().withNonParameterStateChanged(true));
                        } else
                            self->status = "El archivo no contiene el kit de ReBirth";
                        self->repaint();
                    });
            });
            break;
        case midiTarget:
            menu({"Por canal", "303 A", "303 B", "808", "909"}, p.get(10, 2),
                 [this](int v) { p.change(10, 2, v); });
            break;
        }
        repaint();
    }
    void mouseDrag(const MouseEvent &e) override {
        int dy = dragStart - local(e.getPosition()).y;
        if (dragDev >= 0) {
            auto *q = p.find(dragDev, dragCtrl);
            if (q)
                q->value->setValueNotifyingHost(q->value->convertTo0to1(
                    (float)(dragValue + roundToInt(dy * (e.mods.isShiftDown() ? 0.12 : 0.8)))));
        } else if (dragDev == -2) {
            auto q = p.pattern(dev(), pat());
            setPitch(q, dragCtrl, dragValue + dy / 5);
            p.editPattern(dev(), pat(), q);
        }
        repaint();
    }
    void mouseUp(const MouseEvent &) override {
        if (dragDev >= 0)
            if (auto *q = p.find(dragDev, dragCtrl))
                q->value->endChangeGesture();
        dragDev = -1;
    }
    void mouseWheelMove(const MouseEvent &e, const MouseWheelDetails &w) override {
        auto at = local(e.getPosition());
        int delta = w.deltaY > 0 ? 1 : w.deltaY < 0 ? -1 : 0;
        for (auto &h : hits)
            if (h.r.contains(at)) {
                if (h.action == knob)
                    p.change(h.a, h.b, p.get(h.a, h.b) + delta);
                if (h.action == seqCell && dev() <= 2 && h.b == 0) {
                    auto q = p.pattern(dev(), pat());
                    auto *s = q.data() + 2 + 6 * h.a;
                    setPitch(q, h.a, s[0] + 12 * s[3] - 12 * s[4] + delta);
                    p.editPattern(dev(), pat(), q);
                }
                break;
            }
        repaint();
    }
    void timerCallback() override { repaint(); }
};
inline juce::AudioProcessorEditor *makePanel(Processor &p) { return new Panel(p); }
AudioProcessorEditor *Processor::createEditor() { return makePanel(*this); }
} // namespace peerk338
