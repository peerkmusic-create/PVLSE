#pragma once
#include <array>
#include <complex>
#include <cmath>
#include <algorithm>
#include <cstdint>
namespace chop {
constexpr double pi=3.14159265358979323846;
constexpr int N=2048, H=N/4;
inline float finite(float x){return std::isfinite(x)?x:0.f;}
inline double phase(double x){return x-std::floor(x);}
inline double division(int i){static constexpr double v[]={4,6,8./3,2,3,4./3,1,1.5,2./3,.5,.75,1./3,.25,.375,1./6,.125,.1875,1./12,.0625,.09375,1./24};return v[std::clamp(i,0,20)];}
inline float curve(double p,int s){p=phase(p);switch(s){case 0:return p<.5?1.f:0.f;case 1:return float(.5+.5*std::tanh(4*std::sin(2*pi*p)));case 2:return float(.5-.5*std::cos(2*pi*p));case 3:return float(std::exp(-8*p));default:return float(p);}}
struct Smooth {float x=0, a=.001f;void setup(double sr,double ms){a=float(1-std::exp(-1/(sr*ms*.001)));}float run(float t){x+=a*(t-x);if(std::abs(t-x)<1e-4f*std::max(1.f,std::abs(t)))x=t;return x;}};
// Fixed-storage radix-2 FFT. No plan creation, locks or allocation in process().
struct Spectral {
 std::array<float,N> input{},ola{},win{};std::array<std::complex<float>,N> bins{};
 std::array<std::complex<float>,N/2> tw{};
 std::array<float,N/2+1> logMag{},env{},temp{},previousPhase{},synthesisPhase{},magnitudes{},frequencies{};std::array<std::complex<float>,N> shifted{};int pos=0,count=0;double sr=48000;
 void prepare(double rate){sr=rate;input.fill(0);ola.fill(0);pos=count=0;previousPhase.fill(0);synthesisPhase.fill(0);for(int i=0;i<N;++i)win[i]=float(.5-.5*std::cos(2*pi*i/N));for(int i=0;i<N/2;++i)tw[i]=std::polar(1.f,float(-2*pi*i/N));}
 void fft(bool inverse){for(int i=1,j=0;i<N;++i){int b=N>>1;for(;j&b;b>>=1)j^=b;j^=b;if(i<j)std::swap(bins[i],bins[j]);}for(int len=2;len<=N;len*=2){int half=len/2;for(int i=0;i<N;i+=len)for(int j=0;j<half;++j){auto w=tw[j*N/len];if(inverse)w=std::conj(w);auto a=bins[i+j],b=bins[i+j+half]*w;bins[i+j]=a+b;bins[i+j+half]=a-b;}}if(inverse)for(auto& b:bins)b/=float(N);}
 void average(const std::array<float,N/2+1>&src,std::array<float,N/2+1>&dst,int r){double sum=0;for(int j=-r;j<=r;++j)sum+=src[std::clamp(j,0,N/2)];for(int i=0;i<=N/2;++i){dst[i]=float(sum/(2*r+1));sum-=src[std::clamp(i-r,0,N/2)];sum+=src[std::clamp(i+r+1,0,N/2)];}}
 float process(float x,float semitones,float pitch){float out=ola[pos];ola[pos]=0;input[pos]=x;int next=(pos+1)%N;if(++count==H){count=0;for(int i=0;i<N;++i)bins[i]={input[(next+i)%N]*win[i],0};fft(false);
 if(std::abs(semitones)>.0001f){for(int i=0;i<=N/2;++i)logMag[i]=std::log(std::max(1e-5f,std::abs(bins[i])));int r=std::clamp(int(350*N/sr),3,64);average(logMag,temp,r);average(temp,env,r);float ratio=std::pow(2.f,semitones/12.f);double before=0,after=0;
 for(int i=1;i<N/2;++i){before+=std::norm(bins[i]);float src=std::clamp(i/ratio,0.f,float(N/2));int k=int(src);float e=env[k]+(env[std::min(k+1,N/2)]-env[k])*(src-k);float g=std::exp(std::clamp(e-env[i],-2.0723f,2.0723f));bins[i]*=g;after+=std::norm(bins[i]);}
 float norm=float(std::sqrt((before+1e-12)/(after+1e-12)));norm=std::clamp(norm,.25f,4.f);for(int i=1;i<N/2;++i){bins[i]*=norm;bins[N-i]=std::conj(bins[i]);}}

 // Phase-vocoder transposition: remap magnitudes and propagate instantaneous frequency.
 float ratio=std::pow(2.f,pitch/12.f);magnitudes.fill(0);frequencies.fill(0);shifted.fill({0,0});
 for(int i=0;i<=N/2;++i){float angle=std::arg(bins[i]);float expected=float(2*pi*i*H/N);float delta=std::remainder(angle-previousPhase[i]-expected,float(2*pi));previousPhase[i]=angle;float freq=i+delta*float(N/(2*pi*H));float dest=i*ratio;int k=int(dest);float fraction=dest-k;float mag=std::abs(bins[i]);for(int j=0;j<2;++j){int index=k+j;if(index>0&&index<N/2){float weight=mag*(j?fraction:1-fraction);magnitudes[index]+=weight;frequencies[index]+=weight*freq*ratio;}}}
 float blend=std::min(1.f,std::abs(pitch)/.1f);double beforePitch=0,afterPitch=0;
 for(int i=1;i<N/2;++i){if(blend<.001f)synthesisPhase[i]=std::arg(bins[i]);else if(magnitudes[i]>1e-8f)synthesisPhase[i]=std::remainder(synthesisPhase[i]+float(2*pi*H/N)*frequencies[i]/magnitudes[i],float(2*pi));shifted[i]=std::polar(magnitudes[i],synthesisPhase[i]);beforePitch+=std::norm(bins[i]);afterPitch+=std::norm(shifted[i]);}
 if(blend>0){float scale=std::clamp(float(std::sqrt((beforePitch+1e-12)/(afterPitch+1e-12))),.25f,4.f);for(int i=1;i<N/2;++i){bins[i]=(1-blend)*bins[i]+blend*scale*shifted[i];bins[N-i]=std::conj(bins[i]);}}
 fft(true);for(int i=0;i<N;++i)ola[(next+i)%N]+=bins[i].real()*win[i]*(2.f/3.f);}
 pos=next;return finite(out);}
};
struct SVF {float s1=0,s2=0;float run(float x,float g,float q,int mode){float k=1/q,a=1/(1+g*(g+k));float v1=a*(s1+g*(x-s2));float v2=s2+g*v1;s1=2*v1-s1;s2=2*v2-s2;return mode==0?v2:mode==1?x-k*v1-v2:v1;}};
struct Reverb {
 struct Delay{std::array<float,16384> b{};int p=0,n=1;float low=0;float comb(float x,float fb){float y=b[p];low=.25f*y+.75f*low;b[p]=x+fb*low;if(++p==n)p=0;return y;}float allpass(float x){float y=b[p];b[p]=x+.5f*y;if(++p==n)p=0;return y-x;}void reset(int len){b.fill(0);p=0;low=0;n=std::clamp(len,1,16384);}};
 std::array<std::array<Delay,8>,2> combs;std::array<std::array<Delay,4>,2> aps;
 void prepare(double sr){int c[]={1116,1188,1277,1356,1422,1491,1557,1617},a[]={556,441,341,225};for(int ch=0;ch<2;++ch){for(int i=0;i<8;++i)combs[ch][i].reset(int((c[i]+23*ch)*sr/44100));for(int i=0;i<4;++i)aps[ch][i].reset(int((a[i]+23*ch)*sr/44100));}}
 std::array<float,2> run(float l,float r,float size){std::array<float,2>out{};float x=(l+r)*.015f;float fb=.60f+.36f*size;for(int ch=0;ch<2;++ch){float y=0;for(auto& d:combs[ch])y+=d.comb(x,fb);for(auto& d:aps[ch])y=d.allpass(y);out[ch]=y;}return out;}
};
enum P {Speed,Mix,Shape,StutterOn,Formant,FormantOn,FilterMode,Cutoff,Res,FilterOn,Size,Amount,ReverbOn,ChainSpeed,Depth,Recovery,ChainOn,Wet,Gain,Bypass,Tempo,MidiOn,Reduced,Pitch,Bend,BendRange,PitchOn,Count};
using Values=std::array<float,Count>;
inline Values defaults(){return {12,1,0,1,0,0,0,18000,.707f,0,.4f,.2f,0,6,.5f,.5f,0,1,0,0,130,0,0,0,0,2,1};}
struct Engine {
 std::array<Spectral,2>spec;Reverb reverb;std::array<SVF,2>filter;std::array<std::array<float,N>,2>dry{};int pos=0;double sr=48000,freePpq=0;std::array<Smooth,Count> sm;Smooth gate,midiSmooth;
 float inputPeak=0,outputPeak=0,lastGate=1;double lastPhase=0;
 void prepare(double rate,const Values&v){sr=rate;pos=0;freePpq=0;for(auto&s:spec)s.prepare(sr);reverb.prepare(sr);for(auto&f:filter)f={};for(auto&d:dry)d.fill(0);for(int i=0;i<Count;++i){sm[i].setup(sr,15);sm[i].x=v[i];}gate.setup(sr,.35);gate.x=1;midiSmooth.setup(sr,15);midiSmooth.x=0;inputPeak=outputPeak=0;}
 void process(float* const*audio,int channels,int samples,const Values&v,double ppq,double bpm,bool playing,float midiBend=0){double step=bpm/(60*sr);inputPeak=outputPeak=0;for(int n=0;n<samples;++n){Values x;for(int j=0;j<Count;++j)x[j]=sm[j].run(v[j]);float bendValue=midiSmooth.run(midiBend);double musical=ppq+(n-N)*step;double ph=phase(musical/division(int(v[Speed])));float mod=gate.run(playing?curve(ph,int(v[Shape])):1.f);lastGate=mod;lastPhase=ph;
 std::array<float,2> original{},wet{};float g=float(std::tan(pi*std::clamp(double(x[Cutoff]),20.,sr*.45)/sr));
 for(int ch=0;ch<channels;++ch){float in=finite(audio[ch][n]);inputPeak=std::max(inputPeak,std::abs(in));original[ch]=dry[ch][pos];dry[ch][pos]=in;float spectral=spec[ch].process(in,x[Formant]*x[FormantOn],(x[Pitch]+std::clamp(x[Bend]+bendValue,-1.f,1.f)*x[BendRange])*x[PitchOn]);float f=filter[ch].run(spectral,g,std::clamp(x[Res],.5f,8.f),int(v[FilterMode]));wet[ch]=spectral+(f-spectral)*x[FilterOn];wet[ch]*=1+x[Mix]*x[StutterOn]*(mod-1);}
 auto rv=reverb.run(wet[0],channels==2?wet[1]:wet[0],x[Size]);double cp=phase(musical/division(int(v[ChainSpeed])));float duck=playing?float(1-x[Depth]*std::exp(-cp/(.02+.43*x[Recovery]))):1;float pumping=1+x[ChainOn]*(duck-1);float masterWet=x[Wet]*(1-x[Bypass]);float gain=std::pow(10.f,x[Gain]*(1-x[Bypass])/20.f);
 for(int ch=0;ch<channels;++ch){float effected=(wet[ch]+x[Amount]*x[ReverbOn]*rv[ch])*pumping;float out=(original[ch]+masterWet*(effected-original[ch]))*gain;if(v[Wet]==0 && x[Wet]<.000001f)out=original[ch];if(v[Bypass]>0.5f && x[Bypass]>.999999f)out=original[ch];audio[ch][n]=finite(out);outputPeak=std::max(outputPeak,std::abs(audio[ch][n]));}pos=(pos+1)%N;}
 freePpq=ppq+samples*step;
 }
};
}
