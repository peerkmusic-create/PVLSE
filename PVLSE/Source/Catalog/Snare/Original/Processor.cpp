#include "Processor.h"
#include "Editor.h"
using namespace juce;
SnareProcessor::State::ParameterLayout SnareProcessor::layout()
{
    State::ParameterLayout l;
    for (auto s : snare::specs)
    {
        NormalisableRange<float> r(s.lo, s.hi, s.step);
        if (s.logarithmic)
            r.setSkewForCentre(std::sqrt(s.lo * s.hi));
        l.add(std::make_unique<AudioParameterFloat>(ParameterID{s.id, 1}, String::fromUTF8(s.name), r, s.def,
                AudioParameterFloatAttributes().withLabel(s.unit)));
    }
    return l;
}
SnareProcessor::SnareProcessor(): AudioProcessor(BusesProperties().withOutput("Stereo", AudioChannelSet::stereo(), true)),
    state(*this, nullptr, "SnareParameters", layout())
{
    for (int i = 0; i < snare::Count; ++i)
        raw[i] = state.getRawParameterValue(snare::specs[i].id);
}
snare::Patch SnareProcessor::values() const
{
    snare::Patch p{};
    for (int i = 0; i < snare::Count; ++i)
        p[i] = raw[i]->load(std::memory_order_relaxed);
    return p;
}
void SnareProcessor::apply(const snare::Patch &p, bool gestures)
{
    for (int i = 0; i < snare::Count; ++i)
    {
        auto *par = state.getParameter(snare::specs[i].id);
        const float n = par->convertTo0to1(p[i]);
        if (std::abs(par->getValue() - n) < .0000001f)
            continue;
        if (gestures)
            par->beginChangeGesture();
        par->setValueNotifyingHost(n);
        if (gestures)
            par->endChangeGesture();
    }
}
void SnareProcessor::vary()
{
    auto p = values();
    Random rng;
    for (auto idx :
            {
                snare::Body, snare::BodyDecay, snare::Ring, snare::Bend, snare::Stick, snare::StickDecay, snare::Edge,
                snare::Rim, snare::Wires, snare::WireDecay, snare::Colour, snare::Tension, snare::Width
            })
    {
        auto *a = state.getParameter(snare::specs[idx].id);
        p[idx] = a->convertFrom0to1(jlimit(0.f, 1.f, a->getValue() + (rng.nextFloat() - rng.nextFloat()) * .22f));
    }
    apply(p);
}
const String SnareProcessor::getProgramName(int i)
{
    return isPositiveAndBelow(i, getNumPrograms()) ? String::fromUTF8(snare::bank[size_t(i)].name) : String{};
}
void SnareProcessor::setCurrentProgram(int i)
{
    if (isPositiveAndBelow(i, getNumPrograms()))
    {
        currentBank.store(i);
        apply(snare::bank[size_t(i)].p, false);
    }
}
void SnareProcessor::prepareToPlay(double sr, int)
{
    engine.prepare(sr);
    engine.update(values());
    pendingAudition.store(0);
}
bool SnareProcessor::isBusesLayoutSupported(const BusesLayout &l) const
{
    auto out = l.getMainOutputChannelSet();
    return l.getMainInputChannelSet().isDisabled() && (out == AudioChannelSet::stereo() || out == AudioChannelSet::mono());
}
void SnareProcessor::processBlock(AudioBuffer<float> &audio, MidiBuffer &midi)
{
    ScopedNoDenormals noDenormals;
    auto p = values();
    if (p != engine.patch)
        engine.update(p);
    audio.clear();
    if (pendingAudition.exchange(0))
        engine.trigger(1);
    int cursor = 0;
    const int count = audio.getNumSamples();
    auto renderUntil = [&](int limit)
    {
        auto *l = audio.getWritePointer(0);
        auto *r = audio.getNumChannels() > 1 ? audio.getWritePointer(1) : nullptr;
        for (; cursor < limit; ++cursor)
        {
            auto pair = engine.tick();
            l[cursor] = r ? pair[0] : (pair[0] + pair[1]) * .5f;
            if (r)
                r[cursor] = pair[1];
        }
    };
    if (audio.getNumChannels() == 0)
    {
        midi.clear();
        return;
    }
    for (auto meta : midi)
    {
        renderUntil(jlimit(0, count, meta.samplePosition));
        if (meta.numBytes != 3)
            continue;
        const auto *msg = meta.data;
        if ((msg[0] & 0xf0) == 0x90 && msg[2] > 0)
            engine.trigger(msg[2] / 127.f);
        if ((msg[0] & 0xf0) == 0xb0 && (msg[1] == 120 || msg[1] == 123))
            engine.clear();
    }
    renderUntil(count);
    midi.clear();
}
std::unique_ptr<XmlElement> SnareProcessor::encode(const snare::Patch &p, int i)
{
    auto x = std::make_unique<XmlElement>("PeerkSnare");
    x->setAttribute("version", 1);
    x->setAttribute("factory", i);
    for (int j = 0; j < snare::Count; ++j)
        x->setAttribute(snare::specs[j].id, double(p[j]));
    return x;
}
bool SnareProcessor::restore(const XmlElement &x, bool gesture)
{
    if (!x.hasTagName("PeerkSnare") || x.getIntAttribute("version") != 1)
        return false;
    auto p = snare::base();
    for (int i = 0; i < snare::Count; ++i)
    {
        auto s = snare::specs[i];
        if (!x.hasAttribute(s.id))
            return false;
        auto v = float(x.getDoubleAttribute(s.id));
        if (!std::isfinite(v) || v < s.lo - .001f || v > s.hi + .001f)
            return false;
        p[i] = jlimit(s.lo, s.hi, v);
    }
    currentBank.store(jlimit(0, getNumPrograms() - 1, x.getIntAttribute("factory")));
    apply(p, gesture);
    return true;
}
void SnareProcessor::getStateInformation(MemoryBlock &block)
{
    auto x = encode(values(), getCurrentProgram());
    copyXmlToBinary(*x, block);
}
void SnareProcessor::setStateInformation(const void *data, int bytes)
{
    if (auto x = getXmlFromBinary(data, bytes))
        restore(*x, false);
}
AudioProcessorEditor *SnareProcessor::createEditor()
{
    return new SnareEditor(*this);
}
AudioProcessor *JUCE_CALLTYPE createPluginFilter()
{
    return new SnareProcessor;
}
