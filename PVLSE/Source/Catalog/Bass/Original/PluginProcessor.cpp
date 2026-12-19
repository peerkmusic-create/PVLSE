#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <array>

namespace {
    using ID = juce::ParameterID;
    using Float = juce::AudioParameterFloat;
    using Choice = juce::AudioParameterChoice;
    using Int = juce::AudioParameterInt;
    using Bool = juce::AudioParameterBool;
    using Range = juce::NormalisableRange<float>;
}

PeerkBassProcessor::PeerkBassProcessor()
    : juce::AudioProcessor (BusesProperties().withOutput ("Synth Output", juce::AudioChannelSet::stereo(), true)),
      parameters (*this, nullptr, "PARAMETERS", createParameterLayout()) {}

juce::AudioProcessorValueTreeState::ParameterLayout PeerkBassProcessor::createParameterLayout() {
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add (std::make_unique<Choice> (ID{"waveA", 1}, "VCO A WAVE", juce::StringArray{"Saw", "Pulse", "Triangle", "Sine"}, 0));
    layout.add (std::make_unique<Choice> (ID{"waveB", 1}, "VCO B WAVE", juce::StringArray{"Saw", "Pulse", "Triangle", "Sine"}, 1));
    layout.add (std::make_unique<Float> (ID{"oscA", 1}, "VCO A LEVEL", Range{0.f, 1.f, .001f}, .75f));
    layout.add (std::make_unique<Float> (ID{"oscB", 1}, "VCO B LEVEL", Range{0.f, 1.f, .001f}, .36f));
    layout.add (std::make_unique<Int> (ID{"semiB", 1}, "VCO B SEMITONES", -12, 12, 0));
    layout.add (std::make_unique<Float> (ID{"fineB", 1}, "VCO B FINE CENTS", Range{-35.f, 35.f, .1f}, 7.f));
    layout.add (std::make_unique<Float> (ID{"pwm", 1}, "PULSE WIDTH", Range{.1f, .9f, .001f}, .49f));
    layout.add (std::make_unique<Float> (ID{"sub", 1}, "SUB LEVEL", Range{0.f, 1.f, .001f}, .45f));
    layout.add (std::make_unique<Bool> (ID{"sub2", 1}, "SUB -2 OCT", false));
    layout.add (std::make_unique<Float> (ID{"noise", 1}, "NOISE", Range{0.f, 1.f, .001f}, 0.f));
    layout.add (std::make_unique<Float> (ID{"cutoff", 1}, "CUTOFF Hz", Range{25.f, 18000.f, .01f, .29f}, 350.f));
    layout.add (std::make_unique<Float> (ID{"reso", 1}, "RESONANCE", Range{0.f, .96f, .001f}, .35f));
    layout.add (std::make_unique<Float> (ID{"fenv", 1}, "FILTER ENV OCTAVES", Range{0.f, 8.f, .01f}, 2.5f));
    layout.add (std::make_unique<Float> (ID{"keytrk", 1}, "KEY TRACK", Range{0.f, 1.f, .001f}, .35f));
    layout.add (std::make_unique<Float> (ID{"fatt", 1}, "FILTER ATTACK", Range{0.f, 3.f, .0001f, .35f}, .003f));
    layout.add (std::make_unique<Float> (ID{"fdec", 1}, "FILTER DECAY", Range{.005f, 3.f, .0001f, .4f}, .22f));
    layout.add (std::make_unique<Float> (ID{"fsus", 1}, "FILTER SUSTAIN", Range{0.f, 1.f, .001f}, .05f));
    layout.add (std::make_unique<Float> (ID{"frel", 1}, "FILTER RELEASE", Range{.005f, 3.f, .0001f, .4f}, .18f));
    layout.add (std::make_unique<Float> (ID{"aatt", 1}, "AMP ATTACK", Range{0.f, 3.f, .0001f, .35f}, .003f));
    layout.add (std::make_unique<Float> (ID{"adec", 1}, "AMP DECAY", Range{.005f, 3.f, .0001f, .4f}, .35f));
    layout.add (std::make_unique<Float> (ID{"asus", 1}, "AMP SUSTAIN", Range{0.f, 1.f, .001f}, .74f));
    layout.add (std::make_unique<Float> (ID{"arel", 1}, "AMP RELEASE", Range{.005f, 3.f, .0001f, .4f}, .17f));
    layout.add (std::make_unique<Float> (ID{"drive", 1}, "DRIVE dB", Range{0.f, 24.f, .01f}, 6.f));
    layout.add (std::make_unique<Float> (ID{"glide", 1}, "GLIDE ms", Range{0.f, 1000.f, .1f, .5f}, 65.f));
    layout.add (std::make_unique<Bool> (ID{"legato", 1}, "LEGATO", true));
    layout.add (std::make_unique<Float> (ID{"lforate", 1}, "LFO RATE Hz", Range{.05f, 20.f, .001f, .4f}, .35f));
    layout.add (std::make_unique<Float> (ID{"lfodepth", 1}, "LFO FILTER DEPTH", Range{0.f, 3.f, .001f}, 0.f));
    layout.add (std::make_unique<Float> (ID{"output", 1}, "OUTPUT dB", Range{-24.f, 6.f, .01f}, -8.f));
    return layout;
}

peerk::BassParams PeerkBassProcessor::readParameters() const {
    auto f = [this] (const char* id) { return parameters.getRawParameterValue (id)->load(); };
    peerk::BassParams p;
    p.waveA = static_cast<int>(f("waveA")); p.waveB = static_cast<int>(f("waveB"));
    p.oscA=f("oscA"); p.oscB=f("oscB"); p.oscBSemitones=static_cast<int>(f("semiB"));
    p.oscBFineCents=f("fineB"); p.pulseWidth=f("pwm");
    p.sub=f("sub"); p.subTwoOctaves=f("sub2") >= .5f; p.noise=f("noise");
    p.cutoffHz=f("cutoff"); p.resonance=f("reso"); p.filterEnvOctaves=f("fenv"); p.filterKeyTrack=f("keytrk");
    p.filterAttack=f("fatt"); p.filterDecay=f("fdec"); p.filterSustain=f("fsus"); p.filterRelease=f("frel");
    p.ampAttack=f("aatt"); p.ampDecay=f("adec"); p.ampSustain=f("asus"); p.ampRelease=f("arel");
    p.driveDb=f("drive"); p.glideMs=f("glide"); p.legato=f("legato") >= .5f;
    p.lfoHz=f("lforate"); p.lfoDepthOctaves=f("lfodepth"); p.outputDb=f("output");
    return p;
}

void PeerkBassProcessor::prepareToPlay (double sr, int) { engine.prepare(sr); keyboardState.reset(); }
void PeerkBassProcessor::releaseResources() { engine.allNotesOff(); }

bool PeerkBassProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const {
    if (!layouts.getMainInputChannelSet().isDisabled()) return false;
    const auto output = layouts.getMainOutputChannelSet();
    return output == juce::AudioChannelSet::mono() || output == juce::AudioChannelSet::stereo();
}

void PeerkBassProcessor::handleMidi (const juce::MidiMessage& msg) {
    if (msg.isNoteOn()) engine.noteOn (msg.getNoteNumber(), msg.getFloatVelocity());
    else if (msg.isNoteOff()) engine.noteOff (msg.getNoteNumber());
    else if (msg.isAllNotesOff() || msg.isAllSoundOff()) engine.allNotesOff();
    else if (msg.isPitchWheel()) engine.setPitchBend (2.f * (msg.getPitchWheelValue() - 8192.f) / 8192.f);
    else if (msg.isController() && msg.getControllerNumber() == 1) engine.setModWheel(msg.getControllerValue() / 127.f);
}

void PeerkBassProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) {
    juce::ScopedNoDenormals noDenormals;
    const int samples = buffer.getNumSamples();
    keyboardState.processNextMidiBuffer (midi, 0, samples, true);
    engine.setParameters(readParameters());
    buffer.clear();
    float* left = buffer.getWritePointer(0);
    float* right = buffer.getNumChannels()>1 ? buffer.getWritePointer(1) : nullptr;
    juce::MidiBuffer::Iterator iterator(midi);
    juce::MidiMessage msg;
    int position = 0;
    bool hasEvent = iterator.getNextEvent(msg, position);
    for (int i=0;i<samples;++i) {
        while(hasEvent && position<=i) {
            handleMidi(msg);
            hasEvent=iterator.getNextEvent(msg, position);
        }
        const float sample = engine.renderSample();
        left[i]=sample;
        if (right) right[i]=sample;
    }
}

juce::AudioProcessorEditor* PeerkBassProcessor::createEditor() { return new PeerkBassEditor (*this); }

void PeerkBassProcessor::getStateInformation (juce::MemoryBlock& destData) {
    if (auto xml = parameters.copyState().createXml()) copyXmlToBinary(*xml, destData);
}
void PeerkBassProcessor::setStateInformation (const void* data, int bytes) {
    if (auto xml = getXmlFromBinary(data, bytes)) {
        const auto state = juce::ValueTree::fromXml(*xml);
        if (state.isValid() && state.hasType(parameters.state.getType())) parameters.replaceState (state);
    }
}

void PeerkBassProcessor::loadFactoryPreset (int index) {
    // set values in native units; every change is reported to the host for automation / recall.
    const auto set = [this] (const char* key, float v) {
        if (auto* parameter = parameters.getParameter(key))
            parameter->setValueNotifyingHost (parameter->convertTo0to1(v));
    };
    // Explicit complete preset values: no stale values from previously selected presets.
    struct P { const char* id; float value; };
    const std::array<P, 28> defaults{{
        {"waveA",0.f},{"waveB",1.f},{"oscA",.75f},{"oscB",.36f},{"semiB",0.f},{"fineB",7.f},
        {"pwm",.49f},{"sub",.45f},{"sub2",0.f},{"noise",0.f},{"cutoff",350.f},{"reso",.35f},
        {"fenv",2.5f},{"keytrk",.35f},{"fatt",.003f},{"fdec",.22f},{"fsus",.05f},{"frel",.18f},
        {"aatt",.003f},{"adec",.35f},{"asus",.74f},{"arel",.17f},{"drive",6.f},{"glide",65.f},
        {"legato",1.f},{"lforate",.35f},{"lfodepth",0.f},{"output",-8.f}
    }};
    for (auto& item : defaults) set(item.id, item.value);
    switch (index) {
        case 1: // DEEP SUB
            set("waveA",3);set("oscA",.35f);set("oscB",.08f);set("sub",.95f);set("sub2",1);
            set("cutoff",135);set("fenv",.55f);set("reso",.1f);set("drive",4);set("asus",.95f);
            break;
        case 2: // ACID DRIVER
            set("waveA",1);set("oscB",.1f);set("sub",.12f);set("cutoff",170);set("reso",.82f);
            set("fenv",5.6f);set("fdec",.15f);set("fsus",0.f);set("drive",15);set("arel",.08f);
            break;
        case 3: // HARDGROOVE ROLL
            set("waveA",0);set("waveB",2);set("oscA",.85f);set("oscB",.44f);
            set("cutoff",295);set("fenv",3.9f);set("fdec",.13f);set("adec",.19f);
            set("asus",.4f);set("drive",10.f);set("glide",40.f);
            break;
        case 4: // WARM DETUNE
            set("waveA",0);set("waveB",0);set("oscB",.72f);set("fineB",12.f);
            set("sub",.3f);set("cutoff",620);set("reso",.23f);set("fenv",1.6f);
            set("fatt",.015f);set("aatt",.012f);set("drive",5);
            break;
        case 5: // INDUSTRIAL DISTORTION
            set("waveA",1);set("waveB",0);set("oscB",.9f);set("sub",.62f);
            set("cutoff",820);set("reso",.65f);set("noise",.14f);set("fenv",4.2f);
            set("drive",24);set("output",-13);set("lforate",5.1f);set("lfodepth",.16f);
            break;
        case 6: // DUB PRESSURE
            set("waveA",2);set("waveB",3);set("oscB",.11f);set("sub",.8f);
            set("cutoff",210);set("reso",.46f);set("fenv",1.15f);set("fdec",.62f);
            set("frel",.65f);set("adec",.68f);set("arel",.55f);set("drive",4);
            break;
        default: break;
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new PeerkBassProcessor(); }
