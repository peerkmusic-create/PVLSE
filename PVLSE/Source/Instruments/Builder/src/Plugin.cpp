#define PK_FX 0
#define peerk builder22core
#define pk builder22
#include "StudioEditor.h"
namespace pk {juce::AudioProcessorEditor* Processor::createEditor(){return new Editor(*this);}}
std::unique_ptr<juce::AudioProcessor> makeBuilder22(){return std::make_unique<pk::Studio>();}
