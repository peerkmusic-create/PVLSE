#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "Engine.h"
class SnareProcessor final : public juce::AudioProcessor
{
public:
    using State = juce::AudioProcessorValueTreeState;
    SnareProcessor();
    State state;
    std::atomic<unsigned> pendingAudition{0};
    std::atomic<int> currentBank{0};
    snare::Patch values() const;
    void apply(const snare::Patch &, bool gestures = true);
    void vary();
    static std::unique_ptr<juce::XmlElement> encode(const snare::Patch &, int);
    bool restore(const juce::XmlElement &, bool forPreset);
    void prepareToPlay(double, int) override;
    void releaseResources() override {}
    void reset() override
    {
        engine.clear();
    }
    void processBlock(juce::AudioBuffer<float> &, juce::MidiBuffer &) override;
    bool isBusesLayoutSupported(const BusesLayout &) const override;
    bool hasEditor() const override
    {
        return true;
    }
    juce::AudioProcessorEditor *createEditor() override;
    const juce::String getName() const override
    {
        return "Peerk Snare Engine";
    }
    double getTailLengthSeconds() const override
    {
        return 2.4;
    }
    bool acceptsMidi() const override
    {
        return true;
    }
    bool producesMidi() const override
    {
        return false;
    }
    int getNumPrograms() override
    {
        return int(snare::bank.size());
    }
    int getCurrentProgram() override
    {
        return currentBank.load();
    }
    void setCurrentProgram(int) override;
    const juce::String getProgramName(int) override;
    void changeProgramName(int, const juce::String &) override {}
    void getStateInformation(juce::MemoryBlock &) override;
    void setStateInformation(const void *, int) override;
private:
    static State::ParameterLayout layout();
    std::array<std::atomic<float>*, snare::Count> raw{};
    snare::Engine engine;
};
