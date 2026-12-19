#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <array>

// Effects used by the Live 11/12 bank. State is private to the device.
class RackBankEffects {
public:
    enum Kind { echo,chorus,hybrid,overdrive,pedal,roar,vocoder,autofilter,eq3,channelEq,glue,corpus,transmute,spectral,redux };
private:
    Kind kind;
    double rate=48000,phase=0;
    int pos=0;
    uint32_t rng=83;
    juce::AudioBuffer<float> delay;
    juce::Reverb room;
    double holdPhase=0;float held[2]{};
    float low[2]{},high[2]{},feedbackHigh[2]{},envelope=0;
    struct Band {double z1=0,z2=0,env=0,carrierPhase=0,center=0;};
    std::array<std::array<Band,12>,2> bands{};
    float tap(int ch,double seconds)const{
        int len=delay.getNumSamples();double sample=pos-juce::jlimit(1.,double(len-2),rate*seconds);if(sample<0)sample+=len;
        int n=int(sample);auto* x=delay.getReadPointer(ch);return float(x[n]+(sample-n)*(x[(n+1)%len]-x[n]));
    }
public:
    explicit RackBankEffects(Kind k):kind(k){}
    void prepare(double sr,int block){rate=sr;room.setSampleRate(sr);if(kind==echo||kind==chorus||kind==spectral)delay.setSize(2,juce::jmax(block+4,int(sr*4)+8));reset();}
    void reset(){pos=0;phase=holdPhase=0;held[0]=held[1]=0;rng=83;room.reset();delay.clear();bands={};envelope=0;for(int ch=0;ch<2;++ch)low[ch]=high[ch]=feedbackHigh[ch]=0;}
    template<class Get>void process(juce::AudioBuffer<float>& a,double bpm,Get get){
        const int n=a.getNumSamples();const double tau=juce::MathConstants<double>::twoPi;
        auto clamp=[](double k,double l,double h){return juce::jlimit(l,h,k);};
        auto pole=[&](double hz){return float(1-std::exp(-tau*clamp(hz,1,rate*.45)/rate));};
        auto gain=[](float dB){return juce::Decibels::decibelsToGain(juce::jlimit(-80.f,36.f,dB));};
        float mix=float(clamp(get(kind==transmute?"Global_DryWet":kind==roar?"Output_DryWet":"DryWet",1)/(kind==overdrive?100.:1.),0,1));
        if(kind==redux){double step=clamp(get("SampleRate",11025)/rate,.0001,1.),levels=std::exp2(clamp(get("BitDepth",12),1,24)-1);
            for(int i=0;i<n;++i){bool latch=holdPhase<=0;if(latch)holdPhase+=1;holdPhase-=step;
                for(int ch=0;ch<2;++ch){float x=a.getSample(ch,i);if(latch)held[ch]=float(std::round(x*levels)/levels);a.setSample(ch,i,x+mix*(held[ch]-x));}}return;}
        if(kind==hybrid){juce::Reverb::Parameters p;p.roomSize=float(clamp(.22+.21*std::log1p(std::max(.05f,get("Algorithm_Decay",3.f)))+.18*get("Algorithm_Size",.5f),0,.99));
            p.damping=float(clamp(get("Algorithm_Damping",.5),0,1));p.width=float(clamp(get("StereoWidth",1),0,1));p.freezeMode=get("Algorithm_Freeze",0);p.wetLevel=mix*get("Send",1)*.5f;p.dryLevel=(1-mix)*.5f;room.setParameters(p);room.processStereo(a.getWritePointer(0),a.getWritePointer(1),n);return;}
        if(kind==echo||kind==chorus||kind==spectral){
            double time[2],feedback=clamp(get(kind==spectral?"Delay_Feedback":"Feedback",.3f),-.96,.96);
            if(kind==spectral){time[0]=get("Delay_TimeUnit",0)>.5?get("Delay_TimeSixteenths",2)*15./bpm:get("Delay_TimeSeconds",.125f);time[1]=time[0]*(1+.05*get("Delay_StereoSpread",0));}
            else if(kind==chorus){time[0]=time[1]=.012;}
            else for(int c=0;c<2;++c){juce::String side=c&&get("Delay_TimeLink",1)<.5?"R":"L";
                time[c]=get("Delay_Sync"+side,1)>.5?std::max(1.f,get("Delay_SyncedSixteenth"+side,3))*15./bpm:get("Delay_Time"+side,.375f);}
            float amount=get("Amount",.35f),speed=get("Rate",.3f),out=get("OutputGain",1);
            bool filtered=kind==echo&&get("Filter_On",1)>.5, cross=kind==echo&&int(get("ChannelMode",0))==1;
            float lp=pole(get("Filter_LowPassFrequency",8000)),hp=pole(get("Filter_HighPassFrequency",45));
            for(int i=0;i<n;++i){float dry[2]{a.getSample(0,i),a.getSample(1,i)},wet[2];
                for(int ch=0;ch<2;++ch){double t=time[ch];if(kind==chorus)t+=.006*amount*std::sin(tau*(phase+.25*ch));wet[ch]=tap(ch,t);
                    if(filtered){low[ch]+=lp*(wet[ch]-low[ch]);feedbackHigh[ch]+=hp*(low[ch]-feedbackHigh[ch]);wet[ch]=low[ch]-feedbackHigh[ch];}}
                for(int ch=0;ch<2;++ch){delay.setSample(ch,pos,float(clamp(dry[ch]+feedback*wet[cross?1-ch:ch],-6,6)));a.setSample(ch,i,(dry[ch]+mix*(wet[ch]-dry[ch]))*out);}
                pos=(pos+1)%delay.getNumSamples();phase+=speed/rate;phase-=std::floor(phase);}
            return;
        }
        if(kind==vocoder||kind==corpus||kind==transmute){
            const int count=kind==vocoder?12:6;double center[12]{},feedback[12]{},drive[12]{},carrierStep[12]{};
            const double modFreq=get("PartialFrequencies_FrequencyHz",180),stretch=clamp(get("PartialFrequencies_PartialStretch",0),-.9,1.);
            const double decay=kind==corpus?.06+1.6*get("Decay",.3):get("DecayDamping_DecayTime",1.f);
            const double vlow=clamp(get("LowFrequency",65),40,800),vhigh=clamp(get("HighFrequency",8000),vlow*2,rate*.45);
            const double formant=std::exp2(get("FormantShift",0)/12.);
            int carrier=int(get("CarrierSource/Type",0));double release=std::exp(-1./(rate*clamp(.001*get("EnvelopeRelease",50),.004,2.)));
            float out=kind==vocoder?gain(get("OutputGain",0)):get("Global_InputSend",1);
            for(int k=0;k<count;++k){double hz=kind==vocoder?vlow*std::pow(vhigh/vlow,(k+.5)/count):kind==corpus?130.*std::pow(k+1.,1.43):modFreq*std::pow(k+1.,1.+.4*stretch);
                hz=clamp(hz,25,rate*.44);double radius=kind==vocoder?std::exp(-tau*hz*.14/rate):std::exp(-6.9/(rate*clamp(decay/(1.+.4*k),.02,4.)));
                center[k]=2*radius*std::cos(tau*hz/rate);feedback[k]=radius*radius;drive[k]=(1-radius)*2;carrierStep[k]=clamp(hz*formant,25,rate*.44)/rate;}
            for(int i=0;i<n;++i){for(int ch=0;ch<2;++ch){double x=a.getSample(ch,i),wet=0;
                rng=rng*1664525u+1013904223u;float white=float(rng>>8)*(2.f/16777216.f)-1.f;
                for(int k=0;k<count;++k){auto& b=bands[ch][k];double next=center[k]*b.z1-feedback[k]*b.z2+x;
                    double band=(next-b.z2)*drive[k]*.5;b.z2=b.z1;b.z1=next;
                    if(kind==vocoder){double mag=std::abs(band);b.env=mag>b.env?.15*mag+.85*b.env:mag+(b.env-mag)*release;
                        b.carrierPhase+=carrierStep[k];if(b.carrierPhase>=1)b.carrierPhase-=1;
                        double tone=carrier==0?white:carrier==1?std::tanh(3*x):std::sin(tau*b.carrierPhase);
                        wet+=tone*b.env*.9;}else wet+=band*(kind==corpus?3.5:5.)/(1.+.25*k);}
                if(kind==corpus)wet+=getBleed*x;
                a.setSample(ch,i,float(x+mix*(out*wet-x)));}}
            return;
        }
        const float cutoff=get("Cutoff",80),rateLfo=get("Lfo/Frequency",.5f),lfoAmt=get("LfoAmount",0);int mode=int(get("FilterType",0));
        float lowCoef=pole(kind==eq3?get("FreqLo",250):kind==channelEq?150:get("MidFreq",900));
        float highCoef=pole(kind==eq3?get("FreqHi",2500):kind==channelEq?get("MidFrequency",1500)*2:4500.);
        float lo=get(kind==eq3?"GainLo":"LowShelfGain",1),mid=get(kind==eq3?"GainMid":"MidGain",1),hi=get(kind==eq3?"GainHi":"HighShelfGain",1);
        if(kind==eq3){lo*=get("LowOn",1);mid*=get("MidOn",1);hi*=get("HighOn",1);}
        float drive=kind==overdrive?1+.13f*get("Drive",30):kind==pedal?1+14*get("Gain",.2f):get("Input_InputGain",1)*(1+9*get("Stage1_Shaper_Amount",.2f));
        float level=kind==pedal?gain(get("Output",-3)):kind==roar?get("Output_OutputGain",1):kind==channelEq?get("Gain",1):1;
        float threshold=gain(get("Threshold",-12)),makeup=gain(get("Makeup",0));auto ratio=std::max(1.f,get("Ratio",4));
        for(int i=0;i<n;++i){
            float g=1;if(kind==glue){float peak=std::max(std::abs(a.getSample(0,i)),std::abs(a.getSample(1,i)));envelope+=(peak>envelope?.02f:.00025f)*(peak-envelope);if(envelope>threshold)g=std::pow(threshold/envelope,1-1/ratio);}
            float modCoef=kind==autofilter?pole(440*std::exp2((cutoff-69+lfoAmt*std::sin(tau*phase))/12.)):lowCoef;
            for(int ch=0;ch<2;++ch){float x=a.getSample(ch,i),wet=x;
                switch(kind){
                    case glue:wet=x*g*makeup;break;
                    case channelEq:case eq3:low[ch]+=lowCoef*(x-low[ch]);high[ch]+=highCoef*(x-high[ch]);wet=lo*low[ch]+mid*(high[ch]-low[ch])+hi*(x-high[ch]);break;
                    case autofilter:low[ch]+=modCoef*(x-low[ch]);high[ch]+=modCoef*(low[ch]-high[ch]);wet=mode==0?high[ch]:mode==1?x-low[ch]:mode==2?low[ch]-high[ch]:mode==3?x-low[ch]+high[ch]:.5f*(x+high[ch]);break;
                    case overdrive:case pedal:case roar:low[ch]+=lowCoef*(x-low[ch]);wet=std::tanh(drive*(kind==overdrive?x-.55f*low[ch]:x));break;
                    default:break;}
                a.setSample(ch,i,level*(x+mix*(wet-x)));}
            phase+=rateLfo/rate;phase-=std::floor(phase);}
    }
    float getBleed=.15f;
};
