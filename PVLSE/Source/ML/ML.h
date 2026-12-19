#pragma once
#include <tracktion_engine/tracktion_engine.h>
namespace mltools {
constexpr auto type="pvlse_floops_rhythm";
constexpr auto title="ML Rhythm";
void install(tracktion::PluginManager&);
std::unique_ptr<juce::Component> makePanel(tracktion::Plugin::Ptr p);
juce::File importFile(juce::File f,juce::String& status);
int link(tracktion::AudioTrack* src,tracktion::AudioTrack* dst,const juce::Array<tracktion::AudioTrack*>& tracks,juce::String& message);
}
