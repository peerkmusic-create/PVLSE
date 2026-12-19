#pragma once
#include <array>
#include <cmath>
#include <algorithm>
namespace wave {
// Serum threshold measurements from btesser/serum2vital fx_common.py,
// commit b67d9d3, GPL-3.0-or-later. No Vital-specific level offsets applied.
inline float serumThreshold(float x) {
  constexpr float pts[][2]={{0,0},{.048f,-1.3f},{.096f,-2.6f},{.145f,-4.1f},
    {.193f,-5.6f},{.241f,-7.2f},{.289f,-8.9f},{.338f,-10.7f},{.386f,-12.7f},
    {.434f,-14.8f},{.482f,-17.2f},{.531f,-19.7f},{.579f,-22.5f},{.627f,-25.7f},
    {.675f,-29.3f},{.724f,-33.5f},{.772f,-38.5f},{.820f,-44.7f},{.868f,-52.8f},
    {.917f,-64.7f},{.965f,-87.1f},{1,-120}};
  x=std::max(0.f,std::min(1.f,x));
  for(int i=1;i<22;i++)if(x<=pts[i][0])
    return pts[i-1][1]+(pts[i][1]-pts[i-1][1])*(x-pts[i-1][0])/(pts[i][0]-pts[i-1][0]);
  return -120;
}
// Windowed Hilbert transform with matched in-phase delay. State is per channel.
struct AnalyticSignal {
  static constexpr int size=129, delay=64;
  std::array<float,size> ring{};
  int index=0;
  static const std::array<float,size>& coefficients(){
    static const auto h=[] {std::array<float,size> out{};
      for(int i=0;i<size;i++){int n=i-delay;if(n && n%2)
        out[i]=2.f/(3.14159265358979323846f*n)*(.54f-.46f*std::cos(2*3.14159265358979323846f*i/(size-1)));}
      return out;
    }(); return h;
  }
  void tick(float x,float& inPhase,float& quadrature){
    ring[index]=x; inPhase=ring[(index-delay+size)%size];quadrature=0;
    auto& h=coefficients();for(int i=1;i<size;i+=2)quadrature+=h[i]*ring[(index-i+size)%size];
    index=(index+1)%size;
  }
};
}
