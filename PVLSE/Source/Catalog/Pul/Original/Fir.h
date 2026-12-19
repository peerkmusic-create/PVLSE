#pragma once
#include <array>
#include <cmath>
#include <algorithm>
namespace fir {
constexpr int taps=257;
inline double i0(double x) {double s=1,t=1;for(int k=1;k<40;++k){t*=x*x/(4.*k*k);s+=t;if(t<1e-16*s)break;}return s;}
inline std::array<float,taps> kernel(){
 std::array<float,taps> c{};double sum=0;
 for(int n=0;n<taps;++n){double m=n-128.,r=m/128.,v=(m==0?.2375:std::sin(2*3.141592653589793*.11875*m)/(3.141592653589793*m))*i0(9.*std::sqrt(std::max(0.,1.-r*r)))/i0(9.);c[n]=float(v);sum+=v;}
 for(auto& v:c)v=float(v/sum);return c;
}
struct Decimator {
 std::array<float,taps> history{};int index=0;
 void reset(){history.fill(0);index=0;}
 void push(float x){history[index]=x;if(++index==taps)index=0;}
 float read(const std::array<float,taps>& c) const noexcept {double s=0;int j=index-1;if(j<0)j=taps-1;for(int k=0;k<taps;++k){s+=double(c[k])*history[j];if(--j<0)j=taps-1;}return float(s);}
};
}
