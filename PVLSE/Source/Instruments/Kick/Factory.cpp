#include "Source/Plugin/Processor.h"
std::unique_ptr<juce::AudioProcessor> makeKick(){return std::make_unique<PeerkProcessor>();}
