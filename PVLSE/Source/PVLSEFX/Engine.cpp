#include <string_view>
#include "Bank.h"
#include "../EqualiserDSP.h"
#include <mutex>
#include <numeric>
#include <cstdint>
namespace pvfx {
using std::clamp;
using std::min;
using std::max;
constexpr float pi=3.14159265358979f,tau=2*pi;
inline float frac(float x){return x-std::floor(x);}
inline float db(float x){return std::exp2(x*.1660964f);}
inline float level(float x){return 6.0206f*std::log2(max(x,1e-8f));}
inline float sat(float x){return std::tanh(x);}
inline float mix(float a,float b,float t){return a+(b-a)*t;}
inline float wavefold(float x){return 1-4*std::abs(frac(.25f*(x+1))-0.5f);}
inline float curve(float x,int mode){return mode==1?clamp(x,-1.f,1.f):mode==2?wavefold(x):mode==3?std::sin(x):mode==4?sat(x+.35f)-sat(.35f):sat(x);}
float knee(float x,float t,float ratio,float w){
 float d=x-t;if(d<=-w*.5f)return 0;
 return (1.f-1.f/ratio)*(w<=0||d>=w*.5f?d:(d+.5f*w)*(d+.5f*w)/(2*w));
}
float oscillator(float x,int wave,float hold){
 x=frac(x);
 switch(wave){case 1:return 1-4*std::abs(x-.5f);case 2:return 2*x-1;case 3:return x<.5f?1.f:-1.f;case 4:return hold;default:return std::sin(tau*x);}
}
float shape(float x,const Values& v){x=frac(x)*8;int i=min(7,int(x));return mix(v[5+i],v[5+(i+1)%8],frac(x))*.01f;}
float transfer(Kind k,float x,const Values& v){
 if(k==Redux){float q=std::exp2(v[0]-1);return std::round(x*q)/q;}
 if(k==Saturator){int m=int(v[2]);return (curve(x*db(v[0])+v[1],m)-curve(v[1],m))*db(v[4]-.006f*v[3]*v[0]);}
 if(k==Roar){float a=curve(x*db(v[0]),int(v[3])),b=curve((v[6]?x:a)*db(v[1]),int(v[4])),c=curve((v[6]?x:b)*db(v[2]),int(v[5]));return (v[6]?(a+b+c)/3:c)*db(v[9]);}
 if(k==Tube)return (sat(x*db(v[0])+v[1])-sat(v[1]))*db(v[6]);
 if(k==Overdrive)return sat(db(v[0])*x)*db(v[5]);
 if(k==Drum)return mix(sat(x*db(v[0])),wavefold(x*db(v[0])),.01f*v[1])*db(v[7]);
 float a=x*db(v[1]);int m=int(v[0]);
 if(k==Pedal)return (m==0?sat(a+.2f)-sat(.2f):m==1?clamp(a,-.88f,.88f):sat(3*a)*std::sqrt(min(1.f,std::abs(a))))*db(v[6]);
 return (m==0?sat(a*.55f)*1.45f:m==1?sat(a+.15f)-sat(.15f):m==2?sat(2.4f*sat(a)):sat(a)*.8f)*db(v[6]);
}
void transform(float* re,float* im,int n,bool inv){
 for(int i=1,j=0;i<n;++i){int bit=n>>1;while(j&bit){j^=bit;bit>>=1;}j^=bit;if(i<j){std::swap(re[i],re[j]);std::swap(im[i],im[j]);}}
 for(int len=2;len<=n;len*=2){double a=(inv?1:-1)*double(tau)/len,cr=std::cos(a),ci=std::sin(a);
  for(int i=0;i<n;i+=len){double wr=1,wi=0;for(int j=i;j<i+len/2;++j){
   int k=j+len/2;float r=float(wr*re[k]-wi*im[k]),s=float(wi*re[k]+wr*im[k]);re[k]=re[j]-r;im[k]=im[j]-s;re[j]+=r;im[j]+=s;
   double t=wr*cr-wi*ci;wi=wr*ci+wi*cr;wr=t;
  }}
 }
 if(inv)for(int i=0;i<n;++i){re[i]/=n;im[i]/=n;}
}
namespace {
struct Ring {
 std::vector<float> b; int head=0;
 void prepare(int n){b.assign(n+4,0);head=0;}
 void push(float f){b[head]=std::isfinite(f)?clamp(f,-48.f,48.f):0.f;if(++head==int(b.size()))head=0;}
 float tap(float samples)const{int size=int(b.size());samples=clamp(samples,1.f,float(size-2));int d=int(samples);int i=head-d;if(i<0)i+=size;return mix(b[i],b[i?i-1:size-1],samples-d);}
};
struct Filter {
 float s1=0,s2=0,g=0,r=1.414f,a=1,b=0,c=0;
 void setup(float hz,float q,float sr){g=std::tan(pi*clamp(hz/sr,.00001f,.465f));r=1/max(.06f,q);a=1/(1+g*(g+r));b=g*a;c=g*b;}
 float tick(float x,int f=0){
  float t=x-s2,v1=a*s1+b*t,v2=s2+b*s1+c*t;
  s1=2*v1-s1;s2=2*v2-s2;
  return f==1?x-r*v1-v2:f==2?v1*r:f==3?x-r*v1:v2;
 }
};
struct Tone{
 float y=0;
 float lp(float x,float a){return y+=a*(x-y);}
 float hp(float x,float a){return x-lp(x,a);}
};
struct Modal{
 float c1=0,c2=0,k=0,a=0,b=0;
 void set(float f,float d,float sr){float r=std::exp(-6.90776f/(d*sr));float w=tau*min(f,sr*.47f)/sr;c1=2*r*std::cos(w);c2=r*r;k=std::sin(w)*std::sqrt(1-r)*.32f;}
 float run(float x){float y=k*x+c1*a-c2*b;b=a;a=y;return y;}
};
struct Pitch{
 static constexpr int N=2048;
 float r[N]{},smooth=0,hz=0,confidence=0;int wp=0,div=0,steps=0;
 void feed(float sample,float sr,float gate,float stability){
  int dec=max(1,int(sr/11000.f));smooth+=min(1.f,2.f/dec)*(sample-smooth);if(++div<dec)return;
  div=0;r[wp]=smooth;wp=(wp+1)%N;if(++steps<192)return;steps=0;
  float rate=sr/dec;int lo=max(3,int(rate/1400)),hi=min(700,int(rate/32));constexpr int win=640;
  float energy=0;for(int i=0;i<win;++i){auto x=r[(wp-1-i)&(N-1)];energy+=x*x;}
  if(energy<gate*gate*win){hz=confidence=0;return;}
  float scores[705]{};float best=.48f;int pos=0;
  for(int d=lo-1;d<=hi+1;++d){
   float dot=0,other=0;for(int i=0;i<win;++i){float a=r[(wp-i-1)&(N-1)],b=r[(wp-i-1-d)&(N-1)];dot+=a*b;other+=b*b;}
   scores[d]=2*dot/(energy+other+1e-12f);
   if(d>lo&&scores[d-1]>best&&scores[d-1]>scores[d-2]&&scores[d-1]>=scores[d]){pos=d-1;best=scores[pos];if(best>.89f)break;}
  }
  if(!pos){confidence=0;hz=0;return;}
  float a=scores[pos-1],b=scores[pos],c=scores[pos+1],lag=pos+clamp(.5f*(a-c)/(a-2*b+c-1e-10f),-.5f,.5f);
  float newHz=rate/lag;hz=hz>0&&std::abs(newHz/hz-1)<.12f?mix(newHz,hz,.009f*stability):newHz;confidence=best;
 }
};
struct Spectral {
 static constexpr int n=1024,h=256,bins=513;
 using Z=std::complex<float>;
 float x[n]{},ola[n]{},window[n]{},re[n]{},im[n]{};int wp=0,frame=0,count=0;
 std::vector<Z> mem;
 std::array<Z,bins> reson{},held{};
 bool frozen=false;
 void prepare(float sr,Kind k){for(int i=0;i<n;++i)window[i]=std::sin(pi*(i+.5f)/n);count=int(1.6f*sr/h)+2;if(k==SpectralTime)mem.assign(count*bins,Z{});}
 float run(float s,Kind kind,float sr,const Values& v){
  float out=ola[wp];ola[wp]=0;x[wp]=s;wp=(wp+1)%n;
  if(wp%h)return out;
  for(int i=0;i<n;++i){re[i]=x[(i+wp)%n]*window[i];im[i]=0;}
  transform(re,im,n,false);
  for(int j=0;j<bins;++j){
   Z t(re[j],im[j]),u;
   if(kind==SpectralRes){
    float f=float(j)*sr/n,harm=clamp(std::round(f/v[0]),1.f,v[3]),target=harm*v[0]*(1+.00001f*v[4]*harm);
    float width=(1.9f-.016f*v[2])*sr/n,delta=(f-target)/width;
    float g=std::exp(-.5f*delta*delta);float decay=std::exp(-6.91f*h/(sr*v[1]));
    reson[j]=reson[j]*std::polar(decay,tau*h*target/sr)+t*(g*std::sqrt(1-decay)*.28f);
    u=reson[j];
   }else{
    float slope=v[5]==0?j/512.f:v[5]==1?1-j/512.f:frac(j*.61803f);
    int d=clamp(int(v[0]*.001f*sr/h*(1-.0098f*v[2]*slope)+.5f),1,count-1);
    auto prev=mem[((frame+count-d)%count)*bins+j];
    if(v[3]){if(!frozen)held[j]=t;else held[j]*=std::polar(1.f,tau*(j%4)/4.f);t=held[j];}
    Z rot=std::polar(1.f,v[4]*.031f*std::sin(.77f*j+.21f*frame));u=prev*rot;
    mem[frame*bins+j]=t+u*(v[1]*.01f);
   }
   re[j]=u.real();im[j]=j&&j!=n/2?u.imag():0;if(j&&j<n/2){re[n-j]=re[j];im[n-j]=-im[j];}
  }
  frozen=v[3]>.5f;frame=(frame+1)%count;transform(re,im,n,true);
  for(int i=0;i<n;++i)ola[(wp+i)%n]+=.5f*re[i]*window[i];
  return out;
 }
};
struct GrainVoice{float pos=1,d=0,step=0,inc=1;};
struct ChannelData {
 Ring delay,other,dry,grain,aux;Tone tone[32];Filter filt[32];Modal modal[8];pvlseEq::Voice eq[3];
 GrainVoice voices[4];
 float ap[8]{},old=0,hold=0,feedback=0,hilbert[65]{},en=0,reduction=0;
 int hi=0;
 std::unique_ptr<Spectral> fft;
};
constexpr float fractions[]={1,.125f,1.f/6,.25f,1.f/3,.375f,.5f,2.f/3,.75f,1.f,2.f,4.f,8.f};
float timing(float grid,float beat,float free){return grid>0?fractions[clamp(int(grid),1,12)]*beat:free;}
}
struct Engine::Core{
 float sr=48000;
 ChannelData ch[2];
 Ring lines[8];Tone damp[8];float fdenv[24]{},decays[8]{},lengths[8]{},coefs[65]{};
 Pitch pitch;float phase=0,osc=0,flutter=0,randomHold=.5f,env=0,env2=0,gain=0,gain2=0,gate=0,modLevel=0,shiftRatio=1,follow=0;
 int hold=0,repeatLeft=0,repeatSize=0;float repeatPos=0;int64_t lastBeat=-1;
 float splitEnv[3]{},envBand[3]{},counter=0,noise=0,look[2][8]{},sampleHold=0,drift=0,holdJitter=0;int lookStep=0;
 std::uint32_t seed=518023;float randf(){seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;return float(seed>>8)/8388608-1;}
 int run=0,recorded=0,limit=0;double pos=0;std::vector<float> loop;std::mutex loopMutex;
 Values prior{};bool first=true;
 float coeff(float hz) const{return 1-std::exp(-tau*hz/sr);}
 float smooth(float ms) const{return 1-std::exp(-1000/(sr*max(ms,.01f)));}
 void setup(Kind k,float rate){
  sr=rate;
  float seconds=k==Looper?0.f:k==Repeat?2.3f:k==Delay||k==Echo||k==Grain?5.f:k==FilterDelay?1.7f:k==Reverb||k==Hybrid?.5f:k==Rack?1.f:.125f;
  for(auto& c:ch){c.delay.prepare(int(sr*seconds));c.other.prepare(int(sr*(k==FilterDelay?1.7f:k==Rack?1.f:.12f)));c.dry.prepare(2048+int(sr*.01f));
   if(k==SpectralTime||k==SpectralRes){c.fft=std::make_unique<Spectral>();c.fft->prepare(sr,k);}
   if(k==FilterDelay)c.aux.prepare(int(sr*1.7));
   if(k==Rack){c.aux.prepare(int(sr));c.grain.prepare(int(sr));}
   if(k==Grain)for(int i=0;i<4;i++)c.voices[i].pos=1.f+i*.25f;
  }
  if(k==Reverb||k==Hybrid)for(auto& r:lines)r.prepare(int(sr*.19f));
  if(k==Looper)loop.assign(size_t(sr*60)*2,0);
  for(int j=0;j<65;++j)if((j-32)%2)coefs[j]=2.f/(pi*(j-32))*(.5f-.5f*std::cos(tau*j/64));
 }
 void block(Engine&,const Values&,float*,float*,int,float,double,const float*,const float*,bool);
};
Engine::Engine(Kind k):kind(k){}
Engine::~Engine()=default;
void Engine::prepare(double rate){
 auto fresh=std::make_unique<Core>();fresh->setup(kind,float(rate));display.sr=float(rate);
 if(kind==Looper&&core){fresh->recorded=core->recorded;fresh->run=core->run;fresh->limit=core->limit;fresh->pos=core->pos;
  if(core->sr==rate)fresh->loop.swap(core->loop);
  else{auto old=std::move(core);core=std::move(fresh);restoreLoop(old->loop.data(),old->recorded,old->sr);return;}
 }
 core=std::move(fresh);
}
void Engine::reset(){if(core)prepare(core->sr);}
int Engine::latency(double sr)const{return kind==SpectralRes||kind==SpectralTime?1024:kind==Limiter?int(std::ceil(sr*.005)):0;}
std::vector<float> Engine::captureLoop(){
 if(kind!=Looper||!core)return {};
 std::scoped_lock lock(core->loopMutex);return {core->loop.begin(),core->loop.begin()+core->recorded*2};
}
void Engine::restoreLoop(const float* data,int n,double sr){
 if(!core||kind!=Looper||!data||n<=0||sr<8000)return;
 auto& c=*core;std::scoped_lock lock(c.loopMutex);c.recorded=min(int(c.loop.size()/2),int(n*c.sr/sr));c.pos=0;
 for(int i=0;i<c.recorded;++i){double at=i*sr/c.sr;int j=min(n-1,int(at));for(int a:{0,1})c.loop[2*i+a]=mix(data[j*2+a],data[min(n-1,j+1)*2+a],at-j);}
 c.run=2;
}
void Engine::process(const Values& v,float* l,float* r,int n,float bpm,double beat,const float* sl,const float* sr,bool sync){
 if(core&&l&&n>0)core->block(*this,v,l,r,n,clamp(bpm,20.f,999.f),beat,sl,sr,sync);
}
void Engine::Core::block(Engine& owner,const Values& dest,float* left,float* right,int n,float bpm,double beat,const float* sl,const float* srIn,bool sync){
 const auto kind=owner.kind;const auto& specs=def(kind).controls;
 auto& d=owner.display;d.bpm=bpm;float beatS=60.f/bpm,beatN=beatS*sr;
 Values v=dest;
 if(first)prior=dest;
 std::unique_lock<std::mutex> recording(loopMutex,std::defer_lock);
 if(kind==Looper){
  if(!recording.try_lock())return;
  int action=owner.command.exchange(0);
  if(action==1){run=1;recorded=0;pos=0;limit=v[0]>0?min(int(loop.size()/2),int(beatN*std::exp2(v[0]-1)+.5f)):int(loop.size()/2);for(auto& x:d.loop)x=0;}
  if(action==2&&recorded){run=2;pos=0;}
  if(action==3&&recorded)run=run==3?2:3;
  if(action==4){run=0;pos=0;}
  if(action==5){run=recorded=0;pos=0;for(auto& x:d.loop)x=0;}
 }
 const bool dynamics=kind==Compressor||kind==Gate||kind==Glue;
 const int controls=int(specs.size());const int dryDelay=owner.latency(sr);
 float atk=0,rel=0,detector=0;
 if(dynamics){atk=smooth(v[2]);rel=smooth(v[3]);detector=coeff(v[7]);}
 if(kind==AutoFilter){atk=smooth(v[8]);rel=smooth(v[9]);}
 if(kind==Follower){atk=smooth(v[0]);rel=smooth(v[1]);}
 if(kind==Vocoder){atk=smooth(v[3]);rel=smooth(v[4]);}
 if(kind==Multiband){atk=smooth(v[11]);rel=smooth(v[12]);}
 if(kind==Tube){atk=smooth(v[3]);rel=smooth(v[4]);}
 if(kind==Limiter)rel=smooth(v[2]);
 int grid=0;float rateHz=.5f;
 switch(kind){
 case AutoFilter:grid=int(v[6]);rateHz=v[4];break;
 case Chorus:rateHz=v[0];break;
 case AutoPan:grid=int(v[4]);rateHz=v[0];break;
 case Lfo:grid=int(v[3]);rateHz=v[0];break;
 case Shaper:grid=int(v[2]);rateHz=v[0];break;
 case Phaser:grid=int(v[7]);rateHz=v[1];break;
 case Shifter:rateHz=v[4];break;
 case Erosion:rateHz=v[0];break;
 case AutoShift:rateHz=5.1f;break;
 case Vinyl:rateHz=.556f;break;
 default:break;
 }
 if(grid&&sync)phase=frac(float(std::fmod(beat/fractions[grid],1.)));
 const float phaseStep=grid?1/(beatN*fractions[grid]):rateHz/sr;
 const int nb=kind==Vocoder?8+8*int(v[6]):0;
 for(auto& c:ch){
  if(kind==Channel||kind==Amp||kind==Pedal){
   int i=kind==Channel?0:2;
   c.eq[0].configure({pvlseEq::lowShelf,true,135,v[i],.7},sr);
   c.eq[1].configure({pvlseEq::bell,true,kind==Channel?v[3]:830.f,v[i+1],kind==Channel?v[4]:.78f},sr);
   c.eq[2].configure({pvlseEq::highShelf,true,5300,v[i+2],.7},sr);
   if(kind==Channel)c.filt[0].setup(v[5],.707f,sr);
  }
  if(kind==Cabinet){c.filt[0].setup(v[4]+(3-v[0])*7,.76f,sr);c.filt[1].setup(v[5]*(1.1f-.004f*v[2])*(v[3]==1?1.27f:v[3]==2?.72f:1),.68f,sr);c.filt[2].setup(3200-410*v[0],1.3f,sr);}
  if(kind==Overdrive)c.filt[0].setup(v[2],v[3],sr);
  if(kind==Erosion)c.filt[0].setup(v[0],.45f+v[2]*.08f,sr);
  if(kind==FilterDelay)for(int j=0;j<3;j++)c.filt[j].setup(v[3*j+1],v[10],sr);
  if(kind==Drum)c.modal[0].set(v[3],v[4]*.001f,sr);
  if(kind==Resonators||kind==Corpus)for(int i=0;i<5;++i){
   const float ratios[4][5]={{1,2.76f,5.4f,8.94f,13.3f},{1,1.52f,2.13f,2.88f,3.54f},{1,2,3,4,5},{1,3,5,7,9}};
   float f=kind==Resonators?v[0]*std::exp2((i?v[1+i]:0)/12):v[0]*ratios[int(v[2])][i]*(1+i*v[3]*.00039f);
   float wide=kind==Corpus?v[6]:v[7];f*=1+(i%2?1:-1)*(&c==ch?1.f:-1.f)*wide*.000052f;
   c.modal[i].set(f,v[1]/(1+.2f*i),sr);
  }
 }
 if(kind==Vocoder)for(int j=0;j<nb;++j){
  float hz=80*std::pow(110.f,float(j)/(nb-1));
  ch[0].filt[j].setup(hz,.24f*nb,sr);
  ch[1].filt[j].setup(hz*std::exp2((v[2]-50)/50),.24f*nb,sr);
 }
 if(kind==Hybrid||kind==Reverb){
  const float times[8]={.0297f,.0371f,.0411f,.0437f,.0531f,.0599f,.0677f,.0719f};
  for(int j=0;j<8;++j){float delay=times[j]*(.25f+.014f*v[kind==Hybrid?5:2]);lengths[j]=sr*delay;decays[j]=std::pow(.001f,delay/v[0]);}
 }
 float inMax=0,peak[2]{},sumL=0,sumR=0,dot=0,maxGR=0;
 unsigned wp=d.wp.load(std::memory_order_relaxed),gp=d.gp.load(std::memory_order_relaxed);
 auto msToSamples=[&](float t){return t*.001f*sr;};
 const auto smoothK=smooth(3);
 const float fast=smooth(1.7f),slow=smooth(56);
 const int wetIndex=std::string_view(specs.back().title)=="Dry / Wet"?controls-1:-1;
 for(int i=0;i<n;++i){
  for(int j=0;j<controls;++j)if(!specs[j].step)v[j]=prior[j]+(dest[j]-prior[j])*float(i+1)/n;
  float x[2]={left[i],right?right[i]:left[i]},y[2]={x[0],x[1]},dry[2]={x[0],x[1]};
  float mid=(x[0]+x[1])*.5f,absIn=max(std::abs(x[0]),std::abs(x[1])),gr=0;
  float sideL=sl?sl[i]:x[0],sideR=srIn?srIn[i]:sl?sl[i]:x[1];
  inMax=max(inMax,absIn);
  if(dryDelay)for(int a:{0,1}){dry[a]=ch[a].dry.tap(float(dryDelay));ch[a].dry.push(x[a]);}
  const float rnd=randf();
  if(phase+phaseStep>=1)randomHold=rnd;
  auto width=[&](float w){float m=(y[0]+y[1])*.5f,s=(y[0]-y[1])*.005f*w;y[0]=m+s;y[1]=m-s;};
  auto stereo=[&](auto fn){for(int a:{0,1})y[a]=fn(ch[a],x[a],a);};
  auto detect=[&](float a){env+= (a>env?atk:rel)*(a-env);return env;};
  switch(kind){
   case Amp:case Pedal:case Channel:
    stereo([&](auto& c,float s,int){
     if(kind==Channel)s=c.filt[0].tick(s,1);
     if(kind==Amp)s=transfer(kind,s,v);
     if(kind==Pedal)s=transfer(kind,s,v)+c.tone[0].lp(s,coeff(130))*v[5]*.01f;
     for(auto& eq:c.eq)s=float(eq.tick(s));
     if(kind==Amp){s+=.01f*v[5]*c.tone[0].hp(s,coeff(2800));s=c.tone[1].lp(s,coeff(v[0]==3?3100:7900));}
     return kind==Channel?s*db(v[6]):s;
    });break;
   case Rack:
    stereo([&](auto& c,float s,int a){
     auto stage=[&](float t,int j,Ring& r){float m=.01f*v[j*2+1];int f=int(v[j*2]);float o=t;
      switch(f){case 1:o=sat(t*db(m*30))/(1+m);break;case 2:o=c.tone[j].lp(t,coeff(40*std::pow(450.f,m)));break;
       case 3:o=c.tone[j].hp(t,coeff(25*std::pow(300.f,m)));break;case 4:o=wavefold(t*(1+m*14));break;
       case 5:o=mix(t,r.tap((.012f+.006f*m*std::sin(tau*phase+2*a))*sr),m);break;
       case 6:o=mix(t,r.tap(beatN*(.125f+m*.65f)),.44f);break;
       case 7:{float q=std::exp2(14-12*m);o=std::round(t*q)/q;break;}
       case 8:{float e=c.tone[4+j].lp(std::abs(t),.007f);o=t*db(-knee(level(e),-8-35*m,5,4));break;}
       case 9:o=t*std::cos(tau*float(phase)*(1+std::round(m*640)));break;default:break;}
      r.push(t);return o;};
     float one=stage(stage(s,0,c.delay),1,c.other)*db(v[9]),two=stage(stage(s,2,c.aux),3,c.grain)*db(v[10]);return mix(one,two,v[8]*.01f);
    });break;
   case AutoFilter:{
    float hz=clamp(v[0]*std::exp2(.045f*(v[5]*oscillator(phase,int(v[10]),randomHold)+v[7]*detect(absIn))),18.f,sr*.46f);follow=hz;
    stereo([&](auto& c,float s,int){auto& f=c.filt[0];f.setup(hz,v[1],sr);return f.tick(v[3]>.01f?sat(s*db(v[3])):s,int(v[2]));});break;}
   case AutoPan:
    stereo([&](auto& c,float s,int a){auto lfo=.5f+.5f*oscillator(phase+(a*v[2]+v[5])/360,int(v[3]),randomHold);return s*(1-.01f*v[1]*c.tone[0].lp(lfo,smooth(.05f+v[6]*.25f)));});break;
   case AutoShift:case Shifter:case Tuner:case Spectrum:{
    if(kind==Spectrum)break;
    if(kind!=Shifter)pitch.feed(kind==Tuner&&v[4]?x[int(v[4])-1]:mid,sr,kind==Tuner?db(v[1]):.0015f,kind==Tuner?v[2]:30.f);
    if(kind==Tuner){if(pitch.hz>0){float note=12*std::log2(pitch.hz/v[0]);osc=frac(osc+(note-std::round(note))*8/sr);}break;}
    if(kind==Shifter&&v[2]>0){
     osc=frac(osc+(v[0]+v[3]*.01f+v[5]*5*std::sin(phase*tau))/sr);
     stereo([&](auto& c,float s,int){c.hilbert[c.hi]=s+sat(c.old)*.01f*v[6];float imag=0;
      for(int j=1;j<65;j+=2)imag+=coefs[j]*c.hilbert[(c.hi+65-j)%65];
      float real=c.hilbert[(c.hi+33)%65];c.hi=(c.hi+1)%65;
      return c.old=real*std::cos(tau*osc)-(v[2]==1?imag*std::sin(tau*osc):0);
     });break;
    }
    float semis=0;
    if(kind==AutoShift){
     semis=v[0]+v[5]*.01f+.01f*v[6]*std::sin(phase*tau);
     if(pitch.hz>0){
      float note=69+12*std::log2(pitch.hz/440)-v[3];int target=int(std::round(note));float closest=100;
      const int masks[]={4095,2741,1453,661};
      for(int j=int(std::floor(note))-4;j<=int(std::ceil(note))+4;++j)if((masks[int(v[2])]&(1<<((j%12+12)%12)))&&std::abs(note-j)<closest){target=j;closest=std::abs(note-j);}
      semis+=(target-note)*v[1]*.01f;
     }
    }else semis=v[1]+v[3]*.01f+v[5]*.12f*std::sin(tau*phase);
    shiftRatio+=((std::exp2(semis/12)-shiftRatio)*(kind==AutoShift?smooth(v[4]):smoothK));
    float size=sr*.044f;osc=frac(osc+(1-shiftRatio)/size);
    stereo([&](auto& c,float s,int){c.delay.push(s+(kind==Shifter?sat(c.old)*v[6]*.01f:0));float w=.5f-.5f*std::cos(tau*osc);
     return c.old=mix(c.delay.tap(2+frac(osc+.5f)*size),c.delay.tap(2+osc*size),w);});break;}
   case Repeat:{
    float interval=std::exp2(v[0]);double beatAt=sync?beat+i/double(beatN):counter/double(beatN);
    int64_t period=int64_t(std::floor((beatAt-v[3]*.25)/interval));
    if((period!=lastBeat&&v[7]==0)||(v[7]==1&&!repeatLeft)){
      if(v[7]==1||(rnd+1)*50<v[4]){repeatSize=max(4,int(std::round(beatN*.0625*std::exp2(v[1]))));repeatLeft=max(1,int(beatN*interval*v[2]*.01f));repeatPos=0;}
    }
    if(v[7]==2)repeatLeft=0;
    lastBeat=period;
    if(repeatLeft>0){float p=std::fmod(repeatPos,float(repeatSize));float scale=std::exp(-.003f*v[5]*std::floor(repeatPos/repeatSize));
     stereo([&](auto& c,float s,int){float t=c.delay.tap(repeatSize-p);if(counter<repeatSize){c.delay.push(s);return s;}return t*scale;});
     repeatPos+=std::exp2(v[6]/12);--repeatLeft;
    }else for(int a:{0,1})ch[a].delay.push(x[a]);
    counter++;break;}
   case Cabinet:
    stereo([&](auto& c,float s,int){s=c.filt[0].tick(s,1);s=c.filt[1].tick(s)+c.filt[2].tick(s,2)*.34f;c.delay.push(s);return (s+.003f*v[1]*c.delay.tap(1+sr*(.00033f+v[1]*.000055f)))*db(v[6]);});break;
   case Chorus:case Phaser:
    stereo([&](auto& c,float s,int a){
     float lfo=std::sin(tau*(phase+a*v[kind==Chorus?5:6]/360)),q=s+sat(c.feedback)*.01f*v[3];
     if(kind==Phaser&&v[0]==0){float g=std::tan(pi*clamp(v[4]*std::exp2(v[2]*.034f*lfo)/sr,.0001f,.45f)),a1=(g-1)/(g+1);
      for(int j=0;j<6;++j){float z=a1*q+c.ap[j];c.ap[j]=q-a1*z;q=z;}return c.feedback=q;}
     c.delay.push(q);
     float t=kind==Chorus?(v[4]==2?max(2.f,v[2]*.33f):v[2]):v[5]+(v[0]==2?14:0),amount=kind==Chorus?v[1]*.005f:v[2]*.009f;
     float f=c.delay.tap(msToSamples(t*(1+amount*lfo)));
     if(kind==Chorus&&v[4]==1)for(int j=1;j<3;++j)f+=c.delay.tap(msToSamples(t*(1.1f*j+amount*std::sin(tau*phase+j*2.0944f+a))));
     return c.feedback=f/(kind==Chorus&&v[4]==1?3:1);
    });if(kind==Chorus)width(v[6]);break;
   case Compressor:case Gate:case Glue:{
    float sx=std::abs(ch[0].tone[0].hp(sideL,detector)),sy=std::abs(ch[1].tone[0].hp(sideR,detector)),key=max(sx,sy);
    if(kind==Glue|| (kind==Compressor&&v[6])){env2+=fast*(.5f*(sx*sx+sy*sy)-env2);key=std::sqrt(max(0.f,env2));}
    float keydb=level(key);
    if(kind==Gate){if(keydb>=v[0]){gate=1;hold=int(msToSamples(v[4]));}else if(hold>0)--hold;else if(keydb<v[0]-v[5])gate=0;
     float tr=detect(gate);gr=-v[1]*(v[6]?tr:1-tr);
    }else{float target=knee(keydb,v[0],v[1],kind==Glue?9:v[4]);if(kind==Glue)target=min(target,v[4]);gr=detect(target);}
    float g=db((kind==Gate?0:v[5])-gr);stereo([&](auto&,float s,int){return kind==Glue&&v[6]?sat(s*g):s*g;});break;}
   case Corpus:case Resonators:
    stereo([&](auto& c,float s,int){float out=0;for(int j=0;j<5;++j){float bal=kind==Corpus?std::sin((j+1)*pi*(.05f+.0045f*v[5])):1;
     out+=c.modal[j].run(s)*bal*std::pow(.26f+.007f*v[kind==Corpus?4:6],float(j));}return sat(out*(kind==Corpus?2.3f:db(v[8])*1.55f));});break;
   case Delay:case Echo:{
    float pairs[2];bool echo=kind==Echo;float f=.01f*v[echo?1:2];
    env+=fast*(absIn-env);
    for(int a:{0,1}){auto& c=ch[a];float ms;
     if(echo)ms=timing(v[2],beatS*1000,v[0])*(1.f+a*.25f)+v[5]*.085f*std::sin(tau*phase+a);
     else ms=v[3]?timing(v[3],beatS*1000,v[0])*(a?v[6]:1):v[a];
     float q=c.delay.tap(msToSamples(ms));q=c.tone[0].lp(q,coeff(v[echo?4:5]));
     if(echo)q=c.tone[1].hp(q,coeff(v[3]));
     pairs[a]=q;
    }
    stereo([&](auto& c,float s,int a){float w=(echo||v[4]==1)?pairs[1-a]:pairs[a];
     float input=echo?s:(v[4]==1?(a?0.f:mid):v[4]==2?mid:s);float u=input+f*w;
     c.delay.push(echo?sat(u*db(v[6])):u);return echo?pairs[a]/(1+.07f*v[7]*env):pairs[a];});
    if(echo)width(v[8]);break;}
   case Drum:{
    env+=fast*(absIn-env);env2+=slow*(absIn-env2);float tr=1+.016f*v[2]*clamp((env-env2)/(env+.01f),-.55f,1.f);
    stereo([&](auto& c,float s,int){float boom=c.modal[0].run(s);return tr*c.tone[0].lp(transfer(kind,s,v),coeff(v[6]))+.017f*v[5]*sat(boom);});break;}
   case Tube:case Overdrive:case Saturator:case Redux:case Roar:{
    float e=kind==Tube?detect(absIn):0;if(kind==Overdrive)env+=fast*(absIn-env);
    if(kind==Redux){counter+=min(1.f,v[1]/sr)*(1+v[2]*.009f*rnd);gate=counter>=1?1.f:0;if(gate)counter=frac(counter);}
    stereo([&](auto& c,float s,int){
     if(kind==Tube)s=s*(1+v[2]*.02f*e);
     if(kind==Overdrive)s=(s+c.filt[0].tick(s,2))/(1+.018f*v[4]*env);
     if(kind==Redux){if(gate||first&&i==0)c.hold=transfer(kind,s+rnd*std::exp2(-v[0])*v[3]*.01f,v);return c.tone[0].lp(c.hold,coeff(v[4]));}
     if(kind==Roar)s+=sat(c.feedback)*v[8]*.01f;
     float o;
     if(kind==Roar&&v[6]==2){float low=c.tone[2].lp(s,coeff(230)),hi=c.tone[3].hp(s,coeff(2700));o=(curve(low*db(v[0]),int(v[3]))+curve((s-low-hi)*db(v[1]),int(v[4]))+curve(hi*db(v[2]),int(v[5])))*db(v[9]);}
     else o=transfer(kind,s,v);
     if(kind==Saturator)return o;
     c.feedback=o;return c.tone[0].lp(o,coeff(470*std::pow(40.f,v[kind==Roar?7:kind==Tube?5:1]*.01f)));
    });break;}
   case Follower:case Lfo:case Shaper:{
    float a=0;
    if(kind==Follower){float val=clamp(detect(max(std::abs(sideL),std::abs(sideR))*db(v[2])),0.f,1.f);a=mix(v[7]*.01f,1.f,v[6]?1-val:val);}
    if(kind==Lfo)a=.5f+.5f*oscillator(phase+v[4]/360,int(v[2]),randomHold);
    if(kind==Shaper)a=shape(phase,v);
    if(kind!=Follower)modLevel+=smooth(.01f+v[kind==Lfo?7:13]*.58f)*(a-modLevel);else modLevel=a;
    float depth=v[kind==Follower?3:1]*.01f;int target=int(v[kind==Follower?4:kind==Lfo?5:3]);
    follow=modLevel;
    if(target==0)for(auto& t:y)t*=mix(1.f,modLevel,depth);
    if(target==1){float balance=(2*modLevel-1)*depth;y[0]*=min(1.f,1-balance);y[1]*=min(1.f,1+balance);}
    if(target==2)stereo([&](auto& c,float s,int){return c.tone[0].lp(s,coeff(18000*std::exp2(-(1-modLevel)*depth*8)));});break;}
   case Three:case Multiband:{
    bool multi=kind==Multiband;float a=coeff(v[multi?0:3]),b=coeff(v[multi?1:4]),parts[2][3]{};
    for(int k:{0,1}){float lp=ch[k].tone[0].lp(x[k],a),hp=ch[k].tone[1].hp(x[k],b);parts[k][0]=lp;parts[k][1]=x[k]-lp-hp;parts[k][2]=hp;y[k]=0;}
    for(int j=0;j<3;++j){float pk=max(std::abs(parts[0][j]),std::abs(parts[1][j])),g;
     if(multi){float target=knee(level(pk),v[2+j*3],v[3+j*3],5);float& m=splitEnv[j];m+=(target>m?atk:rel)*(target-m);g=db(v[4+j*3]-m);gr=max(gr,m);}
     else g=v[5+j]||v[j]<=-71.99f?0:db(v[j]);
     envBand[j]=max(pk*g,envBand[j]*.99965f);
     for(int k:{0,1})y[k]+=g*parts[k][j];
    }break;}
   case Erosion:
    stereo([&](auto& c,float s,int a){float signal=v[3]==2?std::sin(tau*phase):clamp(c.filt[0].tick(a&&v[3]==1?randf():rnd,2)*2,-1.f,1.f);
      c.delay.push(s);return c.delay.tap(1+sr*.000017f*v[1]*(1+signal));});break;
   case FilterDelay:{
    float out[3];auto& c=ch[0];Ring* lines3[]={&c.delay,&c.other,&c.aux};
    for(int j=0;j<3;++j){auto& r=*lines3[j];float a=c.filt[j].tick(r.tap(msToSamples(v[j*3])),2);
     r.push((j==1?mid:x[j/2])+.01f*v[9]*sat(a));out[j]=a*db(v[j*3+2]);}
    y[0]=out[0]+out[1]*.707f;y[1]=out[2]+out[1]*.707f;break;}
   case Grain:
    stereo([&](auto& c,float s,int){float t=0;
     for(auto& q:c.voices){
      if(q.pos>=1){float length=msToSamples(v[1]);q.pos=first&&i==0?q.pos-1:frac(q.pos);q.step=1/length;q.inc=1-std::exp2((v[3]+randf()*v[4])/12);
       q.d=max(3.f+max(0.f,-q.inc*length),msToSamples(timing(v[6],beatS*1000,v[0])+randf()*v[2]*2));}
      t+=c.delay.tap(q.d)*(.25f-.25f*std::cos(q.pos*tau));q.d+=q.inc;q.pos+=q.step;
     }c.delay.push(s+.01f*v[5]*sat(t));return t;
    });break;
   case Hybrid:case Reverb:{
    const bool hybrid=kind==Hybrid;float feed[2],sum=0,ret[8],lr[2]{};
    for(int a:{0,1}){
     auto& c=ch[a];float z=c.tone[0].hp(x[a],coeff(hybrid?75:v[5]));c.delay.push(z);float base=1+msToSamples(v[1]);feed[a]=c.tone[1].lp(c.delay.tap(base),coeff(hybrid?13300:v[6]));
     if(hybrid){
      // Sparse stereo room responses: sum of delayed, weighted impulses per room.
      float early=0;
      for(int j=0;j<32;++j){int k=(j*31+j*j*17+int(v[2])*47+a*13)%127;
       float tap=base+sr*(.0028f+.0021f*v[2])*(j+.008f*k);
       early+=c.delay.tap(tap)*((k&1)?1:-1)*.43f/(1+.18f*j);}
      lr[a]=early;
     }
    }
    for(int j=0;j<8;++j){ret[j]=damp[j].lp(lines[j].tap(lengths[j]),coeff(16500*std::exp2(-.049f*v[hybrid?4:3])));sum+=ret[j];}
    float wet[2]{};
    for(int j=0;j<8;++j){float diffuse=hybrid?.93f:v[4]*.01f;float refl=mix(ret[(j+3)%8],sum*.25f-ret[j],diffuse);
     lines[j].push((j&2?-1:1)*feed[j%2]*.5f+refl*decays[j]);wet[j%2]+=ret[j]*(j&4?-.5f:.5f);}
    for(int a:{0,1})y[a]=hybrid?mix(lr[a],wet[a],v[3]*.01f):wet[a];width(v[hybrid?6:7]);break;}
   case Limiter:{
    float ceil=db(v[1]),g=db(v[0]);float target[2]{};
    for(int a:{0,1}){
     float pk=std::abs(v[3]>=4.999f?x[a]:ch[a].dry.tap(1+dryDelay-msToSamples(v[3])))*g;
     target[a]=max(pk,std::abs(dry[a])*g);
    }
    float high=max(target[0],target[1]);
    stereo([&](auto& c,float,int a){
     float desired=knee(level(mix(target[a],high,.01f*v[4]))-v[1],0,100000,v[5]?5:0);
     c.reduction=desired>c.reduction?desired:c.reduction*(1-rel);gr=max(gr,c.reduction);
     return clamp(dry[a]*g*db(-c.reduction),-ceil,ceil);
    });break;}
   case Looper:{
    float rot[2]{};
    if(run==1&&recorded<int(loop.size()/2)){int j=recorded++;
     loop[2*j]=x[0];loop[2*j+1]=x[1];pos=recorded;
     int k=min(255,int(256.*j/max(limit,1)));d.loop[k]=max(d.loop[k].load(),absIn);
     if(recorded>=limit){run=2;pos=0;}
    }else if((run==2||run==3)&&recorded){
     if(pos>=recorded||pos<0)pos=0;
     int j=int(pos);
     for(int a:{0,1}){float& f=loop[2*j+a];if(run==3)f=clamp(f*.01f*v[1]+x[a],-4.f,4.f);rot[a]=mix(f,loop[2*((j+1)%recorded)+a],float(pos-j));}
     pos+=(v[3]?-1:1)*(v[4]==0?.5:v[4]==1?1:2);if(pos>=recorded)pos=std::fmod(pos,recorded);if(pos<0)pos+=recorded;
     auto k=clamp(int(256.*j/recorded),0,255);d.loop[k]=max(std::abs(rot[0]),std::abs(rot[1]));
    }
    for(int a:{0,1})y[a]=(rot[a]*v[2]+x[a]*v[5])*.01f*db(v[6]);break;}
   case SpectralRes:case SpectralTime:
    stereo([&](auto& c,float s,int){return c.fft->run(s,kind,sr,v);});break;
   case Utility:{
    if(v[3]==1)y[1]=y[0];if(v[3]==2)y[0]=y[1];if(v[3]==3)std::swap(y[0],y[1]);if(v[3]==4)y[0]=y[1]=mid;if(v[3]==5){y[0]=(x[0]-x[1])*.5f;y[1]=-y[0];}
    if(v[5]){float sub=ch[0].tone[0].lp((y[0]-y[1])*.5f,coeff(v[6]));y[0]-=sub;y[1]+=sub;}
    width(v[0]);for(int a:{0,1})y[a]*=(v[7]?0.f:db(v[2]))*min(1.f,1+(a?1:-1)*.01f*v[1])*((int(v[4])&(a+1))?-1:1);break;}
   case Vinyl:{
    flutter=frac(flutter+5.33f/sr);float delay=1+sr*(v[3]*.00003f*(1+std::sin(phase*tau))+v[4]*.000003f*(1+std::sin(flutter*tau)));
    if(randf()>1-1.6f*v[2]/sr)noise=rnd*v[2]*.003f;noise*=.79f;
    stereo([&](auto& c,float s,int){c.delay.push(s);float a=c.delay.tap(delay),high=a-c.old;c.old=a;
     return c.tone[0].lp(sat(db(v[0])*a+v[1]*.02f*high*high)+noise,coeff(v[5]))*db(v[6]);});break;}
   case Vocoder:{
    osc=frac(osc+v[1]/sr);float carrier=v[0]==0?2*osc-1:v[0]==1?rnd:v[0]==2?(sl?.5f*(sideL+sideR):0):(osc<.5f?.8f:-.8f);
    float sum=0;for(int j=0;j<nb;++j){
     float m=std::abs(ch[0].filt[j].tick(mid,2)),&en=fdenv[j];en+=(m>en?atk:rel)*(m-en);
     sum+=en*ch[1].filt[j].tick(carrier+(j>nb*.67f?v[5]*.01f*rnd:0),2);
    }
    y[0]=y[1]=sat(sum*4*db(v[7]));break;}
   default:break;
  }
  float blend=wetIndex>=0?v[wetIndex]*.01f:1;
  for(int a:{0,1}){
   float sample=mix(dry[a],y[a],blend);y[a]=std::isfinite(sample)?sample:0;peak[a]=max(peak[a],std::abs(y[a]));
  }
  maxGR=max(maxGR,gr);left[i]=y[0];if(right)right[i]=y[1];sumL+=y[0]*y[0];sumR+=y[1]*y[1];dot+=y[0]*y[1];
  float scope=(y[0]+y[1])*.5f;if(kind==Spectrum&&v[4])scope=v[4]==3?.5f*(y[0]-y[1]):y[int(v[4])-1];
  d.wave[(wp++)&4095].store(scope,std::memory_order_relaxed);
  if(wp%512==0)d.reduction[gp++&255].store(kind==Follower?follow:gr,std::memory_order_relaxed);
  phase=frac(phase+phaseStep);
 }
 prior=dest;first=false;d.wp.store(wp,std::memory_order_release);d.gp=gp;
 float fall=std::exp(-float(n)/(.18f*sr));
 d.corr=dot/std::sqrt(sumL*sumR+1e-12f);d.in=max(inMax,d.in.load()*fall);d.out=max(max(peak[0],peak[1]),d.out.load()*fall);
 d.left=max(peak[0],d.left.load()*fall);d.right=max(peak[1],d.right.load()*fall);d.gr=max(maxGR,d.gr.load()*fall);d.pitch=pitch.hz;d.conf=pitch.confidence;d.phase=kind==Tuner?osc:phase;d.motion=follow;
 for(int j=0;j<nb;j++)d.bands[j]=fdenv[j];
 if(kind==Multiband||kind==Three)for(int j=0;j<3;++j)d.bands[j]=envBand[j];
 if(kind==Looper){d.run=run;d.loopPos=float(pos/max(1,run==1?limit:recorded));d.duration=recorded/sr;}
}
}
