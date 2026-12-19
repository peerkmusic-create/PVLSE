#include "src/Processor.h"
std::unique_ptr<juce::AudioProcessor> makeAcid(){return std::make_unique<PeerkProcessor>();}
