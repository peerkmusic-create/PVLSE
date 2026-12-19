#include "../Source/EqualiserDSP.h"
#include <iostream>
#include <stdexcept>
using namespace pvlseEq;
static double analytic(Band b,double sr,double f){
    return 20*std::log10(std::max(1.e-14,design(b,sr).magnitude(std::polar(1.,-2*pi*f/sr))));
}
static double measured(Band b,double sr,double hz){
    Voice voice;voice.configure(b,sr);double out=0,in=0;
    const auto period=sr/hz;
    const int warm=int(std::max(sr*.25,period*6.)),length=int(std::ceil(period*12));
    for(int n=0;n<warm+length;++n){
        double x=std::sin(2*pi*hz*n/sr);double y=voice.tick(x);
        if(n>=warm){in+=x*x;out+=y*y;}
    }
    return 10*std::log10(std::max(out/in,1.e-28));
}
int main(){
    int tests=0;
    auto close=[&](double actual,double target,double tolerance){++tests;if(!std::isfinite(actual)||std::abs(actual-target)>tolerance){std::cerr<<actual<<" versus "<<target<<"\n";throw std::runtime_error("DSP response outside tolerance");}};
    for(double rate:{44100.,48000.,96000.,192000.}){
        for(int shape=0;shape<8;++shape){
            Band b{shape,true,1000,9,.70710678118};
            for(double f:{125.,500.,1500.,4000.,12000.}) close(measured(b,rate,f),analytic(b,rate,f),.10);
            if(shape==bell)close(measured(b,rate,1000),9,.02);
            if(shape==notch)close(measured(b,rate,1000),-200,90);
            b.enabled=false;close(measured(b,rate,1000),0,.0001);
        }
        Band b{highPass48,true,30.3,0,.72};
        for(double f:{7.575,15.15,30.3,60.6,1000.}){
            double v=measured(b,rate,f);close(v,analytic(b,rate,f),.06);
            if(rate==48000)std::cout<<f<<" Hz  "<<v<<" dB\n";
        }
        close(measured(b,rate,15.15)-measured(b,rate,7.575),48.1648,.2);
        b.shape=highPass12;close(measured(b,rate,7.575)-measured(b,rate,3.7875),12.04,.15);
    }
    std::cout<<tests<<" comprobaciones DSP correctas\n";
}
