#pragma once
#include <array>
#include <vector>
#include <cmath>
#include <algorithm>
#include <cstdint>
#include <random>
namespace hg {
constexpr double pi=3.14159265358979323846;
struct Step { int slice=0, ratchet=1; float velocity=.85f, pitch=0; bool on=true, reverse=false, locked=false; };
using Pattern=std::array<Step,32>;
inline Pattern generate(Pattern old,int slices,int length,float density,float chaos,uint32_t seed) {
 std::mt19937 rng(seed); auto u=[&](){return float(rng()>>8)/16777216.f;};
 for(int i=0;i<32;++i) { if(old[i].locked)continue; auto& s=old[i]; s=Step{};
 s.on=i<length && (i%4==0 || u()<density); s.slice=std::min(slices-1,int((i%length)*slices/float(length)));
 if(u()<chaos)s.slice=int(rng()%std::max(1,slices));
 s.ratchet=u()<chaos*.18f?2:1; s.reverse=false;
 s.velocity= i%4==0 ? .95f : .48f+u()*.4f;
 s.pitch=0.f;
 }return old;
}
struct Sample { std::vector<float> l,r; double rate=44100; int size()const{return int(l.size());} };
struct Config {
 float pitch=0,fine=0,attack=0,release=30,volume=1.f,glide=0,stretch=1,cycle=35,phase=0,bendRange=2,bend=0;
 float start=0,end=1,loopStart=0,crushRate=32000,bits=8,modHz=4,modAmt=0;
 int root=60,poly=16,mode=0,modType=0,modShape=0;
 bool interp=true,reverse=false,velocity=true,gate=false,loop=false,pong=false,hold=false,thru=false,stretchOn=false,pitchMode=false,lofi=false;
};
struct Voice {
 bool active=false,releasing=false; int note=60,lo=0,hi=0,loopLo=0,dir=1;
 double pos=0,age=0,grainAge=0,grainStart=0,inc=1; float env=0,vel=1;
 bool reverse=false; float stepPitch=0; int cutFade=0;
};
class Engine {
public:
 Sample sample; std::vector<int> slices{0}; std::array<Voice,16> voices{}; double rate=48000;
 std::array<std::vector<float>,2> delay; size_t delayPos=0; double modPhase=0,holdPhase=0; float held[2]={}, dcX[2]={},dcY[2]={};
 void prepare(double r){rate=r;for(auto& d:delay)d.assign(size_t(r*.031)+4,0);reset();}
 void reset(){for(auto&v:voices)v=Voice{};for(auto&d:delay)std::fill(d.begin(),d.end(),0);delayPos=0;modPhase=holdPhase=0;for(int c=0;c<2;++c)held[c]=dcX[c]=dcY[c]=0;}
 void equal(int n){slices.clear();n=std::clamp(n,1,std::max(1,std::min(64,sample.size())));for(int i=0;i<n;++i)slices.push_back(int((int64_t(sample.size())*i)/n));}
 int zero(int p)const { if(sample.size()<2)return 0;p=std::clamp(p,0,sample.size()-1);int best=p;float val=std::abs(sample.l[p]);for(int j=std::max(0,p-128);j<std::min(sample.size(),p+128);++j)if(std::abs(sample.l[j])<val){val=std::abs(sample.l[j]);best=j;}return best; }
 void transient(float sensitivity){slices={0};if(sample.size()<2)return;float fast=0,slow=0;int last=0;for(int i=0;i<sample.size();++i){float a=std::abs(sample.l[i]);fast+=.08f*(a-fast);slow+=.001f*(a-slow);if(fast>slow*(1.2f+(1-sensitivity)*5.f)+.015f && i-last>sample.rate*.035 && slices.size()<64){slices.push_back(zero(i));last=i;}}}
 void off(int note,const Config& c){if(c.hold||!c.gate)return;for(auto&v:voices)if(v.active&&v.note==note)v.releasing=true;}
 void trigger(int note,float vel,const Config& c,int sliceOverride=-1,bool rev=false,float p=0) {
 if(sample.size()<2)return;
 if(c.mode==1)for(auto& old:voices)if(old.active && old.cutFade==0)old.cutFade=std::max(1,int(rate*.002));
 int count=c.mode==1?16:std::clamp(c.poly,1,16); Voice* v=&voices[0];
 for(int i=0;i<count;++i)if(!voices[i].active){v=&voices[i];break;}else if(voices[i].age>v->age)v=&voices[i];
 double old=v->inc; bool was=v->active; *v=Voice{}; v->active=true;v->note=note;v->vel=c.velocity?vel:1;v->stepPitch=p;v->reverse=c.reverse!=rev;
 int n=int(slices.size());int si=sliceOverride>=0?sliceOverride:note-c.root;
 if(c.mode==1 && (si<0||si>=n)){v->active=false;return;}
 v->lo=std::clamp(int(c.start*sample.size()),0,sample.size()-2);v->hi=std::clamp(int(c.end*sample.size()),v->lo+1,sample.size());
 if(c.mode==1){si=std::clamp(si,0,n-1);v->lo=std::clamp(slices[si],0,sample.size()-1);v->hi=!c.thru&&si+1<n?slices[si+1]:sample.size();}
 v->loopLo=std::clamp(int(c.loopStart*sample.size()),v->lo,std::max(v->lo,v->hi-1));v->dir=v->reverse?-1:1;v->pos=v->reverse?v->hi-1:v->lo;v->grainStart=v->pos;
 double target=sample.rate/rate*std::pow(2.,((c.mode?0:note-c.root)+c.pitch+c.fine*.01+p+c.bend*c.bendRange)/12.);
 v->inc=was&&c.glide>0?old:target;
 }
 float at(const std::vector<float>& b,double pos,int lo,int hi,bool interp)const {
 if(pos<lo||pos>=hi||hi<=lo)return 0;int i=int(pos);if(!interp)return b[i];return b[i]+float(pos-i)*(b[std::min(i+1,hi-1)]-b[i]);
 }
 std::array<float,2> tick(const Config& c) {
 std::array<float,2> out{}; if(sample.size()<2)return out;
 float wave=c.modShape? (modPhase<.5?1.f:-1.f):float(1-4*std::abs(modPhase-.5));
 modPhase+=c.modHz/rate;modPhase-=std::floor(modPhase);
 for(auto&v:voices)if(v.active){
 double semi=(c.mode?0:v.note-c.root)+c.pitch+c.fine*.01+v.stepPitch+c.bend*c.bendRange+(c.modType==0?wave*c.modAmt*2:0);
 double target=sample.rate/rate*std::pow(2.,semi/12.);v.inc+=(target-v.inc)*(c.glide>0?1-std::exp(-1/(rate*c.glide*.001)):1);
 v.env=v.releasing?std::max(0.f,v.env-float(1./std::max(1.,rate*c.release*.001))):std::min(1.f,v.env+float(1./std::max(1.,rate*c.attack*.001)));
 if(v.releasing&&v.env<=0){v.active=false;continue;}
 float fade=std::min(1.f,float(std::min(v.pos-v.lo,v.hi-1-v.pos)/std::max(1.,sample.rate*.0015)));fade=std::max(0.f,fade);if(c.mode==0)fade=1;else fade=std::min(fade,float(v.age/std::max(1.,rate*.0015)));if(v.cutFade>0)fade*=float(v.cutFade)/std::max(1.f,float(rate*.002));
 double read=v.pos;float l=0,r=0;
 if(c.stretchOn&&!c.pitchMode){
 double grain=std::max(32.,c.cycle*.001*rate), a=std::fmod(v.age,grain), b=std::fmod(v.age+grain*.5,grain);
 auto readGrain=[&](const std::vector<float>& buf,double t){double base=v.pos-v.dir*(t*v.inc/c.stretch);double rp=base+v.dir*t*v.inc;double span=v.hi-v.lo;rp=v.lo+std::fmod(std::fmod(rp-v.lo,span)+span,span);return at(buf,rp,v.lo,v.hi,c.interp)*float(.5-.5*std::cos(2*pi*t/grain));};
 l=readGrain(sample.l,a)+readGrain(sample.l,b);r=readGrain(sample.r,a)+readGrain(sample.r,b);
 }else{l=at(sample.l,read,v.lo,v.hi,c.interp);r=at(sample.r,read,v.lo,v.hi,c.interp);}
 float gain=v.env*v.vel*fade*(c.modType==1?1-c.modAmt*.5f*(wave+1):1);
 out[0]+=l*gain;out[1]+=r*gain;
 v.pos+=v.dir*v.inc*(c.stretchOn?(c.pitchMode?c.stretch:1./c.stretch):1.);v.age++;if(v.cutFade>0 && --v.cutFade==0){v.active=false;continue;}
 if(v.pos>=v.hi||v.pos<v.lo){if(c.loop){if(c.pong){v.dir=-v.dir;v.pos=std::clamp(v.pos,double(v.loopLo),double(v.hi-1));}else v.pos=v.dir>0?v.loopLo:v.hi-1;}else v.active=false;}
 }
 if(c.lofi){holdPhase+=std::min(double(c.crushRate),rate)/rate;if(holdPhase>=1){holdPhase-=std::floor(holdPhase);double q=std::pow(2.,c.bits-1);for(int ch=0;ch<2;++ch)held[ch]=float(std::round(std::clamp(out[ch],-1.f,1.f)*q)/q);}for(int ch=0;ch<2;++ch)out[ch]=held[ch];}
 for(int ch=0;ch<2;++ch){if(!delay[ch].empty()){size_t dist=std::max(size_t(1),size_t(c.phase*.001*rate));size_t idx=(delayPos+delay[ch].size()-std::min(dist,delay[ch].size()-1))%delay[ch].size();float wet=delay[ch][idx];delay[ch][delayPos]=out[ch]+wet*.5f;if(c.phase>.01)out[ch]+=wet*.5f;}
 out[ch]*=c.volume;}
 if(!delay[0].empty())delayPos=(delayPos+1)%delay[0].size();return out;
 }
};
}
