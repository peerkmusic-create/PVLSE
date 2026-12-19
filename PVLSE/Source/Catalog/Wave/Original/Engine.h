#pragma once
#include "Parameters.h"
#include <algorithm>
#include <complex>
#include <cstdint>
#include <vector>
#include <memory>
#include <stdexcept>

namespace wave {
constexpr float pi=3.14159265358979323846f;
inline float clamp(float x,float lo,float hi){return std::max(lo,std::min(hi,x));}
inline float sat(float x){ x=clamp(x,-3,3);return x*(27+x*x)/(27+9*x*x); }
inline float random01(uint32_t& x){x^=x<<13;x^=x>>17;x^=x<<5;return (float)(x>>8)*(1.f/16777216.f);}
inline void fft(std::complex<float>* a,int n,bool inverse=false){
    for(int i=1,j=0;i<n;i++){int b=n>>1;for(;j&b;b>>=1)j^=b;j^=b;if(i<j)std::swap(a[i],a[j]);}
    for(int len=2;len<=n;len<<=1){float an=(inverse?2.f:-2.f)*pi/len;std::complex<float> wl(std::cos(an),std::sin(an));
        for(int i=0;i<n;i+=len){std::complex<float>w(1,0);for(int j=0;j<len/2;j++){auto u=a[i+j],v=a[i+j+len/2]*w;a[i+j]=u+v;a[i+j+len/2]=u-v;w*=wl;}}}
    if(inverse)for(int i=0;i<n;i++)a[i]/=(float)n;
}
class Tables {
public:
    static constexpr int size=1024,frames=16,mips=10,nbanks=12;
    std::vector<float> data;
    Tables():data((size+1)*frames*mips*nbanks){
        std::array<std::complex<float>,size> bins{};
        for(int bank=0;bank<nbanks;++bank)for(int f=0;f<frames;++f){float t=f/(float)(frames-1);float norm=1;
            for(int mip=0;mip<mips;++mip){bins.fill({0,0});int maxh=std::max(1,511>>mip);
                for(int h=1;h<=maxh;++h){float amp=harmonic(bank,t,h);bins[h]={0,-amp*size*.5f};bins[size-h]=std::conj(bins[h]);}
                fft(bins.data(),size,true);
                if(mip==0){float peak=0;for(auto v:bins)peak=std::max(peak,std::abs(v.real()));norm=.94f/std::max(.1f,peak);}
                auto* dst=table(bank,f,mip);for(int j=0;j<size;++j)dst[j]=bins[j].real()*norm;dst[size]=dst[0];
            }
        }
    }
    static float harmonic(int b,float t,int h){
        float x=(float)h,odd=(h&1)?1.f:0.f;
        switch(b){
        case 0:return std::pow(x,-(1.7f-.7f*t))*(1.f-.2f*t*std::cos(x*.3f));
        case 1:return h==1?1.f:(std::pow(t,1.3f)*std::exp(-x*(1.0f-.85f*t))/x);
        case 2:return std::sin(pi*x*(.08f+.42f*t))/x;
        case 3:return odd*((h%4==1)?1.f:-1.f)/std::pow(x,2.f-1.25f*t);
        case 4:return odd/std::pow(x,1.2f+.8f*t);
        case 5:return (h==1?.6f:0.f)+std::sin(x*(.55f+2.2f*t))*std::exp(-x/(4+28*t))*.8f/std::sqrt(x);
        case 6:return (h==1?.7f:0.f)+(std::exp(-std::pow((x-(3+14*t))/2.4f,2.f))+ .5f*std::exp(-std::pow((x-(9+20*t))/4.f,2.f)))*.6f/x;
        case 7:return (h==1?1.f:0.f)+(h==2?.65f*t:0.f)+(h==3?.45f:0.f)+(h==4?.35f*t:0.f)+(h==8?.25f*t:0.f);
        case 8:return (h==1?1.f:0.f)+(h==3?.45f*t:0.f)+(h==7?.35f*t:0.f)+(h==11?.2f*t:0.f)+(h==17?.13f*t:0.f);
        case 9:return std::sin(x*(.5f+2.5f*t))*std::sin(x*.35f)/x;
        case 10:return (odd+.2f*(1-odd))*std::exp(-x/(8+32*t))/std::pow(x,.8f+.7f*t);
        case 11:return (1.f+.55f*std::sin(x*(.7f+1.5f*t)))/x*std::exp(-x/(12+60*t));
        default:return 0;
        }
    }
    float* table(int b,int f,int m){return data.data()+(((b*frames+f)*mips+m)*(size+1));}
    const float* table(int b,int f,int m)const{return data.data()+(((b*frames+f)*mips+m)*(size+1));}
    float read(int bank,float frame,int mip,float phase)const{
        frame=clamp(frame,0,1)*(frames-1);int f=(int)frame;int f2=std::min(frames-1,f+1);float fm=frame-f;
        float x=phase*size;int i=(int)x;float u=x-i;
        const auto* a=table(bank,f,mip);const auto* b=table(bank,f2,mip);
        return (a[i]+u*(a[i+1]-a[i]))*(1-fm)+(b[i]+u*(b[i+1]-b[i]))*fm;
    }
};
inline const Tables& tables(){static const Tables value;return value;}

// Immutable table; construction and Fourier transforms run outside the audio callback.
struct UserTable {
    static constexpr int size=2048,mips=11;
    int frames=0;std::string name;std::vector<float> base,data;
    UserTable(std::string title,const std::vector<float>& input,int frameSize):name(std::move(title)){
        if(frameSize<32||frameSize>8192||(frameSize&(frameSize-1))||input.empty()||input.size()%frameSize)throw std::runtime_error("Invalid wavetable frame size");
        frames=(int)input.size()/frameSize;if(frames<1||frames>256)throw std::runtime_error("Wavetable must contain 1-256 frames");
        base.resize(frames*size);data.resize(frames*mips*(size+1));
        std::vector<std::complex<float>> bins(frameSize);std::array<std::complex<float>,size> band{};
        for(int f=0;f<frames;f++){
            for(int i=0;i<frameSize;i++){float v=input[f*frameSize+i];if(!std::isfinite(v)||std::abs(v)>16)throw std::runtime_error("Invalid wavetable sample");bins[i]={v,0};}fft(bins.data(),frameSize);
            for(int m=0;m<mips;m++){band.fill({0,0});int limit=std::min(frameSize/2-1,std::max(1,1023>>m));
                for(int h=1;h<=limit;h++){band[h]=bins[h]*(size/(float)frameSize);band[size-h]=std::conj(band[h]);}
                fft(band.data(),size,true);float* dst=data.data()+(f*mips+m)*(size+1);
                for(int i=0;i<size;i++){dst[i]=band[i].real();if(m==0)base[f*size+i]=dst[i];}dst[size]=dst[0];
            }
        }
    }
    float read(float pos,int mip,float phase)const{
        float frame=clamp(pos,0,1)*(frames-1);int f=(int)frame,f2=std::min(frames-1,f+1);float blend=frame-f;
        float index=phase*size;int i=(int)index;float frac=index-i;
        const auto* a=data.data()+(f*mips+mip)*(size+1);const auto* b=data.data()+(f2*mips+mip)*(size+1);
        return (a[i]+frac*(a[i+1]-a[i]))*(1-blend)+(b[i]+frac*(b[i+1]-b[i]))*blend;
    }
};
struct HybridPatch;
struct ImportAssets {
    std::shared_ptr<const HybridPatch> hybrid;
    std::array<std::shared_ptr<const UserTable>,4> tables;
    std::string name,report;
};

struct Envelope {
    float value=0,releaseStep=0;int stage=0;
    void on(){stage=1;value=0;}
    void off(float release,float sr){if(stage!=0){stage=4;releaseStep=value/std::max(1.f,release*sr);}}
    float tick(float a,float d,float s,float sr){
        if(stage==1){value+=1.f/std::max(1.f,a*sr);if(value>=1){value=1;stage=2;}}
        else if(stage==2){value-=(1-s)/std::max(1.f,d*sr);if(value<=s){value=s;stage=3;}}
        else if(stage==3)value+=.002f*(s-value);
        else if(stage==4){value-=releaseStep;if(value<=0){value=0;stage=0;}}
        return value;
    }
};
struct Ladder {
    float s[4]={},g=.1f,k=0;
    void set(float hz,float res,float sr){float a=std::tan(pi*std::min(hz,sr*.42f)/(sr*2));g=a/(1+a);k=res*3.85f;}
    float tick(float in){float out=0;
        for(int over=0;over<2;++over){float g2=g*g,g3=g2*g,g4=g3*g;
            float S=(s[3]+g*s[2]+g2*s[1]+g3*s[0])*(1-g);
            float x=sat((in-k*S)/(1+k*g4));
            for(int j=0;j<4;++j){float v=(x-s[j])*g;x=v+s[j];s[j]=x+v;}out=x;
        }return out;
    }
};
struct Voice {
    bool active=false,held=false,pedal=false,used=false;int note=0,channel=1,age=0,control=0;
    float velocity=0,pitch=60,target=60,glideStep=0,drift=0,randomTarget=0,shPhase=0;
    uint32_t rng=1;Envelope amp,flight;Ladder filter[2];
    float phase[4][4]={},increment[4][4]={},left[4][4]={},right[4][4]={};int mip[4][4]={};
    float lastL=0,lastR=0;
};
class Engine {
public:
    const Tables& wt;
    const ImportAssets* imported=nullptr;
    float readOsc(int o,int bank,float pos,int mip,float phase)const{
        if(bank==12)return imported&&imported->tables[o]?imported->tables[o]->read(pos,std::min(10,mip+1),phase):0.f;
        return wt.read(bank,pos,mip,phase);
    }
    std::array<Voice,24> voices{};
    Values target=defaults(),smooth=defaults();float sr=48000,bpm=130;
    float wheel[16]={};bool sustain[16]={};int age=0;float anchor=60;bool anchorUsed=false;
    float lfoPhase=0,lfoRandom=0,driftSlew=.01f;uint32_t rng=0xabcdef;
    std::vector<float> delayL,delayR,chorusL,chorusR;int delayPos=0,chorusPos=0;
    float chorusPhase=0,delaySamples=12000,oldDelay=12000,delayCross=1,driveGain=1,master=.3f;
    float delayLow[2]={};int globalControl=0;
    int bankNow[4]={},bankOld[4]={};float bankMix[4]={1,1,1,1};
    Engine():wt(tables()){}
    void prepare(double rate){sr=(float)rate;delayL.assign((size_t)(sr*4)+8,0);delayR=delayL;chorusL.assign((size_t)(sr*.06)+8,0);chorusR=chorusL;driftSlew=1-std::exp(-1.f/(.003f*sr));reset();}
    void reset(){for(auto& v:voices)v=Voice{};std::fill(std::begin(wheel),std::end(wheel),0);std::fill(std::begin(sustain),std::end(sustain),false);std::fill(delayL.begin(),delayL.end(),0);std::fill(delayR.begin(),delayR.end(),0);std::fill(chorusL.begin(),chorusL.end(),0);std::fill(chorusR.begin(),chorusR.end(),0);anchorUsed=false;delayPos=chorusPos=0;delayLow[0]=delayLow[1]=0;smooth=target;globalControl=0;for(int o=0;o<4;o++){bankNow[o]=bankOld[o]=target[UseTable1+o]>.5f?12:(int)target[o*8+Bank];bankMix[o]=1;}}
    void set(const Values& p,double tempo){target=p;bpm=(float)std::max(20.,std::min(400.,tempo));}
    void noteOn(int channel,int note,float vel){
        int idx=-1;float best=1e9f;
        for(int i=0;i<16;i++)if(!voices[i].active){float score=voices[i].used?std::abs(voices[i].pitch-note):1000.f+i;if(score<best){best=score;idx=i;}}
        if(idx<0){int oldest=0;for(int i=1;i<16;i++)if(voices[i].age<voices[oldest].age)oldest=i;idx=oldest;
            int tail=16;for(int i=16;i<24;i++)if(!voices[i].active){tail=i;break;}voices[tail]=voices[idx];voices[tail].held=false;voices[tail].amp.off(.004f,sr);voices[tail].flight.off(.004f,sr);
        }
        auto& v=voices[idx];float start=v.used?v.pitch:(anchorUsed?anchor:(float)note);v=Voice{};v.active=v.held=v.used=true;v.note=note;v.channel=channel;v.velocity=std::sqrt(clamp(vel,0,1));v.age=++age;v.target=(float)note;
        v.pitch=target[GlideOn]>.5f?start:(float)note;v.glideStep=(v.target-v.pitch)/std::max(1.f,target[GlideTime]*sr);
        v.rng=0x9e3779b9u^(uint32_t)(v.age*747796405u+note*2891336453u+channel*211);if(!v.rng)v.rng=1;
        v.shPhase=random01(v.rng);v.randomTarget=random01(v.rng)*2-1;v.amp.on();v.flight.on();
        for(int o=0;o<4;o++)for(int u=0;u<4;u++)v.phase[o][u]=random01(v.rng);
        anchor=(float)note;anchorUsed=true;
    }
    void release(Voice& v){v.held=false;v.pedal=false;v.amp.off(target[AmpR],sr);v.flight.off(target[FlightR],sr);}
    void noteOff(int ch,int note){for(int i=0;i<16;i++){auto& v=voices[i];if(v.active&&v.channel==ch&&v.note==note&&v.held){v.held=false;if(sustain[ch-1])v.pedal=true;else release(v);}}}
    void pedal(int ch,bool down){sustain[ch-1]=down;if(!down)for(auto& v:voices)if(v.active&&v.channel==ch&&v.pedal)release(v);}
    void allNotesOff(int ch){for(auto& v:voices)if(v.active&&(ch==0||v.channel==ch))release(v);}
    int activeCount()const{int n=0;for(int i=0;i<16;i++)n+=voices[i].active;return n;}
    void tick(float& L,float& R){
        if((globalControl++&15)==0){float blend=1-std::exp(-16.f/(.015f*sr));
            for(int i=0;i<Count;i++)smooth[i]+=blend*(target[i]-smooth[i]);
            driveGain=std::pow(10.f,smooth[Drive]/20);master=std::pow(10.f,smooth[Output]/20);
            for(int o=0;o<4;o++){int b=target[UseTable1+o]>.5f?12:(int)target[o*8+Bank];if(b!=bankNow[o]){bankOld[o]=bankNow[o];bankNow[o]=b;bankMix[o]=0;}}
            static const float beats[]={.25f,.5f,1,1.5f,2};float wanted=clamp(sr*60/bpm*beats[(int)target[DelayDivision]],1,(float)delayL.size()-4);
            if(std::abs(wanted-delaySamples)>1&&delayCross>=1){oldDelay=delaySamples;delaySamples=wanted;delayCross=0;}
        }
        for(auto& m:bankMix)m=std::min(1.f,m+1/(.015f*sr));
        float rate=target[LfoSync]>.5f?bpm/60*.25f*std::pow(2.f,std::round(target[LfoRate]*.4f)):smooth[LfoRate];
        lfoPhase+=rate/sr;if(lfoPhase>=1){lfoPhase-=1;lfoRandom=random01(rng)*2-1;}
        float lfo=0;switch((int)target[LfoShape]){case 0:lfo=std::sin(2*pi*lfoPhase);break;case 1:lfo=1-4*std::abs(lfoPhase-.5f);break;case 2:lfo=2*lfoPhase-1;break;case 3:lfo=lfoRandom;break;}
        lfo*=smooth[LfoDepth];int dest=(int)target[LfoTarget];L=R=0;
        for(auto& v:voices){if(!v.active)continue;
            float amp=v.amp.tick(smooth[AmpA],smooth[AmpD],smooth[AmpS],sr);
            float env=v.flight.tick(smooth[FlightA],smooth[FlightD],smooth[FlightS],sr);
            if(v.amp.stage==0){v.active=false;continue;}
            if(target[GlideOn]<.5f)v.pitch=v.target;
            else if(std::abs(v.target-v.pitch)<=std::abs(v.glideStep))v.pitch=v.target;else v.pitch+=v.glideStep;
            v.shPhase+=smooth[DriftRate]/sr;if(v.shPhase>=1){v.shPhase-=1;v.randomTarget=random01(v.rng)*2-1;}
            v.drift+=driftSlew*(v.randomTarget-v.drift);
            if((v.control++&15)==0){
                float pitch=v.pitch+wheel[v.channel-1]*smooth[BendRange]+(target[GlideOn]>.5f?v.drift*smooth[DriftRange]*env*.01f:0)+(dest==3?lfo:0);
                float cutoff=smooth[Cutoff]*std::pow(2.f,smooth[FilterEnv]*env+(dest==2?lfo*4:0));
                for(auto& f:v.filter)f.set(clamp(cutoff,25,20000),smooth[Resonance],sr);
                for(int o=0;o<4;o++){int b=o*8,uCount=(int)target[b+Unison];float hz=440.f*std::pow(2.f,(pitch-69+smooth[Tune1+o])/12+target[b+Octave]);
                    for(int u=0;u<uCount;u++){float spread=uCount==1?0:(u/(float)(uCount-1)*2-1);float freq=hz*std::pow(2.f,spread*smooth[b+Detune]/1200);
                        v.increment[o][u]=std::min(.49f,freq/sr);float allowed=sr*.45f/std::max(1.f,freq);int mip=0;while(mip<9&&(511>>mip)>allowed)++mip;v.mip[o][u]=mip;
                        float pan=clamp(smooth[b+Pan]+spread*.35f,-1,1);float g=smooth[b+Level]/std::sqrt((float)uCount);v.left[o][u]=std::sqrt((1-pan)*.5f)*g;v.right[o][u]=std::sqrt((1+pan)*.5f)*g;
                    }
                }
            }
            float a=0,b=0;
            for(int o=0;o<4;o++){int p=o*8;if(smooth[p+On]<.0001f)continue;int unison=(int)target[p+Unison],bank=bankNow[o];float frame=smooth[p+Position]+(dest==1?lfo*.5f:0);
                for(int u=0;u<unison;u++){float& ph=v.phase[o][u];float x=readOsc(o,bank,frame,v.mip[o][u],ph);if(bankMix[o]<1)x=x*bankMix[o]+readOsc(o,bankOld[o],frame,v.mip[o][u],ph)*(1-bankMix[o]);x*=smooth[p+On];ph+=v.increment[o][u];if(ph>=1)ph-=1;a+=x*v.left[o][u];b+=x*v.right[o][u];}
            }
            // Fixed headroom preserves oscillator balance and velocity across patches.
            float gain=amp*v.velocity*.5f,mix=smooth[FilterMix];L+=(v.filter[0].tick(a*driveGain)*mix+a*(1-mix))*gain;R+=(v.filter[1].tick(b*driveGain)*mix+b*(1-mix))*gain;
        }
        // Chorus is fed even at zero mix, so enabling it never starts with an empty buffer.
        chorusL[chorusPos]=L;chorusR[chorusPos]=R;chorusPhase+=.22f/sr;if(chorusPhase>=1)chorusPhase-=1;
        float cL=readDelay(chorusL,chorusPos,sr*(.014f+.004f*std::sin(2*pi*chorusPhase)));
        float cR=readDelay(chorusR,chorusPos,sr*(.017f+.004f*std::cos(2*pi*chorusPhase)));
        float cm=smooth[Chorus]*.5f;L=L*(1-cm)+cL*cm;R=R*(1-cm)+cR*cm;if(++chorusPos>=(int)chorusL.size())chorusPos=0;
        float dl=readDelay(delayL,delayPos,delaySamples),dr=readDelay(delayR,delayPos,delaySamples);
        if(delayCross<1){dl=dl*delayCross+readDelay(delayL,delayPos,oldDelay)*(1-delayCross);dr=dr*delayCross+readDelay(delayR,delayPos,oldDelay)*(1-delayCross);delayCross=std::min(1.f,delayCross+1/(.025f*sr));}
        delayLow[0]+=.2f*(dl-delayLow[0]);delayLow[1]+=.2f*(dr-delayLow[1]);
        delayL[delayPos]=L+sat(delayLow[1])*smooth[DelayFeedback];delayR[delayPos]=R+sat(delayLow[0])*smooth[DelayFeedback];
        L=(L+dl*smooth[DelayMix]) *master;R=(R+dr*smooth[DelayMix])*master;if(++delayPos>=(int)delayL.size())delayPos=0;
    }
    static float readDelay(const std::vector<float>& a,int pos,float d){float idx=pos-d;while(idx<0)idx+=(float)a.size();int i=(int)idx;float f=idx-i;return a[i]*(1-f)+a[(i+1)%(int)a.size()]*f;}
};
}
