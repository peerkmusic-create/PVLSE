#pragma once
#include "Processor.h"
#include "Studio.h"
namespace waveui {
using namespace juce;
inline Colour signal() { return Colour(0xffd4ed3c); }
inline void panelFrame(Graphics &g, Rectangle<int> r, String name) {
  g.setColour(Colour(0xff171f22));
  g.fillRect(r);
  g.setColour(Colour(0xff394246));
  g.drawRect(r);
  g.setColour(signal());
  g.setFont(Font(12, Font::bold));
  g.drawText(name, r.removeFromTop(25).reduced(8, 0),
             Justification::centredLeft);
}
class ModChip : public TextButton {
  int source;

public:
  ModChip(String text, int id) : TextButton(text), source(id) {
    setTooltip("Arrastra esta fuente a un control para crear una modulacion");
  }
  void setSource(int id) { source = id; }
  void mouseDrag(const MouseEvent &e) override {
    if (e.getDistanceFromDragStart() > 5)
      if (auto *container =
              DragAndDropContainer::findParentDragContainerFor(this))
        if (!container->isDragAndDropActive())
          container->startDragging(source, this);
  }
};
class Dial : public Component, public DragAndDropTarget {
  WaveProcessor &p;
  int id, dest;
  String title;
  Slider slider;
  std::unique_ptr<AudioProcessorValueTreeState::SliderAttachment> link;
  bool over = false;

public:
  Dial(WaveProcessor &proc, int parameter, String text, int target = -1)
      : p(proc), id(parameter), dest(target), title(text) {
    addAndMakeVisible(slider);
    slider.setSliderStyle(Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle(Slider::TextBoxBelow, false, 64, 17);
    slider.setDoubleClickReturnValue(true, wave::specs()[id].def);
    slider.setMouseDragSensitivity(180);
    link = std::make_unique<AudioProcessorValueTreeState::SliderAttachment>(
        p.state, wave::specs()[id].id, slider);
    slider.onDragStart = [this] { p.setValue(wave::HybridOn, 1); };
    slider.onValueChange = [this] {
      if (slider.isMouseButtonDown())
        p.setValue(wave::HybridOn, 1);
    };
    slider.textFromValueFunction = [this](double v) {
      auto unit = wave::specs()[id].unit;
      if (unit == "s")
        return v < 1 ? String(v * 1000, 1) + " ms" : String(v, 2) + " s";
      if (unit == "Hz")
        return v >= 1000 ? String(v / 1000, 2) + " kHz" : String(v, 1) + " Hz";
      if (unit == "%")
        return String(v * 100, 1) + " %";
      return String(v, wave::specs()[id].step == 1 ? 0 : 2);
    };
    slider.valueFromTextFunction = [this](String s) {
      float v = s.getFloatValue();
      if (s.containsIgnoreCase("ms"))
        v *= .001f;
      if (s.containsIgnoreCase("khz"))
        v *= 1000;
      if (wave::specs()[id].unit == "%" || s.containsChar('%'))
        v *= .01f;
      return v;
    };
    slider.updateText();
    slider.setTooltip(wave::specs()[id].name +
                      (dest >= 0 ? " / admite arrastrar modulacion" : ""));
  }
  void resized() override {
    slider.setBounds(0, 14, getWidth(), getHeight() - 14);
  }
  void paint(Graphics &g) override {
    g.setColour(over ? signal() : Colour(0xffa2adb0));
    g.setFont(Font(10, Font::bold));
    g.drawText(title, 0, 0, getWidth(), 14, Justification::centred);
    if (over)
      g.drawRect(getLocalBounds());
  }
  bool isInterestedInDragSource(const SourceDetails &s) override {
    return dest >= 0 && s.description.isInt();
  }
  void itemDragEnter(const SourceDetails &) override {
    over = true;
    repaint();
  }
  void itemDragExit(const SourceDetails &) override {
    over = false;
    repaint();
  }
  void itemDropped(const SourceDetails &s) override {
    over = false;
    int src = (int)s.description;
    if (dest < 0 || src < 1 || src > 61)
      return;
    p.editHybrid([&](auto &h) {
      if (h.routes.size() >= 64)
        return;
      wave::ModRoute r;
      r.source = src;
      r.dest = dest;
      r.amount = .25f;
      r.scale = 1;
      r.label = title.toStdString();
      h.routes.push_back(r);
    });
    repaint();
  }
};
class OscView : public Component {
  WaveProcessor &p;
  int o;

public:
  OscView(WaveProcessor &proc, int osc) : p(proc), o(osc) {}
  void paint(Graphics &g) override {
    g.fillAll(Colour(0xff080e10));
    g.setColour(Colour(0xff29383d));
    for (int k = 1; k < 4; k++) {
      g.drawHorizontalLine(k * getHeight() / 4, 0, (float)getWidth());
      g.drawVerticalLine(k * getWidth() / 4, 0, (float)getHeight());
    }
    auto a = p.getImportedAssets();
    auto h = a ? a->hybrid : nullptr;
    int mode = (int)p.value(wave::OscExtraBase + o * 12 + 10);
    Path path;
    float pos = p.value(o * 8 + wave::Position);
    for (int i = 0; i < getWidth(); i++) {
      float phase = i / (float)std::max(1, getWidth() - 1), v = 0;
      if (mode && h && h->osc[o].sample) {
        const auto &x = h->osc[o].sample->left;
        if (!x.empty())
          v = x[juce::jlimit(0, (int)x.size() - 1,
                             (int)(phase * (x.size() - 1)))];
      } else if (a && a->tables[o] && p.value(wave::UseTable1 + o) > .5f)
        v = a->tables[o]->read(pos, 0, std::min(.999999f, phase));
      else
        v = p.engine.wt.read((int)p.value(o * 8 + wave::Bank), pos, 0,
                             std::min(.999999f, phase));
      float y = getHeight() * .5f - v * getHeight() * .43f;
      if (i == 0)
        path.startNewSubPath(0, y);
      else
        path.lineTo((float)i, y);
    }
    g.setColour(p.value(o * 8 + wave::On) > .5f ? signal()
                                                : Colour(0xff637150));
    g.strokePath(path, PathStrokeType(1.5f));
    g.setColour(Colour(0xff9eaaad));
    g.setFont(Font(9));
    g.drawText(mode ? "SAMPLE / SOURCE"
                    : "WAVETABLE / POSITION " + String(pos, 3),
               5, 3, getWidth() - 10, 13, Justification::centredLeft);
  }
};
class EnvView : public Component {
  WaveProcessor &p;
  int env = 0;

public:
  EnvView(WaveProcessor &proc) : p(proc) {}
  void select(int e) {
    env = e;
    repaint();
  }
  void paint(Graphics &g) override {
    g.fillAll(Colour(0xff080e10));
    float values[8];
    auto a = p.getImportedAssets();
    for (int k = 0; k < 8; k++)
      values[k] = env < 4          ? p.value(wave::EnvExtraBase + env * 8 + k)
                  : a && a->hybrid ? a->hybrid->extraEnv[env - 4][k]
                  : k == 3         ? 1
                                   : 0;
    float hold = std::max(.1f, (values[0] + values[1] + values[2] + values[4]) *
                                   .15f),
          total = std::max(.01f, values[0] + values[1] + values[2] + values[4] +
                                     hold);
    Path path;
    for (int x = 0; x < getWidth(); x++) {
      float t = x / (float)std::max(1, getWidth() - 1) * total, y;
      auto shape = [](float t, float d, float c) {
        return wave::HEnvelope::bend(
            juce::jlimit(0.f, 1.f, t / std::max(.00001f, d)), c);
      };
      if (t < values[0])
        y = shape(t, values[0], values[5]);
      else if ((t -= values[0]) < values[1])
        y = 1;
      else if ((t -= values[1]) < values[2])
        y = 1 - (1 - values[3]) * shape(t, values[2], values[6]);
      else if ((t -= values[2]) < hold)
        y = values[3];
      else
        y = values[3] * (1 - shape(t - hold, values[4], values[7]));
      float py = getHeight() - 5 - y * (getHeight() - 10);
      if (x == 0)
        path.startNewSubPath(0, py);
      else
        path.lineTo((float)x, py);
    }
    g.setColour(signal());
    g.strokePath(path, PathStrokeType(2));
    g.setFont(Font(9));
    g.drawText("ENV " + String(env + 1) + " / A H D S R", 8, 5, 250, 14,
               Justification::centredLeft);
  }
};
class OscPanel : public Component {
  WaveProcessor &p;
  int o;
  ToggleButton enabled;
  ComboBox mode, table, warp, warp2, route;
  OscView view;
  OwnedArray<Dial> dials;
  std::vector<std::unique_ptr<AudioProcessorValueTreeState::ComboBoxAttachment>>
      links;
  std::unique_ptr<AudioProcessorValueTreeState::ButtonAttachment> on;

public:
  OscPanel(WaveProcessor &proc, int osc) : p(proc), o(osc), view(proc, osc) {
    for (auto *c : std::array<Component *, 7>{&enabled, &mode, &table, &warp,
                                              &warp2, &route, &view})
      addAndMakeVisible(c);
    enabled.setButtonText("OSC " + String(o + 1));
    on = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment>(
        p.state, wave::specs()[o * 8].id, enabled);
    mode.addItemList(
        {"WAVETABLE", "SAMPLE", "GRANULAR", "SPECTRAL", "MULTISAMPLE"}, 1);
    links.push_back(
        std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment>(
            p.state, wave::specs()[wave::OscExtraBase + o * 12 + 10].id, mode));
    for (int i = 0; i < 13; i++)
      table.addItem(wave::banks[i], i + 1);
    table.onChange = [this] {
      p.setValue(wave::UseTable1 + o, table.getSelectedId() == 13 ? 1 : 0);
      if (table.getSelectedId() < 13)
        p.setValue(o * 8 + wave::Bank, (float)table.getSelectedId() - 1);
    };
    warp.addItemList(Field::options(wave::OscExtraBase + o * 12 + 5), 1);
    links.push_back(
        std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment>(
            p.state, wave::specs()[wave::OscExtraBase + o * 12 + 5].id, warp));
    warp2.addItemList(Field::options(wave::OscExtraBase + o * 12 + 7), 1);
    links.push_back(
        std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment>(
            p.state, wave::specs()[wave::OscExtraBase + o * 12 + 7].id, warp2));
    route.addItemList(
        {"FILTER BAL", "FILTER 1", "FILTER 2", "FX", "NONE", "MASTER"}, 1);
    route.onChange = [this] {
      p.editHybrid([&](auto &h) {
        h.osc[o].route = route.getSelectedId() - 1;
        if (h.osc[o].route == 0)
          h.osc[o].balance = .5f;
      });
    };
    int b = o * 8, q = wave::OscExtraBase + o * 12;
    std::array<int, 12> ids{b + wave::Octave,
                            wave::Tune1 + o,
                            q + 2,
                            q + 3,
                            b + wave::Position,
                            q,
                            q + 1,
                            q + 4,
                            b + wave::Level,
                            b + wave::Pan,
                            q + 6,
                            q + 8};
    StringArray names{"OCT",    "TUNE",  "PHASE", "RANDOM", "WT POS", "UNISON",
                      "DETUNE", "WIDTH", "LEVEL", "PAN",    "WARP 1", "WARP 2"};
    int targets[] = {-1,         o * 12 + 2, -1,         -1,
                     o * 12 + 3, -1,         o * 12 + 4, o * 12 + 5,
                     o * 12,     o * 12 + 1, o * 12 + 6, o * 12 + 7};
    for (int k = 0; k < 12; k++) {
      auto *d = new Dial(p, ids[k], names[k], targets[k]);
      dials.add(d);
      addAndMakeVisible(d);
    }
    mode.onChange = warp.onChange =
        warp2.onChange = [this] { p.setValue(wave::HybridOn, 1); };
    refresh();
  }
  void refresh() {
    table.setSelectedId(p.value(wave::UseTable1 + o) > .5f
                            ? 13
                            : (int)p.value(o * 8 + wave::Bank) + 1,
                        dontSendNotification);
    auto a = p.getImportedAssets();
    route.setSelectedId(a && a->hybrid ? a->hybrid->osc[o].route + 1 : 1,
                        dontSendNotification);
    view.repaint();
  }
  void resized() override {
    int w = getWidth();
    enabled.setBounds(5, 2, 88, 24);
    mode.setBounds(94, 3, w - 99, 22);
    table.setBounds(6, 31, w - 12, 23);
    view.setBounds(6, 60, w - 12, 84);
    for (int k = 0; k < 12; k++)
      dials[k]->setBounds(3 + (k % 4) * (w - 6) / 4, 150 + (k / 4) * 58,
                          (w - 6) / 4, 57);
    warp.setBounds(6, 328, (w - 24) / 3, 24);
    warp2.setBounds(12 + (w - 24) / 3, 328, (w - 24) / 3, 24);
    route.setBounds(18 + 2 * (w - 24) / 3, 328, (w - 24) / 3, 24);
  }
  void paint(Graphics &g) override { panelFrame(g, getLocalBounds(), ""); }
};
class MiniFreeDial : public Component {
  String label;
  Slider slider;

public:
  MiniFreeDial(String text, float hi, float value,
               std::function<void(float)> edit)
      : label(text) {
    addAndMakeVisible(slider);
    slider.setSliderStyle(Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle(Slider::TextBoxBelow, false, 76, 16);
    slider.setRange(0, hi);
    slider.setValue(value, dontSendNotification);
    slider.setNumDecimalPlacesToDisplay(3);
    slider.setDoubleClickReturnValue(true, 0);
    slider.onValueChange = [this, edit] { edit((float)slider.getValue()); };
  }
  void sync(float v) {
    if (!slider.isMouseButtonDown() && !slider.hasKeyboardFocus(true))
      slider.setValue(v, dontSendNotification);
  }
  void resized() override {
    slider.setBounds(0, 13, getWidth(), getHeight() - 13);
  }
  void paint(Graphics &g) override {
    g.setColour(Colour(0xffa2adb0));
    g.setFont(Font(10, Font::bold));
    g.drawText(label, 0, 0, getWidth(), 13, Justification::centred);
  }
};
class SynthesisPanel : public Component,
                       public DragAndDropContainer,
                       private Timer {
  WaveProcessor &p;
  OwnedArray<OscPanel> oscs;
  OwnedArray<Dial> macros, filters, voice, envDials, lfoDials;
  OwnedArray<ModChip> chips;
  ComboBox envSelect, lfoSelect, voiceMode, lfoMode, lfoDirection;
  TextButton edit{"EDIT / DETAILS"};
  ToggleButton engine{"EXTENDED"}, sync{"BPM"}, host{"HOST"}, glide{"PORTA"},
      noise{"NOISE"};
  EnvView envView;
  CurveEditor lfoView;
  ModChip envDrag{"ENV ->", 2}, lfoDrag{"LFO ->", 6};
  std::vector<std::unique_ptr<AudioProcessorValueTreeState::ComboBoxAttachment>>
      comboLinks;
  std::vector<std::unique_ptr<AudioProcessorValueTreeState::ButtonAttachment>>
      buttonLinks;
  OwnedArray<MiniFreeDial> timing, extraEnv;
  ComboBox filterType[2];
  int envIndex = 0, lfoIndex = 0;
  void attach(ToggleButton &b, int id) {
    buttonLinks.push_back(
        std::make_unique<AudioProcessorValueTreeState::ButtonAttachment>(
            p.state, wave::specs()[id].id, b));
  }
  void buildEnv() {
    envDials.clear();
    extraEnv.clear();
    StringArray names{"ATTACK",  "HOLD",    "DECAY",   "SUSTAIN",
                      "RELEASE", "A CURVE", "D CURVE", "R CURVE"};
    for (int k = 0; k < 8; k++) {
      if (envIndex < 4) {
        auto *d = new Dial(p, wave::EnvExtraBase + envIndex * 8 + k, names[k],
                           wave::HMEnv + envIndex * 8 + k);
        envDials.add(d);
        addAndMakeVisible(d);
      }
    }
    if (envIndex >= 4) {
      auto a = p.getImportedAssets();
      for (int k = 0; k < 8; k++) {
        float v = a && a->hybrid ? a->hybrid->extraEnv[envIndex - 4][k]
                  : k == 3       ? 1
                                 : 0;
        auto *d = new MiniFreeDial(
            names[k], k == 3 || k >= 5 ? 1 : 32, v, [this, k](float x) {
              p.editHybrid([&](auto &h) { h.extraEnv[envIndex - 4][k] = x; });
            });
        extraEnv.add(d);
        addAndMakeVisible(d);
      }
    }
    envView.select(envIndex);
    envDrag.setSource(envIndex < 4 ? 2 + envIndex : 60 + envIndex - 4);
    resized();
  }
  void buildLfo() {
    lfoDials.clear();
    for (int k : {0, 3}) {
      auto *d = new Dial(p, wave::LfoExtraBase + lfoIndex * 4 + k,
                         k == 0 ? "RATE / Hz" : "BEATS",
                         k == 0 ? wave::HMLfo + lfoIndex : -1);
      lfoDials.add(d);
      addAndMakeVisible(d);
    }
    lfoView.select(lfoIndex);
    lfoDrag.setSource(6 + lfoIndex);
    lfoMode.setSelectedId((int)p.value(wave::LfoExtraBase + lfoIndex * 4 + 2) +
                              1,
                          dontSendNotification);
    sync.setToggleState(p.value(wave::LfoExtraBase + lfoIndex * 4 + 1) > .5f,
                        dontSendNotification);
    timing.clear();
    auto a = p.getImportedAssets();
    lfoDirection.setSelectedId(
        a && a->hybrid ? a->hybrid->lfoDirection[lfoIndex] + 1 : 1,
        dontSendNotification);
    host.setToggleState(a && a->hybrid && a->hybrid->lfoHost[lfoIndex],
                        dontSendNotification);
    StringArray names{"PHASE", "DELAY / s", "RISE / s", "SMOOTH / s"};
    for (int k = 0; k < 4; k++) {
      float v = a && a->hybrid ? (k < 3 ? a->hybrid->lfoTiming[lfoIndex][k]
                                        : a->hybrid->lfoSmooth[lfoIndex])
                               : 0;
      auto *f = new MiniFreeDial(names[k],
                                 k == 0   ? 1
                                 : k == 3 ? 4
                                          : 32,
                                 v, [this, k](float x) {
                                   p.editHybrid([&](auto &h) {
                                     if (k < 3)
                                       h.lfoTiming[lfoIndex][k] = x;
                                     else
                                       h.lfoSmooth[lfoIndex] = x;
                                   });
                                 });
      timing.add(f);
      addAndMakeVisible(f);
    }
    updateTimingControls();
    resized();
  }

public:
  std::function<void()> onDetails;
  SynthesisPanel(WaveProcessor &proc) : p(proc), envView(proc), lfoView(proc) {
    for (int o = 0; o < 4; o++) {
      auto *panel = new OscPanel(p, o);
      oscs.add(panel);
      addAndMakeVisible(panel);
    }
    for (auto *c : std::array<Component *, 15>{
             &envSelect, &lfoSelect, &voiceMode, &lfoMode, &lfoDirection, &edit,
             &engine, &sync, &host, &glide, &noise, &envView, &lfoView,
             &envDrag, &lfoDrag})
      addAndMakeVisible(c);
    for (int f = 0; f < 2; f++) {
      addAndMakeVisible(filterType[f]);
      filterType[f].addItemList(Field::options(wave::FilterExtraBase + f * 6),
                                1);
      comboLinks.push_back(
          std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment>(
              p.state, wave::specs()[wave::FilterExtraBase + f * 6].id,
              filterType[f]));
    }
    for (int i = 0; i < 8; i++) {
      auto *d = new Dial(p, wave::MacroBase + i, "MACRO " + String(i + 1));
      macros.add(d);
      addAndMakeVisible(d);
      auto *c = new ModChip("M" + String(i + 1) + " ->", 25 + i);
      chips.add(c);
      addAndMakeVisible(c);
    }
    for (int f = 0; f < 2; f++)
      for (int k : {1, 2, 3, 4}) {
        auto *d = new Dial(p, wave::FilterExtraBase + f * 6 + k,
                           StringArray{"", "CUTOFF", "RESO", "DRIVE", "MIX"}[k],
                           wave::HMFilter + f * 6 + k);
        filters.add(d);
        addAndMakeVisible(d);
      }
    for (int id : {wave::NoiseLevel, wave::NoisePan, wave::GlideTime,
                   wave::FullBend, wave::ModWheel, wave::Pressure}) {
      auto *d = new Dial(p, id, String(wave::specs()[id].name));
      voice.add(d);
      addAndMakeVisible(d);
    }
    for (int e = 0; e < 6; e++)
      envSelect.addItem("ENV " + String(e + 1), e + 1);
    envSelect.setSelectedId(1, dontSendNotification);
    envSelect.onChange = [this] {
      envIndex = envSelect.getSelectedId() - 1;
      buildEnv();
    };
    for (int l = 0; l < 10; l++)
      lfoSelect.addItem("LFO " + String(l + 1), l + 1);
    lfoSelect.setSelectedId(1, dontSendNotification);
    lfoSelect.onChange = [this] {
      lfoIndex = lfoSelect.getSelectedId() - 1;
      buildLfo();
    };
    voiceMode.addItemList({"POLY", "MONO", "LEGATO"}, 1);
    comboLinks.push_back(
        std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment>(
            p.state, wave::specs()[wave::VoiceMode].id, voiceMode));
    lfoMode.addItemList({"FREE", "RETRIG", "ENVELOPE"}, 1);
    lfoMode.onChange = [this] {
      p.setValue(wave::LfoExtraBase + lfoIndex * 4 + 2,
                 (float)lfoMode.getSelectedId() - 1);
      p.setValue(wave::HybridOn, 1);
    };
    lfoDirection.addItemList({"FORWARD", "REVERSE", "PING PONG"}, 1);
    lfoDirection.onChange = [this] {
      p.editHybrid([&](auto &h) {
        h.lfoDirection[lfoIndex] = lfoDirection.getSelectedId() - 1;
      });
    };
    sync.onClick = [this] {
      p.setValue(wave::LfoExtraBase + lfoIndex * 4 + 1,
                 sync.getToggleState() ? 1 : 0);
      updateTimingControls();
    };
    host.onClick = [this] {
      p.editHybrid(
          [&](auto &h) { h.lfoHost[lfoIndex] = host.getToggleState(); });
    };
    attach(engine, wave::HybridOn);
    attach(glide, wave::GlideOn);
    attach(noise, wave::NoiseEnable);
    noise.onClick = [this] { p.setValue(wave::HybridOn, 1); };
    edit.onClick = [this] {
      if (onDetails)
        onDetails();
    };
    buildEnv();
    buildLfo();
    startTimerHz(12);
  }
  void updateTimingControls() {
    bool bpm = sync.getToggleState();
    if (lfoDials.size() == 2) {
      lfoDials[0]->setEnabled(!bpm);
      lfoDials[0]->setAlpha(bpm ? .35f : 1.f);
      lfoDials[1]->setEnabled(bpm);
      lfoDials[1]->setAlpha(bpm ? 1.f : .35f);
    }
    host.setEnabled(bpm && lfoMode.getSelectedId() == 1);
    host.setTooltip("Anclaje a posicion musical: FREE con BPM activado");
  }
  void refresh() {
    buildEnv();
    buildLfo();
    for (auto *o : oscs)
      o->refresh();
    repaint();
  }
  void timerCallback() override {
    if (!isShowing())
      return;
    for (auto *o : oscs)
      o->refresh();
    envView.repaint();
    lfoView.repaint();
    auto a = p.getImportedAssets();
    lfoDirection.setSelectedId(
        a && a->hybrid ? a->hybrid->lfoDirection[lfoIndex] + 1 : 1,
        dontSendNotification);
    host.setToggleState(a && a->hybrid && a->hybrid->lfoHost[lfoIndex],
                        dontSendNotification);
    lfoMode.setSelectedId((int)p.value(wave::LfoExtraBase + lfoIndex * 4 + 2) +
                              1,
                          dontSendNotification);
    sync.setToggleState(p.value(wave::LfoExtraBase + lfoIndex * 4 + 1) > .5f,
                        dontSendNotification);
    updateTimingControls();
    if (a && a->hybrid) {
      for (int k = 0; k < timing.size(); k++)
        timing[k]->sync(k < 3 ? a->hybrid->lfoTiming[lfoIndex][k]
                              : a->hybrid->lfoSmooth[lfoIndex]);
      if (envIndex >= 4)
        for (int k = 0; k < extraEnv.size(); k++)
          extraEnv[k]->sync(a->hybrid->extraEnv[envIndex - 4][k]);
    }
  }
  void resized() override {
    int ow = 260;
    for (int o = 0; o < 4; o++)
      oscs[o]->setBounds(o * ow, 0, ow - 8, 360);
    for (int f = 0; f < 2; f++)
      filterType[f].setBounds(1210, f * 183 + 3, 180, 22);
    for (int f = 0; f < 2; f++)
      for (int k = 0; k < 4; k++)
        filters[f * 4 + k]->setBounds(1048 + (k % 2) * 168,
                                      28 + f * 183 + (k / 2) * 64, 160, 62);
    for (int i = 0; i < 8; i++) {
      chips[i]->setBounds((i % 4) * 61 + 5, 395 + (i / 4) * 88, 55, 18);
      macros[i]->setBounds((i % 4) * 61 + 3, 415 + (i / 4) * 88, 58, 66);
    }
    noise.setBounds(7, 578, 105, 25);
    engine.setBounds(120, 578, 125, 25);
    voice[0]->setBounds(4, 610, 114, 73);
    voice[1]->setBounds(125, 610, 114, 73);
    envSelect.setBounds(260, 384, 112, 25);
    envDrag.setBounds(380, 384, 105, 25);
    envView.setBounds(260, 417, 394, 120);
    for (int k = 0; k < envDials.size(); k++)
      envDials[k]->setBounds(260 + (k % 4) * 99, 545 + (k / 4) * 68, 95, 66);
    for (int k = 0; k < extraEnv.size(); k++)
      extraEnv[k]->setBounds(260 + (k % 4) * 99, 545 + (k / 4) * 68, 95, 66);
    lfoSelect.setBounds(670, 384, 100, 25);
    lfoDrag.setBounds(778, 384, 90, 25);
    lfoMode.setBounds(876, 384, 110, 25);
    lfoDirection.setBounds(994, 384, 112, 25);
    lfoView.setBounds(670, 417, 436, 120);
    for (int k = 0; k < lfoDials.size(); k++)
      lfoDials[k]->setBounds(670 + k * 82, 545, 78, 68);
    sync.setBounds(836, 550, 70, 25);
    host.setBounds(915, 550, 70, 25);
    for (int k = 0; k < timing.size(); k++)
      timing[k]->setBounds(670 + k * 109, 615, 105, 70);
    voiceMode.setBounds(1120, 391, 265, 27);
    glide.setBounds(1120, 428, 110, 25);
    for (int k = 2; k < voice.size(); k++)
      voice[k]->setBounds(1120 + ((k - 2) % 2) * 134, 464 + ((k - 2) / 2) * 78,
                          128, 74);
    edit.setBounds(1120, 644, 265, 35);
  }
  void paint(Graphics &g) override {
    g.fillAll(Colour(0xff101416));
    panelFrame(g, {1044, 0, 356, 177}, "FILTER 1 / APPROX");
    panelFrame(g, {1044, 183, 356, 177}, "FILTER 2 / APPROX");
    panelFrame(g, {0, 374, 248, 320}, "MACROS / NOISE");
    panelFrame(g, {254, 374, 406, 320}, "");
    panelFrame(g, {664, 374, 448, 320}, "");
    panelFrame(g, {1116, 374, 284, 320}, "VOICE / PERFORMANCE");
  }
};
} // namespace waveui
