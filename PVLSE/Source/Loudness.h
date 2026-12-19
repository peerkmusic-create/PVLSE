#pragma once
#include "NativeDevices.h"
#include "SoundCraftAdapted.h"
#include <array>
#include <atomic>

namespace soundcraft {
// Stereo port of crates/dsp/src/meter.rs, MIT, SoundCraft v0.20.1.
// 100 ms sub-blocks, K weighting, absolute/relative gates, 4x sinc true-peak interpolation.
class LoudnessMeter {
    struct Filter {double b0=1,b1=0,b2=0,a1=0,a2=0,z1=0,z2=0;double process(double x){double y=b0*x+z1;z1=b1*x-a1*y+z2;z2=b2*x-a2*y;return y;}};
    std::array<std::array<Filter,2>,2> filters;
    std::array<std::array<float,4>,12> coefficients{};
    std::array<std::array<float,24>,2> history{};std::array<int,2> positions{};
    std::array<double,30> sub{};std::array<uint64_t,1800> counts{};std::array<double,1800> energies{};
    std::array<double,2> accumulator{};int blockLength=4800,blockPosition=0,subIndex=0,filled=0,channels=2;float truePeak=0;
    static float lufs(double energy){return energy>1.e-20?float(-.691+10.*std::log10(energy)):minDb;}
    double recent(int count)const{count=std::min(count,filled);if(!count)return 0;double sum=0;for(int i=1;i<=count;++i)sum+=sub[size_t((subIndex+30-i)%30)];return sum/count;}
    void finish(){double energy=0;for(int c=0;c<channels;++c){energy+=accumulator[size_t(c)]/std::max(1,blockPosition);accumulator[size_t(c)]=0;}
        blockPosition=0;sub[size_t(subIndex)]=energy;subIndex=(subIndex+1)%30;filled=std::min(30,filled+1);
        if(filled>=4){double z=recent(4);float value=lufs(z);if(value>-70){int bin=std::clamp(int((value+70)/.05f),0,1799);++counts[size_t(bin)];energies[size_t(bin)]+=z;}}}
public:
    void prepare(double rate,int channelCount=2){
        rate=std::isfinite(rate)?std::clamp(rate,8000.,384000.):48000.;channels=std::clamp(channelCount,1,2);blockLength=std::max(1,int(std::round(rate*.1)));
        auto prewarp=[&](double f){return std::tan(juce::MathConstants<double>::pi*std::min(f,rate*.49)/rate);};
        double k=prewarp(1681.974450955533),q=.7071752369554196,vh=std::pow(10.,3.999843853973347/20.),vb=std::pow(vh,.4996667741545416),a0=1+k/q+k*k;
        Filter shelf{(vh+vb*k/q+k*k)/a0,2*(k*k-vh)/a0,(vh-vb*k/q+k*k)/a0,2*(k*k-1)/a0,(1-k/q+k*k)/a0};
        k=prewarp(38.13547087602444);q=.5003270373238773;a0=1+k/q+k*k;Filter highPass{1,-2,1,2*(k*k-1)/a0,(1-k/q+k*k)/a0};
        for(auto& channel:filters)channel={shelf,highPass};
        constexpr double pi=juce::MathConstants<double>::pi;
        for(int i=0;i<48;++i){double t=(i-23.5)/4.,sinc=std::abs(t)<1.e-12?1.:std::sin(pi*t)/(pi*t),x=i/47.,window=.42-.5*std::cos(2*pi*x)+.08*std::cos(4*pi*x);coefficients[size_t(i/4)][size_t(i%4)]=float(sinc*window);}
        for(int phase=0;phase<4;++phase){float sum=0;for(const auto& tap:coefficients)sum+=tap[size_t(phase)];if(std::abs(sum)>1.e-6)for(auto& tap:coefficients)tap[size_t(phase)]/=sum;}reset();
    }
    void reset(){for(auto& channel:filters)for(auto& f:channel)f.z1=f.z2=0;for(auto& h:history)h.fill(0);positions.fill(0);accumulator.fill(0);sub.fill(0);counts.fill(0);energies.fill(0);blockPosition=subIndex=filled=0;truePeak=0;}
    void process(const juce::AudioBuffer<float>& buffer,int start,int frames){
        int active=std::min(channels,buffer.getNumChannels());if(start<0||frames<0||start>buffer.getNumSamples())return;frames=std::min(frames,buffer.getNumSamples()-start);
        for(int i=0;i<frames;++i){for(int c=0;c<active;++c){float x=finite(buffer.getSample(c,start+i));auto& filter=filters[size_t(c)];double y=filter[1].process(filter[0].process(x));accumulator[size_t(c)]+=y*y;
            auto& h=history[size_t(c)];int& position=positions[size_t(c)];position=(position+11)%12;h[size_t(position)]=h[size_t(position+12)]=x;std::array<float,4> interpolated{};
            for(int tap=0;tap<12;++tap)for(int phase=0;phase<4;++phase)interpolated[size_t(phase)]+=coefficients[size_t(tap)][size_t(phase)]*h[size_t(position+tap)];truePeak=std::max(truePeak,std::abs(x));for(float value:interpolated)truePeak=std::max(truePeak,std::abs(value));}
            if(++blockPosition>=blockLength)finish();}
    }
    float momentary()const{return filled<4?minDb:lufs(recent(4));}
    float shortTerm()const{return filled<4?minDb:lufs(recent(30));}
    float integrated()const{uint64_t count=0;double energy=0;for(size_t i=0;i<counts.size();++i){count+=counts[i];energy+=energies[i];}if(!count)return minDb;float gate=lufs(energy/double(count))-10;count=0;energy=0;
        for(size_t i=0;i<counts.size();++i)if(-70.f+(float(i)+.5f)*.05f>gate){count+=counts[i];energy+=energies[i];}return count?lufs(energy/double(count)):minDb;}
    float truePeakDb()const{return gainToDb(truePeak);}
};
}

class Loudness final:public NativeBase {
    soundcraft::LoudnessMeter meter;
public:
    static constexpr const char* xmlTypeName="pvlse_loudness";static const char* getPluginName(){return "PVLSE Loudness";}
    juce::String getName()const override{return getPluginName();}juce::String getPluginType()override{return xmlTypeName;}
    std::atomic<float> momentary{-144},shortTerm{-144},integrated{-144},truePeak{-144};std::atomic<bool> resetRequested{false};
    explicit Loudness(te::PluginCreationInfo info):NativeBase(info){}
    void prepareMeter(double rate){meter.prepare(rate,2);publish();}
    void initialise(const te::PluginInitialisationInfo& info)override{prepareMeter(info.sampleRate);}
    void publish(){momentary.store(meter.momentary(),std::memory_order_relaxed);shortTerm.store(meter.shortTerm(),std::memory_order_relaxed);integrated.store(meter.integrated(),std::memory_order_relaxed);truePeak.store(meter.truePeakDb(),std::memory_order_relaxed);}
    void analyse(const juce::AudioBuffer<float>& buffer,int start,int frames){if(resetRequested.exchange(false))meter.reset();meter.process(buffer,start,frames);publish();}
    void applyToBuffer(const te::PluginRenderContext& context)override{if(context.destBuffer&&isEnabled())analyse(*context.destBuffer,context.bufferStartSample,context.bufferNumSamples);}
};
class LoudnessPanel:public juce::Component,private juce::Timer {
    te::Plugin::Ptr keep;Loudness& meter;juce::TextButton reset{"REINICIAR MEDICION"};
    void timerCallback()override{repaint();}
public:
    explicit LoudnessPanel(Loudness& owner):keep(&owner),meter(owner){setSize(760,330);addAndMakeVisible(reset);reset.onClick=[this]{meter.resetRequested=true;};startTimerHz(10);}
    void resized()override{reset.setBounds(18,getHeight()-42,190,27);}
    void paint(juce::Graphics& g)override{g.fillAll(palette::bg);g.setColour(palette::accent);g.setFont(juce::Font(24,juce::Font::bold));g.drawText("PVLSE / LOUDNESS",18,14,getWidth()-36,30,juce::Justification::centredLeft);
        const char* labels[]{"MOMENTARY / LUFS","SHORT TERM / LUFS","INTEGRATED / LUFS","TRUE PEAK / dBTP"};float values[]{meter.momentary.load(),meter.shortTerm.load(),meter.integrated.load(),meter.truePeak.load()};int width=(getWidth()-36)/4;
        for(int i=0;i<4;++i){int x=18+i*width;g.setColour(palette::panel);g.fillRect(x,65,width-8,175);g.setColour(palette::dim);g.setFont(11);g.drawText(labels[i],x+8,74,width-24,22,juce::Justification::centredLeft);g.setColour(i==3&&values[i]>0?palette::orange:palette::text);g.setFont(juce::Font(36,juce::Font::bold));g.drawText(values[i]<=-140?"--":juce::String(values[i],1),x+8,104,width-24,52,juce::Justification::centredLeft);
            g.setColour(palette::line);g.fillRect(x+10,183,width-28,10);g.setColour(palette::accent);g.fillRect(x+10,183,int(juce::jlimit(0.f,1.f,(values[i]+60)/60)*(width-28)),10);g.setColour(palette::dim);g.setFont(10);g.drawText(i==3?"Interpolacion 4x":"Ponderacion K",x+9,205,width-25,20,juce::Justification::centredLeft);}
        g.setColour(palette::dim);g.setFont(11);g.drawText("Estereo / ventanas 400 ms y 3 s / gates -70 LUFS y -10 LU",225,getHeight()-40,getWidth()-240,25,juce::Justification::centredLeft);}
};
