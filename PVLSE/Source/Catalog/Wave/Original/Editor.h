#pragma once
#include "Processor.h"
class WaveEditor: public juce::AudioProcessorEditor {
public:
    explicit WaveEditor(WaveProcessor&);
    ~WaveEditor()override;
    void resized()override;
private:
    class Canvas;std::unique_ptr<Canvas> canvas;
};
