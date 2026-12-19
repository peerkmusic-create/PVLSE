#include "Processor.h"
#include "Core/SettingsFast.h"
#include "Editor.h"
#include "BinaryData.h"
#include <mutex>
using namespace juce;
AudioProcessorValueTreeState::ParameterLayout PeerkProcessor::layout()
{
    AudioProcessorValueTreeState::ParameterLayout l;
    for (auto &p : peerk::parameterList())
    {
        NormalisableRange<float> range(p.lo, p.hi, p.integral ? 1.f : 0.f);
        if (p.id.find("freq") != std::string::npos || p.id == "tune" || p.id == "decay")
            range.setSkewForCentre(sqrt(p.lo * p.hi));
        l.add(std::make_unique<AudioParameterFloat>(ParameterID{p.id, 1}, p.name, range, p.def));
    }
    return l;
}
PeerkProcessor::PeerkProcessor()
    : AudioProcessor(BusesProperties().withOutput("Stereo", AudioChannelSet::stereo(), true)),
      state(*this, nullptr, "PEERK_STATE", layout()), specs(peerk::parameterList())
{
    for (auto &p : specs)
        raw.push_back(state.getRawParameterValue(p.id));
    scratch.resize(raw.size());
    apply(peerk::generate(0,0));
    for (auto &p : samplePointers)
        p.store(nullptr);
}
peerk::Values PeerkProcessor::values() const
{
    peerk::Values v;
    for (size_t i = 0; i < specs.size(); ++i)
        v[specs[i].id] = raw[i]->load();
    return v;
}
peerk::Settings PeerkProcessor::currentSettings() const
{
    auto v = values();
    return peerk::settingsOf(v);
}
void PeerkProcessor::setParam(const std::string &id, float value)
{
    if (auto *p = state.getParameter(id))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost(p->convertTo0to1(value));
        p->endChangeGesture();
    }
}
void PeerkProcessor::apply(const peerk::Values &v)
{
    for (auto &x : v)
        setParam(x.first, x.second);
}
void PeerkProcessor::prepareToPlay(double rate, int)
{
    for (size_t i = 0; i < raw.size(); ++i)
        scratch[i] = raw[i]->load();
    engine.settings = peerk::settingsFast(scratch.data());
    engine.prepare(rate);
    setLatencySamples(engine.latency());
    fifo.reset();
}
void PeerkProcessor::processBlock(AudioBuffer<float> &audio, MidiBuffer &midi)
{
    ScopedNoDenormals no;
    audioBusy.store(true);
    audio.clear();
    for (size_t i = 0; i < raw.size(); ++i)
        scratch[i] = raw[i]->load(std::memory_order_relaxed);
    auto s = peerk::settingsFast(scratch.data());
    if (s.sync)
        if (auto *ph = getPlayHead())
            if (auto pos = ph->getPosition())
                if (auto bpm = pos->getBpm())
                    s.bpm = peerk::clamp(*bpm, 20, 400);
    engine.set(s);
    for (int i = 0; i < 5; ++i)
        engine.samples[i] = samplePointers[i].load();
    if (trigger.exchange(0))
        engine.noteOn(s.root, 1);
    double lr = 0, ll = 0, rr = 0;
    auto it = midi.begin();
    for (int i = 0; i < audio.getNumSamples(); ++i)
    {
        while (it != midi.end() && (*it).samplePosition <= i)
        {
            auto metadata = *it;
            if (metadata.numBytes > 3)
            {
                ++it;
                continue;
            }
            auto msg = metadata.getMessage();
            if (msg.isNoteOn())
                engine.noteOn(msg.getNoteNumber(), msg.getFloatVelocity());
            else if (msg.isNoteOff())
                engine.noteOff(msg.getNoteNumber());
            else if (msg.isAllNotesOff() || msg.isAllSoundOff())
                engine.allOff();
            ++it;
        }
        auto y = engine.tick();
        lr += y[0] * y[1];
        ll += y[0] * y[0];
        rr += y[1] * y[1];
        audio.setSample(0, i, y[0]);
        audio.setSample(1, i, y[1]);
        int a, n, b, m;
        fifo.prepareToWrite(1, a, n, b, m);
        if (n)
        {
            scope[size_t(a)] = (y[0] + y[1]) * .5f;
            fifo.finishedWrite(1);
        }
    }
    correlation.store(float(lr / sqrt(ll * rr + 1.e-20)));
    peak.store(float(engine.meter.peak));
    rms.store(float(sqrt(engine.meter.rms)));
    gr.store(float(engine.meter.gainReduction));
    fundamental.store(float(s.tune));
    midi.clear();
    audioBusy.store(false);
}
void PeerkProcessor::collectSamples()
{
    // Retain imported samples for processor lifetime to protect audio-thread pointers.
}
bool PeerkProcessor::loadSample(const File &file, int layer)
{
    (void)file;(void)layer;return false;
}

std::array<std::shared_ptr<peerk::Sample>, 5> PeerkProcessor::copySamples()
{
    std::array<std::shared_ptr<peerk::Sample>, 5> result;
    std::lock_guard<std::mutex> lock(sampleMutex);
    for (int i = 0; i < 5; ++i)
        for (auto &s : retainedSamples)
            if (s.get() == samplePointers[i].load())
                result[i] = s;
    return result;
}
void PeerkProcessor::getStateInformation(MemoryBlock &dest)
{
    auto tree = state.copyState();
    if (auto xml = tree.createXml())
        copyXmlToBinary(*xml, dest);
}
void PeerkProcessor::setStateInformation(const void *data, int size)
{
    auto xml = getXmlFromBinary(data, size);
    if (!xml || !xml->hasTagName("PEERK_STATE"))
        return;
    auto tree = ValueTree::fromXml(*xml);
    for (auto child : tree)
        if (child.hasType("PARAM"))
        {
            String id = child["id"];
            if (auto *p = state.getParameter(id))
            {
                float x = float(child["value"]);
                if (!std::isfinite(x))
                    return;
                child.setProperty("value", p->convertFrom0to1(p->convertTo0to1(x)), nullptr);
            }
        }
    for(int j=tree.getNumChildren()-1;j>=0;--j)
        if(tree.getChild(j).hasType("SAMPLE"))tree.removeChild(j,nullptr);
    // Legacy synthesis presets predate stereo utility controls: missing means bypass.
    for(const auto* id:{"mono","bassMono"}) {
        bool found=false;for(auto child:tree)if(child["id"].toString()==id)found=true;
        if(!found){ValueTree child("PARAM");child.setProperty("id",id,nullptr);child.setProperty("value",0.f,nullptr);tree.addChild(child,-1,nullptr);}
    }
    // A 2.2 session had all six bands active; preserve that when fields are absent.
    for (int i = 0; i < 6; ++i) {
        String id = "eq" + String(i) + "on";
        bool found = false; for (auto child : tree) if (child["id"].toString() == id) found = true;
        if (!found) { ValueTree child("PARAM"); child.setProperty("id", id, nullptr);
            child.setProperty("value", 1.f, nullptr); tree.addChild(child, -1, nullptr); }
    }
    state.replaceState(tree);
}
AudioProcessorEditor *PeerkProcessor::createEditor()
{
    return new PeerkEditor(*this);
}
AudioProcessor *JUCE_CALLTYPE createPluginFilter()
{
    return new PeerkProcessor();
}
