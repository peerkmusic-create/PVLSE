#pragma once
#include "NativeDevices.h"
#include "RackEngine.h"
#include "RackFormat.h"

class NativeRack final:public NativeBase {
    struct Listener:juce::ValueTree::Listener {
        NativeRack& owner;
        explicit Listener(NativeRack& n):owner(n){}
        void valueTreePropertyChanged(juce::ValueTree&,const juce::Identifier& key)override{
            if(key==juce::Identifier("adgXML"))owner.rebuild();
        }
    } listener{*this};
    std::unique_ptr<RackEngine> processor=std::make_unique<RackEngine>();
    juce::SpinLock swapLock;
    juce::AudioBuffer<float> audio;
    juce::MidiBuffer midi;
    std::atomic<double> sr{48000};
    std::atomic<int> block{512};
    std::atomic<bool> synthFlag{false};
    void rebuild(){
        auto next=std::make_unique<RackEngine>();
        if(!next->load(state.getProperty("adgXML").toString(),te::SourceFileReference::findFileFromString(edit,state.getProperty("adgBase").toString())))return;
        auto rate=sr.load();auto frames=block.load();
        next->prepare(rate,frames);
        {juce::SpinLock::ScopedLockType lock(swapLock);
            if(rate!=sr.load()||frames!=block.load())next->prepare(sr.load(),block.load());
            synthFlag=next->synth;processor.swap(next);
        }
    }
public:
    static constexpr const char* xmlTypeName="pvlse_adg_rack";
    static const char* getPluginName(){return "PVLSE Rack";}
    explicit NativeRack(te::PluginCreationInfo i):NativeBase(i){
        rebuild();
        for(int n=0;n<16;++n)add("macro"+juce::String(n),processor->macroNames[n].isNotEmpty()?processor->macroNames[n]:"Macro "+juce::String(n+1),0,127,processor->macros[n]);
        add("selector","Chain selector",0,127,processor->selector);
        add("rackTrim","Salida dB",-48,18,processor->outputDb);add("rackWidth","Anchura",0,3,processor->stereoWidth);
        state.addListener(&listener);
    }
    ~NativeRack()override{state.removeListener(&listener);}
    const RackEngine& rack()const{return *processor;}
    std::unique_ptr<juce::XmlElement> document()const{
        auto x=juce::parseXML(state.getProperty("adgXML").toString());if(!x)return {};
        if(!x->hasTagName("PVLSERack")){x=pvlseRack::convert(*x);if(x)if(auto level=pvlseRack::bankTrim(state.getProperty("adgXML").toString()))x->setAttribute("bankTrim",*level);}return x;
    }
    bool commit(const juce::XmlElement& doc){
        if(!pvlseRack::expand(doc))return false;
        state.setProperty("adgXML",doc.toString(),getUndoManager());
        state.setProperty("adgName",doc.getStringAttribute("name","Rack"),getUndoManager());return true;
    }
    juce::String getName()const override{return "Rack / "+state.getProperty("adgName","Rack").toString();}
    juce::String getPluginType()override{return xmlTypeName;}
    bool isSynth()override{return synthFlag.load();}bool takesMidiInput()override{return true;}
    bool takesAudioInput()override{return !isSynth();}bool producesAudioWhenNoAudioInput()override{return true;}
    void initialise(const te::PluginInitialisationInfo& i)override{
        juce::SpinLock::ScopedLockType lock(swapLock);
        sr=i.sampleRate;block=i.blockSizeSamples;audio.setSize(2,juce::jmax(8192,i.blockSizeSamples));midi.ensureSize(65536);
        processor->prepare(sr.load(),block.load());
    }
    void reset()override{juce::SpinLock::ScopedLockType lock(swapLock);processor->reset();}
    void applyToBuffer(const te::PluginRenderContext& c)override{
        if(!isEnabled()||!c.destBuffer||c.bufferNumSamples<1)return;
        juce::SpinLock::ScopedTryLockType lock(swapLock);int size=c.bufferNumSamples;
        if(!lock.isLocked()||size>audio.getNumSamples()){if(isSynth())c.destBuffer->clear(c.bufferStartSample,size);return;}
        for(int i=0;i<16;++i)processor->macros[i]=val(i);processor->selector=val(16);processor->outputDb=val(17);processor->stereoWidth=val(18);
        processor->seconds=c.editTime.getStart().inSeconds();processor->beats=edit.tempoSequence.toBeats(c.editTime.getStart()).inBeats();processor->playing=c.isPlaying;
        processor->bpm=juce::jlimit(10.,999.,edit.tempoSequence.getTempoAt(c.editTime.getStart()).getBpm());
        for(int ch=0;ch<2;++ch){if(ch<c.destBuffer->getNumChannels())audio.copyFrom(ch,0,*c.destBuffer,ch,c.bufferStartSample,size);else audio.clear(ch,0,size);}
        midi.clear();if(c.bufferForMidiMessages){
            if(c.bufferForMidiMessages->isAllNotesOff)for(int ch=1;ch<=16;++ch)midi.addEvent(juce::MidiMessage::allNotesOff(ch),0);
            for(auto& m:*c.bufferForMidiMessages)midi.addEvent(m,juce::jlimit(0,size-1,juce::roundToInt(m.getTimeStamp()*sr.load())));
            c.bufferForMidiMessages->clear();
        }
        juce::AudioBuffer<float> view(audio.getArrayOfWritePointers(),2,size);processor->process(view,midi);
        for(int ch=0;ch<juce::jmin(2,c.destBuffer->getNumChannels());++ch)c.destBuffer->copyFrom(ch,c.bufferStartSample,view,ch,0,size);
        if(c.bufferForMidiMessages)for(auto ev:midi){auto m=ev.getMessage();m.setTimeStamp(ev.samplePosition/sr.load());c.bufferForMidiMessages->addMidiMessage(m,te::MPESourceID{});}
    }
};
