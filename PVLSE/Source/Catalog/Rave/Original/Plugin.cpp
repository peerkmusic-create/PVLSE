#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_gui_extra/juce_gui_extra.h>
#include "Engine.h"
using namespace juce;
class Rave final : public AudioProcessor {
public:
 using State = AudioProcessorValueTreeState;
 static State::ParameterLayout layout() {
  State::ParameterLayout result;
  auto add = [&](String id, String name, float low, float high, float initial, float interval = .001f) {
   NormalisableRange<float> range(low, high, interval);
   if (id == "cutoff") range.setSkewForCentre(1500);
   result.add(std::make_unique<AudioParameterFloat>(ParameterID{id, 1}, name, range, initial));
  };
  add("attack", "Attack", .001, 2, .003); add("decay", "Decay", .01, 3, .4);
  add("sustain", "Sustain", 0, 1, .6); add("release", "Release", .005, 3, .15);
  add("cutoff", "Cutoff", 40, 18000, 12000, 1); add("resonance", "Resonance", .1, 1, .2);
  add("drive", "Drive", 0, 1, .1); add("texture", "Sampler grain", 0, 1, 0);
  add("delay", "Delay mix", 0, .6, .12); add("feedback", "Delay feedback", 0, .85, .3);
  add("space", "Reverb mix", 0, .7, .12); add("output", "Output dB", -36, 0, -12, .1);
  add("pitch", "Pitch envelope", -24, 24, 0, .1); add("pitchtime", "Pitch decay", .005, 2, .1);
  add("sequence", "Sequence enabled", 0, 1, 0, 1); add("tempo", "Internal BPM", 60, 200, 130, 1);
  add("speed", "Step division", 1, 4, 3, 1); add("gate", "Gate length", .05, .95, .6);
  add("moddepth", "Filter modulation", 0, 4, 1);
  for (int layer = 0; layer < 16; ++layer) {
   String prefix = "l" + String(layer) + "_";
   add(prefix + "sample", "Layer sample", 0, 20, 0, 1);
   add(prefix + "gain", "Layer gain", 0, 1, layer == 0 ? .8 : 0);
   add(prefix + "pan", "Layer pan", -1, 1, 0); add(prefix + "tune", "Layer transpose", -36, 36, 0, 1);
   add(prefix + "start", "Sample start", 0, .99, 0); add(prefix + "end", "Sample end", .01, 1, 1);
   add(prefix + "loop", "Loop", 0, 1, 0, 1); add(prefix + "reverse", "Reverse", 0, 1, 0, 1);
   add(prefix + "low", "Low MIDI note", 0, 127, 0, 1); add(prefix + "high", "High MIDI note", 0, 127, 127, 1);
  }
  for (int step = 0; step < 16; ++step) {
   String prefix = "s" + String(step) + "_";
   add(prefix + "pitch", "Step transpose", -24, 24, step % 4 == 3 ? 7 : 0, 1);
   add(prefix + "chord", "Step chord", 0, 4, 0, 1); add(prefix + "active", "Step on", 0, 1, 1, 1);
   add(prefix + "mod", "Step filter", -1, 1, 0);
  }
  return result;
 }
 State state{*this, nullptr, "PeerkRave", layout()};
 rave::Engine engine;
 MidiKeyboardState keyboard;
 AudioFormatManager formats;
 Reverb reverb;
 std::vector<float> delayL, delayR;
 int delayPosition = 0, root = -1, currentStep = -1;
 int64_t previousStep = INT64_MIN;
 double freeBeat = 0;
 std::array<bool, 128> held{};
 std::array<float, 128> velocities{};
 float filter1[2]{}, filter2[2]{};
 bool previousSequence = false, gateOpen = false;
 std::atomic<int> displayStep{-1}, presetNumber{0};
 std::atomic<float> peak{0};
 String sampleNames[16];
 Rave() : AudioProcessor(BusesProperties().withOutput("Output", AudioChannelSet::stereo(), true)) { formats.registerBasicFormats(); }
 float value(const String& id) const { return state.getRawParameterValue(id)->load(); }
 void set(const String& id, float number) {
  auto* parameter = state.getParameter(id);
  parameter->beginChangeGesture(); parameter->setValueNotifyingHost(parameter->convertTo0to1(number)); parameter->endChangeGesture();
 }
 const String getName() const override { return "Peerk Rave"; }
 bool acceptsMidi() const override { return true; }
 bool producesMidi() const override { return false; }
 bool isMidiEffect() const override { return false; }
 double getTailLengthSeconds() const override { return 12; }
 int getNumPrograms() override { return 20; }
 int getCurrentProgram() override { return presetNumber; }
 const String getProgramName(int index) override { return rave::names[jlimit(0, 19, index)]; }
 void changeProgramName(int, const String&) override {}
 void setCurrentProgram(int index) override {
  index = jlimit(0, 19, index); presetNumber = index;
  for (int layer = 0; layer < 16; ++layer) {
   String prefix = "l" + String(layer) + "_";
   set(prefix + "gain", layer == 0 ? .8 : 0); set(prefix + "sample", index); set(prefix + "tune", 0);
   set(prefix + "start", 0); set(prefix + "end", 1); set(prefix + "loop", 0); set(prefix + "reverse", 0);
   set(prefix + "pan", 0); set(prefix + "low", 0); set(prefix + "high", 127);
  }
  set("attack", .003); set("decay", index < 8 ? .25 : .6); set("sustain", index < 8 ? .35 : .7); set("release", .15); set("pitch", 0);
 }
 bool isBusesLayoutSupported(const BusesLayout& layout) const override { return layout.getMainOutputChannelSet() == AudioChannelSet::stereo(); }
 void prepareToPlay(double rate, int) override {
  engine.rate = rate; engine.stop(); held.fill(false); root = -1; freeBeat = 0; currentStep = -1; previousStep = INT64_MIN; gateOpen = false;
  delayL.assign(size_t(rate * 2) + 1, 0); delayR = delayL; delayPosition = 0;
  std::fill(std::begin(filter1), std::end(filter1), 0); std::fill(std::begin(filter2), std::end(filter2), 0);
  reverb.setSampleRate(rate); reverb.reset();
 }
 void releaseResources() override {}
 void syncParameters() {
  engine.attack = value("attack"); engine.decay = value("decay"); engine.sustain = value("sustain"); engine.release = value("release");
  engine.pitchAmount = value("pitch"); engine.pitchTime = value("pitchtime");
  for (int i = 0; i < 16; ++i) {
   auto& layer = engine.layers[i]; String prefix = "l" + String(i) + "_";
   layer.sample = int(value(prefix + "sample")); layer.gain = value(prefix + "gain"); layer.tune = int(value(prefix + "tune")); layer.pan = value(prefix + "pan");
   layer.start = value(prefix + "start"); layer.end = std::max(layer.start + .001f, value(prefix + "end"));
   layer.loop = value(prefix + "loop") > .5; layer.reverse = value(prefix + "reverse") > .5;
   layer.low = int(value(prefix + "low")); layer.high = int(value(prefix + "high"));
  }
 }
 void releaseSequence() { engine.releaseAll(); gateOpen = false; }
 void processBlock(AudioBuffer<float>& audio, MidiBuffer& midi) override {
  ScopedNoDenormals guard;
  audio.clear(); keyboard.processNextMidiBuffer(midi, 0, audio.getNumSamples(), true); syncParameters();
  bool sequence = value("sequence") > .5;
  if (sequence != previousSequence) { engine.stop(); previousStep = INT64_MIN; gateOpen = false; previousSequence = sequence; }
  double bpm = value("tempo"), startBeat = freeBeat;
  bool running = false;
  if (auto* playhead = getPlayHead()) if (auto position = playhead->getPosition()) {
   if (auto hostBpm = position->getBpm()) bpm = *hostBpm;
   running = position->getIsPlaying();
   if (running) if (auto beat = position->getPpqPosition()) startBeat = *beat;
  }
  bpm = jlimit(20., 400., bpm);
  double beatIncrement = bpm / (60 * getSampleRate());
  int division = 1 << int(value("speed") - 1);
  int stepPitch[16], stepChord[16]; float stepMod[16]; bool stepOn[16];
  for (int i = 0; i < 16; ++i) {
   String prefix = "s" + String(i) + "_";
   stepPitch[i] = int(value(prefix + "pitch")); stepChord[i] = int(value(prefix + "chord")); stepMod[i] = value(prefix + "mod"); stepOn[i] = value(prefix + "active") > .5;
  }
  float cutoff = value("cutoff"), resonance = value("resonance"), depth = value("moddepth"), gate = value("gate");
  float drive = 1 + value("drive") * 7, levels = std::pow(2.f, 16 - value("texture") * 11);
  float delayMix = value("delay"), feedback = value("feedback"), gain = Decibels::decibelsToGain(value("output"));
  int delaySamples = jlimit(1, int(delayL.size()) - 1, int(getSampleRate() * 60 / bpm * .75));
  auto iterator = midi.cbegin(); auto end = midi.cend(); float maxPeak = 0;
  for (int sample = 0; sample < audio.getNumSamples(); ++sample) {
   while (iterator != end && (*iterator).samplePosition <= sample) {
    auto message = (*iterator).getMessage();
    if (message.isNoteOn()) {
     int note = message.getNoteNumber(); held[note] = true; velocities[note] = message.getFloatVelocity(); root = note;
     if (sequence) { previousStep = INT64_MIN; if (!running) startBeat = -sample * beatIncrement; }
     else engine.on(note, message.getFloatVelocity());
    } else if (message.isNoteOff()) {
     int note = message.getNoteNumber(); held[note] = false;
     if (!sequence) engine.off(note);
     if (root == note) {
      root = -1; for (int n = 0; n < 128; ++n) if (held[n]) root = n;
      if (sequence && root < 0) releaseSequence();
     }
    } else if (message.isAllNotesOff() || message.isAllSoundOff()) { held.fill(false); root = -1; engine.stop(); gateOpen = false; }
    ++iterator;
   }
   if (sequence && root >= 0) {
    double position = (startBeat + sample * beatIncrement) * division;
    int64_t absolute = int64_t(std::floor(position)); int step = int((absolute % 16 + 16) % 16);
    if (absolute != previousStep) {
     releaseSequence(); previousStep = absolute; currentStep = step; displayStep = step;
     if (stepOn[step]) {
      int note = root + stepPitch[step]; float velocity = velocities[root]; int chord = stepChord[step];
      engine.on(jlimit(0, 127, note), velocity);
      if (chord) {
       int interval = chord == 1 || chord == 4 ? 3 : chord == 2 ? 4 : 7;
       engine.on(jlimit(0, 127, note + interval), velocity * .8f);
       if (chord != 3) engine.on(jlimit(0, 127, note + 7), velocity * .8f);
       if (chord == 4) engine.on(jlimit(0, 127, note + 10), velocity * .7f);
      }
      gateOpen = true;
     }
    }
    if (position - std::floor(position) >= gate && gateOpen) releaseSequence();
   } else displayStep = -1;
   float left, right; engine.tick(left, right);
   float mod = sequence && currentStep >= 0 ? stepMod[currentStep] * depth : 0;
   float frequency = jlimit(30.f, float(getSampleRate() * .4), cutoff * std::pow(2.f, mod));
   float coefficient = 1 - std::exp(-2 * rave::pi * frequency / getSampleRate());
   float channels[2]{left, right};
   for (int channel = 0; channel < 2; ++channel) {
    float input = std::tanh(channels[channel] * drive - filter2[channel] * resonance * 1.8f);
    filter1[channel] += coefficient * (input - filter1[channel]);
    filter2[channel] += coefficient * (filter1[channel] - filter2[channel]);
    channels[channel] = std::round(filter2[channel] * levels) / levels;
   }
   int read = (delayPosition + int(delayL.size()) - delaySamples) % int(delayL.size());
   left = channels[0] + delayL[read] * delayMix; right = channels[1] + delayR[read] * delayMix;
   delayL[delayPosition] = channels[0] + delayR[read] * feedback;
   delayR[delayPosition] = channels[1] + delayL[read] * feedback;
   delayPosition = (delayPosition + 1) % int(delayL.size());
   audio.setSample(0, sample, left); audio.setSample(1, sample, right);
  }
  freeBeat = startBeat + audio.getNumSamples() * beatIncrement;
  Reverb::Parameters settings; settings.roomSize = .7; settings.wetLevel = value("space"); settings.dryLevel = 1; settings.width = 1;
  reverb.setParameters(settings); reverb.processStereo(audio.getWritePointer(0), audio.getWritePointer(1), audio.getNumSamples());
  for (int channel = 0; channel < 2; ++channel) for (int sample = 0; sample < audio.getNumSamples(); ++sample) {
   float output = std::tanh(audio.getSample(channel, sample) * gain);
   audio.setSample(channel, sample, output); maxPeak = std::max(maxPeak, std::abs(output));
  }
  peak = maxPeak; midi.clear();
 }
 String importFile(int layer, const File& file) {
  std::unique_ptr<AudioFormatReader> reader(formats.createReaderFor(file));
  if (!reader) return "Formato no compatible";
  if (reader->lengthInSamples < 4 || reader->lengthInSamples > reader->sampleRate * 30 || reader->sampleRate > 192000) return "Usa hasta 30 s y 192 kHz";
  AudioBuffer<float> buffer(2, int(reader->lengthInSamples));
  if (!reader->read(&buffer, 0, buffer.getNumSamples(), 0, true, true)) return "No se ha podido leer el audio";
  rave::Sample data; data.rate = reader->sampleRate;
  data.left.resize(buffer.getNumSamples()); data.right.resize(buffer.getNumSamples());
  for (int i = 0; i < buffer.getNumSamples(); ++i) {
   float left = buffer.getSample(0, i), right = buffer.getSample(reader->numChannels > 1 ? 1 : 0, i);
   data.left[i] = std::isfinite(left) ? jlimit(-4.f, 4.f, left) : 0;
   data.right[i] = std::isfinite(right) ? jlimit(-4.f, 4.f, right) : 0;
  }
  { const ScopedLock lock(getCallbackLock()); engine.stop(); engine.imported[layer] = std::move(data); sampleNames[layer] = file.getFileName(); }
  set("l" + String(layer) + "_sample", 20); return {};
 }
 void getStateInformation(MemoryBlock& data) override {
  const ScopedLock lock(getCallbackLock()); MemoryOutputStream out(data, false); out.writeInt(1);
  auto tree = state.copyState(); tree.setProperty("program", presetNumber.load(), nullptr); tree.writeToStream(out);
  for (int i = 0; i < 16; ++i) {
   const auto& sample = engine.imported[i]; out.writeString(sampleNames[i]); out.writeDouble(sample.rate); out.writeInt(int(sample.left.size()));
   out.write(sample.left.data(), sample.left.size() * sizeof(float)); out.write(sample.right.data(), sample.right.size() * sizeof(float));
  }
 }
 void setStateInformation(const void* data, int bytes) override {
  MemoryInputStream in(data, size_t(bytes), false); if (in.readInt() != 1) return;
  auto tree = ValueTree::readFromStream(in); if (!tree.isValid() || tree.getType() != Identifier("PeerkRave")) return;
  std::array<rave::Sample, 16> imports; String filenames[16];
  for (int i = 0; i < 16; ++i) {
   filenames[i] = in.readString(); double rate = in.readDouble(); int size = in.readInt();
   if (size < 0 || size > 5760000 || !std::isfinite(rate) || rate < 8000 || rate > 192000 || in.getNumBytesRemaining() < int64_t(size) * 8) return;
   imports[i].rate = rate; imports[i].left.resize(size); imports[i].right.resize(size);
   in.read(imports[i].left.data(), size * 4); in.read(imports[i].right.data(), size * 4);
   for (int n = 0; n < size; ++n) if (!std::isfinite(imports[i].left[n]) || !std::isfinite(imports[i].right[n])) return;
  }
  const ScopedLock lock(getCallbackLock()); engine.stop(); engine.imported = std::move(imports);
  for (int i = 0; i < 16; ++i) sampleNames[i] = filenames[i];
  presetNumber = jlimit(0, 19, int(tree.getProperty("program", 0))); state.replaceState(tree);
 }
 bool hasEditor() const override { return true; }
 AudioProcessorEditor* createEditor() override;
};
#include "Editor.h"
AudioProcessorEditor* Rave::createEditor() { return new Editor(*this); }
AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Rave(); }
