#pragma once
#include "EqualiserDSP.h"

class EQ8 final : public NativeBase {
public:
    static constexpr const char* xmlTypeName = "pvlse_eq8";
    static const char* getPluginName() { return "PVLSE EQ 8"; }
    juce::String getName() const override { return getPluginName(); }
    juce::String getPluginType() override { return xmlTypeName; }
    enum Field { frequency, gain, quality, shape, enabled };
    enum { modeIndex=80, adaptiveIndex, scaleIndex, trimIndex };
    static int index(int bank, int n, Field field) {
        if (bank) return 40+n*5+int(field);
        return field <= quality ? n*3+int(field) : 24+n*2+int(field)-3;
    }
    static constexpr int fftSize=4096;
    using Frame=std::array<std::array<float,fftSize>,2>;
    std::atomic<double> sr {48000.};
    std::atomic<bool> watching {false};
    EQ8(te::PluginCreationInfo i) : NativeBase(i) {
        const float frequencies[]={40,100,250,600,1500,3500,8000,16000};
        auto addBandField=[&](int bank,int n,Field field){
            const auto num=juce::String(n+1);
            const auto suffix=bank?"_b"+num:num;
            const auto label=(bank?"B/":"")+juce::String("B")+num+" ";
            switch(field){
                case frequency: add("f"+suffix,label+"Hz",20,20000,frequencies[n],.25f); break;
                case gain: add("g"+suffix,label+"dB",-24,24,0); break;
                case quality: add("q"+suffix,label+"Q",.1f,12,.707f,.5f); break;
                case shape: add("type"+suffix,label+"Filtro",0,7,pvlseEq::bell,1,1); break;
                case enabled: add("on"+suffix,label+"Activo",0,1,1,1,1); break;
            }
        };
        // Original IDs, parameter indices, defaults and automation ranges remain intact.
        for(int n=0;n<8;++n) for(auto f:{frequency,gain,quality}) addBandField(0,n,f);
        for(int n=0;n<8;++n) for(auto f:{shape,enabled}) addBandField(0,n,f);
        for(int n=0;n<8;++n) for(auto f:{frequency,gain,quality,shape,enabled}) addBandField(1,n,f);
        add("channelMode","Modo",0,2,0,1,1);
        add("adaptiveQ","Q adaptativa",0,1,0,1,1);
        add("gainScale","Escala %",-200,200,100);
        add("eqOutput","Salida dB",-24,24,0);
    }
    pvlseEq::Band band(int bank,int n) const {
        auto get=[&](Field f){return val(index(bank,n,f));};
        const int type=juce::roundToInt(get(shape));
        const double db=std::clamp(double(get(gain)*val(scaleIndex)/100.),-48.,48.);
        const double q=get(quality)*(type==pvlseEq::bell && val(adaptiveIndex)>.5f ? std::pow(2.,std::abs(db)/24.) : 1.);
        return {type,get(enabled)>.5f,get(frequency),db,q};
    }
    void initialise(const te::PluginInitialisationInfo& info) override {
        sr.store(info.sampleRate); voices={}; previousMode=-1;
        output.reset(info.sampleRate,.008);
        output.setCurrentAndTargetValue(juce::Decibels::decibelsToGain(val(trimIndex)));
        framePosition=0;
    }
    bool takeFrame(Frame& destination) {
        if(!frameAvailable.load(std::memory_order_acquire)) return false;
        destination=published;
        frameAvailable.store(false,std::memory_order_release);
        return true;
    }
    void applyToBuffer(const te::PluginRenderContext& c) override {
        if(c.destBuffer && isEnabled()) process(*c.destBuffer,c.bufferStartSample,c.bufferNumSamples);
    }
    void process(juce::AudioBuffer<float>& buffer,int start,int length) {
        if(length<=0 || buffer.getNumChannels()==0) return;
        juce::ScopedNoDenormals noDenormals;
        const int mode=juce::roundToInt(val(modeIndex));
        const double rate=sr.load(std::memory_order_relaxed);
        if(mode!=previousMode){voices={}; previousMode=mode;}
        const bool stereo=buffer.getNumChannels()>1;
        for(int b=0;b<8;++b){
            const auto a=band(0,b);
            voices[0][b].configure(a,rate);
            if(stereo) voices[1][b].configure(mode==0?a:band(1,b),rate);
        }
        output.setTargetValue(juce::Decibels::decibelsToGain(val(trimIndex)));
        auto* left=buffer.getWritePointer(0,start);
        auto* right=stereo?buffer.getWritePointer(1,start):nullptr;
        const bool capture=watching.load(std::memory_order_relaxed);
        if(!capture) framePosition=0;
        for(int n=0;n<length;++n){
            double a=left[n],b=right?right[n]:0.;
            if(mode==2 && stereo){const auto mid=(a+b)*.5; b=(a-b)*.5; a=mid;}
            for(auto& v:voices[0]) a=v.tick(a);
            if(stereo) for(auto& v:voices[1]) b=v.tick(b);
            if(mode==2 && stereo){const auto l=a+b; b=a-b; a=l;}
            const float g=output.getNextValue();
            left[n]=float(a*g); if(right)right[n]=float(b*g);
            if(capture){
                work[0][framePosition]=left[n]; work[1][framePosition]=right?right[n]:left[n];
                if(++framePosition==fftSize){
                    framePosition=0;
                    if(!frameAvailable.load(std::memory_order_acquire)){
                        published=work;
                        frameAvailable.store(true,std::memory_order_release);
                    }
                }
            }
        }
    }
private:
    std::array<std::array<pvlseEq::Voice,8>,2> voices {};
    juce::SmoothedValue<float> output;
    int previousMode=-1,framePosition=0;
    Frame published {},work {};
    std::atomic<bool> frameAvailable {false};
};
