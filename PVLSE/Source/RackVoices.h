#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <cmath>

// Native interpretations of four different instrument families used in imported racks.
class RackVoices {
public:
    enum class Family { drift, wavetable, meld, string };
private:
    using String=juce::String;
    static constexpr double tau=juce::MathConstants<double>::twoPi;
    struct Layer {
        float gain=0,pan=0,shape=.5f,cut=14000,reso=0,filterEnv=0;
        int wave=0,mode=0,bank=0;
        double ratio=1;
        juce::ADSR::Parameters env{.005f,.25f,.6f,.12f};
    };
    struct Patch {
        std::array<Layer,2> layers;
        float gain=1,noise=0,sub=0,velocity=1,drift=0,exciter=.5f,decay=.9f,brightness=.5f,pick=.3f,body=.2f;
        int poly=12,bend=2;juce::ADSR::Parameters modEnv{.002f,.4f,.3f,.08f};
        float lfoRate=1;
    };
    struct Voice {
        int key=-1,ch=0;
        uint64_t age=0;
        float velocity=1,detune=1;
        std::array<double,2> phase{},low{},band{};
        std::array<juce::ADSR,2> env;juce::ADSR modEnv;double lfo=0;
        std::vector<float> string;
        int write=0;
        double hz=440,subPhase=0;
    };
    Family family;
    double rate=48000;
    uint64_t stamp=0;
    uint32_t rng=173;
    std::array<Voice,24> voices;
    std::array<double,16> bend{};
    std::array<int,2> tables{};float pitchMods[2][4]{},cutMods[4]{};
    static float clamp(float x,float lo=0,float hi=1){return juce::jlimit(lo,hi,x);}
    float noise(){rng=rng*1664525u+1013904223u;return float(rng>>8)*(2.f/16777216.f)-1.f;}
    static int tableId(String s){if(s.containsIgnoreCase("Saw"))return 5;if(s.containsIgnoreCase("Pulse")||s.containsIgnoreCase("Squar"))return 6;if(s.startsWithIgnoreCase("Sub"))return 7;if(s.containsIgnoreCase("FM"))return 8;
        if(s.containsIgnoreCase("filter"))return 1;if(s.containsIgnoreCase("Freak"))return 2;if(s.containsIgnoreCase("Echo"))return 3;if(s.containsIgnoreCase("Noise"))return 4;return s.isEmpty()||s=="Basic Shapes"?0:9+(s.hashCode()&7);}
    template<class Get> Patch patch(Get get)const{
        Patch p;auto& a=p.layers[0];auto& b=p.layers[1];
        auto ratio=[](double semi){return std::exp2(juce::jlimit(-96.,96.,semi)/12.);};
        auto envelope=[&](String prefix){return juce::ADSR::Parameters{
            clamp(get(prefix+"Attack",.005f),.0001f,30),clamp(get(prefix+"Decay",.3f),.001f,30),
            clamp(get(prefix.contains("Times_")?prefix.upToLastOccurrenceOf("Times_",false,false)+"Sustain":prefix+"Sustain",.7f)),
            clamp(get(prefix+"Release",.15f),.002f,35)};};
        if(family==Family::drift){
            p.poly=int(get("Global_VoiceCount",8));p.gain=get("Global_Volume",.7f);p.velocity=get("Global_VolVelMod",.6f);p.drift=get("Global_DriftDepth",.1f);
            for(int i=0;i<2;++i){auto& l=p.layers[i];String n(i+1),pre="Oscillator"+n+"_";
                l.wave=int(get(pre+"Type",i));l.shape=get("Oscillator1_Shape",.5f);
                l.ratio=ratio(get("Global_Transpose",0)+12*get(pre+"Transpose",0)+(i?get("Oscillator2_Detune",0)*.01f:0.f));
                l.gain=get("Mixer_OscillatorOn"+n,1)>.5?get("Mixer_OscillatorGain"+n,.6f):0;
                l.env=envelope("Envelope1_");l.cut=get("Filter_OscillatorThrough"+n,1)>.5?get("Filter_Frequency",8000):20000;
                l.reso=get("Filter_Resonance",0);l.filterEnv=get("Filter_ModAmount1",0);l.mode=0;}
            p.noise=get("Mixer_NoiseOn",1)>.5?get("Mixer_NoiseLevel",0):0;
        }else if(family==Family::wavetable){
            p.poly=get("MonoPoly",1)>.5?int(get("PolyVoices",8)):1;p.gain=get("Volume",.6f);
            for(int i=0;i<2;++i){auto& l=p.layers[i];String pre="Voice_Oscillator"+String(i+1)+"_";l.bank=tables[i];
                l.ratio=ratio(get("Voice_Global_Transpose",0)+get(pre+"Pitch_Transpose",0)+get(pre+"Pitch_Detune",0)*.01);
                l.gain=get(pre+"On",1)>.5?get(pre+"Gain",.7f):0;l.pan=get(pre+"Pan",0);
                l.shape=clamp(get(pre+"Wavetables_WavePosition",.3f)+.10f*get(pre+"Effects_Effect1",0));l.env=envelope("Voice_Modulators_AmpEnvelope_Times_");
                l.cut=get("Voice_Filter1_On",1)>.5?get("Voice_Filter1_Frequency",10000):20000;l.mode=int(get("Voice_Filter1_Type",0));l.reso=get("Voice_Filter1_Resonance",0);}
            p.modEnv=envelope("Voice_Modulators_Envelope2_Times_");p.modEnv.sustain=clamp(get("Voice_Modulators_Envelope2_Values_Sustain",.4f));
            p.lfoRate=get("Voice_Modulators_Lfo1_Time_Rate",1);
            p.sub=get("Voice_SubOscillator_On",0)>.5?get("Voice_SubOscillator_Gain",0):0;
        }else if(family==Family::meld){
            p.poly=int(get("PolyVoices",8));p.gain=get("Volume",.75f);
            for(int i=0;i<2;++i){auto& l=p.layers[i];String pre=i?"MeldVoice_EngineB_":"MeldVoice_EngineA_";
                l.wave=int(get(pre+"Oscillator_OscillatorType",0));l.ratio=ratio(get(pre+"Oscillator_Pitch_Transpose",0)+12*get(pre+"Oscillator_Pitch_TransposeOctaves",0)+get(pre+"Oscillator_Pitch_Detune",0));
                l.gain=get(pre+"On",1)>.5?juce::Decibels::decibelsToGain(get(pre+"Volume",-6)):0;l.pan=get(pre+"Pan",0);
                l.shape=clamp(.15f+.6f*get(pre+"Oscillator_Macro1",.5f)+.25f*get(pre+"Oscillator_Macro2",.5f));l.cut=get(pre+"Filter_On",1)>.5?get(pre+"Filter_Frequency",8000):20000;
                l.env=envelope(pre+"AmpEnvelope_Times_");}
        }else{
            p.poly=int(get("Polyphony",8));p.bend=int(get("PitchBendRange",2));a.ratio=ratio(12*get("Octave",0)+get("Transpose",0));a.gain=get("ExcitatorToggle",1);
            p.exciter=clamp(get("ExcitatorParameterX",.5f));p.decay=clamp(get("StringDecay",.65f));p.brightness=clamp(1-get("StringDamping",.35f));p.pick=clamp(get("GeoExcitatorPosition",.25f),.03f,.97f);
            p.body=get("BodyToggle",1)>.5?clamp(get("BodyMix",.25f)):0;
            a.env={.001f,.1f,1.f,.04f+.5f*p.decay};b.env=a.env;a.cut=get("FilterToggle",1)>.5?25.f*std::pow(800.f,clamp(get("FilterCutoffFrequency",.85f))):20000.f;
        }
        p.poly=juce::jlimit(1,int(voices.size()),p.poly);return p;
    }
    void start(const juce::MidiMessage& msg,const Patch& p){
        Voice* v=&voices[0];for(int i=0;i<p.poly;++i){auto& candidate=voices[i];if(candidate.key<0){v=&candidate;break;}if(candidate.age<v->age)v=&candidate;}
        v->key=msg.getNoteNumber();v->ch=msg.getChannel()-1;v->hz=juce::MidiMessage::getMidiNoteInHertz(v->key);v->age=++stamp;v->detune=1+.003f*noise()*p.drift;
        v->velocity=(1-clamp(p.velocity)) +clamp(p.velocity)*msg.getFloatVelocity();v->lfo=0;v->modEnv.reset();v->modEnv.setParameters(p.modEnv);v->modEnv.noteOn();v->phase={0.,.11};v->subPhase=0;v->low={};v->band={};
        for(int i=0;i<2;++i){v->env[i].reset();v->env[i].setParameters(p.layers[i].env);v->env[i].noteOn();}
        if(family==Family::string){
            const int length=int(v->string.size());int period=juce::jlimit(2,length-2,int(rate/(v->hz*p.layers[0].ratio)));
            std::fill(v->string.begin(),v->string.end(),0.f);float previous=0;
            for(int j=0;j<=period;++j){float white=noise();previous+=(.35f+.6f*p.brightness)*(white-previous);double x=double(j)/period;
                float pluck=float(x<p.pick?x/p.pick:(1-x)/(1-p.pick));v->string[j]=(1-p.exciter)*previous+p.exciter*(2*pluck-1);}
            v->write=period;
        }
    }
    static double blep(double t,double dt){if(t<dt){double x=t/dt;return 2*x-x*x-1;}if(t>1-dt){double x=(t-1)/dt;return x*x+2*x+1;}return 0;}
    double oscillator(double t,double dt,const Layer& l)const{
        double sine=std::sin(tau*t),tri=1-4*std::abs(t-.5),saw=2*t-1-blep(t,dt);
        double width=.12+.76*l.shape,other=t-width;if(other<0)other+=1;
        double pulse=(t<width?1.:-1.)+blep(t,dt)-blep(other,dt);
        if(family==Family::drift){switch(l.wave){case 0:return sine;case 1:return tri;case 2:return saw;case 3:return saw*(1.-.55*l.shape)+pulse*.55*l.shape;default:return pulse;}}
        if(family==Family::meld){
            if(l.wave==22)return .6*sine+.4*std::sin(tau*t*3+2*l.shape*std::sin(2*tau*t));
            if(l.wave==2)return (1-l.shape)*tri+l.shape*saw;
            return .6*saw+.4*std::sin(tau*t+(l.wave%6)*sine);}
        if(l.bank==5)return (1-.5*l.shape)*saw+.5*l.shape*pulse;
        if(l.bank==6)return pulse;if(l.bank==7)return .8*sine+.2*l.shape*tri;
        if(l.bank==8)return std::sin(tau*t+3.5*l.shape*sine);
        if(l.bank==0){double pos=3*clamp(l.shape);double waves[]{sine,tri,saw,pulse};int j=std::min(2,int(pos));return waves[j]+(waves[j+1]-waves[j])*(pos-j);}
        double y=sine;for(int k=2;k<=10&&k*dt<.46;++k){
            double weight=std::sin((k*(l.bank+1)+1)*.71+l.shape*4.4)*std::min(1.,l.shape+.18)/k;
            y+=weight*std::sin(k*tau*t+l.bank*.23*k);}return y*.82;
    }
public:
    RackVoices(Family f,const String& a,const String& b):family(f),tables{tableId(a),tableId(b)}{}
    void setMod(const String& target,int source,float amount){
        if(!juce::isPositiveAndBelow(source,4))return;
        if(target=="Filter 1 Freq")cutMods[source]=amount;
        for(int i=0;i<2;++i)if(target=="Osc "+String(i+1)+" Pitch")pitchMods[i][source]=amount;
    }
    void prepare(double sr){rate=sr;for(auto& v:voices){v.modEnv.setSampleRate(sr);if(family==Family::string)v.string.resize(size_t(sr/8)+8);for(auto& e:v.env)e.setSampleRate(sr);}reset();}
    void reset(){rng=173;bend={};stamp=0;for(auto& v:voices){v.key=-1;for(auto& e:v.env)e.reset();}}
    template<class Get>void process(juce::AudioBuffer<float>& out,juce::MidiBuffer& midi,Get get){
        Patch p=patch(get);out.clear();auto it=midi.begin();
        for(int i=0;i<out.getNumSamples();++i){
            while(it!=midi.end()&&(*it).samplePosition<=i){auto m=(*it).getMessage();++it;int ch=m.getChannel()-1;if(ch<0)continue;
                if(m.isNoteOn())start(m,p);
                else if(m.isPitchWheel())bend[ch]=(m.getPitchWheelValue()-8192)/8192.*p.bend;
                else if(m.isNoteOff()||m.isAllNotesOff()||m.isAllSoundOff())for(auto& v:voices)if(v.key>=0&&v.ch==ch&&(m.isAllNotesOff()||m.isAllSoundOff()||v.key==m.getNoteNumber())){
                    if(m.isAllSoundOff())v.key=-1;else {for(auto& env:v.env)env.noteOff();v.modEnv.noteOff();}}}
            float left=0,right=0;
            for(auto& v:voices)if(v.key>=0){double fundamental=v.hz*v.detune*(bend[v.ch]==0?1.:std::exp2(bend[v.ch]/12.));
                float env2=v.modEnv.getNextSample(),lfo=float(std::sin(tau*v.lfo));v.lfo+=p.lfoRate/rate;v.lfo-=std::floor(v.lfo);
                for(int l=0;l<2;++l){const auto& layer=p.layers[l];float amp=v.env[l].getNextSample();if(layer.gain<=0&&!(l==0&&(p.sub||p.noise)))continue;
                    double pitchFactor=1,cutOctaves=5*layer.filterEnv*amp;
                    if(family==Family::wavetable){const float pitch=pitchMods[l][0]*amp+pitchMods[l][1]*env2+pitchMods[l][3]*lfo;pitchFactor=std::exp2(4*pitch);cutOctaves+=8*(cutMods[0]*amp+cutMods[1]*env2+cutMods[3]*lfo);}
                    double delta=juce::jlimit(.00001,.45,fundamental*pitchFactor*layer.ratio/rate),x=0;
                    if(family==Family::string){
                        double distance=juce::jlimit(2.,double(v.string.size()-2),1./delta-.5),pos=v.write-distance;if(pos<0)pos+=v.string.size();
                        int a=int(pos),b=(a+1)%int(v.string.size());x=v.string[a]+(v.string[b]-v.string[a])*(pos-a);
                        float smoothed=float(.5*(x+v.band[1]));v.band[1]=x;v.string[v.write]=float((p.brightness*x+(1-p.brightness)*smoothed)*(.94+.0594*p.decay));
                        v.write=(v.write+1)%int(v.string.size());x=(1.-.32*p.body)*x+.32*p.body*smoothed;
                    }else{x=oscillator(v.phase[l],delta,layer);v.phase[l]+=delta;if(v.phase[l]>=1)v.phase[l]-=1;}
                    x*=layer.gain;
                    if(l==0){if(p.noise>0)x+=p.noise*noise();if(p.sub>0){x+=p.sub*std::sin(tau*v.subPhase);v.subPhase+=delta*.5;if(v.subPhase>=1)v.subPhase-=1;}}
                    const double cut=juce::jlimit(18.,rate*.44,double(layer.cut)*std::exp2(cutOctaves));
                    // Two-integrator state-variable filter, stable at high cutoff and resonance.
                    double g=std::tan(juce::MathConstants<double>::pi*cut/rate),k=2.-1.85*clamp(layer.reso);
                    double band=(v.band[l]+g*(x-v.low[l]))/(1+g*(g+k)),low=v.low[l]+g*band;
                    v.band[l]=2*band-v.band[l];v.low[l]=2*low-v.low[l];
                    float y=float((layer.mode==1?x-k*band-low:layer.mode==2?band:low)*amp*v.velocity);
                    left+=y*(1-std::max(0.f,layer.pan));right+=y*(1+std::min(0.f,layer.pan));
                }
                if(!v.env[0].isActive()&&!v.env[1].isActive())v.key=-1;
            }
            out.setSample(0,i,left*p.gain*.65f);out.setSample(1,i,right*p.gain*.65f);
        }midi.clear();
    }
};
