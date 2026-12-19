#pragma once

namespace tracktion { inline namespace engine {

// Device callbacks are serial for one open device. Only the diagnostic window drains
// this queue. A full queue drops the measurement, never audio or a transport event.
class CallbackTrace {
public:
    struct Block {
        uint64_t generation;
        int64_t start, elapsed;
        double rate;
        int frames;
        unsigned mutedChunks;
    };
    void beginDevice(double hz) noexcept { rate = hz; running.store(true, std::memory_order_relaxed); }
    void endDevice() noexcept { running.store(false, std::memory_order_relaxed); }
    std::atomic<bool> running {false};
    std::atomic<uint64_t> callbacks {0}, lost {0}, capture {0};
    unsigned mutedChunks = 0; // audio thread only
    struct Scope {
        CallbackTrace& trace;
        uint64_t generation;
        int frames;
        int64_t start;
        Scope(CallbackTrace& t, int n) noexcept
            : trace(t), generation(t.capture.load(std::memory_order_acquire)), frames(n),
              start(generation ? juce::Time::getHighResolutionTicks() : 0) { trace.mutedChunks = 0; }
        ~Scope() noexcept {
            if (generation)
                trace.push({generation, start, juce::Time::getHighResolutionTicks() - start,
                            trace.rate, frames, trace.mutedChunks});
            trace.callbacks.fetch_add(1, std::memory_order_relaxed);
        }
    };
    bool pop(Block& block) noexcept {
        const auto r = read.load(std::memory_order_relaxed);
        if (r == written.load(std::memory_order_acquire)) return false;
        block = data[r % capacity];
        read.store(r + 1, std::memory_order_release);
        return true;
    }
private:
    static constexpr unsigned capacity = 4096;
    std::array<Block, capacity> data{};
    alignas(64) std::atomic<unsigned> written {0}, read {0};
    double rate = 0;
    void push(Block b) noexcept {
        const auto w = written.load(std::memory_order_relaxed);
        if (w - read.load(std::memory_order_acquire) >= capacity) {
            lost.fetch_add(1, std::memory_order_relaxed);
            return;
        }
        data[w % capacity] = b;
        written.store(w + 1, std::memory_order_release);
    }
};
}}
