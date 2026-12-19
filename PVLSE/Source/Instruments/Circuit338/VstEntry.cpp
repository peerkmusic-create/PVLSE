#include <juce_audio_processors/juce_audio_processors.h>
std::unique_ptr<juce::AudioProcessor> makeCircuit338();
juce::AudioProcessor *JUCE_CALLTYPE createPluginFilter() { return makeCircuit338().release(); }
