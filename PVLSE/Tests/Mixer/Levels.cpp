#include "../../Source/MixFaderScale.h"
#include "../../third_party/modules/tracktion_engine/playback/PvlseMeterFeed.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <vector>
int main() {
    bool ok=true;
    double previous=-101,positionError=0;
    for(int i=0;i<=100000;++i){
        double p=i/100000.,level=mixfader::db(p);
        ok&=level>previous;previous=level;
        positionError=std::max(positionError,std::abs(mixfader::position(level)-p));
    }
    ok&=positionError<1e-10;
    std::printf("Round trip normalized error %.12g\n",positionError);
    for(double d:{6.,0.,-3.,-6.,-12.,-18.,-24.,-36.,-48.,-60.})std::printf("Fader %5.1f dB at %.6f\n",d,mixfader::position(d));
    std::puts("Hz,frames,left_peak_dBFS,left_rms_dBFS,one_sample_right_peak_dBFS");
    auto db=[](float x){return 20.*std::log10(x);};
    for(auto rate:{44100,48000}) for(auto size:{64,256,1024}){
        pvlse_meter::Feed feed;feed.users=1;feed.sampleRate=rate;
        std::vector<float> l(size,0),r(size,0);const float* channels[]{l.data(),r.data()};
        double phase=0;
        for(int off=0;off<rate*2;off+=size){
            for(auto& sample:l){sample=float(std::pow(10.,-24./20.)*std::sin(phase));phase+=6.283185307179586*997./rate;}
            feed.audio(channels,2,0,size);
        }
        auto tone=feed.read(2000.);
        std::fill(l.begin(),l.end(),0);r.back()=-.8f;
        feed.audio(channels,2,0,size);r.back()=0;
        for(int i=0;i<32;++i) feed.audio(channels,2,0,size);
        auto impulse=feed.read(2200.);
        std::printf("%d,%d,%.5f,%.5f,%.5f\n",rate,size,db(tone.peak[0]),db(tone.rms[0]),db(impulse.peak[1]));
        ok&=std::abs(db(tone.peak[0])+24)<.001 && std::abs(db(tone.rms[0])+27.0103)<.03;
        ok&=tone.peak[1]==0 && impulse.peak[0]==0 && std::abs(db(impulse.peak[1])+1.9382)<.0001;
    }
    return ok?0:1;
}
