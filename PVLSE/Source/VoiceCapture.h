#pragma once
#include <juce_audio_devices/juce_audio_devices.h>
#include "../third_party/soxr/src/soxr.h"
#include <array>
#include <atomic>
#include <memory>

// Each listening session owns a separate queue. The device callback only copies
// the chosen mono input. Conversion and blocking reads happen on the speech side.
class VoiceCapture final : public juce::AudioIODeviceCallback {
public:
    VoiceCapture(int physicalInput, double sampleRate, juce::String displayName)
        : rate(sampleRate), name(std::move(displayName)), physical(physicalInput) {}
    const double rate;
    const juce::String name;
    std::atomic<bool> armed{false}, closed{false}, overrun{false};
    std::atomic<uint64_t> frames{0};
    std::atomic<float> peak{0};

    void configure(const juce::BigInteger& active, double deviceRate) {
        if (!active[physical] || deviceRate != rate) { closed = true; return; }
        inputIndex = 0;
        for (int i=0; i<physical; ++i) if (active[i]) ++inputIndex;
    }
    void audioDeviceAboutToStart(juce::AudioIODevice* device) override {
        configure(device->getActiveInputChannels(), device->getCurrentSampleRate());
    }
    void audioDeviceStopped() override { closed = true; }
    void audioDeviceIOCallbackWithContext(const float* const* inputs, int inputCount,
        float* const* outputs, int outputCount, int samples, const juce::AudioIODeviceCallbackContext&) override {
        for (int ch=0; ch<outputCount; ++ch)
            if (outputs[ch]) juce::FloatVectorOperations::clear(outputs[ch], samples);
        if (!armed.load(std::memory_order_relaxed) || closed.load(std::memory_order_relaxed)) return;
        if (!juce::isPositiveAndBelow(inputIndex,inputCount) || !inputs[inputIndex]) {
            closed = true; return;
        }
        const float* mono = inputs[inputIndex];
        auto range = juce::FloatVectorOperations::findMinAndMax(mono,samples);
        const auto blockPeak = std::max(std::abs(range.getStart()),std::abs(range.getEnd()));
        auto last = peak.load(std::memory_order_relaxed);
        while (last < blockPeak && !peak.compare_exchange_weak(last,blockPeak,std::memory_order_relaxed)) {}
        auto write = fifo.write(samples);
        if (write.blockSize1 + write.blockSize2 != samples) { overrun = true; closed = true; return; }
        std::copy_n(mono,write.blockSize1,data.data()+write.startIndex1);
        std::copy_n(mono+write.blockSize1,write.blockSize2,data.data()+write.startIndex2);
        frames.fetch_add(static_cast<unsigned>(samples), std::memory_order_relaxed);
    }
    int read(float* dest,int count) {
        auto r=fifo.read(count);
        std::copy_n(data.data()+r.startIndex1,r.blockSize1,dest);
        std::copy_n(data.data()+r.startIndex2,r.blockSize2,dest+r.blockSize1);
        return r.blockSize1+r.blockSize2;
    }
private:
    const int physical;
    int inputIndex=-1;
    std::array<float,262144> data{};
    juce::AbstractFifo fifo{static_cast<int>(data.size())};
};

class VoicePcmReader final {
public:
    explicit VoicePcmReader(std::shared_ptr<VoiceCapture> source) : capture(std::move(source)) {
        auto io=soxr_io_spec(SOXR_FLOAT32_I,SOXR_INT16_I);
        auto quality=soxr_quality_spec(SOXR_MQ,SOXR_DOUBLE_PRECISION);
        converter=soxr_create(capture->rate,16000,1,nullptr,&io,&quality,nullptr);
    }
    VoicePcmReader(const VoicePcmReader&)=delete;
    ~VoicePcmReader(){if(converter)soxr_delete(converter);}
    bool valid() const {return converter!=nullptr;}
    // Nonblocking. A partial input block and odd-sized byte requests carry over.
    int read(void* destination,int bytes) {
        auto* out=static_cast<uint8_t*>(destination);
        int copied=0;
        while (copied<bytes && !capture->closed.load()) {
            if (bytePos < byteCount) {
                int n=std::min(bytes-copied,byteCount-bytePos);
                std::memcpy(out+copied,reinterpret_cast<uint8_t*>(pcm.data())+bytePos,n);
                bytePos+=n; copied+=n; continue;
            }
            if (inPos==inCount) {
                inPos=0; inCount=capture->read(block.data(),static_cast<int>(block.size()));
                if (!inCount) break;
            }
            size_t consumed=0,produced=0;
            auto error=soxr_process(converter,block.data()+inPos,inCount-inPos,&consumed,
                                    pcm.data(),pcm.size(),&produced);
            if (error || (!consumed&&!produced)) {capture->closed=true;break;}
            inPos+=static_cast<int>(consumed);bytePos=0;byteCount=static_cast<int>(produced*sizeof(int16_t));
        }
        return copied;
    }
private:
    std::shared_ptr<VoiceCapture> capture;
    soxr_t converter=nullptr;
    std::array<float,1024> block{};
    std::array<int16_t,1024> pcm{};
    int inPos=0,inCount=0,bytePos=0,byteCount=0;
};
