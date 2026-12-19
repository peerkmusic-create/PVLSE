#pragma once
#include <juce_audio_formats/juce_audio_formats.h>
#include <atomic>
#include <functional>
#include <map>
namespace pvlse {
// Offline only. Readers, FFT buffers and output writers never enter the audio callback.
bool renderWarpAudio(const juce::File& source,const juce::File& destination,
                     const std::map<size_t,size_t>& anchors,int64_t outputFrames,int mode,
                     const std::function<bool()>& cancelled,std::atomic<float>& progress);
}
