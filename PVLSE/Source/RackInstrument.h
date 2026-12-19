#pragma once
#include "RackEngine.h"
#include "InstrumentBridge.h"
class RackInstrument final:public RackEngine::Instrument,private juce::AudioPlayHead{
    std::unique_ptr<juce::AudioProcessor> proc;
    std::vector<std::pair<juce::String,float>> defs;
    double rate=44100,bpm=120,beats=0,seconds=0;
    bool running=false,prepared=false;
public:
    explicit RackInstrument(std::unique_ptr<juce::AudioProcessor> p):proc(std::move(p)){
        for(auto* param:proc->getParameters())defs.emplace_back(param->getName(64),param->getValue());
        proc->setPlayHead(this);
    }
    ~RackInstrument()override{proc->setPlayHead(nullptr);if(prepared)proc->releaseResources();}
    const std::vector<std::pair<juce::String,float>>& parameters()const override{return defs;}
    void set(int index,float value)override{auto& ps=proc->getParameters();if(juce::isPositiveAndBelow(index,ps.size())&&std::abs(ps[index]->getValue()-value)>.000001f)ps[index]->setValue(juce::jlimit(0.f,1.f,value));}
    void prepare(double sr,int block)override{if(prepared)proc->releaseResources();rate=sr;proc->setPlayConfigDetails(0,2,sr,block);proc->prepareToPlay(sr,block);prepared=true;}
    void reset()override{proc->reset();}
    void process(juce::AudioBuffer<float>& a,juce::MidiBuffer& m,double tempo,double ppq,double time,bool playing)override{
        bpm=tempo;beats=ppq;seconds=time;running=playing;a.clear();proc->processBlock(a,m);m.clear();
    }
    juce::Optional<PositionInfo> getPosition()const override{PositionInfo p;p.setBpm(bpm);p.setTimeInSeconds(seconds);p.setTimeInSamples(int64_t(std::llround(seconds*rate)));p.setPpqPosition(beats);p.setIsPlaying(running);return p;}
};
