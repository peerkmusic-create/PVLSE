#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include "Engine.h"
class PeerkProcessor final:public juce::AudioProcessor {
public:
 PeerkProcessor();~PeerkProcessor()override=default;
 const juce::String getName()const override{return "Peerk 90s Generator";}
 bool acceptsMidi()const override{return true;}bool producesMidi()const override{return false;}bool isMidiEffect()const override{return false;}
 double getTailLengthSeconds()const override{return 12;}
 void prepareToPlay(double,int)override;void releaseResources()override{};void processBlock(juce::AudioBuffer<float>&,juce::MidiBuffer&)override;
 bool isBusesLayoutSupported(const BusesLayout&l)const override{return l.getMainOutputChannelSet()==juce::AudioChannelSet::stereo();}
 bool hasEditor()const override{return true;}juce::AudioProcessorEditor*createEditor()override;
 int getNumPrograms()override{return 1;}int getCurrentProgram()override{return 0;}void setCurrentProgram(int)override{};const juce::String getProgramName(int)override{return "Default";}void changeProgramName(int,const juce::String&)override{}
 void getStateInformation(juce::MemoryBlock&)override;void setStateInformation(const void*,int)override;
 juce::AudioProcessorValueTreeState state;juce::MidiKeyboardState keys;p90::Engine engine;
 std::atomic<int>selected{0};std::atomic<bool>panicRequested{false};std::atomic<int>revision{0};juce::String status,presetName="Init";juce::var factory;
 int soundCount()const{return published.load();}p90::Sound*sound(int id)const{return id>0&&id<p90::maxSounds?engine.sounds[id].load():nullptr;}
 float get(const juce::String&id)const;void set(const juce::String&id,float value);static juce::String lid(int l,const juce::String&id){return "l"+juce::String(l)+"_"+id;}
 void chooseSound(int layer,int sample);void init();void loadFactory(int index);int importFile(const juce::File&);bool savePreset(const juce::File&);bool loadPreset(const juce::File&);juce::StringArray factoryNames()const;
private:
 static juce::AudioProcessorValueTreeState::ParameterLayout layout();
 struct LRefs {std::array<std::atomic<float>*,23>p{};};std::array<LRefs,16>lp;std::array<std::atomic<float>*,25>gp{};
 std::vector<std::unique_ptr<p90::Sound>>owned;std::atomic<int>published{0};juce::CriticalSection assetsLock;juce::File bankPath;double sampleRate=48000;float held[16][128]{};double arpClock=0;int arpNote=-1,arpCh=1,arpStep=0;bool wasArp=false,wasPlaying=false;int gateRemain=0;juce::Random random;double lastPpq=-1;int previousBlock=0;
 void loadBank();int addSound(std::unique_ptr<p90::Sound>);std::unique_ptr<p90::Sound>decodeSound(const juce::String&,const juce::MemoryBlock&);void snapshot();void midi(const juce::MidiMessage&,bool arp);void arpTick();void clearHeld();
};
