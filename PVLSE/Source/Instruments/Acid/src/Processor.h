#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include "Engine.h"
#include "AcidLibrary.h"
#include "MidiClip.h"
#include "TranceBank.h"
struct Spec{const char* id;const char* label;float lo,hi,def,skew;bool integral;void(*apply)(pae::Params&,float);};
const std::vector<Spec>& specs();
struct AtomicStep{
 std::atomic<int> note{36},gate{1},accent{0},slide{0},repeat{1},probability{100};std::atomic<float> cutoff{-1},decay{-1},drive{-1};
 std::atomic<bool> scaleGenerated{false};
 pae::Step get()const{return{note.load(),gate.load(),accent.load(),slide.load(),repeat.load(),probability.load(),cutoff.load(),decay.load(),drive.load(),scaleGenerated.load()};}
 void set(const pae::Step&s){note=s.note;gate=s.gate;accent=s.accent;slide=s.slide;repeat=s.repeat;probability=s.probability;cutoff=s.cutoff;decay=s.decay;drive=s.drive;scaleGenerated=s.scaleGenerated;}
};
inline constexpr const char* morphIds[]={"cutoff","resonance","env","decay","accent","slide","wave","pulse","preDrive","postDrive","feedback","envCurve","slideCurve","envMemory"};
inline constexpr int morphCount=14;
class PeerkProcessor:public juce::AudioProcessor{
public:
 PeerkProcessor();~PeerkProcessor()override=default;
 juce::AudioProcessorValueTreeState state;
 std::array<std::array<AtomicStep,64>,16> bank;
 std::array<std::array<AtomicStep,64>,2> scenes;
 std::atomic<float> sceneTimbre[2][morphCount]{};
 std::atomic<bool> sceneValid[2]{{false},{false}};std::array<std::atomic<bool>,64> morphLocks{};
 void captureScene(int);void bakeMorph();pae::Pattern effectivePattern(int)const;pae::Params effectiveParameters()const;

 std::atomic<bool> auditionEnabled{true};
 void auditionStep(int bankIndex,int stepIndex);
 std::atomic<bool> preview{false};std::atomic<float> level{0},anger{0},accentLevel{0},slideLevel{0};std::atomic<int> step{-1},actualQuality{1};std::atomic<float> bands[3]{};
 std::atomic<float> stepPhase{0};std::atomic<int> soundingPattern{0};
 std::atomic<uint32_t> seed{303};std::atomic<int> midiLearn{-1};std::array<std::atomic<int>,128> ccMap;
 std::array<std::unique_ptr<pae::Engine>,4> engines;
 int selectedPreset=0;bool legacySelection=false;bool lockSound=false,lockPattern=false;juce::String status="Ready";
 const juce::String getName()const override{return "Peerk Acid Engine";}
 bool acceptsMidi()const override{return true;}bool producesMidi()const override{return false;}bool isMidiEffect()const override{return false;}
 double getTailLengthSeconds()const override{return 20;}
 bool hasEditor()const override{return true;}juce::AudioProcessorEditor*createEditor()override;
 void prepareToPlay(double,int)override;void releaseResources()override{}
 bool isBusesLayoutSupported(const BusesLayout&)const override;
 void processBlock(juce::AudioBuffer<float>&,juce::MidiBuffer&)override;
 int getNumPrograms()override;int getCurrentProgram()override{const int n=catalogueSelection.load();return n>=0?n:selectedPreset;}void setCurrentProgram(int n)override{loadPreset(n);}
 const juce::String getProgramName(int)override;void changeProgramName(int,const juce::String&)override{}
 void getStateInformation(juce::MemoryBlock&)override;void setStateInformation(const void*,int)override;
 float get(const char*)const;void set(const char*,float);pae::Params parameters()const;
 pae::Pattern pattern(int index)const;void putPattern(int,const pae::Pattern&);void randomise(bool mutate);void randomiseAll(bool clipAlreadyEdited=false);void randomiseDist();
 void loadPreset(int);void snapshot();void undo();void redo();
 std::shared_ptr<const pae::MidiClip> currentClip()const;
 std::atomic<double> clipPosition{-1};
 std::shared_ptr<const pae::MidiClip> editClip(const std::shared_ptr<const pae::MidiClip>&,
     const std::vector<pae::ClipChange>&,int64_t length);
 void auditionMidi(int note,int velocity);
 void loadTrance(int,bool recordUndo=true);void leaveClip();
 static int fm1PresetCount();
 int visibleProgram()const{return catalogueSelection.load();}
 int factoryStepCount(int index)const;
 void loadAcidSequence(int index,bool adaptToScale);
 juce::String exportMidi(const juce::File&);juce::String importMidi(const juce::File&);juce::String exportWav(const juce::File&,int cycles=4);
 bool savePreset(const juce::File&);bool readPreset(const juce::File&);
private:
 // The editor publishes the most recent gesture. Only the audio thread touches this voice.
 std::shared_ptr<const pae::MidiClip> importedClip;
 pae::ClipPlayer clipPlayer;
 int clipQuality=-1;
 std::atomic<bool> clipChanged{false};
 bool clipEdited=false;
 std::atomic<int> catalogueSelection{0};
 void useClip(std::shared_ptr<const pae::MidiClip>,bool notify=true);
 juce::String loadClip(const void*,size_t,const juce::String&,int,bool recordUndo=true);
 void processClipBlock(const pae::MidiClip&,juce::AudioBuffer<float>&,juce::MidiBuffer&);
 juce::String exportClipWav(const pae::MidiClip&,const juce::File&,int);
 std::atomic<int> pendingAudition{-1};
 pae::Engine auditionVoice;
 int auditionGateSamples=0;
 bool auditionActive=false;
 void beginAuditionBlock(const pae::Params&,const pae::Engine&);
 std::array<float,2> renderAudition(double beat);
 // Interactive randomness must not rewind with presets, undo or host state.
 juce::Random generatorRandom;
 std::atomic<bool> refreshSequence{false};
 // Odd while the editor is publishing a global random patch.
 std::atomic<uint64_t> globalEditRevision{0};
 uint64_t renderedRevision=0;
 pae::Params blockSettings;
 pae::Pattern targetSteps{},activeSteps{};
 std::array<float,2> lastOutput{},transitionStart{};
 int blendSamples=0,blendRemaining=0;
 bool hasRendered=false;
 void readBlockState();
 void startPatchTransition(pae::Engine&);
 static juce::AudioProcessorValueTreeState::ParameterLayout layout();std::vector<std::atomic<float>*>raw;
 float bend=0;double freeBeat=0,hostTempo=130;int quality=1,lastMode=-1,activePattern=0,stackN=0;bool pedal=false,keyRunning=false,previewWas=false,wasKey=false;double keyStartBeat=0;
 std::array<int,128>stack{};std::array<bool,128>keys{};std::array<float,128>velocity{};std::vector<juce::MemoryBlock>history,future;
 void midi(const juce::MidiMessage&,pae::Engine&,int);
 JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PeerkProcessor)
};
