#pragma once
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>

namespace pvlse_meter {
// One audio producer per measurer. All display clients share one message-thread snapshot.
class Feed {
public:
    struct Frame { float peak[2]{}, rms[2]{}, midi{}; };
    std::atomic<int> users{0};
    std::atomic<int> sampleRate{48000};
    void audio(const float* const* src, int channels, int offset, int frames) noexcept {
        if (frames <= 0 || !users.load(std::memory_order_relaxed)) return;
        const int sr=std::max(1,sampleRate.load(std::memory_order_relaxed));
        if (frames!=lastSize || sr!=lastRate) {
            memory=std::exp(-double(frames)/(0.150*sr));
            lastSize=frames; lastRate=sr;
        }
        for (int c=0;c<2;++c) {
            float peak=0; double sum=0;
            if (c<channels) {
                const auto* p=src[c]+offset;
                for (int i=0;i<frames;++i) {
                    const float x=p[i];
                    peak=std::max(peak,std::abs(x));
                    sum+=double(x)*x;
                }
            }
            const double energy=std::isfinite(sum)?sum/frames:0;
            mean[c]=memory*mean[c]+(1-memory)*energy;
            rms[c].store(float(std::sqrt(mean[c])),std::memory_order_relaxed);
            publishMax(peaks[c],peak);
        }
        sequence.fetch_add(1,std::memory_order_release);
    }
    void note(float velocity) noexcept { publishMax(midi,velocity); }
    Frame read(double now) noexcept {
        if (now==lastRead) return cached;
        const auto written=sequence.load(std::memory_order_acquire);
        const auto decay=float(std::exp(-std::max(0.,now-lastRead)/300.));
        for (int c=0;c<2;++c) {
            cached.peak[c]=peaks[c].exchange(0,std::memory_order_relaxed);
            cached.rms[c]=written==lastBlock?cached.rms[c]*decay:rms[c].load(std::memory_order_relaxed);
        }
        cached.midi=midi.exchange(0,std::memory_order_relaxed);
        lastBlock=written; lastRead=now;
        return cached;
    }
private:
    static_assert(std::atomic<float>::is_always_lock_free && std::atomic<unsigned>::is_always_lock_free);
    static void publishMax(std::atomic<float>& dst,float value) noexcept {
        auto old=dst.load(std::memory_order_relaxed);
        while (value>old && !dst.compare_exchange_weak(old,value,std::memory_order_relaxed)) {}
    }
    std::atomic<float> peaks[2]{},rms[2]{},midi{0};
    std::atomic<unsigned> sequence{0};
    double mean[2]{},memory=0;
    int lastRate=0,lastSize=0;
    unsigned lastBlock=0;
    double lastRead=-1;
    Frame cached;
};
}
