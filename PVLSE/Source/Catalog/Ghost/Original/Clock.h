#pragma once
#include <cmath>
#include <limits>
namespace ghost {
// The host gives its PPQ at the first sample of each block. Sampling the
// integer beat number preserves groove across arbitrary audio block sizes.
class Clock {
    double ppq=0, increment=0, division=1;
    long long lastBeat=0;
    bool playing=false, initial=true;
public:
    void reset(){ppq=0;initial=true;playing=false;}
    void begin(double rate,double bpm,double startPPQ,bool run,double step) {
        bool hasPPQ=std::isfinite(startPPQ);
        const bool jumped=hasPPQ && std::abs(startPPQ-ppq)>std::max(.0005,increment*4);
        const bool resetBeat=!playing||initial||jumped||division!=step;
        if(hasPPQ) ppq=startPPQ;
        else if(!playing)ppq=0;
        division=step; increment=bpm/(60.*rate); playing=run;
        if(resetBeat){
            double position=ppq/division;
            lastBeat=static_cast<long long>(std::floor(position+1.e-9));
            if(std::abs(position-std::round(position))<1.e-8) --lastBeat;
        }
        initial=false;
    }
    bool tick(){
        if(!playing)return false;
        const auto beat=static_cast<long long>(std::floor(ppq/division+1.e-9));
        bool hit=beat!=lastBeat;lastBeat=beat;ppq+=increment;return hit;
    }
};
}
