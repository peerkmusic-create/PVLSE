#pragma once
#include <juce_core/juce_core.h>
namespace voiceTranscription {
using Cancel=std::function<bool()>;
juce::File assets();
juce::File executable(const juce::String&,const juce::String&);
bool transcribe(const juce::File&,bool,juce::String&,const Cancel&);
}
