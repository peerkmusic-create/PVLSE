#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "Engine.h"
#include "SerumImport.h"
#include "HybridEngine.h"
#include "HybridIO.h"
#include "PresetNavigation.h"
class WaveProcessor: public juce::AudioProcessor {
public:
    WaveProcessor();
    const juce::String getName()const override{return "Peerk WAVE";}
    void prepareToPlay(double,int) override;
    void releaseResources()override{}
    void processBlock(juce::AudioBuffer<float>&,juce::MidiBuffer&)override;
    bool isBusesLayoutSupported(const BusesLayout& b)const override{return b.getMainInputChannelSet().isDisabled()&&(b.getMainOutputChannelSet()==juce::AudioChannelSet::stereo()||b.getMainOutputChannelSet()==juce::AudioChannelSet::mono());}
    bool acceptsMidi()const override{return true;}
    bool producesMidi()const override{return false;}
    bool isMidiEffect()const override{return false;}
    double getTailLengthSeconds()const override{return 20;}
    bool hasEditor()const override{return true;}
    juce::AudioProcessorEditor* createEditor()override;
    int getNumPrograms()override{return 12;}
    int getCurrentProgram()override{return program.load();}
    void setCurrentProgram(int)override;
    const juce::String getProgramName(int n)override{return wave::presetNames[juce::jlimit(0,11,n)];}
    void changeProgramName(int,const juce::String&)override{}
    void getStateInformation(juce::MemoryBlock&)override;
    void setStateInformation(const void*,int)override;
    static juce::AudioProcessorValueTreeState::ParameterLayout layout();
    juce::AudioProcessorValueTreeState state;
    std::array<std::atomic<float>*,wave::Count> raw{};
    std::array<juce::RangedAudioParameter*,wave::Count> params{};
    wave::Engine engine;
    std::unique_ptr<wave::HybridEngine> hybrid=std::make_unique<wave::HybridEngine>();
    void setHybridPatch(std::shared_ptr<const wave::ImportAssets> assets);
    void editHybrid(const std::function<void(wave::HybridPatch&)>& edit,bool rebuild=false);
    juce::MidiKeyboardState keyboard;
    std::atomic<bool> panic{false};std::atomic<int> program{0},active{0};
    std::atomic<float> peak{0};std::array<std::atomic<float>,1024> scope{};std::array<std::atomic<float>,16> motion{};
    std::atomic<unsigned> scopeWrite{0};std::atomic<double> displayRate{48000};
    float value(int i)const{return raw[i]->load();}
    void setValue(int i,float v,bool gesture=true);
    std::shared_ptr<const wave::ImportAssets> getImportedAssets()const{return std::atomic_load(&importedAssets);}
    void applyImport(const wave::ImportResult&);
    std::atomic<bool> importedActive{false};
    juce::File tablesRoot;
    juce::StringArray getLibraryRoots()const {const juce::ScopedLock lock(libraryLock);return libraryRoots;}
    void setLibraryRoots(const juce::StringArray&);
    wave::BrowserContext getBrowserContext()const {const juce::ScopedLock lock(libraryLock);return browserContext;}
    void setBrowserContext(const wave::BrowserContext& c){const juce::ScopedLock lock(libraryLock);browserContext=c;}

private:
    mutable juce::CriticalSection libraryLock;juce::StringArray libraryRoots;wave::BrowserContext browserContext;
    std::shared_ptr<const wave::ImportAssets> importedAssets;
    std::vector<std::shared_ptr<const wave::ImportAssets>> retiredAssets;
    void installAssets(std::shared_ptr<const wave::ImportAssets>);
    juce::Reverb reverb;juce::AudioBuffer<float> stereo;unsigned capture=0;int decimate=0;
    double tempo=130;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(WaveProcessor)
};
