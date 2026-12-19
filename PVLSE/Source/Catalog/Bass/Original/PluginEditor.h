#pragma once

#include "PluginProcessor.h"
#include <memory>
#include <vector>

class PeerkBassEditor final : public juce::AudioProcessorEditor {
public:
    explicit PeerkBassEditor (PeerkBassProcessor&);
    ~PeerkBassEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
private:
    class IndustrialLook;
    class Knob;
    class Selector;
    class Switch;
    struct Section {
        juce::String index, title, description;
        juce::Rectangle<int> bounds;
        std::vector<juce::Component*> members;
    };
    PeerkBassProcessor& processor;
    std::unique_ptr<IndustrialLook> appearance;
    std::vector<Section> sections;
    std::vector<std::unique_ptr<juce::Component>> controls;
    juce::ComboBox presets;
    juce::MidiKeyboardComponent keyboard;
    void addKnob (int section, const char* id, const char* name);
    void addSelector (int section, const char* id, const char* name);
    void addSwitch (int section, const char* id, const char* name);
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PeerkBassEditor)
};
