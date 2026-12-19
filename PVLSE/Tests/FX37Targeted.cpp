#include "../Source/PVLSEFX/Bank.h"
#include <iostream>
using namespace pvfx;
int main(){
 int fail=0;
 auto check=[&](bool ok, const std::string& msg){std::cout<<(ok?"PASS ":"FAIL ")<<msg<<std::endl;if(!ok)++fail;};
 auto params=[](Kind k){Values v{};int j=0;for(auto& c:def(k).controls)v[j++]=c.initial;return v;};
 auto signal=[](float hz){std::vector<float> audio(48000);
 for(int i=0;i<48000;++i)audio[i]=.32f*std::sin(6.283185307*hz*i/48000);
 return audio;};
 auto power=[](auto& v){double e=0;for(int i=24000;i<48000;++i)e+=v[i]*v[i];return std::sqrt(e/24000);};
 for(int j:{0,1,2}){Engine f(Three);f.prepare(48000);auto v=params(Three);
  auto a=signal(j==0?38:j==1?790:12800);auto b=a;
  f.process(v,b.data(),nullptr,48000,140,0);
  float dif=0;for(int i=0;i<48000;++i)dif=std::max(dif,std::abs(a[i]-b[i]));
  check(dif<.00001,"EQ Three unidad "+std::to_string(j+1));
  v[j+5]=1;f.process(v,b.data(),nullptr,48000,140,0);
  check(power(b)<power(a)*.5,"EQ Three kill "+std::to_string(j+1));
 }
 for(auto k:{Compressor,Glue,Gate,Vocoder}){
  Engine f(k),g(k);f.prepare(48000);g.prepare(48000);
  auto v=params(k);if(k==Vocoder){v[0]=2;v[5]=0;}
  auto a=signal(250),b=a,c=signal(180),zero=signal(0);
  f.process(v,a.data(),nullptr,48000,140,0,c.data(),c.data());
  g.process(v,b.data(),nullptr,48000,140,0,zero.data(),zero.data());
  check(std::abs(power(a)-power(b))>.002,std::string(def(k).title)+" sidechain");
 }
 for(auto k:{Tuner,Spectrum,AutoFilter,Reverb,Saturator,Grain,Chorus,Delay,Roar,Shifter,Hybrid}){
  Engine fx(k);fx.prepare(48000);auto v=params(k);if(k!=Tuner&&k!=Spectrum)v[def(k).controls.size()-1]=0;
  auto orig=signal(110),a=orig;fx.process(v,a.data(),nullptr,48000,140,0);
  float dif=0;for(int i=0;i<48000;++i)dif=std::max(dif,std::abs(a[i]-orig[i]));
  check(dif<.000001,std::string(def(k).title)+" señal seca");
 }
 Engine f(Looper);f.prepare(48000);auto v=params(Looper);v[0]=1;v[5]=0;v[6]=0;
 f.command=1;auto a=signal(110);f.process(v,a.data(),nullptr,48000,120,0);
 auto mem=f.captureLoop();check(mem.size()==48000&&power(a)>.2,"Looper longitud y reproducción");
 Engine clone(Looper);clone.prepare(48000);clone.restoreLoop(mem.data(),int(mem.size()/2),48000);auto b=signal(0);clone.process(v,b.data(),nullptr,48000,120,0);check(std::abs(power(a)-power(b))<.00001,"Looper recuperar audio");
 Engine lim(Limiter);lim.prepare(48000);auto opts=params(Limiter);auto c=signal(120);opts[1]=-9;opts[0]=20;
 lim.process(opts,c.data(),nullptr,48000,120,0);float peak=0;for(auto z:c)peak=std::max(peak,std::abs(z));check(peak<.35483&&peak>.35,"Limiter ceiling -9 dB");
 std::cout<<"FAILURES "<<fail<<std::endl;return fail?1:0;
}
