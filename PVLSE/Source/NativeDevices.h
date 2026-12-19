#pragma once
#include <tracktion_engine/tracktion_engine.h>
namespace te = tracktion;
// All state and automatable values belong to the engine's project/undo model.
class NativeBase : public te::Plugin {
public:
 struct Param { juce::CachedValue<float> value; te::AutomatableParameter::Ptr parameter; };
 std::vector<std::unique_ptr<Param>> params;
 NativeBase(te::PluginCreationInfo i):te::Plugin(i){}
 ~NativeBase() override { notifyListenersOfDeletion(); for(auto& p:params)p->parameter->detachFromCurrentValue(); }
 void add(const juce::String& id,const juce::String& name,float lo,float hi,float def,float skew=1,float interval=0,bool exactLog=false){
  auto p=std::make_unique<Param>();p->value.referTo(state,juce::Identifier(id),getUndoManager(),def);
  juce::NormalisableRange<float> range(lo,hi,interval,skew);if(exactLog&&lo>0&&hi>lo)range=juce::NormalisableRange<float>(lo,hi,[](float a,float b,float t){return a*std::pow(b/a,t);},[](float a,float b,float value){return std::log(value/a)/std::log(b/a);});p->parameter=addParam(id,name,range);p->parameter->attachToCurrentValue(p->value);params.push_back(std::move(p));
 }
 float val(int n)const{return params[(size_t)n]->parameter->getCurrentValue();}
 juce::String getSelectableDescription() override{return getName();}
 void deinitialise()override{}
 void restorePluginStateFromValueTree(const juce::ValueTree& v)override{
  for(auto& p:params){p->value=v.getProperty(p->value.getPropertyID(),p->value.getDefault());p->parameter->updateFromAttachedValue();}
 }
};
#include "EqualiserDevice.h"
class Saturator final:public NativeBase{
public:
 static constexpr const char* xmlTypeName="pvlse_saturator";static const char* getPluginName(){return "PVLSE Saturator";}
 juce::String getName()const override{return getPluginName();}juce::String getPluginType()override{return xmlTypeName;}
 juce::SmoothedValue<float> drive,mix,out;
 Saturator(te::PluginCreationInfo i):NativeBase(i){add("drive","Drive dB",0,24,3);add("mix","Dry / Wet",0,1,1);add("out","Output dB",-36,6,-3);}
 void initialise(const te::PluginInitialisationInfo& i)override{for(auto* s:{&drive,&mix,&out})s->reset(i.sampleRate,.02);drive.setCurrentAndTargetValue(juce::Decibels::decibelsToGain(val(0)));mix.setCurrentAndTargetValue(val(1));out.setCurrentAndTargetValue(juce::Decibels::decibelsToGain(val(2)));}
 void applyToBuffer(const te::PluginRenderContext& c)override{
  if(!c.destBuffer||!isEnabled())return;
  drive.setTargetValue(juce::Decibels::decibelsToGain(val(0)));mix.setTargetValue(val(1));out.setTargetValue(juce::Decibels::decibelsToGain(val(2)));
  for(int n=0;n<c.bufferNumSamples;n++){float d=drive.getNextValue(),m=mix.getNextValue(),o=out.getNextValue();for(int ch=0;ch<c.destBuffer->getNumChannels();ch++){float& x=c.destBuffer->getWritePointer(ch,c.bufferStartSample)[n];x=((1-m)*x+m*std::tanh(d*x))*o;}}
 }
};
class PeakLimiter final:public NativeBase{
public:
 static constexpr const char* xmlTypeName="pvlse_limiter";static const char* getPluginName(){return "PVLSE Peak Limiter";}
 juce::String getName()const override{return getPluginName();}juce::String getPluginType()override{return xmlTypeName;}
 double sr=48000;float gain=1;
 PeakLimiter(te::PluginCreationInfo i):NativeBase(i){add("ceil","Ceiling dB",-24,0,-1);add("release","Release ms",5,500,80);}
 void initialise(const te::PluginInitialisationInfo& i)override{sr=i.sampleRate;gain=1;}
 void applyToBuffer(const te::PluginRenderContext& c)override{
  if(!c.destBuffer||!isEnabled())return;float ceil=juce::Decibels::decibelsToGain(val(0)),release=std::exp(-1.0f/(float(sr)*val(1)*.001f));
  for(int n=0;n<c.bufferNumSamples;n++){float peak=0;for(int ch=0;ch<c.destBuffer->getNumChannels();ch++)peak=juce::jmax(peak,std::abs(c.destBuffer->getSample(ch,c.bufferStartSample+n)));float target=peak>ceil?ceil/peak:1;gain=target<gain?target:release*gain+(1-release)*target;for(int ch=0;ch<c.destBuffer->getNumChannels();ch++)c.destBuffer->getWritePointer(ch,c.bufferStartSample)[n]*=gain;}
 }
};
class Utility final:public NativeBase{
public:
 static constexpr const char* xmlTypeName="pvlse_utility";static const char* getPluginName(){return "PVLSE Utility";}
 juce::String getName()const override{return getPluginName();}juce::String getPluginType()override{return xmlTypeName;}
 juce::SmoothedValue<float> gain,width;
 Utility(te::PluginCreationInfo i):NativeBase(i){add("gain","Gain dB",-60,24,0);add("width","Width (0 = mono)",0,2,1);}
 void initialise(const te::PluginInitialisationInfo& i)override{gain.reset(i.sampleRate,.02);width.reset(i.sampleRate,.02);gain.setCurrentAndTargetValue(juce::Decibels::decibelsToGain(val(0)));width.setCurrentAndTargetValue(val(1));}
 void applyToBuffer(const te::PluginRenderContext& c)override{if(!c.destBuffer||!isEnabled())return;gain.setTargetValue(juce::Decibels::decibelsToGain(val(0)));width.setTargetValue(val(1));for(int n=0;n<c.bufferNumSamples;n++){float g=gain.getNextValue(),w=width.getNextValue();int ix=c.bufferStartSample+n;float l=c.destBuffer->getSample(0,ix),r=c.destBuffer->getNumChannels()>1?c.destBuffer->getSample(1,ix):l;float m=.5f*(l+r),s=.5f*(l-r)*w;c.destBuffer->setSample(0,ix,(m+s)*g);if(c.destBuffer->getNumChannels()>1)c.destBuffer->setSample(1,ix,(m-s)*g);}}
};
