#pragma once
#include <array>
#include <vector>
#include <cmath>
#include <algorithm>
#include <cstdint>
#include "Effects.h"
#include "Scales.h"
namespace pae {
constexpr double pi=3.14159265358979323846;
template<class T> T clamp(T x,T a,T b){return std::max(a,std::min(b,x));}
inline float sat(float x){x=clamp(x,-3.f,3.f);return x*(27.f+x*x)/(27.f+9.f*x*x);}
inline float db(float v){return std::pow(10.f,v/20.f);}
inline float blep(float t,float d){if(t<d){t/=d;return t+t-t*t-1;}if(t>1-d){t=(t-1)/d;return t*t+t+t+1;}return 0;}
inline uint32_t hash(uint32_t x){x^=x>>16;x*=0x7feb352d;x^=x>>15;x*=0x846ca68b;return x^(x>>16);}
struct Step{int note=36,gate=1,accent=0,slide=0,repeat=1,probability=100;float cutoff=-1,decay=-1,drive=-1;bool scaleGenerated=false;};
using Pattern=std::array<Step,64>;
struct Params{
 float pitchBend=0;float cutoff=420,resonance=.63f,env=3.5f,decay=.22f,accent=.65f,accDecay=.16f,accSweep=.65f,attack=.0008f,release=.012f,slide=.06f;
 float intensity=.20f,drive=.18f,body=.0f,output=-9,wave=0,pulse=.5f,retro=.15f,oscB=0,detune=9,width=.5f,tuneB=0;
 int model=0,voices=1,phaseReset=0,mode=0,length=16,pattern=0,direction=0,root=0,rate=2,quality=1;
 float swing=0,gate=.6f,bpm=130,lowDrive=.2f,midDrive=.3f,highDrive=.15f,character=.3f,distMix=.7f,loCross=240,hiCross=2600;
 float lowGain=0,midGain=0,highGain=0,delayMix=.12f,delayTime=3,delayFeedback=.3f,delayLow=180,delayHigh=5600,delayWidth=1,duck=.1f;
 float lfoRate[2]={2,3},lfoDepth[2]={0,0},lfoPhase[2]={0,0};int lfoShape[2]={0,1},lfoDest[2]={0,0};
 int delaySync=1,lfoSync[2]={1,1},autoGain=1,solo=0,reducedMotion=0,repeatMode=0;
 float intDrive=.8f,intRes=.18f,intEnv=1.5f,intChar=.6f,lowMono=100;
 float genDensity=.82f,genAccent=.3f,genSlide=.25f;int genScale=0,genRoot=0,genRange=12;
 int distBypass=0,scaleEnabled=1,scaleMask=0; int bandType[3]={0,0,0};
 float bandBias[3]={0,0,0},bandShape[3]={.5f,.5f,.5f};
 int delayMode=1;float delayMod=0,delayColour=0;
 float reverbMix=0,reverbDecay=2.5f,reverbSize=.55f,reverbPredelay=.02f,reverbDamping=.55f,reverbLow=180,reverbHigh=8500,reverbWidth=1,reverbDuck=.3f,reverbMod=.15f,reverbDiffusion=.7f,reverbEarly=.4f;
 int engineMode=0,accentLength=0,slideLength=0,timbreLength=0;
 float preDrive=.18f,postDrive=.18f,feedback=0,envCurve=1,slideCurve=1,envMemory=0;
 int morphEnabled=0,morphNotes=1,morphAccent=1,morphSlide=1,morphTimbre=1;
 float morphAmount=0;
 uint32_t seed=303;
};
inline int sequencePitch(const Params& p,const Step& step,int keyTranspose=0){
 const int midi=clamp(step.note+p.root+keyTranspose,0,127);
 return step.scaleGenerated && p.scaleEnabled
     ? nearestScaleNote(midi,p.genRoot,resolvedScaleMask(p.scaleMask,p.genScale)) : midi;
}
struct Ladder{
 float s[4]={},fbHp=0;
 void clear(){for(auto& v:s)v=0;fbHp=0;}
 float run(float x,float g,float r,int model){
  float G=g/(1+g);
  float feedback=clamp(r,0.f,.995f)*(model?3.92f:4.18f);
  float gg[4]={G,G,G,G};if(!model){gg[1]=g*.76f/(1+g*.76f);gg[2]=g*1.12f/(1+g*1.12f);gg[3]=g*.88f/(1+g*.88f);}
  float a=x;
  for(int it=0;it<3;++it){float y=a;for(int j=0;j<4;++j)y=s[j]+gg[j]*(sat(y)-s[j]);a=.55f*a+.45f*(x-feedback*y);}
  float y=a;for(int j=0;j<4;++j){float z=sat(y);if(!model&&j==1)z=sat(y+.09f)-sat(.09f);float v=(z-s[j])*gg[j];y=v+s[j];s[j]=clamp(y+v,-5.f,5.f);}
  return y*(1+1.6f*r);
 }
};
// Separate modern filter: bounded nonlinear feedback and per-stage asymmetry.
// This is a designed instrument model, not a component-accurate 303 emulation.
struct ModernFilter{
 Ladder core;float feedbackState=0,feedbackDC=0;
 void clear(){core.clear();feedbackState=feedbackDC=0;}
 float run(float x,float g,float resonance,float amount,int model,float fs){
  feedbackDC+=(1-std::exp(-float(2*pi)*35/fs))*(feedbackState-feedbackDC);
  float loop=sat((feedbackState-feedbackDC)*(1+amount*3));
  float input=sat(x+amount*.65f*loop);
  float y=core.run(input,g,resonance,model);
  feedbackState=sat(y*.7f);
  return y/(1+amount*.35f);
 }
};
struct BandState{float lo[2]={},hi[2]={},env[3]={},dryPower[3]={},wetPower[3]={},dcIn=0,dcOut=0;};
struct Engine{
 FdnReverb reverb;float smoothDelay=0,delayEnvelope=0;
 double sr=48000;int os=2,firLen=129,latency=32,ringPos=0,delayPos=0;float env=0,amp=0,acc=0,vel=1,pitch=36,targetPitch=36;
 bool held=false,slideActive=false,wasPlaying=false;int activeStep=-1,lastRatchet=0;int64_t serial=-1;double seqStart=0,noteOffBeat=0;uint64_t samples=0;
 float phase[7][2]={},delayLP[2]={},delayHP[2]={},dcX[2]={},dcY[2]={},monoSide=0;
 double lfoFree[2]={};
 float bandEnergy[3]={},meter=0,accentMeter=0,slideMeter=0,anger=0;
 float smoothCutoff=420,smoothRes=.63f,smoothIntensity=.2f,smoothDrive=.18f,smoothEnv=3.5f,smoothOutput=.355f;
 ModernFilter modernFilters[2];float smoothPre=.18f,smoothPost=.18f,smoothFeedback=0;
 Ladder filters[2];BandState band[2];std::array<float,257> coeff{};float fir[2][257]={};float fracOld[2]={};
 std::vector<float> delay[2],capture[2],previous[2];int capPos=0,prevLen=0,repeatPos=0;Step current{};Params p;
 void configureVoice(double fs,int factor){sr=fs;os=factor;firLen=os==1?33:os*32+1;latency=16; // linear-phase decimator, integer base-rate delay
  coeff.fill(0);if(os==1)coeff[16]=1;else{double sum=0;for(int i=0;i<firLen;++i){double k=i-(firLen-1)*.5,c=.46/os;double v=k==0?2*c:std::sin(2*pi*c*k)/(pi*k);v*=.42-.5*std::cos(2*pi*i/(firLen-1))+.08*std::cos(4*pi*i/(firLen-1));coeff[i]=float(v);sum+=v;}for(int i=0;i<firLen;++i)coeff[i]/=float(sum);}
 }
 void prepare(double fs,int factor=2){configureVoice(fs,factor);reverb.prepare(fs);
  for(int c=0;c<2;++c){delay[c].assign(size_t(sr*5)+8,0);capture[c].assign(size_t(sr*2),0);previous[c].assign(size_t(sr*2),0);}reset();
 }
 void reset(){reverb.reset();smoothDelay=0;delayEnvelope=0;env=amp=acc=0;held=false;serial=-1;activeStep=-1;wasPlaying=false;samples=0;delayPos=ringPos=capPos=prevLen=repeatPos=0;
  for(int c=0;c<2;++c){filters[c].clear();modernFilters[c].clear();band[c]=BandState{};std::fill(std::begin(fir[c]),std::end(fir[c]),0);std::fill(delay[c].begin(),delay[c].end(),0);delayLP[c]=delayHP[c]=dcX[c]=dcY[c]=0;}
  for(int i=0;i<7;++i)for(int c=0;c<2;++c)phase[i][c]=float(hash(i*117+c*39)%65536)/65536;pitch=targetPitch=36;monoSide=0;
 }
 void noteOn(int note,float velocity,bool glide=false){
 if(p.engineMode){bool priorHeld=held;float previousEnv=env;targetPitch=float(note);vel=velocity;held=true;slideActive=glide;
  if(!glide){pitch=targetPitch;env=clamp(1.f-p.envMemory*.45f*previousEnv*(priorHeld?1.f:.5f),.25f,1.f);if(p.phaseReset)for(auto& v:phase)v[0]=v[1]=0;}
  // Accents retrigger independently of legato; unaccented notes retain the tail.
  if(velocity>.75f){acc=clamp(acc*.25f+1.f,0.f,1.25f);accentMeter=1;}
  if(glide)slideMeter=1;return;
 }
 targetPitch=float(note);vel=velocity;held=true;slideActive=glide;if(!glide){pitch=targetPitch;env=1;acc=velocity>.75f?1.f:0.f;accentMeter=acc;if(p.phaseReset)for(auto& v:phase)v[0]=v[1]=0;}else slideMeter=1;}
 void noteOff(){held=false;}
 float lfo(int i,double beat){double rawPhase=p.lfoSync[i]?beat/std::pow(2.,p.lfoRate[i]-2):lfoFree[i];rawPhase+=p.lfoPhase[i];float ph=float(rawPhase-std::floor(rawPhase));lfoFree[i]+=std::pow(2.,p.lfoRate[i]-2)/sr;
  switch(p.lfoShape[i]){case 0:return std::sin(float(2*pi)*ph);case 1:return 1-4*std::abs(ph-.5f);case 2:return 2*ph-1;case 3:return ph<.5f?1:-1;case 4:return float(hash(uint32_t(std::floor(rawPhase))+p.seed+i)%65536)/32768-1;case 5:return -2*std::exp(-8*ph)+1;case 6:return 1-2*std::exp(-16*ph*ph);case 7:return std::fmod(ph*4,1)<.5f?1:-1;case 8:return 2*std::fmod(ph*4,1)-1;default:return 2*ph*ph-1;}
 }
 static double stepDuration(int rate){static const double r[]={1,.5,.25,.125,1./3,1./6};return r[clamp(rate,0,5)];}
 static int sequenceIndex(int64_t id,int n,int direction,uint32_t seed){
  int ix=int((id%n+n)%n);
  if(direction==1)return n-1-ix;
  if(direction==2){int span=std::max(1,2*n-2),j=int((id%span+span)%span);return j<n?j:span-j;}
  if(direction==3)return int(hash(uint32_t(id)^seed)%n);
  return ix;
 }
 void sequence(double beat,bool playing,const Pattern& pat,int transpose=0){
  if(!playing){if(wasPlaying)noteOff();wasPlaying=false;serial=-1;activeStep=-1;return;}
  double d=stepDuration(p.rate),pair=std::floor(beat/(2*d)),within=beat-pair*2*d,split=d*(1+p.swing);int64_t id=int64_t(pair)*2+(within>=split);double start=pair*2*d+(within>=split?split:0),dur=within>=split?2*d-split:split;
  if(!wasPlaying||id!=serial){bool contiguous=wasPlaying&&id==serial+1;bool glide=contiguous&&current.slide&&held;serial=id;wasPlaying=true;int n=clamp(p.length,1,64),ix=sequenceIndex(id,n,p.direction,p.seed);activeStep=ix;current=pat[ix];
   if(p.accentLength>0)current.accent=pat[sequenceIndex(id,clamp(p.accentLength,1,64),p.direction,p.seed)].accent;
   if(p.slideLength>0)current.slide=pat[sequenceIndex(id,clamp(p.slideLength,1,64),p.direction,p.seed)].slide;
   if(p.timbreLength>0){auto& lane=pat[sequenceIndex(id,clamp(p.timbreLength,1,64),p.direction,p.seed)];current.cutoff=lane.cutoff;current.decay=lane.decay;current.drive=lane.drive;}
   seqStart=start;lastRatchet=0;
   if(capPos>0){prevLen=capPos;for(int c=0;c<2;++c)capture[c].swap(previous[c]);capPos=0;repeatPos=0;}
   bool fire=current.gate!=0&&hash(uint32_t(id)^p.seed)%100<uint32_t(clamp(current.probability,0,100));
   if(fire){if(current.gate==2){if(!contiguous)noteOff();else if(p.engineMode&&current.accent){acc=clamp(acc*.25f+1.f,0.f,1.25f);accentMeter=1;}}else noteOn(sequencePitch(p,current,transpose),current.accent?.98f:.62f,glide);}else noteOff();
   noteOffBeat=start+dur*clamp(p.gate,.05f,.99f);int nextIx=sequenceIndex(id+1,n,p.direction,p.seed);
   bool nextTie=pat[nextIx].gate==2&&hash(uint32_t(id+1)^p.seed)%100<uint32_t(clamp(pat[nextIx].probability,0,100));
   if(current.slide||current.gate==2||nextTie)noteOffBeat=start+dur+.00001;
  }
  if(!p.repeatMode&&current.repeat>1&&current.gate==1){int rat=int((beat-start)/dur*current.repeat);if(rat>lastRatchet&&rat<current.repeat){lastRatchet=rat;noteOn(sequencePitch(p,current,transpose),current.accent?.98f:.62f,false);noteOffBeat=start+(rat+p.gate)*dur/current.repeat;}}
  if(beat>=noteOffBeat)noteOff();
 }
 float distort(float x,int c,float drive,float intensity){auto& b=band[c];float a=1-std::exp(-float(2*pi)*p.loCross/float(sr*os));float z=1-std::exp(-float(2*pi)*p.hiCross/float(sr*os));b.lo[0]+=a*(x-b.lo[0]);b.lo[1]+=a*(b.lo[0]-b.lo[1]);b.hi[0]+=z*(x-b.hi[0]);b.hi[1]+=z*(b.hi[0]-b.hi[1]);
  float v[3]={b.lo[1],b.hi[1]-b.lo[1],x-b.hi[1]},ds[3]={p.lowDrive,p.midDrive,p.highDrive},gs[3]={p.lowGain,p.midGain,p.highGain};float wet=0;
  for(int j=0;j<3;++j){float t=clamp(ds[j]+drive*.4f+intensity*p.intDrive*.65f,0.f,1.5f),gain=1+t*15,bias=.13f*clamp(p.character+intensity*p.intChar,0.f,1.f);gain*=.5f+p.bandShape[j];bias+=p.bandBias[j]*.6f;float sh=sat(v[j]*gain+bias)-sat(bias);float hard=clamp(v[j]*gain,-1.f,1.f);sh+=(hard-sh)*clamp((p.character+intensity*p.intChar)-.3f,0.f,.7f);
   if(p.bandType[j]!=0)sh=shapeSample(v[j],p.bandType[j],gain,p.bandBias[j],p.bandShape[j]);b.env[j]+=(std::abs(v[j])-b.env[j])*(std::abs(v[j])>b.env[j]?.002f:.00005f);sh/=std::sqrt(1+b.env[j]*drive*6);float coeff=1-std::exp(-1.f/float(sr*os*.1));b.dryPower[j]+=coeff*(v[j]*v[j]-b.dryPower[j]);b.wetPower[j]+=coeff*(sh*sh-b.wetPower[j]);if(p.autoGain){if(p.bandType[j]==0)sh/=std::sqrt(gain);else sh*=clamp(std::sqrt((b.dryPower[j]+1e-7f)/(b.wetPower[j]+1e-7f)),.08f,4.f);}sh*=db(gs[j]);if(!p.solo||p.solo==j+1)wet+=sh;if(c==0)bandEnergy[j]+=.001f*(std::abs(sh)-bandEnergy[j]);}
  return p.distBypass?x:p.solo?wet:x+(wet-x)*p.distMix;
 }
 std::array<float,2> renderVoice(double beat,float& outputMod){
  float sm=float(1-std::exp(-1/(sr*.004)));smoothCutoff+=sm*(p.cutoff-smoothCutoff);smoothRes+=sm*(p.resonance-smoothRes);smoothIntensity+=sm*(p.intensity-smoothIntensity);smoothDrive+=sm*(p.drive-smoothDrive);smoothEnv+=sm*(p.env-smoothEnv);smoothOutput+=sm*(db(p.output)-smoothOutput);
  float mod[8]={};for(int i=0;i<2;++i)mod[clamp(p.lfoDest[i],0,7)]+=lfo(i,beat)*p.lfoDepth[i];
  float I=clamp(smoothIntensity,0.f,1.f),cut=current.cutoff>=0&&p.mode!=2?current.cutoff:smoothCutoff,dec=current.decay>=0&&p.mode!=2?current.decay:p.decay,drv=current.drive>=0&&p.mode!=2?current.drive:smoothDrive;
  drv=clamp(drv+mod[2]*.5f,0.f,1.f);float res=clamp(smoothRes+I*p.intRes+mod[1]*.4f,0.f,.985f);float ed=smoothEnv+I*p.intEnv;
  env*=float(std::exp(-1/(sr*std::max(.015f,dec))));acc*=float(std::exp(-1/(sr*std::max(.015f,p.accDecay))));float ampTarget=held?1.f:0.f;amp+=(ampTarget-amp)*float(1-std::exp(-1/(sr*(held?std::max(.0003f,p.attack):std::max(.002f,p.release)))));
  float slideSeconds=p.slide;
  if(p.engineMode)slideSeconds*=std::pow(std::max(.1f,std::abs(targetPitch-pitch)/12.f),p.slideCurve-1.f);
  pitch+=(targetPitch-pitch)*float(1-std::exp(-1/(sr*(slideActive?std::max(.001f,slideSeconds):.0001))));
  float hz=clamp(cut*std::pow(2.f,ed*(p.engineMode?std::pow(std::max(0.f,env),p.envCurve):env)+acc*p.accent*p.accSweep*2+mod[0]*4),20.f,float(sr*.42));
  float freq=440*std::pow(2.f,(pitch-69+p.pitchBend+mod[4]*12)/12);int voices=clamp(p.voices,1,7);float filterG=std::tan(float(pi)*clamp(hz,15.f,float(sr*os*.19))/float(sr*os));float frame[2]={};
  if(p.engineMode){smoothPre+=sm*(p.preDrive-smoothPre);smoothPost+=sm*(p.postDrive-smoothPost);smoothFeedback+=sm*(p.feedback-smoothFeedback);}
  for(int k=0;k<os;++k){float raw[2]={};for(int v=0;v<voices;++v){float spread=voices>1?float(v)*2/(voices-1)-1:0;float drift=std::sin(float((samples*os+k)/(sr*os))*.9f+v)*p.retro*.8f;float f=freq*std::pow(2.f,(spread*p.detune+drift)/1200);float mix=0;
    for(int b=0;b<2;++b){float ff=f*(b?std::pow(2.f,p.tuneB/12):1),dt=clamp(ff/float(sr*os),.000001f,.45f);float ph=phase[v][b];float saw=2*ph-1-blep(ph,dt);float pw=clamp(p.pulse+mod[5]*.2f,.1f,.9f),pulse=(ph<pw?1.f:-1.f)+blep(ph,dt)-blep(std::fmod(ph+1-pw,1.f),dt);float wave=clamp(p.wave,0.f,1.f);mix+=(saw*(1-wave)+pulse*wave)*(b?p.oscB:1);phase[v][b]=std::fmod(ph+dt,1.f);}
    float norm=1/std::sqrt(float(voices)),pan=spread*p.width;raw[0]+=mix*norm*std::sqrt((1-pan)*.5f);raw[1]+=mix*norm*std::sqrt((1+pan)*.5f);
   }
   for(int c=0;c<2;++c){float pre=sat(raw[c]*(1+(p.engineMode?smoothPre:drv)*4))*.65f;
    float y=p.engineMode?modernFilters[c].run(pre,filterG,res,smoothFeedback,p.model,float(sr*os)):filters[c].run(pre,filterG,res,p.model);y+=p.body*.23f*std::sin(float(2*pi)*phase[0][0]);y*=amp*(.32f+.68f*vel)*(1+acc*p.accent*.8f);y=distort(y,c,p.engineMode?(current.drive>=0&&p.mode!=2?current.drive:smoothPost):drv,I);fir[c][ringPos]=y;}
   ringPos=(ringPos+1)%firLen;
  }
  for(int c=0;c<2;++c){for(int t=0;t<firLen;++t)frame[c]+=coeff[t]*fir[c][(ringPos-1-t+firLen)%firLen];float v=frame[c]-dcX[c]+.9985f*dcY[c];dcX[c]=frame[c];dcY[c]=v;frame[c]=v;}
  anger=clamp(I*.75f+drv*.15f+res*.1f,0.f,1.f);
  outputMod=mod[3];
  return {frame[0],frame[1]};
 }
 std::array<float,2> tick(double beat, std::array<float,2> audition = {}){
  float outputMod=0;
  auto frame=renderVoice(beat,outputMod);
  if(p.repeatMode&&current.repeat>1&&prevLen>32&&wasPlaying){int len=std::max(32,prevLen/current.repeat),ix=repeatPos%len;float fade=std::min(1.f,float(std::min(ix,len-1-ix))/std::max(1.f,float(sr*.0007)));for(int c=0;c<2;++c)frame[c]=previous[c][ix]*fade;repeatPos++;}
  if(wasPlaying&&capPos<int(capture[0].size())){for(int c=0;c<2;++c)capture[c][capPos]=frame[c];++capPos;}
  // Mix the editor voice after repeat capture, before the patch's stereo effects.
  frame[0]+=audition[0];frame[1]+=audition[1];
  return processEffects(frame,outputMod);
 }
 std::array<float,2> processEffects(std::array<float,2> frame,float outputMod){
  float mid=(frame[0]+frame[1])*.5f,side=(frame[0]-frame[1])*.5f;monoSide+=(1-std::exp(-float(2*pi)*p.lowMono/float(sr)))*(side-monoSide);side-=monoSide;frame[0]=mid+side;frame[1]=mid-side;
  static const float divisions[]={.125f,.25f,.333333f,.5f,.75f,1,1.5f,2};float time=p.delaySync?60/std::max(20.f,p.bpm)*divisions[clamp(int(p.delayTime),0,7)]:.015f+std::pow(2.f,p.delayTime)*.015f;
  float targetDelay=clamp(time*float(sr),1.f,float(delay[0].size()-4));if(smoothDelay<=0)smoothDelay=targetDelay;smoothDelay+=(targetDelay-smoothDelay)*float(1-std::exp(-1/(sr*.025)));
  float wet[2];for(int c=0;c<2;++c){float modDelay=p.delayMod*float(sr*.002)*std::sin(float(samples/sr)*1.6f+c*1.7f);float readDelay=clamp(smoothDelay+(p.delayMode==2&&c==1?smoothDelay*.5f:0)+modDelay,1.f,float(delay[0].size()-4));float d=FdnReverb::read(delay[c],delayPos,readDelay);delayLP[c]+=(1-std::exp(-float(2*pi)*std::min(p.delayHigh,float(sr*.4))/float(sr)))*(d-delayLP[c]);delayHP[c]+=(1-std::exp(-float(2*pi)*p.delayLow/float(sr)))*(delayLP[c]-delayHP[c]);wet[c]=delayLP[c]-delayHP[c];}
  float detector=std::max(std::abs(frame[0]),std::abs(frame[1]));delayEnvelope+=(detector-delayEnvelope)*float(1-std::exp(-1/(sr*(detector>delayEnvelope?.004:.12))));
  float wm=(wet[0]+wet[1])*.5f;for(int c=0;c<2;++c){float feedback=wet[p.delayMode==1?1-c:c];float coloured=sat(feedback*(1+p.delayColour*5))/(1+p.delayColour*2);feedback+=(coloured-feedback)*p.delayColour;delay[c][delayPos]=sat(frame[c]+feedback*clamp(p.delayFeedback,0.f,.92f));float w=wm+(wet[c]-wm)*p.delayWidth;frame[c]+=w*p.delayMix/(1+delayEnvelope*p.duck*8);}
  auto reverbed=reverb.process(frame[0],frame[1],p.reverbMix,p.reverbDecay,p.reverbSize,p.reverbPredelay,p.reverbDamping,p.reverbLow,p.reverbHigh,p.reverbWidth,p.reverbDuck,p.reverbMod,p.reverbDiffusion,p.reverbEarly);
  for(int c=0;c<2;++c){frame[c]=reverbed[c]*(1+clamp(outputMod,-1.f,1.f));meter=std::max(meter*.9997f,std::abs(frame[c]));frame[c]=sat(frame[c]*smoothOutput);if(!std::isfinite(frame[c])){frame[c]=0;filters[c].clear();}}
  delayPos=(delayPos+1)%int(delay[0].size());accentMeter*=.9993f;slideMeter*=.9995f;++samples;return{frame[0],frame[1]};
 }
};
}
