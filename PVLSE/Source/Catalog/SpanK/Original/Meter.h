#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <vector>
namespace measure {
constexpr double pi=3.141592653589793;
inline double db(double a){return a>1.e-12?20*std::log10(a):-240;}
inline double loud(double e){return e>1.e-20?-.691+10*std::log10(e):-240;}
struct Filter {
 double b0=1,b1=0,b2=0,a1=0,a2=0,x=0,y=0;
 double run(double v){double z=b0*v+x;x=b1*v-a1*z+y;y=b2*v-a2*z;return z;}
};
struct Engine {
 Filter shelf[2],highpass[2];
 double coeff[3][32]{}, hist[2][64]{}, energy[30]{}, squares[2]{},cross=0,weighted=0;
 double peaks[2]{},trueMax[2]{}, rms[2]{}, lastPeak[2]{}, correlation=0,M=-240,S=-240,I=-240;
 std::array<double,1101> sums{};std::array<unsigned long long,1101> counts{};
 double total=0;unsigned long long blocks=0,clips[2]{};
 int length=4800,samples=0,pos=0,slot=0,filled=0;
 void init(double rate){
  *this=Engine();length=std::max(1,int(std::round(rate*.1)));
  double k=std::tan(pi*1681.974450955533/rate),h=std::pow(10.,3.999843853973347/20),m=std::pow(h,.4996667741545416),q=.7071752369554196,d=1+k/q+k*k;
  for(auto& f:shelf)f={(h+m*k/q+k*k)/d,2*(k*k-h)/d,(h-m*k/q+k*k)/d,2*(k*k-1)/d,(1-k/q+k*k)/d};
  k=std::tan(pi*38.13547087602444/rate);q=.5003270373238773;d=1+k/q+k*k;
  for(auto& f:highpass)f={1,-2,1,2*(k*k-1)/d,(1-k/q+k*k)/d};
  for(int p=0;p<3;p++){double norm=0;for(int t=0;t<32;t++){double x=t-15-(p+1)*.25;coeff[p][t]=std::sin(pi*x)/(pi*x)*(.42-.5*std::cos(2*pi*t/31)+.08*std::cos(4*pi*t/31));norm+=coeff[p][t];}for(auto& v:coeff[p])v/=norm;}
 }
 bool push(double l,double r,bool stereo){
  double v[2]={l,r};
  for(int c=0;c<2;c++){double a=v[c];squares[c]+=a*a;peaks[c]=std::max(peaks[c],std::abs(a));clips[c]+=std::abs(a)>=1;
   auto& ring=hist[c];ring[pos]=ring[pos+32]=a;
   double peak=std::abs(a);for(auto& phase:coeff){double z=0;for(int j=0;j<32;j++)z+=phase[j]*ring[pos+j];peak=std::max(peak,std::abs(z));}
   trueMax[c]=std::max(trueMax[c],peak);double w=highpass[c].run(shelf[c].run(a));if(stereo||c==0)weighted+=w*w;
  }
  pos=(pos+31)%32;cross+=l*r;if(++samples<length)return false;
  correlation=squares[0]*squares[1]>1.e-30?cross/std::sqrt(squares[0]*squares[1]):0;
  for(int c=0;c<2;c++){rms[c]=std::sqrt(squares[c]/samples);lastPeak[c]=peaks[c];squares[c]=peaks[c]=0;}
  energy[slot]=weighted/samples;filled=std::min(30,filled+1);
  auto mean=[&](int n){double s=0;for(int j=0;j<n;j++)s+=energy[(slot+30-j)%30];return s/n;};
  if(filled>=4){double e=mean(4);M=loud(e);if(M>=-70){int ix=std::clamp(int((M+70)*10),0,1100);sums[ix]+=e;counts[ix]++;total+=e;blocks++;
   int gate=std::clamp(int(std::round((loud(total/blocks)-10+70)*10)),0,1100);double s=0;unsigned long long n=0;
   for(int j=gate;j<=1100;j++){s+=sums[j];n+=counts[j];}if(n)I=loud(s/n);}}
  if(filled==30)S=loud(mean(30));slot=(slot+1)%30;weighted=cross=0;samples=0;return true;
 }
};
inline void transform(std::vector<std::complex<double>>& a){
 int n=int(a.size());for(int i=1,j=0;i<n;i++){int k=n/2;for(;j&k;k>>=1)j^=k;j^=k;if(i<j)std::swap(a[i],a[j]);}
 for(int step=2;step<=n;step*=2){auto rot=std::polar(1.,-2*pi/step);for(int i=0;i<n;i+=step){std::complex<double>w=1.;for(int j=0;j<step/2;j++){auto b=w*a[i+j+step/2],v=a[i+j];a[i+j]=v+b;a[i+j+step/2]=v-b;w*=rot;}}}
}
}
