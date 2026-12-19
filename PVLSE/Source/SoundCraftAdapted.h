#pragma once
// Adapted from SoundCraft v0.20.1, commit a52bbdccbe15342f44e0de1906bf71a621e7a68f.
// Copyright (c) 2026 ArtCraft Team and the SoundCraft contributors. MIT licence.
// See third_party/SoundCraft/UPSTREAM.txt and Licenses/SoundCraft-MIT.txt.
// PVLSE changes: JUCE buffers/FFT, beat units, finite-value guards and bounded input.
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>
#include <functional>
#include <tuple>
#include <numeric>
#include <vector>

namespace soundcraft {
constexpr float minDb = -144.f;
inline float finite(float x) { return std::isfinite(x) ? x : 0.f; }
inline double unit(double x) { return std::isfinite(x) ? std::clamp(x, 0., 1.) : 0.; }
inline float dbToGain(float db) { return std::pow(10.f, std::clamp(finite(db), -144.f, 96.f) / 20.f); }
inline float gainToDb(float value) { return value > 0 && std::isfinite(value) ? std::max(minDb, 20.f * std::log10(value)) : minDb; }

// crates/midi/src/rng.rs: xorshift64*; stable seed makes undo/reproduction possible.
struct XorShift {
    uint64_t state;
    explicit XorShift(uint64_t seed) : state(seed ? seed : UINT64_C(0x9E3779B97F4A7C15)) {}
    uint64_t next() { auto x=state; x^=x>>12; x^=x<<25; x^=x>>27; state=x; return x*UINT64_C(0x2545F4914F6CDD1D); }
    double signedUnit() { return double(next()>>11) / 9007199254740992. * 2. - 1.; }
};

// crates/midi/src/ops.rs: test adjacent swung lines rather than shifting an already rounded line.
inline double nearestSwing(double beat, double grid, double swing) {
    if (!std::isfinite(beat) || !std::isfinite(grid) || grid<=0) return std::isfinite(beat)?beat:0.;
    const double k=std::floor(beat/grid+.5), off=unit(swing)*grid/3.;
    double best=beat, distance=1.e100;
    for (int j=-1;j<=1;++j) { double index=k+j, line=index*grid+(std::fmod(std::abs(index),2.)>=1.?off:0.);
        if (std::abs(line-beat)<distance) { distance=std::abs(line-beat);best=line; } }
    return best;
}
struct Note { double start=0,length=1; int pitch=60,velocity=100,channel=1; };
inline void humanize(std::vector<Note>& notes,double timing,int velocity,uint64_t seed) {
    XorShift rng(seed); timing=std::isfinite(timing)?std::clamp(timing,0.,4.):0.;velocity=std::clamp(velocity,0,126);
    for(auto& n:notes) { if(timing>0)n.start=std::max(0.,n.start+rng.signedUnit()*timing);
        if(velocity>0)n.velocity=std::clamp(n.velocity+int(std::round(rng.signedUnit()*velocity)),1,127); }
}
inline void velocityRamp(std::vector<Note>& notes,int from,int to) {
    if(notes.empty())return; double first=notes.front().start,last=first;
    for(const auto& n:notes){first=std::min(first,n.start);last=std::max(last,n.start);}
    from=std::clamp(from,1,127);to=std::clamp(to,1,127);
    for(auto& n:notes)n.velocity=std::clamp(int(std::round(from+(to-from)*(last>first?(n.start-first)/(last-first):0.))),1,127);
}
inline void legato(std::vector<Note>& notes,double gap) {
    std::vector<double> starts;for(const auto& n:notes)starts.push_back(n.start);
    std::sort(starts.begin(),starts.end());starts.erase(std::unique(starts.begin(),starts.end()),starts.end());
    for(auto& n:notes){auto next=std::upper_bound(starts.begin(),starts.end(),n.start);
        if(next!=starts.end())n.length=std::max(1./16384.,*next-std::max(0.,gap)-n.start);}
}
inline void removeOverlaps(std::vector<Note>& notes) {
    std::vector<size_t> order(notes.size());std::iota(order.begin(),order.end(),0);
    std::stable_sort(order.begin(),order.end(),[&](size_t a,size_t b){const auto& x=notes[a];const auto& y=notes[b];
        return std::tie(x.channel,x.pitch,x.start)<std::tie(y.channel,y.pitch,y.start);});
    for(size_t i=1;i<order.size();++i){auto& a=notes[order[i-1]];const auto& b=notes[order[i]];
        if(a.channel==b.channel&&a.pitch==b.pitch&&a.start+a.length>b.start)a.length=std::max(1./16384.,b.start-a.start);}
}

// crates/dsp/src/offline.rs: linked-channel peak normalization and finite-sample DC mean.
inline float peak(const juce::AudioBuffer<float>& audio) {
    float result=0;for(int c=0;c<audio.getNumChannels();++c)for(int i=0;i<audio.getNumSamples();++i)
        result=std::max(result,std::abs(finite(audio.getSample(c,i))));return result;
}
inline void sanitize(juce::AudioBuffer<float>& audio) {
    for(int c=0;c<audio.getNumChannels();++c)for(int i=0;i<audio.getNumSamples();++i)
        if(!std::isfinite(audio.getSample(c,i)))audio.setSample(c,i,0);
}
inline void normalize(juce::AudioBuffer<float>& audio,float targetDb,bool separate=false) {
    sanitize(audio);const double target=dbToGain(std::clamp(finite(targetDb),-144.f,0.f));
    const float common=peak(audio);
    for(int c=0;c<audio.getNumChannels();++c){double p=separate?audio.getMagnitude(c,0,audio.getNumSamples()):common;
        if(p<=0)continue;double gain=target/p;
        for(int i=0;i<audio.getNumSamples();++i)audio.setSample(c,i,float(double(audio.getSample(c,i))*gain));}
}
inline void removeDC(juce::AudioBuffer<float>& audio) {
    for(int c=0;c<audio.getNumChannels();++c){double sum=0;size_t count=0;
        for(int i=0;i<audio.getNumSamples();++i){float x=audio.getSample(c,i);if(std::isfinite(x)){sum+=x;++count;}}
        const double mean=count?sum/double(count):0.;
        for(int i=0;i<audio.getNumSamples();++i){float x=audio.getSample(c,i);audio.setSample(c,i,std::isfinite(x)?float(double(x)-mean):0.f);}}
}

// crates/dsp/src/offline.rs: streaming strip-silence scanner, channel-linked detection.
class SilenceScan {
    float threshold; int64_t minGap,length=0,lastLoud=0;std::optional<int64_t> start;
    std::vector<std::pair<int64_t,int64_t>> raw;
public:
    explicit SilenceScan(float db=-48,int64_t gap=0):threshold(dbToGain(std::clamp(std::isfinite(db)?db:-48.f,-144.f,0.f))),minGap(std::max<int64_t>(1,gap)){}
    void push(const juce::AudioBuffer<float>& audio) {
        for(int k=0;k<audio.getNumSamples();++k){bool loud=false;for(int c=0;c<audio.getNumChannels();++c)loud|=std::abs(finite(audio.getSample(c,k)))>threshold;
            if(!loud)continue;int64_t i=length+k;if(start&&i-lastLoud>minGap){raw.emplace_back(*start,lastLoud+1);start=i;}else if(!start)start=i;lastLoud=i;}
        length+=audio.getNumSamples();
    }
    std::vector<std::pair<int64_t,int64_t>> finish(int64_t before,int64_t after) const {
        auto regions=raw;if(start)regions.emplace_back(*start,lastLoud+1);std::vector<std::pair<int64_t,int64_t>> out;
        for(auto [a,b]:regions){a=std::max<int64_t>(0,a-std::max<int64_t>(0,before));b=std::min(length,b+std::max<int64_t>(0,after));
            if(!out.empty()&&a<=out.back().second)out.back().second=std::max(out.back().second,b);else out.emplace_back(a,b);}return out;
    }
};

// crates/dsp/src/meter.rs: instantaneous attack, timed dB decay, two-second peak hold.
struct PeakMeter {
    float level=minDb,held=minDb,holdLeft=0,holdSeconds=2,release=20;bool clipped=false;
    void feedDb(float db,float elapsed) {
        db=std::isfinite(db)?std::clamp(db,minDb,96.f):minDb;elapsed=std::isfinite(elapsed)?std::clamp(elapsed,0.f,5.f):0.f;
        clipped|=db>=0;level=std::max(db,std::max(minDb,level-release*elapsed));
        if(db>=held){held=db;holdLeft=holdSeconds;}else if(holdLeft>0)holdLeft-=elapsed;else held=std::max(level,held-release*elapsed);
    }
    void reset(){level=held=minDb;holdLeft=0;clipped=false;}
};

// crates/dsp/src/offline.rs: multichannel SuperFlux with logarithmic bands and attack refinement.
inline std::vector<std::vector<std::pair<int,float>>> logBands(int n,double sr) {
    std::vector<int> centres;for(double hz=30;hz<=std::min(20000.,sr*.45);hz*=std::pow(2.,1./24.)){
        int bin=int(std::round(hz*n/sr));if(centres.empty()||bin>centres.back())centres.push_back(bin);}
    std::vector<std::vector<std::pair<int,float>>> bands;
    for(size_t i=2;i<centres.size();++i){int lo=centres[i-2],mid=centres[i-1],hi=centres[i];float sum=0;std::vector<std::pair<int,float>> band;
        for(int k=lo;k<=hi;++k){float w=k<=mid?float(k-lo)/std::max(1,mid-lo):float(hi-k)/std::max(1,hi-mid);if(w>0){band.emplace_back(k,w);sum+=w;}}
        if(sum>0){for(auto& p:band)p.second/=sum;bands.push_back(std::move(band));}}
    return bands;
}
inline std::pair<int,double> attackStart(const juce::AudioBuffer<float>& audio,int frame,int n,double sr) {
    int before=std::max(1,int(sr*.006)),after=std::max(1,int(sr*.003)),shortWindow=std::max(1,int(sr*.0005));
    int from=std::max(0,frame-before),to=frame+n+n/2+after;
    std::vector<double> cumulative(size_t(to-from+1),0.);
    auto sample=[&](int c,int i){return i>=0&&i<audio.getNumSamples()?finite(audio.getSample(c,i)):0.f;};
    for(int i=from;i<to;++i){double energy=0;for(int c=0;c<audio.getNumChannels();++c){double d=sample(c,i)-sample(c,i-1);energy+=d*d;}cumulative[size_t(i-from+1)]=cumulative[size_t(i-from)]+energy;}
    auto at=[&](int i){return cumulative[size_t(std::clamp(i-from,0,to-from))];};
    auto mean=[&](int a,int b){return (at(b)-at(a))/std::max(1,b-a);};
    auto contrast=[&](int k){return std::log((mean(k,k+after)+1.e-12)/(mean(std::max(0,k-before),k)+1.e-12));};
    int best=frame;double score=-1.e100;for(int i=frame;i<frame+n+n/2;++i){double x=contrast(i);if(x>score){best=i;score=x;}}
    double level=std::sqrt(mean(std::max(0,best-before),best)*mean(best,best+after));
    for(int i=std::max(0,best-after);i<=best;++i)if(mean(i,i+shortWindow)>level)return {i,score};return {best,score};
}
inline std::vector<int> detectTransients(const juce::AudioBuffer<float>& audio,double sampleRate,double sensitivity,
                                       const std::function<bool(double)>& progress={}) {
    if(!std::isfinite(sampleRate)||sampleRate<8000||sampleRate>384000||audio.getNumChannels()<1)return {};
    int n=juce::nextPowerOfTwo(std::clamp(int(sampleRate*.012),64,8192)),hop=n/4,len=audio.getNumSamples();if(len<n)return {};
    int order=0;while((1<<order)<n)++order;juce::dsp::FFT fft(order);auto bands=logBands(n,sampleRate);
    std::vector<float> buffer(size_t(n*2)),power(size_t(n/2+1)),window(size_t(n),0.f),previous,flux,energy;
    for(int i=0;i<n;++i)window[size_t(i)]=float(.5-.5*std::cos(2.*juce::MathConstants<double>::pi*i/n));
    int frames=(len-n)/hop+1;flux.reserve(size_t(frames));energy.reserve(size_t(frames));float gain=40000.f/n;
    for(int m=0;m<frames;++m){if(progress&&m%32==0&&!progress(double(m)/frames))return {};
        std::fill(power.begin(),power.end(),0.f);
        for(int c=0;c<audio.getNumChannels();++c){std::fill(buffer.begin(),buffer.end(),0.f);for(int i=0;i<n;++i)buffer[size_t(i)]=finite(audio.getSample(c,m*hop+i))*window[size_t(i)];
            fft.performRealOnlyForwardTransform(buffer.data());for(int k=0;k<=n/2;++k)power[size_t(k)]+=(buffer[size_t(k*2)]*buffer[size_t(k*2)]+buffer[size_t(k*2+1)]*buffer[size_t(k*2+1)])/audio.getNumChannels();}
        energy.push_back(std::accumulate(power.begin(),power.end(),0.f));std::vector<float> current;current.reserve(bands.size());
        for(const auto& band:bands){float sum=0;for(auto [k,w]:band)if(k<int(power.size()))sum+=std::sqrt(power[size_t(k)])*w;current.push_back(std::log10(1.f+gain*sum));}
        float change=0;if(!previous.empty())for(int b=0;b<int(current.size());++b){float old=0;for(int k=std::max(0,b-1);k<std::min(int(previous.size()),b+2);++k)old=std::max(old,previous[size_t(k)]);change+=std::max(0.f,current[size_t(b)]-old);}
        flux.push_back(change);previous=std::move(current);
    }
    auto count=[&](double seconds){return std::max(1,int(seconds*sampleRate)/hop);};int near=count(.03),before=count(.1),after=count(.07),gap=count(.03),last=-gap;
    float delta=float(2.5*std::pow(2.,(.5-unit(sensitivity))*4.));std::vector<int> out;
    for(int m=0;m<frames;++m){float value=flux[size_t(m)],maximum=0,sum=0;for(int k=std::max(0,m-near);k<std::min(frames,m+near+1);++k)maximum=std::max(maximum,flux[size_t(k)]);
        int begin=std::max(0,m-before),end=std::min(frames,m+after+1);for(int k=begin;k<end;++k)sum+=flux[size_t(k)];float mean=sum/std::max(1,end-begin);
        if(value<=0||value<maximum||value<mean+delta||m-last<gap)continue;auto [at,contrast]=attackStart(audio,m*hop,n,sampleRate);
        float was=m>0?energy[size_t(m-1)]:0;bool grows=energy[size_t(m)]>was||(m+1<frames&&energy[size_t(m+1)]>was);
        if(contrast<std::log(2.)&&!grows)continue;last=m;if(at<len&&(out.empty()||at>out.back()))out.push_back(at);
    }
    return out;
}
}
