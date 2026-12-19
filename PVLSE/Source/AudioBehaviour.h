#pragma once
#include <tracktion_engine/tracktion_engine.h>
#include "FactoryDevices.h"

// Old projects keep this slot, its ID and its saved automation. No DSP is loaded.
class RetiredIgniteSlot final : public tracktion::Plugin {
public:
    static constexpr auto type = "pvlse_ignite";
    explicit RetiredIgniteSlot(tracktion::PluginCreationInfo info) : Plugin(info) {}
    ~RetiredIgniteSlot() override { notifyListenersOfDeletion(); }

    juce::String getName() const override { return "Ignite (retirado)"; }
    juce::String getPluginType() override { return type; }
    juce::String getSelectableDescription() override { return getName(); }
    int getNumOutputChannelsGivenInputs(int channels) override { return channels; }
    bool takesMidiInput() override { return true; }
    void initialise(const tracktion::PluginInitialisationInfo&) override {}
    void deinitialise() override {}
    void applyToBuffer(const tracktion::PluginRenderContext&) override {}

    // The base implementation would discard the saved values of unknown parameters.
    void flushPluginStateToValueTree() override {}
    void restorePluginStateFromValueTree(const juce::ValueTree& saved) override {
        if (saved == state || saved[tracktion::IDs::type].toString() != type)
            return;
        auto copy = saved.createCopy();
        copy.setProperty(tracktion::IDs::id, state[tracktion::IDs::id], nullptr);
        state.copyPropertiesAndChildrenFrom(copy, getUndoManager());
    }
};

// Leave scheduling capacity for the driver, GUI and disk readers. Creating one
// high-priority graph worker per logical CPU penalises small/medium projects.
class AudioBehaviour final : public tracktion::EngineBehaviour {
public:
    tracktion::Plugin::Ptr createCustomPlugin(tracktion::PluginCreationInfo info) override {
        if (info.state[tracktion::IDs::type].toString() == RetiredIgniteSlot::type)
            return new RetiredIgniteSlot(info);
        return EngineBehaviour::createCustomPlugin(info);
    }
    std::unique_ptr<juce::PluginDescription> findDescriptionForFileOrID(const juce::String& file) override {
        return factoryDevices::describe(file);
    }
    static int threadBudget(int physicalCores) noexcept {return std::clamp(physicalCores-std::max(1,physicalCores/4),1,16);}
    int getNumberOfCPUsToUseForAudio() override {
        static const int count=threadBudget(juce::SystemStats::getNumPhysicalCpus());
        return count;
    }
};
