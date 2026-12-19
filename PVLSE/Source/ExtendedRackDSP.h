#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <cmath>

// PVLSE interpretations of the MIDI, FM and audio modules. All buffers are
// owned by the instance and allocated during playback preparation.
class ExtendedRackDSP {
    using Buffer=juce::AudioBuffer<float>;
    using Midi=juce::MidiBuffer;
    using Msg=juce::MidiMessage;
    static constexpr double tau=6.283185307179586;
    double rate=48000,phase=0,countdown=0,gateOff=0;
    int numHeld=0,step=0,arpKey=-1,arpChan=1,write=0;
    std::array<std::array<unsigned char,128>,16> held{};
    std::array<std::array<std::array<int,7>,128>,16> chordNotes{};
    std::array<std::array<int,128>,16> references{};
    struct Voice {int key=-1,chan=0;float velocity=0,pan=0,filter=0;bool releasing=false;std::array<double,4> phase{},env{};double age=0;};
    std::array<Voice,32> voices{};
    unsigned stamp=0;
    Buffer ring;Midi events;
    std::array<std::array<float,16>,2> z{};
    std::array<std::array<float,3>,2> bands{};
    float envFast=0,envSlow=0;double boomA=0,boomB=0;
    static double bounded(double x,double low,double high){return std::clamp(x,low,high);}
    static float soft(float x){return std::tanh(x);}
    static double waveform(double turns,int shape){
        turns-=std::floor(turns);
        if(shape==0)return std::sin(tau*turns);
        if(shape==1||shape==2)return (std::sin(tau*turns)+.32*std::sin(3*tau*turns))*.85;
        if(shape<8)return 1.-4.*std::abs(turns-.5);
        if(shape<16)return std::tanh(3*std::sin(tau*turns));
        return 2*turns-1;
    }
    float tap(int ch,double delay)const{
        const int n=ring.getNumSamples();double t=write-bounded(delay,1,n-2);if(t<0)t+=n;
        int i=int(t);float mix=float(t-i);auto* p=ring.getReadPointer(ch);return p[i]+(p[(i+1)%n]-p[i])*mix;
    }
public:
    void prepare(double sr,int length,bool needsDelay){
        rate=sr;events.ensureSize(65536);if(needsDelay)ring.setSize(2,std::max(length+4,int(sr*3)+4));reset();
    }
    void reset(){held={};references={};voices={};for(auto& channel:chordNotes)for(auto& n:channel)n.fill(-1);events.clear();
        phase=countdown=gateOff=0;numHeld=step=write=0;arpKey=-1;ring.clear();z={};bands={};envFast=envSlow=0;boomA=boomB=0;stamp=0;}
    template<class Get>void chord(Midi& midi,Get get){
        int shift[7]{};float strength[7]{1};
        for(int i=1;i<=6;++i){shift[i]=int(std::round(get("Shift"+juce::String(i),0)));strength[i]=get("Velocity"+juce::String(i),1);}
        events.clear();
        for(auto e:midi){
            auto m=e.getMessage();int ch=m.getChannel()-1;
            if(ch<0){events.addEvent(m,e.samplePosition);continue;}
            if(m.isNoteOn()||m.isNoteOff()){
                auto& row=chordNotes[ch][m.getNoteNumber()];
                // Retrigger the same input key cleanly before replacing its mapping.
                for(auto& note:row)if(note>=0){if(--references[ch][note]==0)events.addEvent(Msg::noteOff(ch+1,note),e.samplePosition);note=-1;}
                if(m.isNoteOn())for(int i=0;i<7;++i){
                    int k=m.getNoteNumber()+shift[i];if((i&&shift[i]==0)||k<0||k>127||std::find(row.begin(),row.end(),k)!=row.end())continue;
                    row[i]=k;if(references[ch][k]++==0)events.addEvent(Msg::noteOn(ch+1,k,float(bounded(m.getFloatVelocity()*strength[i],1./127,1))),e.samplePosition);
                }
            }else{if(m.isAllNotesOff()||m.isAllSoundOff()){references[ch].fill(0);for(auto& n:chordNotes[ch])n.fill(-1);}events.addEvent(m,e.samplePosition);}
        }midi.swapWith(events);
    }
    template<class Get>void arp(Midi& midi,int length,double bpm,Get get){
        const double beats[]={.0625,.083333,.125,1./6,.1875,1./3,.25,.375,.5,.75,1,1.5,2,3,4};
        double interval=std::max(1.,get("SyncState",1)>.5?rate*60./bpm*beats[int(bounded(get("SyncedRate",6),0,14))]:rate*.001*get("FreeRate",125));
        double gate=bounded(get("Gate",100)*.01,.01,2.);int pattern=int(get("Mode",0));
        auto it=midi.begin();events.clear();
        auto off=[&](int i){if(arpKey>=0)events.addEvent(Msg::noteOff(arpChan,arpKey),i);arpKey=-1;};
        for(int i=0;i<length;++i){
            while(it!=midi.end()&&(*it).samplePosition<=i){
                auto m=(*it).getMessage();++it;int c=m.getChannel()-1;
                if(c>=0&&(m.isNoteOn()||m.isNoteOff())){auto& v=held[c][m.getNoteNumber()];numHeld+=int(m.isNoteOn())-int(v>0);v=m.isNoteOn()?m.getVelocity():0;}
                else{if(c>=0&&(m.isAllNotesOff()||m.isAllSoundOff())){for(auto v:held[c])numHeld-=int(v>0);held[c].fill(0);off(i);}events.addEvent(m,i);}
            }
            if(arpKey>=0&&--gateOff<=0)off(i);
            if(numHeld==0){countdown=0;step=0;continue;}if(--countdown>0)continue;
            int keys[128*16],n=0;for(int k=0;k<128;++k)for(int c=0;c<16;++c)if(held[c][k])keys[n++]=c*128+k;
            if(!n){step=0;countdown=1;continue;}
            int j=step%n;
            if(pattern%4==1)j=n-1-j;
            else if(pattern%4==2&&n>1){int q=step%(2*n-2);j=q<n?q:2*n-2-q;}
            else if(pattern%4==3)j=(step*7+step/n)%n;
            int id=keys[j];off(i);arpChan=id/128+1;arpKey=id%128;
            events.addEvent(Msg::noteOn(arpChan,arpKey,held[arpChan-1][arpKey]),i);++step;countdown+=interval;gateOff=std::min(interval,interval*gate);
        }midi.swapWith(events);
    }
    template<class Get>void fm(Buffer& audio,Midi& midi,Get get){
        struct Osc{double mul,volume,attack,decay,sustain,release,vel,frequency;int shape;bool fixed,pitch;};std::array<Osc,4> os;
        for(int k=0;k<4;++k){auto p="Operator."+juce::String(k)+"/";auto g=[&](const char* n,float def){return get(p+n,def);};
            double coarse=g("Tune/Coarse",1)+g("Tune/CoarseOffset",0);
            os[k]={std::max(.5,coarse)+.001*g("Tune/Fine",0),g("IsOn",1)>.5?g("Volume",k==3?.65f:.15f):0.,
                std::max(.0001,.001*g("Envelope/AttackTime",1)),std::exp(-6.9/(rate*std::max(.001,.001*g("Envelope/DecayTime",250)))),
                g("Envelope/SustainLevel",.1f),std::exp(-6.9/(rate*std::max(.002,.001*g("Envelope/ReleaseTime",80)))),
                .01*g("VelScale",75),g("Tune/FixedFrequency",100),int(g("WaveForm",0)),g("Tune/FixedFrequencyOn",0)>.5,g("PitchEnvOn",0)>.5};
        }
        const double transpose=get("Globals/Transpose",0),out=get("Globals/Volume",.6f),cut=get("Filter/Frequency",8000);
        const bool filter=get("Filter/OnOff",1)>.5, pitch=get("PitchEnv/PitchEnvOn",0)>.5;
        const double pStart=get("PitchEnv/PitchEnv/DecayLevel",0),pEnd=get("PitchEnv/PitchEnv/SustainLevel",0);
        const double pTime=std::max(.001,.001*get("PitchEnv/PitchEnv/DecayTime",8)),stereo=bounded(get("Globals/PanoramaRndScale",25)/100.,0,1);
        const int algorithm=int(get("Globals/Algorithm",4));const double filterEnv=bounded(get("Filter/EnvelopeAmount",0)*.01,0,1);
        std::array<double,128> noteHz{};for(int k=0;k<128;++k)noteHz[k]=440.*std::exp2((k-69+transpose)/12.);
        auto it=midi.begin();audio.clear();
        for(int i=0;i<audio.getNumSamples();++i){
            while(it!=midi.end()&&(*it).samplePosition<=i){auto m=(*it).getMessage();++it;
                if(m.isNoteOn()){
                    auto found=std::find_if(voices.begin(),voices.end(),[](auto& v){return v.key<0;});
                    auto& v=found==voices.end()?*std::max_element(voices.begin(),voices.end(),[](auto& a,auto& b){return a.age<b.age;}):*found;
                    v=Voice{};v.key=m.getNoteNumber();v.chan=m.getChannel();v.velocity=m.getFloatVelocity();v.pan=float(stereo*((++stamp*2654435761u>>16)/32767.5-1));
                }else if(m.isNoteOff()){for(auto& v:voices)if(v.key==m.getNoteNumber()&&v.chan==m.getChannel())v.releasing=true;}
                else if(m.isAllNotesOff()||m.isAllSoundOff()){for(auto& v:voices)if(v.chan==m.getChannel()){if(m.isAllSoundOff())v.key=-1;else v.releasing=true;}}
            }
            for(auto& v:voices)if(v.key>=0){double sample[4],maxEnv=0;
                const double bend=pitch?std::exp2((pEnd+(pStart-pEnd)*std::exp(-v.age*5/pTime))/12.):1.;
                for(int k=0;k<4;++k){auto& o=os[k];auto& env=v.env[k];if(v.releasing)env*=o.release;else if(v.age<o.attack)env=std::min(1.,env+1./(rate*o.attack));else env=o.sustain+(env-o.sustain)*o.decay;
                    maxEnv=std::max(maxEnv,env);double hz=o.fixed?o.frequency:noteHz[v.key]*o.mul*(o.pitch?bend:1.);
                    double mod=k==0||algorithm>=10?0:sample[k-1]*((algorithm==4&&k==2)?0.:2.);
                    sample[k]=o.volume*env*((1-o.vel)+o.vel*v.velocity)*waveform(v.phase[k]+mod,o.shape);
                    v.phase[k]+=bounded(hz,0,rate*.48)/rate;v.phase[k]-=std::floor(v.phase[k]);
                }
                double y=algorithm>=10?sample[0]+sample[1]+sample[2]+sample[3]:algorithm==4?sample[1]+sample[3]:sample[3]+.15*sample[1];
                y*=out*2.7;
                if(filter){float a=float(1-std::exp(-tau*bounded(cut*(1.+3.*filterEnv*std::exp(-v.age*18)),40,rate*.46)/rate));v.filter+=a*(float(y)-v.filter);y=v.filter;}
                audio.addSample(0,i,float(y*(1.-.6*v.pan)));audio.addSample(1,i,float(y*(1.+.6*v.pan)));
                v.age+=1./rate;if(v.releasing&&maxEnv<.00012)v.key=-1;
            }
        }midi.clear();
    }
    template<class Get>void fx(const juce::String& type,Buffer& a,double bpm,Get get){
        const int n=a.getNumSamples();const bool amp=type=="Amp",mod=type=="PhaserNew",shift=type=="Shifter",delay=type=="Delay",multi=type=="MultibandDynamics";
        const double mix=bounded(get(shift?"Global_DryWet":"DryWet",1),0,1);
        if(mix<=0&&!delay)return;
        double drive=get("Gain",5)*.8+1,ampOut=.15*get("Volume",5);
        auto coeff=[&](double hz){return 1.-std::exp(-tau*bounded(hz,1,rate*.47)/rate);};
        double bass=get("Bass",5)/5.,mid=get("Middle",5)/5.,hi=get("Treble",5)/5.,presence=get("Presence",5)/5.;
        double speed=get("Modulation_Frequency",.2),depth=get("Modulation_Amount",.25),feedback=bounded(get("Feedback",.3),-.95,.95);
        int mode=int(get("Mode",1));double baseMs=1000*get(mode==2?"DoublerDelayTime":"FlangerDelayTime",.003f);
        double shiftRatio=std::exp2((get("Pitch_Coarse",0)+get("Pitch_Fine",0))/12.),window=rate*bounded(get("Pitch_WindowSize",.06),.015,.15);
        double freq=get("ModBasedShifting_RingMod_Coarse",120),freqShift=get("ModBasedShifting_FShift_Coarse",50);int shiftMode=int(get("Global_ShifterMode",0));
        double delayS=get("DelayLine_SyncL",1)>.5?(60./bpm*.25*std::max(1.,double(get("DelayLine_SyncedSixteenthL",3))+1)):get("DelayLine_TimeL",.375);
        bool ping=get("DelayLine_PingPong",1)>.5;
        double multGain=std::pow(10.,get("OutputGain",0)*.05),lowCoef=coeff(get("SplitLowMid",120)),hiCoef=coeff(get("SplitMidHigh",2500));
        double ig[3],bg[3],below[3],above[3],br[3],ar[3],att[3],rel[3];
        if(multi)for(int k=0;k<3;++k){juce::String s=k==0?"Low":k==1?"Mid":"High";ig[k]=std::pow(10.,get("InputGain"+s,0)*.05);bg[k]=std::pow(10.,get("Gain"+s,0)*.05);
            below[k]=std::pow(10.,get("BelowThreshold"+s,-60)*.05);above[k]=std::pow(10.,get("AboveThreshold"+s,0)*.05);br[k]=get("BelowRatio"+s,0);ar[k]=get("AboveRatio"+s,0);
            att[k]=std::exp(-1./(rate*std::max(.0001,.001*get("Attack"+s,5))));rel[k]=std::exp(-1./(rate*std::max(.001,.001*get("Release"+s,80))));}
        double boom=get("BoomAmount",.1f),hz=get("BoomFrequency",70),damp=std::exp(-1./(rate*(.024+.22*get("BoomDecay",.2f))));
        double pole=2*damp*std::cos(tau*hz/rate),r2=damp*damp,trim=get("InputTrim",1),trimOut=get("OutputGain",1);
        double transient=get("TransientShaping",0),dist=1+3*get("DriveAmount",.1f)+2*get("CrunchAmount",0);
        double fast=coeff(120),slow=coeff(5),boomGain=boom*2*(1-damp)*std::sin(tau*hz/rate)*2.4;
        for(int i=0;i<n;++i){float l=a.getSample(0,i),r=a.getSample(1,i);float wet[2]{l,r};
            if(amp){for(int c=0;c<2;++c){float x=wet[c];z[c][0]+=.032f*(x-z[c][0]);z[c][1]+=.31f*(x-z[c][1]);float shaped=float(z[c][0]*bass+(z[c][1]-z[c][0])*mid+(x-z[c][1])*hi);wet[c]=soft(float(drive*shaped))*float(ampOut*(.85+.15*presence));}}
            else if(mod||shift||delay){
                for(int c=0;c<2;++c){double ph=phase+(c?.25:0);ph-=std::floor(ph);
                    if(mod){
                        double lfo=std::sin(tau*ph);
                        if(mode==0){double hz0=bounded(getCenter*(1+depth*lfo),25,rate*.45);float k=float((1.-tau*hz0/rate)/(1.+tau*hz0/rate));float x=wet[c]+float(feedback)*z[c][10];for(int j=0;j<6;++j){float y=z[c][j]-k*x;z[c][j]=x+k*y;x=y;}wet[c]=z[c][10]=x;}
                        else wet[c]=tap(c,rate*.001*baseMs*(1+.7*depth*lfo));
                    }else if(delay)wet[c]=tap(c,rate*delayS);
                    else if(shiftMode==0){double p2=std::fmod(ph+.5,1.);double w=.5-.5*std::cos(tau*ph);wet[c]=float(w*tap(c,4+ph*window)+(1-w)*tap(c,4+p2*window));}
                    else wet[c]*=float(std::cos(tau*ph));
                }
                ring.setSample(0,write,float(bounded(l+(shift?0:feedback)*(delay&&ping?wet[1]:wet[0]),-6,6)));
                ring.setSample(1,write,float(bounded(r+(shift?0:feedback)*(delay&&ping?wet[0]:wet[1]),-6,6)));write=(write+1)%ring.getNumSamples();
                phase+=mod?speed/rate:shift?(shiftMode==0?(1-shiftRatio)/window:(shiftMode==1?freqShift:freq)/rate):0;phase-=std::floor(phase);
            }else if(multi){for(int c=0;c<2;++c){float x=wet[c];z[c][0]+=float(lowCoef)*(x-z[c][0]);z[c][1]+=float(hiCoef)*(x-z[c][1]);
                    double a3[]={z[c][0],z[c][1]-z[c][0],x-z[c][1]};double sum=0;
                    for(int k=0;k<3;++k){double signal=a3[k]*ig[k],mag=std::abs(signal);float& env=bands[c][k];auto co=mag>env?att[k]:rel[k];env=float(mag+co*(env-mag));
                        double g=1;if(env<below[k]&&br[k]!=0)g=std::pow(bounded(env/below[k],.001,1),bounded(-br[k],-1.,4.));else if(env>above[k]&&ar[k]!=0)g=std::pow(env/above[k],bounded(ar[k],-1.,1.));sum+=signal*bg[k]*g;
                    }wet[c]=float(sum*multGain);}}
            else{double mag=std::max(std::abs(l),std::abs(r));envFast+=float(fast*(mag-envFast));envSlow+=float(slow*(mag-envSlow));double boost=bounded(1.+transient*(envFast-envSlow)/(envSlow+.03),.2,3.);
                double reson=pole*boomA-r2*boomB+.5*(l+r);boomB=boomA;boomA=reson;
                for(int c=0;c<2;++c)wet[c]=float(trimOut*(soft(float(trim*dist*boost*wet[c]))+boomGain*reson));}
            a.setSample(0,i,float(l+mix*(wet[0]-l)));a.setSample(1,i,float(r+mix*(wet[1]-r)));
        }
    }
    double getCenter=800;
};
