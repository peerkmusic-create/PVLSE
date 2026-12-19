#pragma once
#include "NativeDevices.h"
#include "MidiFX/Receiver.h"
std::unique_ptr<juce::AudioProcessor> makeKick();
std::unique_ptr<juce::AudioProcessor> makeAcid();
class InstrumentBridge:public NativeBase,public pmidi::Receiver,private juce::AudioProcessorParameter::Listener,private juce::Timer,public juce::AudioPlayHead{
public:
 std::unique_ptr<juce::AudioProcessor> processor;
 juce::AudioBuffer<float> buffer;juce::MidiBuffer midi;
 te::MPESourceID midiSourceID=te::createUniqueMPESourceID();
 std::atomic<uint64_t> positionSequence{0};
 std::atomic<double> positionSeconds{0},positionBpm{120},positionBeats{0};
 std::atomic<int64_t> positionSamples{0};std::atomic<int> positionFlags{0},positionNumerator{4},positionDenominator{4};
 std::unique_ptr<std::atomic<float>[]> changes,previous;std::unique_ptr<std::atomic<int>[]> gestures;
 // Listener callbacks caused by the host must not re-enter the GUI-to-host queue.
 inline static thread_local const InstrumentBridge* applyingHost=nullptr;
 bool resumeMidiReset=false;
 double sr=48000;bool prepared=false;bool instrument=true;
 InstrumentBridge(te::PluginCreationInfo i,std::unique_ptr<juce::AudioProcessor> p,bool isInstrument=true):NativeBase(i),processor(std::move(p)),instrument(isInstrument){
  auto& ps=processor->getParameters();gestures=std::make_unique<std::atomic<int>[]>(ps.size());changes=std::make_unique<std::atomic<float>[]>(ps.size());previous=std::make_unique<std::atomic<float>[]>(ps.size());
  for(int n=0;n<ps.size();n++){auto* par=ps[n];add("p"+juce::String(n),par->getName(64),0,1,par->getValue());params.back()->parameter->valueToStringFunction=[par](float v){return par->getText(v,48);};changes[n]=-1;previous[n]=-1;gestures[n]=0;par->addListener(this);}
  watchCC(state,ps.size());loadBlob(state);
  if(auto* bytes=state["pvlseRecoveryValues"].getBinaryData();bytes&&bytes->getSize()==sizeof(float)*params.size()){
   juce::MemoryInputStream values(*bytes,false);
   for(size_t n=0;n<params.size();++n){float value=values.readFloat();params[n]->parameter->setParameter(value,juce::dontSendNotification);processor->getParameters()[int(n)]->setValueNotifyingHost(value);previous[n]=value;changes[n]=-1;}
  }
  state.removeProperty("pvlseRecoveryValues",nullptr);processor->setPlayHead(this);startTimerHz(30);
 }
 ~InstrumentBridge()override{stopTimer();for(auto* p:processor->getParameters())p->removeListener(this);processor->setPlayHead(nullptr);if(prepared)processor->releaseResources();}
 bool isSynth()override{return instrument;}bool takesMidiInput()override{return true;}bool takesAudioInput()override{return !instrument;}bool producesAudioWhenNoAudioInput()override{return true;}
 bool needsConstantBufferSize()override{return false;}double getLatencySeconds()override{return processor->getLatencySamples()/sr;}
 juce::Optional<PositionInfo> getPosition()const override{
  for(int attempt=0;attempt<3;++attempt){auto before=positionSequence.load(std::memory_order_acquire);if(before&1)continue;PositionInfo p;
   p.setTimeInSeconds(positionSeconds.load());p.setTimeInSamples(positionSamples.load());p.setBpm(positionBpm.load());p.setPpqPosition(positionBeats.load());
   int flags=positionFlags.load();p.setIsPlaying(flags&1);p.setIsRecording(flags&2);p.setIsLooping(flags&4);p.setTimeSignature(juce::AudioPlayHead::TimeSignature{positionNumerator.load(),positionDenominator.load()});
   if(before==positionSequence.load(std::memory_order_acquire))return p;
  }return {};
 }
 void flushPluginStateToValueTree()override{const juce::ScopedLock access(processor->getCallbackLock());sync();{juce::ScopedValueSetter<const InstrumentBridge*> hostUpdate(applyingHost,this);for(int n=0;n<(int)params.size();n++){float base=params[n]->parameter->getCurrentValue();processor->getParameters()[n]->setValueNotifyingHost(base);previous[n]=base;}}juce::MemoryBlock b;processor->getStateInformation(b);state.setProperty("instrumentState",b.toBase64Encoding(),nullptr);NativeBase::flushPluginStateToValueTree();}
 void loadBlob(const juce::ValueTree& v){const juce::ScopedLock access(processor->getCallbackLock());juce::MemoryBlock b;if(b.fromBase64Encoding(v.getProperty("instrumentState").toString())&&b.getSize())processor->setStateInformation(b.getData(),(int)b.getSize());for(int n=0;n<(int)params.size();n++){float x=processor->getParameters()[n]->getValue();params[n]->parameter->setParameter(x,juce::dontSendNotification);previous[n]=x;changes[n]=-1;}}
 void restorePluginStateFromValueTree(const juce::ValueTree& v)override{NativeBase::restorePluginStateFromValueTree(v);loadBlob(v);}
 void initialise(const te::PluginInitialisationInfo& i)override{const juce::ScopedLock access(processor->getCallbackLock());resetCC();sr=i.sampleRate;buffer.setSize(2,juce::jmax(i.blockSizeSamples,8192));midi.ensureSize(65536);processor->setPlayConfigDetails(instrument?0:2,2,sr,i.blockSizeSamples);processor->prepareToPlay(sr,i.blockSizeSamples);prepared=true;}
 void deinitialise()override{const juce::ScopedLock access(processor->getCallbackLock());if(prepared){processor->releaseResources();prepared=false;}}
 void reset()override{const juce::ScopedLock access(processor->getCallbackLock());processor->reset();}
 void applyToBuffer(const te::PluginRenderContext& c)override{
  if(!c.destBuffer||!isEnabled()||!prepared||c.bufferNumSamples<=0)return;
  if(c.bufferNumSamples>buffer.getNumSamples()){for(int ch=0;ch<c.destBuffer->getNumChannels();++ch)c.destBuffer->clear(ch,c.bufferStartSample,c.bufferNumSamples);return;}
  struct Access {
   const juce::CriticalSection& lock;bool held;
   Access(const juce::CriticalSection& l,bool offline):lock(l),held(false){if(offline){lock.enter();held=true;}else held=lock.tryEnter();}
   ~Access(){if(held)lock.exit();}
  } access(processor->getCallbackLock(),c.isRendering);
  if(!access.held||processor->isSuspended()){
   for(int ch=0;ch<c.destBuffer->getNumChannels();++ch)c.destBuffer->clear(ch,c.bufferStartSample,c.bufferNumSamples);
   if(c.bufferForMidiMessages)c.bufferForMidiMessages->clear();resumeMidiReset=true;return;
  }
  receiveCC(c.bufferForMidiMessages);
  {juce::ScopedValueSetter<const InstrumentBridge*> hostUpdate(applyingHost,this);
   for(int n=0;n<(int)params.size();n++){auto& ap=*params[n]->parameter;float v=mappedCC(n,ap.getCurrentValue());if(std::abs(v-previous[n].load(std::memory_order_relaxed))>1e-7f){processor->getParameters()[n]->setValueNotifyingHost(v);previous[n].store(v,std::memory_order_relaxed);}}}
  midi.clear();if(resumeMidiReset){for(int ch=1;ch<=16;++ch){midi.addEvent(juce::MidiMessage::allSoundOff(ch),0);midi.addEvent(juce::MidiMessage::allNotesOff(ch),0);}resumeMidiReset=false;}if(c.bufferForMidiMessages){if(c.bufferForMidiMessages->isAllNotesOff)for(int ch=1;ch<=16;ch++)midi.addEvent(juce::MidiMessage::allNotesOff(ch),0);for(auto& m:*c.bufferForMidiMessages)midi.addEvent(m,juce::jlimit(0,c.bufferNumSamples-1,juce::roundToInt(m.getTimeStamp()*sr)));c.bufferForMidiMessages->clear();}
  positionSequence.fetch_add(1,std::memory_order_acq_rel);
  auto time=c.editTime.getStart();positionSeconds.store(time.inSeconds());positionSamples.store((int64_t)(time.inSeconds()*sr));positionBpm.store(edit.tempoSequence.getTempoAt(time).getBpm());positionBeats.store(edit.tempoSequence.toBeats(time).inBeats());
  positionFlags.store((c.isPlaying?1:0)|(edit.getTransport().isRecording()?2:0)|(edit.getTransport().looping?4:0));auto& signature=edit.tempoSequence.getTimeSigAt(time);positionNumerator.store(int(signature.numerator));positionDenominator.store(int(signature.denominator));
  positionSequence.fetch_add(1,std::memory_order_release);
  buffer.clear(0,c.bufferNumSamples);if(!instrument)for(int ch=0;ch<juce::jmin(2,c.destBuffer->getNumChannels());ch++)buffer.copyFrom(ch,0,*c.destBuffer,ch,c.bufferStartSample,c.bufferNumSamples);juce::AudioBuffer<float> view(buffer.getArrayOfWritePointers(),2,c.bufferNumSamples);processor->setNonRealtime(c.isRendering);processor->processBlock(view,midi);
  for(int ch=0;ch<juce::jmin(2,c.destBuffer->getNumChannels());ch++)c.destBuffer->copyFrom(ch,c.bufferStartSample,view,ch,0,c.bufferNumSamples);
  if(c.bufferForMidiMessages)for(auto event:midi)c.bufferForMidiMessages->addMidiMessage(event.getMessage(),c.midiBufferOffset+event.samplePosition/sr,midiSourceID);
 }
private:
 void parameterValueChanged(int n,float v)override{if(applyingHost!=this&&n>=0&&n<(int)params.size())changes[n].store(v,std::memory_order_relaxed);}
 void parameterGestureChanged(int n,bool start)override{if(applyingHost!=this&&n>=0&&n<(int)params.size())gestures[n].fetch_or(start?1:2);}
 void sync(){for(int n=0;n<(int)params.size();n++){int g=gestures[n].exchange(0);auto& parameter=*params[n]->parameter;if(g&1)parameter.parameterChangeGestureBegin();float v=changes[n].exchange(-1);if(v>=0)parameter.setParameter(v,juce::sendNotification);if(g&2)parameter.parameterChangeGestureEnd();}}
 void timerCallback()override{sync();}
};
class KickInstrument final:public InstrumentBridge{public:static constexpr const char* xmlTypeName="pvlse_peerk_kick";static const char* getPluginName(){return "Peerk Kick Engine";}KickInstrument(te::PluginCreationInfo i):InstrumentBridge(i,makeKick()){}juce::String getName()const override{return getPluginName();}juce::String getPluginType()override{return xmlTypeName;}};
class AcidInstrument final:public InstrumentBridge{public:static constexpr const char* xmlTypeName="pvlse_peerk_acid";static const char* getPluginName(){return "Peerk Acid Engine";}AcidInstrument(te::PluginCreationInfo i):InstrumentBridge(i,makeAcid()){}juce::String getName()const override{return getPluginName();}juce::String getPluginType()override{return xmlTypeName;}};

std::unique_ptr<juce::AudioProcessor> makeBuilder22();
class BuilderInstrument final:public InstrumentBridge{public:static constexpr const char* xmlTypeName="pvlse_builder22";static const char* getPluginName(){return "Peerk Kick Builder 2.2";}BuilderInstrument(te::PluginCreationInfo i):InstrumentBridge(i,makeBuilder22()){}juce::String getName()const override{return getPluginName();}juce::String getPluginType()override{return xmlTypeName;}};
