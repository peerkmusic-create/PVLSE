#include "Engine.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <limits>
#include <numeric>
#include <tuple>

namespace extract {
namespace {
constexpr double pi = 3.14159265358979323846;
struct Spectrum {
    int size;
    std::vector<float> window, mag;
    std::vector<int> reverse;
    std::vector<std::complex<float>> data, twiddles;
    explicit Spectrum(int n) : size(n), window(n), mag(n/2), reverse(n), data(n), twiddles(n/2) {
        for (int i=0; i<n; ++i) {
            reverse[i] = (reverse[i/2]>>1) | ((i&1)*(n/2));
            window[i] = float(.5-.5*std::cos(2*pi*i/n));
        }
        for (int i=0; i<n/2; ++i) twiddles[i] = std::polar(1.f, float(-2*pi*i/n));
    }
    void frame(const std::vector<float>& x, int centre) {
        for (int i=0; i<size; ++i) {
            const int pos = centre + i-size/2;
            data[reverse[i]] = pos>=0 && pos<int(x.size()) ? x[pos]*window[i] : 0.f;
        }
        for (int len=2; len<=size; len*=2)
            for (int off=0; off<size; off+=len)
                for (int k=0; k<len/2; ++k) {
                    const auto a=data[off+k], b=data[off+k+len/2]*twiddles[k*(size/len)];
                    data[off+k]=a+b;
                    data[off+k+len/2]=a-b;
                }
        for (int i=0; i<size/2; ++i) mag[i]=std::abs(data[i])*(4.f/size);
    }
};
int velocity(float amplitude) {
    return std::clamp(int(104+19*std::log10(std::max(.0001f, amplitude))),1,127);
}
struct Peak { float pitch, amp; };
std::array<float,128> pickPitches(const Spectrum& sp, int voices, float sense, float floor) {
    std::array<float,128> active{};
    const auto& m=sp.mag;
    const float top=*std::max_element(m.begin()+4,m.end());
    if (top<floor) return active;
    std::vector<Peak> peaks;
    for (int k=4; k<int(m.size())-1; ++k) {
        if (m[k]<std::max(top*.012f, floor*.3f) || m[k]<m[k-1] || m[k]<=m[k+1]) continue;
        const double left=std::log(m[k-1]+1e-14), mid=std::log(m[k]+1e-14), right=std::log(m[k+1]+1e-14);
        const double delta=std::clamp(.5*(left-right)/(left-2*mid+right-1e-15),-.5,.5);
        const double hz=(k+delta)*rate/sp.size;
        peaks.push_back({float(69+12*std::log2(hz/440)), float(std::exp(mid-.25*(left-right)*delta))});
    }
    // A detected fundamental can claim a bounded share of each of its upper partials.
    // Leaving the surplus lets actual octave notes coexist with harmonic-rich tones.
    static const std::array<float,9> interval=[]{
        std::array<float,9> a{}; for (int h=1; h<=8; ++h) a[h]=12.f*std::log2(float(h)); return a;
    }();
    for (int v=0; v<voices; ++v) {
        int best=-1;
        float bestScore=0;
        for (int i=0; i<int(peaks.size()); ++i) {
            const auto candidate=peaks[i];
            const int key=int(std::lround(candidate.pitch));
            if (key<26 || key>105 || active[key]>0 || candidate.amp<std::max(floor,top*(.24f-.18f*sense))) continue;
            float score=candidate.amp;
            for (int h=2; h<=6; ++h) {
                const float target=candidate.pitch+interval[h];
                auto p=std::lower_bound(peaks.begin()+i+1,peaks.end(),target-.45f,
                       [](const Peak& x,float pitch){return x.pitch<pitch;});
                if(p!=peaks.end() && p->pitch<target+.45f)
                    score+=std::min(p->amp,candidate.amp*2)*(.95f/std::sqrt(float(h)));
            }
            if(score>bestScore) { bestScore=score; best=i; }
        }
        if(best<0) break;
        const auto fundamental=peaks[best];
        active[std::lround(fundamental.pitch)]=fundamental.amp;
        for(auto& p:peaks) {
            for(int h=1; h<=8; ++h) {
                if(std::abs(p.pitch-fundamental.pitch-interval[h])<.52f) {
                    p.amp=std::max(0.f,p.amp-fundamental.amp*(h==1?1.f:1.16f/float(h)));
                    break;
                }
            }
        }
    }
    return active;
}
Notes tonal(const std::vector<float>& x, int voices, float sensitivity, const Progress& progress) {
    Spectrum sp(4096);
    constexpr int hop=256;
    struct Track {int first=-1,last=-1; float peak=0;};
    std::array<Track,128> tracks{};
    Notes out;
    float peak=0;
    for(float a:x) peak=std::max(peak,std::abs(a));
    const auto floor=std::max(.0006f,peak*(.027f-.022f*sensitivity));
    const double duration=double(x.size())/rate;
    const auto flush=[&](int k) {
        auto& t=tracks[k];
        if(t.first>=0 && (t.last-t.first)>=4) {
            const double start=std::clamp((t.first*hop+128.)/rate,0.,duration);
            const double end=std::clamp((t.last*hop-64.)/rate,0.,duration);
            if(end-start>.035) out.push_back({t.first<=1?0.:start,end,k,velocity(t.peak)});
        }
        t=Track{};
    };
    for(int centre=0, frame=0; centre<int(x.size()); centre+=hop,++frame) {
        if((frame%12)==0 && progress && !progress(.98f*float(centre)/x.size())) return {};
        sp.frame(x,centre);
        const auto detected=pickPitches(sp,voices,sensitivity,floor);
        for(int k=26; k<=105; ++k) {
            auto& t=tracks[k];
            if(detected[k]>0) {
                if(t.first<0) t.first=frame;
                t.last=frame; t.peak=std::max(t.peak,detected[k]);
            } else if(t.first>=0 && frame-t.last>2) flush(k);
        }
    }
    for(int k=26; k<=105; ++k) flush(k);

    // Reconcile the long pitch window with short time-domain gates. This also splits
    // repeated notes of the same pitch across rests shorter than an FFT window.
    std::vector<std::pair<double,double>> regions;
    constexpr int gate=64;
    const float noiseGate=std::max(1.e-6f,peak*.003f);
    int begin=-1,last=-1;
    for(int pos=0;pos<int(x.size())+4*gate;pos+=gate) {
        double energy=0;
        for(int i=pos;i<std::min(pos+gate,int(x.size()));++i) energy+=double(x[i])*x[i];
        if(energy>gate*noiseGate*noiseGate){if(begin<0)begin=pos; last=pos;}
        else if(begin>=0 && pos-last>=4*gate) {
            regions.emplace_back(double(begin)/rate,std::min(duration,double(last+gate)/rate));
            begin=-1;
        }
    }
    Notes gated;
    for(const auto& n:out) {
        auto r=std::lower_bound(regions.begin(),regions.end(),n.start,
                [](const auto& region,double pos){return region.second<pos;});
        for(;r!=regions.end() && r->first<n.end;++r) {
            auto cut=n;
            cut.start=std::max(n.start,r->first);cut.end=std::min(n.end,r->second);
            if(r->second==duration && duration-cut.end<double(hop*2)/rate)cut.end=duration;
            if(cut.end-cut.start>.035)gated.push_back(cut);
        }
    }
    // Short, isolated transients can put two adjacent stabs inside a long FFT.
    // Analyse each short gate in isolation and discard sidelobes from its abrupt edges.
    // Longer phrases retain the independent per-note starts and releases above.
    Notes isolated;
    std::vector<std::pair<double,double>> shortGates;
    for(const auto& region:regions) {
        if(progress && !progress(.98f+.02f*float(region.first/duration)))return {};
        const double seconds=region.second-region.first;
        if(seconds<.048 || seconds>.205) continue;
        int a=std::max(0,int(std::llround(region.first*rate)));
        int b=std::min(int(x.size()),int(std::llround(region.second*rate)));
        int len=b-a;
        std::vector<float> clip(len);
        for(int i=0;i<len;++i){
            const double phase=2*pi*i/(len-1);
            // A tapered gate suppresses edge-generated sidebands as the note decays.
            clip[i]=float(x[a+i]*(.5-.5*std::cos(phase)));
        }
        sp.frame(clip,len/2);
        auto pitch=pickPitches(sp,voices,sensitivity,floor*.45f);
        float strongest=*std::max_element(pitch.begin(),pitch.end());
        for(int k=26;k<=105;++k) if(pitch[k]>std::max(floor*.45f,strongest*(.19f-.10f*sensitivity)))
            isolated.push_back({region.first,region.second,k,velocity(pitch[k]*std::max(1.,3000./len))});
        shortGates.push_back(region);
    }
    auto inShortGate=[&](const Note& n){
        auto it=std::lower_bound(shortGates.begin(),shortGates.end(),n.start,
                [](const auto& region,double pos){return region.second<=pos;});
        return it!=shortGates.end() && it->first<n.end;
    };
    gated.erase(std::remove_if(gated.begin(),gated.end(),inShortGate),gated.end());
    gated.insert(gated.end(),isolated.begin(),isolated.end());
    return gated;
}

Notes percussion(const std::vector<float>& x,float sense,const Progress& progress) {
    constexpr int hop=128;
    Spectrum sp(512);
    struct Bands { std::array<float,3> energy{},flux{}; };
    const int frames=int((x.size()+hop-1)/hop);
    std::vector<Bands> env(frames);
    std::vector<float> prev(sp.mag.size());
    std::array<float,3> maxFlux{};
    for(int f=0; f<frames; ++f) {
        if(f%32==0 && progress && !progress(.85f*f/frames)) return {};
        sp.frame(x,f*hop);
        for(int k=1; k<int(sp.mag.size()); ++k) {
            const float hz=float(k*rate)/sp.size;
            const int band=hz<155?0:hz<3300?1:2;
            const float val=sp.mag[k];
            // Exclude the kick fundamental and its immediate harmonics from snare evidence.
            if(band!=1 || hz>=255) {
                env[f].energy[band]+=val*val;
                const float inc=std::max(0.f,val-prev[k]);
                env[f].flux[band]+=inc*inc;
            }
            prev[k]=val;
        }
        for(int b=0;b<3;++b) {
            env[f].flux[b]=std::sqrt(env[f].flux[b]);
            env[f].energy[b]=std::sqrt(env[f].energy[b]);
            maxFlux[b]=std::max(maxFlux[b],env[f].flux[b]);
        }
    }
    Notes notes;
    std::array<int,3> last{-99,-99,-99};
    const double duration=double(x.size())/rate;
    for(int f=0; f<frames; ++f) {
        if(f%128==0 && progress && !progress(.85f+.15f*f/frames)) return {};
        for(int b=0;b<3;++b) {
            const float val=env[f].flux[b];
            if(val<std::max(.00115f,maxFlux[b]*(.18f-.135f*sense)) || f-last[b]<(b==2?7:10)) continue;
            float local=0, nearMax=0;
            for(int g=std::max(0,f-18);g<f-2;++g) local+=env[g].flux[b];
            for(int g=std::max(0,f-2);g<=std::min(frames-1,f+2);++g) nearMax=std::max(nearMax,env[g].flux[b]);
            if(val<nearMax || val<local*(2.5f-sense)/16.f) continue;
            std::array<float,3> power{};
            for(int g=f;g<std::min(frames,f+6);++g)
                for(int j=0;j<3;++j) power[j]=std::max(power[j],env[g].energy[j]);
            if(b==0 && power[0]<power[1]*.45f) continue;
            if(b==1 && (power[1]<power[0]*.15f || power[1]<power[2]*.55f)) continue;
            if(b==2 && power[2]<std::max(power[0]*.055f,power[1]*.68f)) continue;
            float held=0; int count=0;
            for(int g=f+12;g<std::min(frames,f+20);++g) {held+=env[g].energy[b]; ++count;}
            const int key=b==0?36:b==1?38:(count>0 && held/count>power[2]*.26f)?46:42;
            double start=std::max(0.,double(f*hop-64)/rate);
            notes.push_back({start,std::min(duration,start+(key==46?.16:.065)),key,velocity(power[b])});
            last[b]=f;
        }
    }
    return notes;
}
void variable(std::vector<uint8_t>& out, unsigned n) {
    uint8_t bytes[5]; int used=0; bytes[used++]=uint8_t(n&127);
    while((n>>=7)>0) bytes[used++]=uint8_t(128|(n&127));
    while(used) out.push_back(bytes[--used]);
}
}
Notes transcribe(const std::vector<float>& x,Mode mode,float sensitivity,const Progress& progress) {
    if(x.empty()) return {};
    sensitivity=std::clamp(sensitivity,0.f,1.f);
    auto n=mode==Mode::drums?percussion(x,sensitivity,progress):tonal(x,mode==Mode::melody?1:6,sensitivity,progress);
    std::sort(n.begin(),n.end(),[](auto a,auto b){return std::tie(a.start,a.key)<std::tie(b.start,b.key);});
    return n;
}
void quantise(Notes& notes,double bpm,int divisions,double duration) {
    if(divisions<1 || bpm<=0 || duration<=0) return;
    const double step=240./(bpm*divisions);
    for(auto& n:notes) {
        const double length=std::min(duration,n.end-n.start);
        const double lastGrid=std::floor(std::max(0.,duration-length)/step+1.e-10);
        n.start=std::clamp(std::round(n.start/step),0.,lastGrid)*step;
        n.end=n.start+length;
    }
}
std::vector<uint8_t> midi(const Notes& notes,double bpm,bool drums,double duration) {
    constexpr int ppq=960;
    const int us=int(std::lround(60000000./std::clamp(bpm,20.,400.)));
    const auto tick=[&](double s){return int(std::llround(s*1e6*ppq/us));};
    struct Tone {int on,off,key,vel;};
    std::vector<Tone> tones;
    for(auto n:notes) {
        int on=std::max(0,tick(n.start)),off=std::max(on+1,tick(n.end));
        tones.push_back({on,off,std::clamp(n.key,0,127),std::clamp(n.velocity,1,127)});
    }
    std::sort(tones.begin(),tones.end(),[](auto a,auto b){return std::tie(a.key,a.on,a.off)<std::tie(b.key,b.on,b.off);});
    std::vector<Tone> unique;
    for(auto t:tones) {
        if(!unique.empty() && unique.back().key==t.key) {
            auto& prev=unique.back();
            if(prev.on==t.on){prev.off=std::max(prev.off,t.off);prev.vel=std::max(prev.vel,t.vel);continue;}
            prev.off=std::min(prev.off,t.on);
        }
        unique.push_back(t);
    }
    struct Ev {int time,status,key,vel;};
    std::vector<Ev> events;
    int channel=drums?9:0;
    for(auto t:unique) {events.push_back({t.on,0x90|channel,t.key,t.vel});events.push_back({t.off,0x80|channel,t.key,0});}
    std::sort(events.begin(),events.end(),[](auto a,auto b){return std::tie(a.time,a.status,a.key)<std::tie(b.time,b.status,b.key);});
    std::vector<uint8_t> tr{0,255,81,3,uint8_t(us>>16),uint8_t(us>>8),uint8_t(us)};
    int last=0;
    for(auto e:events) {variable(tr,unsigned(e.time-last));last=e.time;tr.insert(tr.end(),{uint8_t(e.status),uint8_t(e.key),uint8_t(e.vel)});}
    variable(tr,unsigned(std::max(0,tick(duration)-last)));tr.insert(tr.end(),{255,47,0});
    auto len=tr.size();
    std::vector<uint8_t> file{'M','T','h','d',0,0,0,6,0,0,0,1,uint8_t(ppq>>8),uint8_t(ppq),'M','T','r','k',uint8_t(len>>24),uint8_t(len>>16),uint8_t(len>>8),uint8_t(len)};
    file.insert(file.end(),tr.begin(),tr.end());return file;
}
}
