#pragma once
#include <tracktion_engine/tracktion_engine.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <atomic>

// User-installed VST3. A project may identify this factory device, but cannot
// supply an arbitrary binary for it. Resolve only on this computer.
namespace voxSpan {
inline constexpr auto type="pvlse_factory_voxengo_span";
inline constexpr auto website="https://www.voxengo.com/product/span/";
inline bool matches(const juce::PluginDescription& d) {
    auto title=d.name.trim();
    return !d.isInstrument && d.pluginFormatName.equalsIgnoreCase("VST3")
        && (title.equalsIgnoreCase("SPAN") || title.equalsIgnoreCase("Voxengo SPAN"))
        && d.manufacturerName.trim().equalsIgnoreCase("Voxengo");
}
struct Registry {
    juce::CriticalSection lock;
    juce::PluginDescription current;
    juce::Time modified;
    std::unique_ptr<juce::PluginDescription> descriptor(const juce::String& path) {
        juce::ScopedLock guard(lock);
        if(path.isEmpty() || path!=current.fileOrIdentifier) return {};
        return std::make_unique<juce::PluginDescription>(current);
    }
    juce::File resolve(juce::KnownPluginList& list) {
        using namespace juce;
        Array<File> paths;
        auto denied=list.getBlacklistedFiles();
        VST3PluginFormat format;
        auto roots=format.getDefaultLocationsToSearch();
       #if JUCE_WINDOWS
        const auto common=SystemStats::getEnvironmentVariable("CommonProgramFiles","");
        if(File::isAbsolutePath(common))roots.addIfNotAlreadyThere(File(common).getChildFile("VST3"));
       #endif
        for(int i=0;i<roots.getNumPaths();++i)
            for(auto name:{"SPAN.vst3","Voxengo/SPAN.vst3","Voxengo SPAN.vst3","Voxengo/Voxengo SPAN.vst3"})
                paths.addIfNotAlreadyThere(roots[i].getChildFile(name));
        for(auto& d:list.getTypes())
            if(matches(d)&&File::isAbsolutePath(d.fileOrIdentifier))paths.addIfNotAlreadyThere(File(d.fileOrIdentifier));
        for(auto& f:paths) {
            const auto path=f.getFullPathName();
            if(!f.exists() || !f.hasFileExtension("vst3") || denied.contains(path,true))continue;
            const auto stamp=f.getLastModificationTime();
            {
                ScopedLock guard(lock);
                if(current.fileOrIdentifier==path&&stamp==modified)return f;
            }
            OwnedArray<PluginDescription> types;
            format.findAllTypesForFile(types,path);
            for(auto* d:types)if(matches(*d)) {
                ScopedLock guard(lock);
                current=*d;current.fileOrIdentifier=path;modified=stamp;
                return f;
            }
        }
        return {};
    }
};
inline Registry& registry(){static Registry local;return local;}

// Single producer and consumer. No FFT, allocation or blocking on the audio thread.
struct Tap {
    static constexpr int size=32768;
    juce::AbstractFifo fifo{size};
    std::array<float,size> l{},r{};
    std::atomic<double> rate{44100.};
    std::atomic<int> readers{0};
    void push(const juce::AudioBuffer<float>& input,int start,int count) noexcept {
        if(!readers.load(std::memory_order_relaxed)||input.getNumChannels()<1||count<=0)return;
        auto* left=input.getReadPointer(0,start);
        auto* right=input.getReadPointer(input.getNumChannels()>1?1:0,start);
        auto block=fifo.write(juce::jmin(count,size-1));
        auto copy=[&](int dst,int offset,int n){
            if(n<=0)return;
            std::copy_n(left+offset,n,l.data()+dst);
            std::copy_n(right+offset,n,r.data()+dst);
        };
        copy(block.startIndex1,0,block.blockSize1);
        copy(block.startIndex2,block.blockSize1,block.blockSize2);
    }
};
#if JUCE_WINDOWS
void offerInstaller(std::function<void()> retry);
#endif
}
