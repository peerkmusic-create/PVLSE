#pragma once
#include "TitleFont.inc"
struct RaveLook : LookAndFeel_V4 {
 Colour ink{0xff111016}, panel{0xff20172b}, paper{0xfffff4da};
 Colour acid{0xffe9ff00}, lime{0xff6dff45}, pink{0xffff36b2}, orange{0xffff7434};
 RaveLook() {
  setColour(ComboBox::backgroundColourId, ink); setColour(ComboBox::textColourId, paper);
  setColour(ComboBox::outlineColourId, lime); setColour(PopupMenu::backgroundColourId, ink);
  setColour(PopupMenu::textColourId, paper); setColour(PopupMenu::highlightedBackgroundColourId, pink);
  setColour(Slider::textBoxTextColourId, paper); setColour(Slider::textBoxOutlineColourId, Colours::transparentBlack);
  setColour(Slider::thumbColourId, pink); setColour(Slider::trackColourId, lime);
  setColour(TextButton::buttonColourId, panel); setColour(TextButton::buttonOnColourId, acid);
  setColour(TextButton::textColourOffId, paper); setColour(TextButton::textColourOnId, ink);
 }
 void drawButtonBackground(Graphics& g, Button& button, const Colour&, bool over, bool down) override {
  auto box = button.getLocalBounds().toFloat().reduced(1);
  g.setColour(button.getToggleState() ? acid : over || down ? pink : panel); g.fillRect(box);
  g.setColour(button.getToggleState() ? acid : pink); g.drawRect(box, 1.5f);
 }
 void drawRotarySlider(Graphics& g, int x, int y, int width, int height, float position, float start, float end, Slider&) override {
  float diameter = std::min(width, height) - 19.f;
  auto box = Rectangle<float>(x + (width - diameter) / 2, y + (height - diameter) / 2, diameter, diameter);
  auto center = box.getCentre(); float angle = start + position * (end - start);
  for (int tick = 0; tick <= 10; ++tick) {
   float theta = start + tick * (end - start) / 10;
   Point<float> a(center.x + std::sin(theta) * (diameter / 2 + 3), center.y - std::cos(theta) * (diameter / 2 + 3));
   Point<float> b(center.x + std::sin(theta) * (diameter / 2 + 6), center.y - std::cos(theta) * (diameter / 2 + 6));
   g.setColour(tick <= position * 10 ? lime : Colour(0xff665974)); g.drawLine({a, b}, 1.5f);
  }
  g.setColour(Colours::black); g.fillEllipse(box.translated(2, 4));
  g.setGradientFill(ColourGradient(Colour(0xff4a3e50), box.getTopLeft(), ink, box.getBottomRight(), false)); g.fillEllipse(box);
  g.setColour(acid); g.drawEllipse(box.reduced(2), 2);
  Point<float> endPoint(center.x + std::sin(angle) * diameter * .36f, center.y - std::cos(angle) * diameter * .36f);
  g.setColour(pink); g.drawLine({center, endPoint}, 4);
  g.setColour(paper); g.fillEllipse(center.x - 2, center.y - 2, 4, 4);
 }
};
class LocalKeyboard : public Component {
 MidiKeyboardState& state;
 int active = -1;
 static bool black(int note) { int value = note % 12; return value == 1 || value == 3 || value == 6 || value == 8 || value == 10; }
 Rectangle<float> keyBox(int note) const {
  int whites = 0; for (int n = 36; n < note; ++n) if (!black(n)) ++whites;
  float width = getWidth() / 29.f;
  if (black(note)) return {whites * width - width * .3f, 0, width * .6f, getHeight() * .62f};
  return {whites * width, 0, width, float(getHeight())};
 }
 int hit(Point<float> point) const {
  for (int note = 36; note <= 84; ++note) if (black(note) && keyBox(note).contains(point)) return note;
  for (int note = 36; note <= 84; ++note) if (!black(note) && keyBox(note).contains(point)) return note;
  return -1;
 }
 void play(int note) {
  if (note == active) return;
  if (active >= 0) state.noteOff(1, active, 0);
  active = note;
  if (active >= 0) state.noteOn(1, active, .85f);
  repaint();
 }
public:
 explicit LocalKeyboard(MidiKeyboardState& value) : state(value) {}
 ~LocalKeyboard() override { play(-1); }
 void mouseDown(const MouseEvent& event) override { play(hit(event.position)); }
 void mouseDrag(const MouseEvent& event) override { play(hit(event.position)); }
 void mouseUp(const MouseEvent&) override { play(-1); }
 void paint(Graphics& g) override {
  for (bool isBlack : {false, true}) for (int note = 36; note <= 84; ++note) if (black(note) == isBlack) {
   g.setColour(note == active ? Colour(0xffff36b2) : isBlack ? Colour(0xff17121f) : Colour(0xfffff4da));
   g.fillRect(keyBox(note)); g.setColour(Colour(0xff16121e)); g.drawRect(keyBox(note), 1);
  }
 }
};
class Editor final : public AudioProcessorEditor, private Timer {
 using Attachment = AudioProcessorValueTreeState::SliderAttachment;
 using ChoiceAttachment = AudioProcessorValueTreeState::ComboBoxAttachment;
 using ButtonAttachment = AudioProcessorValueTreeState::ButtonAttachment;
 struct Knob { Slider slider; Label label; std::unique_ptr<Attachment> attachment; };
 Rave& processor;
 RaveLook look;
 Typeface::Ptr titleTypeface = Typeface::createSystemTypefaceFor(titleFontData, sizeof(titleFontData));
 ComboBox programs, layer, source;
 TextButton soundTab{"SOUND"}, sequenceTab{"SEQUENCE"}, importButton{"IMPORT WAV / AIFF"};
 TextButton reverse{"REVERSE"}, loop{"LOOP"}, sequence{"ENABLE"};
 std::vector<std::unique_ptr<Knob>> globalKnobs, layerKnobs, sequenceKnobs;
 std::array<Slider, 16> pitch, modulation;
 std::array<ComboBox, 16> chord;
 std::array<TextButton, 16> active;
 std::vector<std::unique_ptr<Attachment>> stepAttachments;
 std::vector<std::unique_ptr<ChoiceAttachment>> chordAttachments;
 std::vector<std::unique_ptr<ButtonAttachment>> activeAttachments;
 std::unique_ptr<ChoiceAttachment> sourceAttachment;
 std::unique_ptr<ButtonAttachment> reverseAttachment, loopAttachment, sequenceAttachment;
 std::unique_ptr<FileChooser> chooser;
 LocalKeyboard keyboard{processor.keyboard};
 Label status;
 int selectedLayer = 0, page = 0;
 void makeKnob(std::vector<std::unique_ptr<Knob>>& collection, String id, String caption) {
  auto knob = std::make_unique<Knob>();
  knob->slider.setSliderStyle(Slider::RotaryHorizontalVerticalDrag);
  knob->slider.setTextBoxStyle(Slider::TextBoxBelow, false, 94, 20);
  knob->label.setText(caption, dontSendNotification); knob->label.setJustificationType(Justification::centred);
  knob->label.setColour(Label::textColourId, look.paper); knob->label.setFont(Font("Arial", 11.5f, Font::bold));
  addAndMakeVisible(knob->slider); addAndMakeVisible(knob->label);
  knob->attachment = std::make_unique<Attachment>(processor.state, id, knob->slider);
  if (id == "speed") {
   knob->slider.textFromValueFunction = [](double value) { return String(1 << (int(value) - 1)); };
   knob->slider.valueFromTextFunction = [](const String& text) { return 1. + std::log2(double(jlimit(1, 8, text.getIntValue()))); };
   knob->slider.updateText();
  }
  collection.push_back(std::move(knob));
 }
 void selectLayer() {
  selectedLayer = layer.getSelectedId() - 1; String prefix = "l" + String(selectedLayer) + "_";
  sourceAttachment.reset(); reverseAttachment.reset(); loopAttachment.reset(); layerKnobs.clear();
  sourceAttachment = std::make_unique<ChoiceAttachment>(processor.state, prefix + "sample", source);
  reverseAttachment = std::make_unique<ButtonAttachment>(processor.state, prefix + "reverse", reverse);
  loopAttachment = std::make_unique<ButtonAttachment>(processor.state, prefix + "loop", loop);
  const char* ids[] = {"gain", "tune", "pan", "start", "end", "low", "high"};
  const char* captions[] = {"LAYER LEVEL", "TRANSPOSE", "PAN", "START", "END", "LOW NOTE", "HIGH NOTE"};
  for (int i = 0; i < 7; ++i) makeKnob(layerKnobs, prefix + ids[i], captions[i]);
  status.setText(processor.sampleNames[selectedLayer].isEmpty() ? "FACTORY SOURCE  /  ROOT MIDI 60" : processor.sampleNames[selectedLayer], dontSendNotification);
  resized(); showPage();
 }
 void showPage() {
  bool sound = page == 0;
  for (Component* component : std::array<Component*, 6>{&layer, &source, &importButton, &reverse, &loop, &status}) component->setVisible(sound);
  for (auto* group : {&globalKnobs, &layerKnobs}) for (auto& knob : *group) { knob->slider.setVisible(sound); knob->label.setVisible(sound); }
  for (auto& knob : sequenceKnobs) { knob->slider.setVisible(!sound); knob->label.setVisible(!sound); }
  sequence.setVisible(!sound);
  for (int i = 0; i < 16; ++i) { pitch[i].setVisible(!sound); modulation[i].setVisible(!sound); chord[i].setVisible(!sound); active[i].setVisible(!sound); }
  soundTab.setToggleState(sound, dontSendNotification); sequenceTab.setToggleState(!sound, dontSendNotification); repaint();
 }
 void timerCallback() override { programs.setSelectedId(processor.presetNumber + 1, dontSendNotification); repaint(); }
 void text(Graphics& g, String value, Rectangle<int> bounds, float size, Colour colour, int flags = Font::bold) {
  g.setColour(colour); g.setFont(Font("Arial", size, flags)); g.drawFittedText(value, bounds, Justification::centredLeft, 1);
 }
 void smile(Graphics& g, float x, float y, float diameter) {
  g.setColour(look.acid); g.fillEllipse(x, y, diameter, diameter); g.setColour(look.ink);
  g.fillEllipse(x + diameter * .28f, y + diameter * .23f, diameter * .1f, diameter * .19f);
  g.fillEllipse(x + diameter * .62f, y + diameter * .23f, diameter * .1f, diameter * .19f);
  Path mouth; mouth.startNewSubPath(x + diameter * .22f, y + diameter * .57f);
  mouth.quadraticTo(x + diameter * .5f, y + diameter * .97f, x + diameter * .78f, y + diameter * .57f);
  g.strokePath(mouth, PathStrokeType(diameter * .045f));
 }
public:
 Editor(Rave& value) : AudioProcessorEditor(value), processor(value) {
  setLookAndFeel(&look); setSize(1180, 800);
  for (int i = 0; i < 20; ++i) { String name = String(i + 1).paddedLeft('0', 2) + " / " + rave::names[i]; programs.addItem(name, i + 1); source.addItem(name, i + 1); }
  source.addItem("USER SAMPLE", 21); programs.setSelectedId(value.presetNumber + 1, dontSendNotification);
  programs.onChange = [this] { processor.setCurrentProgram(programs.getSelectedId() - 1); };
  for (int i = 1; i <= 16; ++i) layer.addItem("LAYER " + String(i).paddedLeft('0', 2), i);
  layer.setSelectedId(1, dontSendNotification); layer.onChange = [this] { selectLayer(); };
  soundTab.onClick = [this] { page = 0; showPage(); }; sequenceTab.onClick = [this] { page = 1; showPage(); };
  for (auto* button : {&loop, &reverse, &sequence}) button->setClickingTogglesState(true);
  sequenceAttachment = std::make_unique<ButtonAttachment>(value.state, "sequence", sequence);
  importButton.onClick = [this] {
   int target = selectedLayer;
   chooser = std::make_unique<FileChooser>("Import sample", File{}, "*.wav;*.aif;*.aiff");
   Component::SafePointer<Editor> safe(this);
   chooser->launchAsync(FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [safe, target](const FileChooser& dialog) {
    if (!safe) return;
    auto file = dialog.getResult(); if (!file.existsAsFile()) return;
    auto error = safe->processor.importFile(target, file);
    safe->status.setText(error.isEmpty() ? file.getFileName() : error, dontSendNotification);
   });
  };
  for (Component* component : std::array<Component*, 11>{&programs, &layer, &source, &soundTab, &sequenceTab, &importButton, &reverse, &loop, &sequence, &keyboard, &status}) addAndMakeVisible(component);
  status.setColour(Label::textColourId, look.lime); status.setFont(Font(12));
  const char* ids[] = {"attack", "decay", "sustain", "release", "cutoff", "resonance", "pitch", "drive", "texture", "delay", "feedback", "space", "output", "pitchtime"};
  const char* labels[] = {"ATTACK / s", "DECAY / s", "SUSTAIN", "RELEASE / s", "CUTOFF / Hz", "RESONANCE", "PITCH ENV / st", "DRIVE", "SAMPLER GRAIN", "DELAY", "FEEDBACK", "SPACE", "OUTPUT / dB", "PITCH DECAY / s"};
  for (int i = 0; i < 14; ++i) makeKnob(globalKnobs, ids[i], labels[i]);
  makeKnob(sequenceKnobs, "tempo", "INTERNAL BPM"); makeKnob(sequenceKnobs, "speed", "STEPS  1 / 2 / 4 / 8");
  makeKnob(sequenceKnobs, "gate", "GATE"); makeKnob(sequenceKnobs, "moddepth", "FILTER OCTAVES");
  for (int i = 0; i < 16; ++i) {
   String prefix = "s" + String(i) + "_";
   pitch[i].setSliderStyle(Slider::LinearVertical); pitch[i].setTextBoxStyle(Slider::TextBoxBelow, false, 48, 20);
   modulation[i].setSliderStyle(Slider::LinearVertical); modulation[i].setTextBoxStyle(Slider::TextBoxBelow, false, 48, 20);
   chord[i].addItemList({"1", "min", "maj", "5th", "7th"}, 1);
   active[i].setButtonText(String(i + 1).paddedLeft('0', 2)); active[i].setClickingTogglesState(true);
   for (Component* component : std::array<Component*, 4>{&pitch[i], &modulation[i], &chord[i], &active[i]}) addAndMakeVisible(component);
   stepAttachments.push_back(std::make_unique<Attachment>(value.state, prefix + "pitch", pitch[i]));
   stepAttachments.push_back(std::make_unique<Attachment>(value.state, prefix + "mod", modulation[i]));
   chordAttachments.push_back(std::make_unique<ChoiceAttachment>(value.state, prefix + "chord", chord[i]));
   activeAttachments.push_back(std::make_unique<ButtonAttachment>(value.state, prefix + "active", active[i]));
  }
  selectLayer(); startTimerHz(20);
 }
 ~Editor() override { stopTimer(); chooser.reset(); setLookAndFeel(nullptr); }
 void resized() override {
  programs.setBounds(765, 27, 390, 37); soundTab.setBounds(765, 80, 174, 37); sequenceTab.setBounds(951, 80, 204, 37);
  layer.setBounds(198, 176, 138, 32); source.setBounds(346, 176, 345, 32);
  importButton.setBounds(703, 176, 218, 32); reverse.setBounds(933, 176, 120, 32); loop.setBounds(1064, 176, 90, 32);
  status.setBounds(198, 214, 940, 22);
  for (int i = 0; i < int(layerKnobs.size()); ++i) { int x = 196 + i * 137; layerKnobs[i]->label.setBounds(x, 242, 125, 22); layerKnobs[i]->slider.setBounds(x, 264, 125, 100); }
  for (int i = 0; i < int(globalKnobs.size()); ++i) { int x = 196 + (i % 7) * 137, y = 404 + (i / 7) * 137; globalKnobs[i]->label.setBounds(x, y, 125, 21); globalKnobs[i]->slider.setBounds(x, y + 22, 125, 105); }
  sequence.setBounds(198, 181, 140, 32);
  for (int i = 0; i < int(sequenceKnobs.size()); ++i) { int x = 380 + i * 190; sequenceKnobs[i]->label.setBounds(x, 163, 180, 22); sequenceKnobs[i]->slider.setBounds(x, 185, 180, 100); }
  for (int i = 0; i < 16; ++i) { int x = 200 + i * 59; active[i].setBounds(x, 314, 52, 30); pitch[i].setBounds(x, 358, 52, 110); chord[i].setBounds(x, 483, 54, 30); modulation[i].setBounds(x, 547, 52, 108); }
  keyboard.setBounds(198, 711, 956, 69);
 }
 void paint(Graphics& g) override {
  g.fillAll(look.ink);
  g.setColour(look.pink); Path header; header.startNewSubPath(0, 0); header.lineTo(735, 0); header.lineTo(680, 129); header.lineTo(0, 129); header.closeSubPath(); g.fillPath(header);
  {
   Graphics::ScopedSaveState saved(g);
   g.addTransform(AffineTransform::shear(-.13f, 0).translated(10, 0));
   g.setFont(Font(titleTypeface).withHeight(81));
   g.setColour(look.acid); g.drawFittedText("PEERK RAVE", 29, 21, 670, 94, Justification::centredLeft, 1);
   g.setColour(look.ink); g.drawFittedText("PEERK RAVE", 23, 15, 670, 94, Justification::centredLeft, 1);
  }
  g.setColour(look.ink.withAlpha(.4f));
  for (int row = 0; row < 9; ++row) for (int col = 0; col < 5; ++col)
   g.fillEllipse(681.f + col * 9, 12.f + row * 11, 3, 3);
  g.setColour(look.acid); g.fillRect(0, 132, 1180, 20);
  text(g, "NEW BEAT  /  ACID HOUSE  /  BELGIAN RAVE", {198, 132, 790, 20}, 12, look.ink);
  for (int i = 0; i < 10; ++i) for (int j = 0; j < 2; ++j) { g.setColour((i + j) % 2 ? look.ink : look.acid); g.fillRect(i * 10, 132 + j * 10, 10, 10); }
  g.setColour(look.panel); g.fillRect(181, 160, 986, 627);
  g.setColour(look.lime); g.drawRect(181, 160, 986, 627, 1);
  g.setColour(look.pink);
  for (int ray = 0; ray < 12; ++ray) {
   float angle = float(ray * MathConstants<double>::twoPi / 12);
   g.drawLine(90 + std::cos(angle) * 72, 254 + std::sin(angle) * 72, 90 + std::cos(angle) * 79, 254 + std::sin(angle) * 79, 2);
  }
  smile(g, 24, 188, 132);
  text(g, "NEW", {22, 342, 144, 51}, 43, look.lime, Font::bold | Font::italic);
  text(g, "BEAT", {22, 388, 144, 51}, 43, look.lime, Font::bold | Font::italic);
  g.setColour(look.orange); g.fillRect(20, 458, 140, 35);
  text(g, "SIDE A / 001", {27, 459, 129, 33}, 15, look.ink);
  g.setColour(look.pink); g.drawEllipse(34, 524, 112, 112, 2); g.drawEllipse(42, 532, 96, 96, 1); g.drawEllipse(50, 540, 80, 80, 1);
  g.setColour(look.acid); g.fillEllipse(66, 556, 48, 48); g.setColour(look.ink); g.fillEllipse(87, 577, 6, 6);
  text(g, "16 LAYERS", {25, 657, 140, 25}, 17, look.paper);
  text(g, "20 SOURCES", {25, 685, 140, 25}, 17, look.paper);
  text(g, "VST3 / 0.1.0", {25, 749, 140, 22}, 12, look.pink);
  if (page == 0) { g.setColour(look.pink); g.fillRect(198, 378, 956, 2); text(g, "ENVELOPES / FILTER / FX", {198, 381, 700, 21}, 11, look.lime); }
  else {
   text(g, "TRANSPOSE", {198, 291, 180, 20}, 11, look.lime);
   text(g, "CHORD", {198, 464, 180, 19}, 11, look.lime);
   text(g, "FILTER MODULATION", {198, 523, 300, 20}, 11, look.lime);
   int step = processor.displayStep;
   if (step >= 0) { g.setColour(look.pink); g.drawRect(197 + step * 59, 310, 58, 350, 2); }
  }
  text(g, "PLAY / MIDI 36 - 84", {200, 681, 500, 22}, 12, look.lime);
  text(g, "OUT  " + String(Decibels::gainToDecibels(processor.peak.load(), -90.f), 1) + " dBFS", {951, 681, 203, 22}, 12, look.acid);
 }
};
