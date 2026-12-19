#pragma once
#include <array>
#include <vector>
#include <string>
#include <memory>
#include <atomic>
#include <algorithm>
#include <cmath>
namespace pvfx {
enum Kind {Amp,Rack,AutoFilter,AutoPan,AutoShift,Repeat,Cabinet,Channel,Chorus,Compressor,Corpus,Delay,Drum,Tube,Echo,Follower,Three,Erosion,FilterDelay,Gate,Glue,Grain,Hybrid,Lfo,Limiter,Looper,Multiband,Overdrive,Pedal,Phaser,Redux,Resonators,Reverb,Roar,Saturator,Shaper,Shifter,SpectralRes,SpectralTime,Spectrum,Tuner,Utility,Vinyl,Vocoder,Count};
constexpr int maxParams=20;
struct Control{
 const char* title;float lo,hi,initial;const char* unit="";float step=0; const char* choices="";bool logarithmic=false;
 float pos(float v)const {v=std::clamp(v,lo,hi);return logarithmic?std::log(v/lo)/std::log(hi/lo):(v-lo)/(hi-lo);}
 float at(float x)const {x=std::clamp(x,0.f,1.f);float v=logarithmic?lo*std::pow(hi/lo,x):lo+(hi-lo)*x;return step>0?std::clamp(lo+std::round((v-lo)/step)*step,lo,hi):v;}
};
struct Def{Kind kind;const char* id;const char* title;const char* group;int x,y;std::vector<Control> controls;};
const std::vector<Def>& list();
inline const Def& def(Kind k){return list()[size_t(k)];}
inline bool side(Kind k){return k==Compressor||k==Glue||k==Gate||k==Vocoder||k==Follower;}
inline bool mod(Kind k){return k==Follower||k==Lfo||k==Shaper;}
using Values=std::array<float,maxParams>;
struct Display{
 std::atomic<float> in{0},out{0},left{0},right{0},gr{0},pitch{0},conf{0},phase{0},motion{0},sr{48000},bpm{120},loopPos{0},duration{0},corr{0};
 std::array<std::atomic<float>,32> bands{};
 std::array<std::atomic<float>,256> loop{};
 std::array<std::atomic<float>,4096> wave{};
 std::array<std::atomic<float>,256> reduction{};
 std::atomic<unsigned> wp{0},gp{0};
 std::atomic<int> run{0};
};
struct Engine {
 struct Core;
 std::unique_ptr<Core> core;
 Kind kind;
 Display display;
 std::atomic<int> command{0};
 explicit Engine(Kind);
 ~Engine();
 void prepare(double);
 void reset();
 void process(const Values&,float* l,float* r,int n,float bpm,double beat,const float* sl=nullptr,const float* sr=nullptr,bool sync=true);
 int latency(double)const;
 std::vector<float> captureLoop();
 void restoreLoop(const float*,int,double);
};
float transfer(Kind,float,const Values&);
float knee(float,float,float,float);
float oscillator(float,int,float);
float shape(float,const Values&);
void transform(float*,float*,int,bool);
}
