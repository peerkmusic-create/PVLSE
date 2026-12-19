#pragma once
#include "Parameters.h"
namespace peerk {
// Two cascaded first-order high-passes on the side signal. The mid is untouched.
class StereoControl {
    double rate=48000, coefficient=0, low1=0, low2=0;
    double monoMix=0,bassMix=0,monoTarget=0,bassTarget=0,step=1./240.;
    static double ramp(double x,double target,double step) {return x+clamp(target-x,-step,step);}
public:
    void prepare(double sr,bool mono,double cutoff) {
        rate=sr;step=1./(.005*rate);low1=low2=0;set(mono,cutoff);
        monoMix=monoTarget;bassMix=bassTarget;
    }
    void set(bool mono,double cutoff) {
        monoTarget=mono?1:0;bassTarget=cutoff>0?1:0;
        coefficient=1-std::exp(-2*pi*clamp(cutoff,1,500)/rate);
    }
    double processSide(double side) {
        low1+=coefficient*(side-low1);double high=side-low1;
        low2+=coefficient*(high-low2);high-=low2;
        monoMix=ramp(monoMix,monoTarget,step);bassMix=ramp(bassMix,bassTarget,step);
        return (side+bassMix*(high-side))*(1-monoMix);
    }
};
}
