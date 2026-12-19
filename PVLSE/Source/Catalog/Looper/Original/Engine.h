#pragma once
#include <vector>
#include <array>
#include <algorithm>
#include <cmath>
struct Engine {
 double sr=48000; int head=0,valid=0,start=0,captured=0,pos=0,division=2,roll=0; bool active=false,request=false,pending=false; double due=0,lastBeat=-1,elapsed=0; float blend=0; std::array<float,2> smooth{}; std::array<std::vector<float>,2> ring;
 void prepare(double rate){sr=rate;for(auto& c:ring)c.assign((int)(sr*32),0);reset();}
 void reset(){head=valid=pos=captured=0;active=request=pending=false;blend=0;elapsed=0;lastBeat=-1;smooth={};}
 std::array<float,2> tick(float l,float r,double beat,double bpm,bool gate,int div,int quant,bool reverse,bool autoRoll,float wet,float fade,float gain,bool bypass){
  bpm=std::clamp(bpm,20.0,400.0); div=std::clamp(div,0,7);
  if(lastBeat>=0 && (beat<lastBeat-0.01 || beat-lastBeat>1.0)) reset(); lastBeat=beat;
  if(gate!=request){request=gate;pending=true; double q=quant==0?0:4.0/std::pow(2.0,quant-1);due=q>0?std::ceil((beat-1e-8)/q)*q:beat;}
  if(pending && beat+1e-9>=due && (!request || valid>=std::min((int)ring[0].size(),(int)std::ceil(sr*60/bpm*4/std::pow(2.0,div))))){pending=false;if(request && valid>0){active=true;captured=std::min(valid,(int)std::llround(sr*60/bpm*4));start=(head-captured+(int)ring[0].size())%ring[0].size();pos=0;roll=0;elapsed=0;}else active=false;}
  int n=std::max(1,std::min(captured,(int)std::llround(sr*60/bpm*4/std::pow(2.0,std::min(7,div+roll)))));
  if(autoRoll && active){elapsed+=1.0/sr;if(elapsed>=60/bpm){elapsed-=60/bpm;roll=std::min(7-div,roll+1);}}else roll=0;
  float target=active?wet:0;float step=1.0f/std::max(1.0,sr*fade/1000.0);blend+=std::clamp(target-blend,-step,step);
  std::array<float,2> in{l,r},out{};
  for(int c=0;c<2;++c){float loop=0;if(captured>0){int p=pos%n;int idx=reverse?n-1-p:p;loop=ring[c][(start+captured-n+idx)%ring[c].size()];int f=std::min(n/4,(int)(sr*fade/1000));if(f>0){float env=std::min(1.f,std::min((float)p/f,(float)(n-1-p)/f));loop*=std::max(0.f,env);}}out[c]=bypass?in[c]:(in[c]*(1-blend)+loop*blend)*gain;}
  if(active || blend>0){++pos;}else{for(int c=0;c<2;++c)ring[c][head]=in[c];head=(head+1)%ring[0].size();valid=std::min(valid+1,(int)ring[0].size());}
  return out;
 }
};
