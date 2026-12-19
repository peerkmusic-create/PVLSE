#pragma once
#include <algorithm>
#include <array>
#include <cmath>
namespace ghost {
struct Settings {
    bool curve = false;
    float depth = 9, threshold = -24, timeMs = 180;
    std::array<float,5> points{1,.85f,.38f,.10f,0};
};
inline float shaped(const std::array<float,5>& points,float phase) {
    const float pos=std::clamp(phase,0.f,1.f)*4;
    const int i=std::min(3,int(pos));
    const float t=pos-i, blend=t*t*(3-2*t);
    return points[i]+(points[i+1]-points[i])*blend;
}
class Engine {
    double rate=48000, phase=1;
    float envelope=0, gain=1, peakDecay=0, slew=0, threshold=.063f, follow=0, recovery=0;
    bool armed=true;
    int lockout=0, mergeLock=0;
    float silentKick=0, kickDecay=0;
    Settings settings;
public:
    bool hit=false;
    float position() const {return float(phase);}
    void reset(double sr) {
        rate=sr; phase=1; gain=1; envelope=follow=0;armed=true;lockout=0;hit=false;
        peakDecay=std::exp(-1./(.012*rate));slew=1-std::exp(-1./(.0015*rate));
        silentKick=0;mergeLock=0;kickDecay=std::exp(-1./(.033*rate));
        configure(settings);
    }
    void configure(Settings s) {
        settings=s;threshold=std::pow(10.f,s.threshold/20);
        recovery=std::exp(-1./(.001*std::max(5.f,s.timeMs)*rate));
    }
    float tick(float key, bool clockHit=false, int source=1) {
        if(source==0) key=0;
        if(mergeLock>0)--mergeLock;
        envelope=std::max(std::isfinite(key)?std::abs(key):0.f,envelope*peakDecay);
        if(lockout>0)--lockout;
        if(envelope<threshold*.50f)armed=true;
        const bool external=source!=0 && armed && !lockout && envelope>=threshold;
        if(external){armed=false;lockout=int(rate*.020);}
        const bool internal=source!=1 && clockHit;
        hit=(internal||external) && (source!=2 || !mergeLock);
        if(hit){
            phase=0;mergeLock=int(rate*.035);
            if(internal&&!external)silentKick=1;
        }
        if(source==1)silentKick=0;
        silentKick*=kickDecay;
        float target=std::clamp((envelope/threshold-1.f)/3.f,0.f,1.f);
        follow=std::max({target,silentKick,follow*recovery});
        const float amount=settings.curve?shaped(settings.points,float(phase)):follow;
        phase=std::min(1.,phase+1000./(rate*std::max(5.f,settings.timeMs)));
        const float wanted=std::pow(10.f,-settings.depth*amount/20);
        gain+=(wanted-gain)*slew;
        if(wanted==1.f && gain>.99997f)gain=1;
        return gain;
    }
};
}
