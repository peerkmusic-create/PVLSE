// Build the same translation unit twice, pointing the include path at each JUCE revision.
#include <algorithm>
#include <array>
#include <atomic>
#include <cassert>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <thread>
#include <vector>
#define jassert(x) assert(x)
#include "juce_FlagCache.h"

int main(int argc, char** argv) {
    constexpr size_t instances = 8, parameters = 4096;
    std::array<juce::FlaggedFloatCache<1>, instances> bank;
    for (auto& cache : bank) cache = juce::FlaggedFloatCache<1>(parameters);
    // Groups spanning word boundaries, the final partial word and two independent flag bits.
    juce::FlagCache<2> flags(67);
    for (size_t n : {0, 15, 16, 31, 32, 66}) { flags.set(n, 1); flags.set(n, 2); }
    std::vector<size_t> seen;
    flags.ifSet([&](size_t n, uint32_t bits) { if (bits != 3) std::abort(); seen.push_back(n); });
    if (seen != std::vector<size_t>{0,15,16,31,32,66}) return 1;
    flags.ifSet([](size_t, uint32_t){ std::abort(); });
    // Independent producers can publish during a drain. All final values must arrive.
    juce::FlaggedFloatCache<1> concurrent(197);
    std::atomic<int> done{};
    auto publish = [&](size_t parity) {
        for (int pass = 1; pass <= 200; ++pass)
            for(size_t n=parity; n<197; n+=2) concurrent.setValueAndBits(n, float(pass), 1);
        done.fetch_add(1, std::memory_order_release);
    };
    std::thread a(publish, 0), b(publish, 1);
    std::array<float,197> last{};
    auto drain = [&]{ concurrent.ifSet([&](size_t n, float x, uint32_t){last[n]=x;}); };
    while(done.load(std::memory_order_acquire)!=2) drain();
    a.join(); b.join(); drain();
    if(!std::all_of(last.begin(),last.end(),[](float x){return x==200.0f;})) return 2;
    const int writes = argc>1 ? std::stoi(argv[1]) : 1;
    if(writes<0 || writes>int(parameters)) return 3;
    const int blocks = writes>100 ? 600 : 6000;
    uint64_t count=0, checksum=0;
    std::vector<double> timings;
    for(int block=-200;block<blocks;++block) {
        for(auto& cache:bank)
            for(int j=0;j<writes;++j) cache.setValueAndBits((uint32_t(block)*17+j*97)%parameters, float(j+1),1);
        auto start=std::chrono::steady_clock::now();
        for(auto& cache:bank) cache.ifSet([&](size_t i,float v,uint32_t){++count;checksum+=i+uint32_t(v);});
        auto end=std::chrono::steady_clock::now();
        if(block>=0) timings.push_back(std::chrono::duration<double,std::micro>(end-start).count());
    }
    if(count != uint64_t(blocks+200)*writes*instances) return 4;
    std::sort(timings.begin(),timings.end());
    auto q=[&](double p){return timings[size_t(std::ceil(p*timings.size()))-1];};
    std::cout << writes<<','<<blocks<<','<<q(.5)<<','<<q(.95)<<','<<q(.99)<<','<<q(.999)<<','<<timings.back()<<','<<count<<','<<checksum<<'\n';
}
