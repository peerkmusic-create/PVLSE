#pragma once
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <vector>
#include <fstream>
#include <filesystem>
#include <string>
namespace pulse {
enum {Bypass,Mix,Grid,Swing,Depth,Output,First,Count=First+8*16};
constexpr const char* names[]={"Bypass","Mezcla","Rejilla","Swing","Intensidad","Salida"};
constexpr const char* rows[]={"GATE","DUCK","REPEAT 2","REPEAT 4","REVERSE","LOW PASS","DRIVE","PAN"};
constexpr double steps[]={.125,.25,.5};
inline double sat(double x){return std::clamp(x,0.,1.);}
inline int step(double a){return int(std::round(a*2));}
using Params=std::array<double,Count>;
inline Params preset(int i){
 Params p{};p[Grid]=.5;p[Mix]=1;p[Depth]=1;p[Output]=.8;
 auto on=[&](int lane,int mask,double v=1.){for(int j=0;j<16;++j)if(mask&(1<<j))p[First+lane*16+j]=v;};
 switch(i){case 1:on(1,0x1111);on(7,0x4444,.5);on(6,0x8080,.5);p[Swing]=.3;break;
 case 2:on(0,0x2288);on(2,0x4080);on(3,0x8000);on(4,0x0800);on(7,0x4444);break;
 case 3:on(1,0x1111);on(5,0x7777,.5);on(4,0xc0c0);on(6,0x8888,.5);p[Mix]=.78;break;
 case 4:on(5,0x0f00);on(4,0x1000);on(2,0x2000);on(3,0xc000);on(6,0xe000,.5);break;}
 return p;
}
struct Track {
 std::vector<std::array<float,2>> pcm;
 double rate=44100;
 bool load(const std::filesystem::path& file){
  std::ifstream f(file,std::ios::binary|std::ios::ate);auto n=f.tellg();if(n<44||n>268435456)return false;
  std::vector<uint8_t> v(size_t(n),0);f.seekg(0);if(!f.read((char*)v.data(),n))return false;
  auto u=[&](size_t k,int len=4){uint32_t a=0;for(int j=0;j<len;j++)a|=uint32_t(v[k+j])<<(j*8);return a;};
  auto tag=[&](size_t k,const char* s){return !memcmp(v.data()+k,s,4);};
  if(!tag(0,"RIFF")||!tag(8,"WAVE"))return false;
  int kind=0,ch=0,bits=0;size_t pos=0,bytes=0;
  for(size_t i=12;i+8<=v.size();){
   size_t b=u(i+4);if(i+8+b>v.size())return false;
   if(tag(i,"fmt ")&&b>=16){kind=u(i+8,2);ch=u(i+10,2);rate=u(i+12);bits=u(i+22,2);if(kind==65534&&b>=40)kind=u(i+32,2);}
   if(tag(i,"data")){bytes=b;pos=i+8;}i+=8+b+(b&1);
  }
  if(ch<1||ch>2||rate<8000||rate>384000||!pos||!((kind==1&&(bits==16||bits==24||bits==32))||(kind==3&&bits==32)))return false;
  int width=bits/8;size_t frames=bytes/(ch*width);if(!frames||frames>35000000)return false;
  pcm.resize(frames);
  for(auto& s:pcm){
   for(int k=0;k<ch;k++){
    uint32_t raw=u(pos,width);pos+=width;float sample;
    if(kind==3)memcpy(&sample,&raw,4);else sample=float(int32_t(raw<<(32-bits))/2147483648.);
    s[k]=std::isfinite(sample)?std::clamp(sample,-1.f,1.f):0.f;
   }
   if(ch==1)s[1]=s[0];
  }return true;
 }
};
struct Engine {
 double sr=48000,stepSamples=6000,phase=0,lp[2]{},gate=1,fade=0,sw=0,power=0,bpower=0,trim=1,peak=0;int last=-1,head=0,count=0,anchor=0,startAvail=0;
 std::vector<std::array<double,2>> ring;
 std::array<double,8> lane{};
 bool prepare(double s){if(!(s>=8000&&s<=384000))return false;sr=s;try{ring.assign(size_t(s*2.4)+32,{});}catch(...){return false;}reset();return true;}
 void reset(){head=count=0;last=-1;anchor=startAvail=0;lane={};lp[0]=lp[1]=0;gate=1;fade=sw=power=bpower=peak=0;trim=1;}
 double old(int c,int stepsBack)const{
  if(stepsBack>startAvail||stepsBack<1)return 0;
  return ring[(anchor+int(ring.size())-stepsBack)%int(ring.size())][c];
 }
 void fx(const Params& p,double beat,double bpm,double* y){
  const double grid=steps[step(p[Grid])],swing=p[Swing]*.40;
  const double pair=beat/(grid*2),inside=(pair-std::floor(pair))*2;
  const int second=inside>=(1+swing);
  const int z=(int(std::fmod(std::floor(pair),8.)+8)%8)*2+second;
  const double span=second?1-swing:1+swing;
  const double u=std::clamp((inside-(second?1+swing:0))/span,0.,.99999999);
  phase=(z+u)/16.;
  stepSamples=sr*grid*60./bpm;
  if(z!=last){last=z;anchor=head;startAvail=count;}
  int length=std::max(2,int(stepSamples+.5));
  const double smooth=std::min(1.,500./sr);
  for(int j=0;j<8;j++){
    double target=p[First+j*16+z]*p[Depth];
    if(j==1)target*=std::pow(1-u,2);
    if(j==2||j==3||j==4){
      int split=j==2?2:j==3?4:1;double w=u*split-std::floor(u*split);
      target*=std::min(1.,std::min(w,1.-w)*span*stepSamples*650./(split*sr));
      lane[j]=startAvail<length?0:target;
    }else lane[j]+=smooth*(target-lane[j]);
  }
  double k=.5*(1+std::cos(u*6.28318530718));
  gate+=smooth*((1-lane[0]*(u>.48))*(1-.98*lane[1])-gate);
  for(int c=0;c<2;c++){
    const double input=y[c];double v=input;
    double m=p[Mix];ring[head][c]=input;
    for(int j=2;j<=4;j++)if(lane[j]>0){
     int r=j==2?2:j==3?4:1;
     double w=u*r-std::floor(u*r);
     int back=(j==4)?1+int(w*(length-1)):std::max(1,int((1-w)*length/r));
     v+=lane[j]*(old(c,back)-v);
    }
    lp[c]+=(.018+.12*(1-lane[5]))*(v-lp[c]);v+=lane[5]*(lp[c]-v);
    if(lane[6]>1e-6)v+=lane[6]*(std::tanh(v*4.)*.65-v);
    double pan=(z/2%2?1.:-1.)*(.65+.35*k)*lane[7];v*=gate*(1-std::max(0.,c==0?pan:-pan));
    y[c]=p[Bypass]>=.5?input:(input+m*(v-input))*std::pow(10.,(p[Output]*30.-24.)/20.);
  }
  if(++head==int(ring.size()))head=0;count=std::min(count+1,int(ring.size()));
 }
 void compare(double* y,const Track* r,double sample,bool listen,bool match){
  double ref[2]{};
  if(r&&!r->pcm.empty()){
    double b=sample*r->rate/sr;
    b=std::fmod(std::max(0.,b),double(r->pcm.size()));auto j=size_t(b);auto k=(j+1)%r->pcm.size();
    for(int c=0;c<2;c++)ref[c]=r->pcm[j][c]+(b-j)*(r->pcm[k][c]-r->pcm[j][c]);
  }
  double alpha=1./(sr*1.5);
  power+=alpha*(.5*(y[0]*y[0]+y[1]*y[1])-power);
  bpower+=alpha*(.5*(ref[0]*ref[0]+ref[1]*ref[1])-bpower);
  double gain=match&&power>1e-8&&bpower>1e-8?std::clamp(std::sqrt(power/bpower),.125,2.):1.;
  trim+=.0002*(gain-trim);
  fade=std::clamp(fade+(listen?1.:-1.)*180/sr,0.,1.);
  for(int c=0;c<2;c++)y[c]+=fade*(std::clamp(ref[c]*trim,-1.,1.)-y[c]);
 }
};
}
