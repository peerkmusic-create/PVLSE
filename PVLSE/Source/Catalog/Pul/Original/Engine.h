#pragma once
#include "Fir.h"
#include <complex>
namespace pul {
constexpr double pi=3.14159265358979323846;
constexpr int lowHz[]={20,30,60,100},highHz[]={3000,4000,5000,8000,10000,12000,16000},cutHz[]={5000,10000,20000};
struct Params {double low=60,boost=0,cut=0,high=8000,air=0,width=.6,cutFreq=10000,roll=0,drive=0,trim=0,on=1;};
struct Coeff {
 double b0=1,b1=0,b2=0,a1=0,a2=0;
 double db(double hz,double sr) const{
   auto z=std::polar(1.,-2*pi*hz/sr);
   return 20*std::log10(std::abs((b0+b1*z+b2*z*z)/(1.+a1*z+a2*z*z)));
 }
};
enum class Type{Low,Peak,High};
inline Coeff design(Type type,double freq,double db,double q,double sr){
 if(std::abs(db)<1.e-8)return {};
 double w=2*pi*std::clamp(freq,5.,sr*.475)/sr, c=std::cos(w), A=std::pow(10.,db/40),alpha=std::sin(w)/(2*q);
 double h=2*std::sqrt(A)*alpha,b0,b1,b2,a0,a1,a2;
 if(type==Type::Peak){b0=1+alpha*A;b1=-2*c;b2=1-alpha*A;a0=1+alpha/A;a1=b1;a2=1-alpha/A;}
 else if(type==Type::Low){b0=A*((A+1)-(A-1)*c+h);b1=2*A*((A-1)-(A+1)*c);b2=A*((A+1)-(A-1)*c-h);a0=(A+1)+(A-1)*c+h;a1=-2*((A-1)+(A+1)*c);a2=(A+1)+(A-1)*c-h;}
 else{b0=A*((A+1)+(A-1)*c+h);b1=-2*A*((A-1)+(A+1)*c);b2=A*((A+1)+(A-1)*c-h);a0=(A+1)-(A-1)*c+h;a1=2*((A-1)-(A+1)*c);a2=(A+1)-(A-1)*c-h;}
 return {b0/a0,b1/a0,b2/a0,a1/a0,a2/a0};
}
inline std::array<Coeff,4> bands(const Params&p,double sr){
 return {design(Type::Low,p.low*1.65,p.boost,1.05,sr),design(Type::Low,p.low*4,-p.cut,.7071,sr),design(Type::Peak,p.high,p.air,3.0*std::pow(.15,p.width),sr),design(Type::High,p.cutFreq,-p.roll,.7071,sr)};
}
struct Delay {std::array<float,64> z{};int i=0;float tick(float x){float out=z[i];z[i]=x;i=(i+1)%64;return out;}};
struct Channel{
 std::array<double,4> z1{},z2{};std::array<double,65> hist{};int head=0;
 fir::Decimator dec;Delay clean,dry;double last=0,dc=0;
 float process(float x,const std::array<Coeff,4>& filters,const std::array<float,257>& kernel,double drive,double mix,double trim,double on,double pole){
   double y=x;
   for(int i=0;i<4;i++){const auto &f=filters[i];double out=f.b0*y+z1[i];z1[i]=f.b1*y-f.a1*out+z2[i];z2[i]=f.b2*y-f.a2*out;y=out;}
   double delayed=clean.tick(float(y)),original=dry.tick(x);
   hist[head]=y;float wet=0;constexpr double bias=.16;
   for(int ph=0;ph<4;ph++){double up=0;int j=head;for(int k=ph;k<257;k+=4){up+=hist[j]*kernel[k];if(--j<0)j=64;}
     double v=(std::tanh(4*up*drive+bias)-std::tanh(bias))/(drive*(1-std::tanh(bias)*std::tanh(bias)));
     dec.push(float(v));if(ph==0)wet=dec.read(kernel);}
   head=(head+1)%65;dc=wet-last+pole*dc;last=wet;
   return float(original+on*(trim*(delayed+mix*(dc-delayed))-original));
 }
};
class Engine{
 double sr=48000,pole=.999,slow=.02,fast=.001,drive=1,mix=0,trim=1,on=1;int countdown=0;
 Params current{},target{};std::array<Coeff,4> filters{};std::array<Channel,2> channels{};const std::array<float,257> kernel=fir::kernel();
 void step(){
   auto smooth=[&](double& a,double b){a+=slow*(b-a);if(std::abs(a-b)<1.e-7)a=b;};
   smooth(current.low,target.low);smooth(current.boost,target.boost);smooth(current.cut,target.cut);
   smooth(current.high,target.high);smooth(current.air,target.air);smooth(current.width,target.width);smooth(current.cutFreq,target.cutFreq);smooth(current.roll,target.roll);
   filters=bands(current,sr);
 }
public:
 void reset(double rate,Params p={}){sr=rate;pole=std::exp(-2*pi*5/sr);slow=1-std::exp(-32./(.015*sr));fast=1-std::exp(-1./(.012*sr));channels={};target=current=p;filters=bands(p,sr);countdown=0;drive=std::pow(10.,p.drive/20);mix=std::min(1.,p.drive/3.);trim=std::pow(10.,p.trim/20);on=p.on;}
 void configure(Params p){target=p;}
 void block(float* const* buffers,int nc,int n){
   double targetDrive=std::pow(10.,target.drive/20),targetMix=std::min(1.,target.drive/3.),targetTrim=std::pow(10.,target.trim/20);
   for(int i=0;i<n;i++){if(countdown--==0){step();countdown=31;}
     drive+=fast*(targetDrive-drive);mix+=fast*(targetMix-mix);trim+=fast*(targetTrim-trim);on+=fast*(target.on-on);
     for(int c=0;c<nc;c++)buffers[c][i]=channels[c].process(buffers[c][i],filters,kernel,drive,mix,trim,on,pole);
   }
 }
};
}
