#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <utility>
#include <vector>

namespace rack {
enum Param { Low, Mid, High, Threshold, Ratio, Attack, Release, Drive, Ceiling, Air, Focus, Body, BassPunch, Analog, Transients, Width, Push, Volume, EqOff, CompOff, OneOff, LimOff, Compare, MasterGain, Count };
struct Spec { const char* id; const char* name; float lo,hi,initial; const char* unit; };
constexpr Spec spec[Count] = {
 {"low","Low", -12,12,0,"dB"},{"mid","Mid",-12,12,0,"dB"},{"high","High",-12,12,0,"dB"},
 {"threshold","Threshold",-48,0,-12,"dB"},{"ratio","Ratio",1,12,2,":1"},{"attack","Attack",0.5f,100,20,"ms"},{"release","Release",10,600,120,"ms"},
 {"drive","Drive",0,18,0,"dB"},{"ceiling","Ceiling",-12,0,-1,"dB"},
 {"air","Air",-6,6,0,"dB"},{"focus","Focus",-6,6,0,"dB"},{"body","Body",-6,6,0,"dB"},{"bass","Bass Punch",0,100,0,"%"},
 {"analog","Analog",0,100,0,"%"},{"transients","Transients",-100,100,0,"%"},{"width","Width",0,200,100,"%"},
 {"push","Push",0,100,0,"%"},{"volume","Volume",0,12,0,"dB"},
 {"eqOff","EQ bypass",0,1,0,""},{"compOff","Comp bypass",0,1,0,""},{"oneOff","One bypass",0,1,0,""},{"limOff","Limiter bypass",0,1,0,""},{"compare","Matched bypass",0,1,0,""},
 {"masterGain","Master Gain",-24,30,0,"dB"} };
using Values=std::array<float,Count>;
inline double gain(double d){return std::pow(10.,d/20.);}
struct Engine {
 std::vector<std::array<double,4>> delay; int pos=0, peakHold=0;
 double rate=48000, lowK{},hiK{},slew{},fast{},slow{},energyK{};
 double poles[2][2][2]{},bass[2]{}, comp=1,inner=1,lim=1,oneLim=1,ef=0,es=0,inEnergy=0,outEnergy=0,match=1,fade=0;
 double dryOutL=0,dryOutR=0,limiterGain=1;
 std::array<double,Count> sm{};
 void prepare(double sr){*this=Engine{};rate=sr;delay.resize(std::max(1,int(std::round(sr*.002))));lowK=1-std::exp(-6.2831853*170/sr);hiK=1-std::exp(-6.2831853*3300/sr);slew=1-std::exp(-1/(.006*sr));fast=1-std::exp(-1/(.002*sr));slow=1-std::exp(-1/(.045*sr));energyK=1-std::exp(-1/(.4*sr));for(int i=0;i<Count;++i)sm[i]=spec[i].initial;}
 double eq(double x,int section,int ch,double l,double m,double h){
  auto& s=poles[section][ch];s[0]+=lowK*(x-s[0]);s[1]+=hiK*(x-s[1]);
  return x*m+s[0]*(l-m)+(x-s[1])*(h-m);}
 void tick(double& l,double& r,const Values& target,bool stereo=true){
  for(int i=0;i<Count;++i)sm[i]+=slew*(target[i]-sm[i]);
  const auto& p=sm;const double dl=l,dr=r;
  auto mix=[](double a,double b,double t){return a+(b-a)*t;};
  auto peak=[&]{return std::max(std::abs(l),std::abs(r));};
  auto compress=[&](double& g,double th,double ratio,double atk,double rel,double wet){
   double level=peak(),t=level>th?std::pow(th/level,1-1/ratio):1;
   g+=(1-std::exp(-1/(rate*.001*(t<g?atk:rel))))*(t-g);
   double v=mix(1,g,wet);l*=v;r*=v;};
  auto limit=[&](double& g,double ceiling){double t=std::min(1.,ceiling/std::max(1e-15,peak()));g=t<g?t:g+slow*(t-g);l*=g;r*=g;};
  auto tone=[&](int section,int lo,int mid,int hi,double wet){
   double a=gain(p[lo]),b=gain(p[mid]),c=gain(p[hi]);
   l=mix(l,eq(l,section,0,a,b,c),wet);r=mix(r,eq(r,section,1,a,b,c),wet);};
  tone(0,Low,Mid,High,1-p[EqOff]);compress(comp,gain(p[Threshold]),p[Ratio],p[Attack],p[Release],1-p[CompOff]);
  double bl=l,br=r;tone(1,Body,Focus,Air,1);
  auto colour=[&](double x,int ch){bass[ch]+=lowK*(x-bass[ch]);double b=bass[ch],bp=p[BassPunch]*.01;
   x+=bp*b*(1.5/(1+2*std::abs(b))-.3);
   double a=.01*p[Analog];return mix(x,std::tanh(x*(1+2*a))/(1+a*.8),a);};
  l=colour(l,0);r=colour(r,1);const double level=peak();ef+=fast*(level-ef);es+=slow*(level-es);
  double shape=std::clamp((ef-es)/(es+.005),0.,1.);double tr=gain(shape*p[Transients]*.065);l*=tr;r*=tr;
  if(stereo){double m=(l+r)*.5,s=(l-r)*.005*p[Width];l=m+s;r=m-s;}
  const double push=.01*p[Push];compress(inner,gain(-24*push),1+5*push,30-23*push,150-65*push,1);
  double v=gain(p[Volume]);l*=v;r*=v;limit(oneLim,1.);l=mix(l,bl,p[OneOff]);r=mix(r,br,p[OneOff]);
  // Keep the legacy Volume and Drive paths unchanged. Master Gain feeds the
  // final lookahead limiter after the complete rack, including ONE's ceiling.
  if(p[MasterGain]!=0.){v=gain(p[MasterGain]);l*=v;r*=v;}
  const double inputL=l,inputR=r;auto delayed=delay[pos];delay[pos]={l,r,dl,dr};
  if(++pos==int(delay.size()))pos=0;
  v=gain(p[Drive]);double ceiling=gain(p[Ceiling]);
  double need=std::min(1.,ceiling/std::max(1.e-15,v*std::max(std::abs(inputL),std::abs(inputR))));
  if(need<=lim){lim=need;peakHold=int(delay.size());}else if(peakHold>0)--peakHold;else lim+=slow*(need-lim);
  const double drivenPeak=v*std::max(std::abs(delayed[0]),std::abs(delayed[1]));
  limiterGain=mix(std::min(lim,ceiling/std::max(1.e-15,drivenPeak)),1.,p[LimOff]);
  l=mix(std::clamp(delayed[0]*v*lim,-ceiling,ceiling),delayed[0],p[LimOff]);
  r=mix(std::clamp(delayed[1]*v*lim,-ceiling,ceiling),delayed[1],p[LimOff]);
  inEnergy+=energyK*((delayed[2]*delayed[2]+delayed[3]*delayed[3])*.5-inEnergy);outEnergy+=energyK*((l*l+r*r)*.5-outEnergy);
  if(target[Compare]<.5&&inEnergy>1e-8)match+=slow*(std::clamp(std::sqrt(outEnergy/inEnergy),.1,10.)-match);
  fade=p[Compare];l=mix(l,delayed[2]*match,fade);r=mix(r,delayed[3]*match,fade);
  dryOutL=delayed[2];dryOutR=delayed[3];
 }
};
}
