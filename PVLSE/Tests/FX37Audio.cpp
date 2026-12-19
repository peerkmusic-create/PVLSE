#include "../Source/PVLSEFX/Bank.h"
#include <iostream>
#include <iomanip>
#include <cassert>
#include <cmath>
#include <random>
using namespace pvfx;
int main(){
 int failures=0,cases=0;std::mt19937 rng(37);
 for(auto& d:list()){
  assert(&d==&def(d.kind)&&d.controls.size()<=maxParams);
  double difference=0,maxPeak=0,detected=0;
  for(int rate:{44100,48000,96000}){
   Engine e(d.kind);e.prepare(rate);
   Values v{};
   for(int n=0;n<int(d.controls.size());++n)v[n]=d.controls[n].initial;
   int t=0;float l[512],r[512],s[512],old[512],oldR[512];
   if(d.kind==Three)v[5]=1; if(d.kind==Utility)v[0]=0; if(d.kind==Looper)e.command=1;
   while(t<rate*2){
    int n=std::min(t%2==0?257:512,rate*2-t);
    if(d.kind==Looper&&t>=rate/2&&t<rate/2+512)e.command=2;
    for(int j=0;j<n;++j){double time=double(t+j)/rate;
     float f=std::sin(time*2*3.14159265359*220)*.51f;
     if(d.kind!=Tuner&&d.kind!=AutoShift)f+=float(.15*std::cos(time*28200)+.25*std::exp(-std::fmod(time,.21)*30)*std::sin(time*310));
     l[j]=old[j]=f;r[j]=oldR[j]=f*.8f;s[j]=std::sin(time*580)*.85;
    }
    e.process(v,l,r,n,140,140.*t/(60.*rate),s,s);
    for(int j=0;j<n;++j){if(!std::isfinite(l[j]+r[j]))failures++;maxPeak=std::max(maxPeak,double(std::max(std::abs(l[j]),std::abs(r[j]))));difference+=std::abs(l[j]-old[j])+std::abs(r[j]-oldR[j]);}t+=n;
   }
   if(d.kind==Tuner||d.kind==AutoShift){detected=e.display.pitch;if(std::abs(detected-220)>2)failures++;}
   if(d.kind==Limiter&&maxPeak>.892)failures++;
   if(d.kind==Looper){auto save=e.captureLoop();if(save.size()<size_t(rate*.9))failures++;}
   for(int b=0;b<48;++b){
    for(int j=0;j<int(d.controls.size());++j)v[j]=d.controls[j].at(b==0?0.f:b==1?1.f:float(rng()%10000)/9999.f);
    for(int j=0;j<512;++j){l[j]=old[j];r[j]=oldR[j];}
    e.process(v,l,b%2?r:nullptr,512,90+2*b,.5*b);
    for(auto x:l)if(!std::isfinite(x))failures++;
    cases++;
   }
   cases++;
  }
  bool meter=d.kind==Tuner||d.kind==Spectrum;
  if((difference<.01&&!meter)||(meter&&difference>.05)||maxPeak==0)++failures;
  std::cout<<d.title<<"\t"<<std::fixed<<std::setprecision(3)<<maxPeak<<"\t"<<difference<<"\t"<<detected<<"\t"<<failures<<std::endl;
 }
 std::cout<<"Cases "<<cases<<" errors "<<failures<<std::endl;
 return failures?1:0;
}
