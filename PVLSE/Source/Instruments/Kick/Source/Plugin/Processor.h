#pragma once
#include "Core/Generator.h"
#include "Core/WavExporter.h"
#include <atomic>
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>
#include <mutex>
class PeerkProcessor : public juce::AudioProcessor
{
  public:
    PeerkProcessor();
    ~PeerkProcessor() override = default;
    juce::AudioProcessorValueTreeState state;
    std::vector<peerk::Param> specs;
    std::vector<std::atomic<float> *> raw;
    std::vector<float> scratch;
    peerk::AudioEngine engine;
    juce::AbstractFifo fifo{32768};
    std::array<float, 32768> scope{};
    std::atomic<float> peak{0}, rms{0}, gr{0}, fundamental{50}, correlation{1};
    std::atomic<int> trigger{0};
    std::atomic<bool> audioBusy{false};
    std::array<std::atomic<const peerk::Sample *>, 5> samplePointers{};
    std::vector<std::shared_ptr<peerk::Sample>> retainedSamples;
    std::mutex sampleMutex;
    static juce::AudioProcessorValueTreeState::ParameterLayout layout();
    peerk::Settings currentSettings() const;
    peerk::Values values() const;
    void apply(const peerk::Values &);
    void setParam(const std::string &, float);
    void collectSamples();
    bool loadSample(const juce::File &, int);
    std::array<std::shared_ptr<peerk::Sample>, 5> copySamples();
    void prepareToPlay(double, int) override;
    void releaseResources() override {}
    void processBlock(juce::AudioBuffer<float> &, juce::MidiBuffer &) override;
    bool isBusesLayoutSupported(const BusesLayout &l) const override
    {
        return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
    }
    const juce::String getName() const override
    {
        return "Peerk Kick Engine";
    }
    bool acceptsMidi() const override
    {
        return true;
    }
    bool producesMidi() const override
    {
        return false;
    }
    double getTailLengthSeconds() const override
    {
        return 8;
    }
    int getNumPrograms() override
    {
        return 1;
    }
    int getCurrentProgram() override
    {
        return 0;
    }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override
    {
        return "";
    }
    void changeProgramName(int, const juce::String &) override {}
    bool hasEditor() const override
    {
        return true;
    }
    juce::AudioProcessorEditor *createEditor() override;
    void getStateInformation(juce::MemoryBlock &) override;
    void setStateInformation(const void *, int) override;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PeerkProcessor)
};
