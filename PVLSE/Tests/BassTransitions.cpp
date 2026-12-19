// Build twice, with the old and new BassEngine.cpp. No DAW, master or effects.
#include "BassEngine.h"
#include <iostream>
#include <vector>
#include <fstream>
#include <algorithm>
#include <cmath>
#include <cassert>
#include <string>
using namespace peerk;
struct Event {int sample,note,vel;};
static std::vector<float> render(int sr,int block,int kind,float release,bool legato,bool dump=false) {
 BassEngine engine; BassParams p; p.ampRelease=release;p.legato=legato;
 engine.prepare(sr);engine.setParameters(p);
 int off=kind==1?sr*8/10:sr*93/1000, on=kind==2?off+sr/1000:kind==3?off-sr/40:off;
 std::vector<Event> ev{{0,36,117},{off,36,0}};
 if(kind>=2){int next=kind==2?36:43;ev.push_back({on,next,79});ev.push_back({on+sr/7,next,0});}
 std::stable_sort(ev.begin(),ev.end(),[](auto a,auto b){return a.sample<b.sample;});
 std::vector<float> out(ev.back().sample+int(sr*release)+sr/50);
 auto it=ev.begin();
 for(int n=0;n<(int)out.size();n+=block){
  engine.setParameters(p);
  for(int i=n;i<std::min(n+block,(int)out.size());++i){
   while(it!=ev.end()&&it->sample==i){if(it->vel)engine.noteOn(it->note,it->vel/127.f);else engine.noteOff(it->note);++it;}
   out[i]=engine.renderSample();assert(std::isfinite(out[i]));
  }
 }
 if(dump){
  int end=ev.back().sample+int(sr*release);
  auto jump=[&](int i){return std::abs(out[i]-out[i-1]);};
  float peak=0;for(int i=end-1;i<=end+3;++i)peak=std::max(peak,jump(i));
  std::cout<<sr<<","<<kind<<","<<release<<","<<legato<<","<<jump(off)<<","<<jump(on)<<","<<peak<<","<<out.back()<<"\n";
 }
 assert(out.back()==0);
 return out;
}
int main(int argc,char** argv){
 std::cout<<"rate,case,release,legato,offDelta,nextDelta,endDelta,last\n";
 for(int sr:{44100,48000,96000}) for(int kind=0;kind<5;++kind)for(float rel:{.005f,.17f,.55f})for(bool legato:{false,true}){
  auto a=render(sr,64,kind,rel,legato,true);
  assert(a==render(sr,1024,kind,rel,legato));
  if(sr==48000&&argc>1&&legato)std::ofstream(std::string(argv[1])+std::to_string(kind)+"_"+std::to_string(int(rel*1000))+".raw",std::ios::binary).write((char*)a.data(),a.size()*4);
 }
}
