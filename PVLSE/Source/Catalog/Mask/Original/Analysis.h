#pragma once
#include <array>
#include <cmath>
#include <algorithm>
namespace mask {
constexpr int bands=24;
inline float frequency(int i) { return 35.f*std::pow(8000.f/35.f,float(i)/(bands-1)); }
struct Filter {
 double b0=0,b2=0,a1=0,a2=0,z1=0,z2=0;
 void setup(double sr,double hz) { double w=6.283185307179586*hz/sr, a=std::sin(w)/(2*4.0), d=1+a; b0=a/d;b2=-a/d;a1=-2*std::cos(w)/d;a2=(1-a)/d;z1=z2=0; }
 float tick(float x) { double y=b0*x+z1;z1=-a1*y+z2;z2=b2*x-a2*y;return float(y); }
};
struct Bank {
 std::array<std::array<Filter,2>,bands> filters;
 std::array<float,bands> power{};
 float decay=.999f;
 void setup(double sr) { decay=float(std::exp(-1.0/(sr*.12))); power.fill(0); for(int i=0;i<bands;++i) for(auto& f:filters[i]) f.setup(sr,frequency(i)); }
 std::array<float,2> tick(float l,float r,int selected) {
  std::array<float,2> out{};
  for(int i=0;i<bands;++i) { auto a=filters[i][0].tick(l),b=filters[i][1].tick(r);power[i]=decay*power[i]+(1-decay)*.5f*(a*a+b*b);if(i==selected)out={a,b}; } return out;
 }
};
inline float db(float p) { return 10.f*std::log10(std::max(p,1.e-12f)); }
inline float overlap(float a,float b) { return std::min(a,b); }
}
