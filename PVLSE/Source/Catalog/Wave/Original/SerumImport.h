#pragma once
#include "Engine.h"
#include <juce_audio_formats/juce_audio_formats.h>
namespace wave {
struct ImportResult {
    Values values=defaults();
    std::shared_ptr<ImportAssets> assets=std::make_shared<ImportAssets>();
    juce::String error;
    juce::StringArray notes,missing;
    int format=0,oscillators=0;
    bool parsed=false;
    bool playable()const{return parsed&&oscillators>0;}
    juce::String report()const;
};
void readVital(const juce::var&, ImportResult&);
ImportResult readSerumPreset(const juce::File&,const juce::File& tablesRoot={});
juce::var decodeSerum2(const juce::MemoryBlock&,juce::var& metadata);
juce::var decodeXferContainer(const juce::MemoryBlock&,juce::var& metadata,const juce::String& expectedType);
std::shared_ptr<UserTable> loadWavetable(const juce::File&);
}
