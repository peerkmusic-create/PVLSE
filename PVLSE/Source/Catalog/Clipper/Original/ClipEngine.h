#pragma once
#include <array>
#include <algorithm>
#include <cmath>
namespace ignite {
constexpr int factor=4, taps=257, latency=64;
inline float shape(float x,float knee) noexcept {
 const float a=std::abs(x), k=.45f*std::clamp(knee,0.f,1.f);
 float y;
 if(k<1.e-5f)y=std::min(a,1.f);
 else if(a<=1.f-k)y=a;
 else if(a>=1.f+k)y=1.f;
 else {const float d=1.f+k-a;y=1.f-d*d/(4.f*k);}
 return std::copysign(y,x);
}
inline double i0(double x) {double s=1,t=1;for(int k=1;k<40;++k){t*=x*x/(4.*k*k);s+=t;if(t<1e-16*s)break;}return s;}
inline std::array<float,taps> kernel(){
 std::array<float,taps> c{};double sum=0;
 for(int n=0;n<taps;++n){double m=n-128.,r=m/128.,v=(m==0?.2375:std::sin(2*3.141592653589793*.11875*m)/(3.141592653589793*m))*i0(9.*std::sqrt(std::max(0.,1.-r*r)))/i0(9.);c[n]=float(v);sum+=v;}
 for(auto& v:c)v=float(v/sum);return c;
}
struct Decimator {
 std::array<float,taps> history{};int index=0;
 void reset(){history.fill(0);index=0;}
 void push(float x){history[index]=x;if(++index==taps)index=0;}
 float read(const std::array<float,taps>& c) const noexcept {double s=0;int j=index-1;if(j<0)j=taps-1;for(int k=0;k<taps;++k){s+=double(c[k])*history[j];if(--j<0)j=taps-1;}return float(s);}
};
struct Channel {
 std::array<float,65> input{};std::array<float,latency> dry{};
 Decimator wet,delta;int inputIndex=0,dryIndex=0;
 void reset(){input.fill(0);dry.fill(0);wet.reset();delta.reset();inputIndex=dryIndex=0;}
 struct Result{float wet,delta,dry,reduction;};
 Result tick(float x,float drive,float knee,const std::array<float,taps>& c) noexcept {
  if(!std::isfinite(x))x=0;
  float delayed=dry[dryIndex];dry[dryIndex]=x;if(++dryIndex==latency)dryIndex=0;
  input[inputIndex]=x;float out=0,residual=0,gr=0;
  for(int phase=0;phase<factor;++phase){
   double up=0;int j=inputIndex;
   for(int k=phase;k<taps;k+=factor){up+=double(c[k])*input[j];if(--j<0)j=64;}
   float driven=float(up*factor)*drive,clipped=shape(driven,knee);
   if(std::abs(driven)>1.e-10f)gr=std::max(gr,20.f*std::log10(std::max(1.f,std::abs(driven)/std::max(std::abs(clipped),1.e-10f))));
   wet.push(clipped);delta.push(driven-clipped);
   if(phase==0){out=wet.read(c);residual=delta.read(c);}
  }
  if(++inputIndex==65)inputIndex=0;
  return {out,residual,delayed,gr};
 }
};
struct Engine {
 const std::array<float,taps> coefficients=kernel();std::array<Channel,2> channels;
 void reset(){for(auto& c:channels)c.reset();}
 Channel::Result tick(int ch,float x,float drive,float knee)noexcept{return channels[ch].tick(x,drive,knee,coefficients);}
};
}
