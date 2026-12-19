#pragma once
#include <array>
#include <vector>
#include <cmath>
#include <algorithm>
namespace pae {
inline float shapeSample(float x,int type,float gain,float bias,float shape){
 auto clip=[](float z){return std::max(-1.f,std::min(1.f,z));};
 auto soft=[](float z){z=std::max(-3.f,std::min(3.f,z));return z*(27+z*z)/(27+9*z*z);};
 float b=bias*.65f;
 auto curve=[&](float z){switch(type){
  case 1: return z>=0?soft(z*(1+shape*3)):soft(z*(.35f+shape*.65f))*.85f;
  case 2: return std::sin(z*(1+shape*3));
  case 3: return clip(z*(1+shape*2));
  case 4: {float knee=.15f+shape*.6f;return std::copysign(1-std::exp(-std::abs(z)/(knee+.1f)),z);}
  case 5: {float levels=std::pow(2.f,3+shape*9);return std::round(soft(z)*levels)/levels;}
  default: return soft(z);
 }};
 return curve(x*gain+b)-curve(b);
}
struct FdnReverb {
 double sr=48000;int pos=0,prePos=0;float phase=0,env=0,smMix=0,smPred=0;
 std::array<std::vector<float>,8> lines;std::array<int,8> lengths{},heads{};
 std::array<float,8> damp{};std::array<std::vector<float>,4> diff;std::array<int,4> diffPos{};
 std::vector<float> pred[2];float low[2]{},high[2]{};
 void prepare(double rate){sr=rate;static const float ms[]={29.7f,37.1f,41.1f,43.7f,53.1f,61.7f,71.9f,79.3f};
  for(int i=0;i<8;++i){lengths[i]=int(sr*ms[i]*.001f);lines[i].assign(size_t(sr*.23)+16,0);}
  const float dm[]={.0047f,.0083f,.0127f,.0179f};for(int i=0;i<4;++i)diff[i].assign(size_t(sr*dm[i])+1,0);
  for(auto&v:pred)v.assign(size_t(sr*.31)+4,0);reset();
 }
 void reset(){for(auto&v:lines)std::fill(v.begin(),v.end(),0);for(auto&v:diff)std::fill(v.begin(),v.end(),0);for(auto&v:pred)std::fill(v.begin(),v.end(),0);heads.fill(0);damp.fill(0);diffPos.fill(0);for(int c=0;c<2;++c)low[c]=high[c]=0;prePos=0;phase=env=smMix=smPred=0;}
 static float read(const std::vector<float>&v,int head,float delay){float p=float(head)-delay;while(p<0)p+=float(v.size());int a=int(p)%int(v.size()),b=(a+1)%int(v.size());return v[a]+(v[b]-v[a])*(p-std::floor(p));}
 std::array<float,2> process(float l,float r,float mix,float decay,float size,float predelay,float damping,float loCut,float hiCut,float width,float duck,float modulation,float diffusion,float early){
  float s=1-std::exp(-1.f/float(sr*.015));smMix+=s*(mix-smMix);smPred+=s*(predelay*float(sr)-smPred);
  float amplitude=std::max(std::abs(l),std::abs(r));env+=(amplitude-env)*(amplitude>env?float(1-std::exp(-1/(sr*.004))):float(1-std::exp(-1/(sr*.18))));
  pred[0][prePos]=l;pred[1][prePos]=r;float in[2]={read(pred[0],prePos,smPred),read(pred[1],prePos,smPred)};
  float earlyL=read(pred[0],prePos,smPred+float(sr*.009))*.38f+read(pred[1],prePos,smPred+float(sr*.017))*.26f;
  float earlyR=read(pred[1],prePos,smPred+float(sr*.011))*.38f+read(pred[0],prePos,smPred+float(sr*.023))*.26f;
  prePos=(prePos+1)%int(pred[0].size());float input=(in[0]+in[1])*.25f;
  for(int i=0;i<4;++i){float delayed=diff[i][diffPos[i]],g=.15f+diffusion*.55f;float out=delayed-g*input;diff[i][diffPos[i]]=input+g*out;diffPos[i]=(diffPos[i]+1)%int(diff[i].size());input=out;}
  float taps[8],feedback[8];float dampHz=1500+(1-damping)*15000;float dc=1-std::exp(-6.283185307f*std::min(dampHz,float(sr*.4))/float(sr));
  phase+=float(.17/sr);if(phase>=1)phase-=1;float scale=.55f+size*1.7f;
  for(int i=0;i<8;++i){float delay=lengths[i]*scale+modulation*float(sr*.0007)*std::sin(6.283185307f*(phase+i*.131f));taps[i]=read(lines[i],heads[i],delay);damp[i]+=dc*(taps[i]-damp[i]);feedback[i]=damp[i]*std::pow(.001f,float(lengths[i]*scale/sr)/std::max(.15f,decay));}
  // Normalised Hadamard scattering preserves energy; decay gains are below one.
  for(int stride=1;stride<8;stride*=2)for(int base=0;base<8;base+=2*stride)for(int j=0;j<stride;++j){float a=feedback[base+j],b=feedback[base+j+stride];feedback[base+j]=a+b;feedback[base+j+stride]=a-b;}
  for(int i=0;i<8;++i){float v=feedback[i]*.35355339f+input*(i%2?-.38f:.38f)+(i==0?in[0]*.1f:i==3?in[1]*.1f:0);lines[i][heads[i]]=std::max(-8.f,std::min(8.f,v));heads[i]=(heads[i]+1)%int(lines[i].size());}
  float wet[2]={(taps[0]+taps[2]-taps[4]+taps[6])*.4f+earlyL*early,(taps[1]-taps[3]+taps[5]+taps[7])*.4f+earlyR*early};
  float lc=1-std::exp(-6.283185307f*loCut/float(sr)),hc=1-std::exp(-6.283185307f*std::min(hiCut,float(sr*.4))/float(sr));
  for(int c=0;c<2;++c){low[c]+=lc*(wet[c]-low[c]);high[c]+=hc*(wet[c]-low[c]-high[c]);wet[c]=high[c];}
  float mid=(wet[0]+wet[1])*.5f,side=(wet[0]-wet[1])*.5f*width,amount=smMix/(1+env*duck*12);
  return {l+(mid+side)*amount,r+(mid-side)*amount};
 }
};
}
