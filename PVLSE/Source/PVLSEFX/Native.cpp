#include "Native.h"
#include "../MidiFX/Receiver.h"
#include "Mapping.cpp.h"
namespace pvfx {
using namespace juce;
struct Factory final:te::PluginManager::BuiltInType{
 const Def& spec;
 explicit Factory(const Def& d):BuiltInType(d.id),spec(d){}
 te::Plugin::Ptr create(te::PluginCreationInfo i)override{return new Effect(i,spec);}
};
class ExtendedSampler final:public te::SamplerPlugin,public pmidi::Receiver {
 std::array<juce::CachedValue<float>,7> stored;
 std::array<te::AutomatableParameter::Ptr,7> params;
 pvlseEq::Voice filters[2];double rate=48000;
public:
 ExtendedSampler(te::PluginCreationInfo info):te::SamplerPlugin(info){
  watchCC(state,7);
  const char* labels[]={"Attack ms","Decay ms","Sustain %","Release ms","Cutoff Hz","Resonance","Output dB"};
  float lo[]={0,1,0,1,25,.35f,-60},hi[]={3000,5000,100,8000,20000,14,18},init[]={0,210,100,3,20000,.707f,0};
  for(int j=0;j<7;j++){
   juce::String key="pvSampler"+juce::String(j);
   stored[j].referTo(state,juce::Identifier(key),getUndoManager(),init[j]);
   params[j]=addParam(key,labels[j],juce::NormalisableRange<float>(lo[j],hi[j],0,j==2||j==6?1.f:.31f));
   params[j]->attachToCurrentValue(stored[j]);
  }
 }
 int firstAssignable()const override{return 4;}
 ~ExtendedSampler()override{for(auto& p:params)p->detachFromCurrentValue();}
 void initialise(const te::PluginInitialisationInfo& setup)override{resetCC();rate=setup.sampleRate;filters[0]={};filters[1]={};te::SamplerPlugin::initialise(setup);}
 void applyToBuffer(const te::PluginRenderContext& ctx)override{
  receiveCC(ctx.bufferForMidiMessages);te::SamplerPlugin::applyToBuffer(ctx);if(!ctx.destBuffer)return;
  auto readCC=[&](int n){auto& p=params[n];if(assignedCC(n)<0)return p->getCurrentValue();return p->valueRange.convertFrom0to1(mappedCC(n,p->getCurrentNormalisedValue()));};
  float hz=readCC(4),q=readCC(5),g=juce::Decibels::decibelsToGain(readCC(6));
  for(int i=0;i<juce::jmin(2,ctx.destBuffer->getNumChannels());++i){
   auto* out=ctx.destBuffer->getWritePointer(i,ctx.bufferStartSample);
   filters[i].configure({pvlseEq::lowPass12,hz<19999.9f,hz,0,q},rate);
   for(int j=0;j<ctx.bufferNumSamples;++j)out[j]=g*float(filters[i].tick(out[j]));
  }
 }
};
#include "LegacyDelay.h"
void registerTypes(te::PluginManager& pm){pm.createBuiltInType<ExtendedSampler>();pm.createBuiltInType<ExtendedDelay>();for(auto& d:list())pm.registerBuiltInType(std::make_unique<Factory>(d));}
String textOf(const Control& p,float v,bool withUnits){
 if(*p.choices){auto strings=StringArray::fromTokens(String::fromUTF8(p.choices),"|","");return strings[jlimit(0,strings.size()-1,roundToInt(v))];}
 String num(v,p.step>0?0:std::abs(v)>=100?1:std::abs(v)<10?2:1);
 return (withUnits&&*p.unit)?num+" "+String::fromUTF8(p.unit):num;
}
Effect::Effect(te::PluginCreationInfo info,const Def& d):NativeBase(info),spec(d),dsp(d.kind){
 if(mod(spec.kind))routes=std::make_unique<mapping::Routes>(*this);
 int index=0;
 for(const auto& c:spec.controls){
  auto name=String::fromUTF8(c.title);
  if(spec.kind==Multiband&&index>=2&&index<=10&&((index-2)%3)!=2)name=String(index<5?"Low ":index<8?"Mid ":"High ")+name;
  if(spec.kind==Resonators&&index>=2&&index<=5)name="Voice "+String(index);
  if(spec.kind==Roar&&index<3)name+=" "+String(index+1);
  add("p37_"+String(index),name,c.lo,c.hi,c.initial,1,c.step,c.logarithmic);
  auto& p=params.back()->parameter;
  p->valueToStringFunction=[c](float v){return textOf(c,v);};
  p->stringToValueFunction=[c](const String& s){
   if(*c.choices){auto strings=StringArray::fromTokens(String::fromUTF8(c.choices),"|","");int i=strings.indexOf(s.trim(),true);if(i>=0)return float(i);}
   float value=s.replaceCharacter(',','.').getFloatValue();
   if(s.containsIgnoreCase("kHz"))value*=1000;
   return jlimit(c.lo,c.hi,value);
  };++index;
 }
}
Values Effect::read()const{Values v{};for(int i=0;i<int(params.size());i++)v[i]=val(i);return v;}
void Effect::getChannelNames(StringArray* in,StringArray* out){
 if(in){in->add("Left");in->add("Right");if(side(spec.kind)){in->add("SC Left");in->add("SC Right");}}
 if(out){out->add("Left");out->add("Right");}
}
double Effect::getTailLength()const{
 switch(spec.kind){case Hybrid:case Reverb:case Corpus:case Resonators:case SpectralRes:return val(1)*(spec.kind==Corpus||spec.kind==Resonators||spec.kind==SpectralRes)+((spec.kind==Reverb||spec.kind==Hybrid)?val(0)+val(1)*.001:0);
 case Echo:case Delay:case Grain:case FilterDelay:case SpectralTime:return 8;
 case Looper:return dsp.display.duration.load();
 default:return .15;}
}
void Effect::initialise(const te::PluginInitialisationInfo& setup){
 sampleRate=setup.sampleRate;
 bool fresh=!dsp.core;dsp.prepare(sampleRate);
 source.reset();clearLink();
 if(auto* chain=getOwnerList()){
  int i=chain->indexOf(this);
  if(i>0)if(auto* prev=dynamic_cast<Effect*>((*chain)[i-1]);prev&&mod(prev->spec.kind))source=prev->link;
 }
 if(fresh&&spec.kind==Looper&&state.hasProperty("pvLoopData")){
  MemoryBlock bytes;double oldRate=state["pvLoopRate"];
  if(bytes.fromBase64Encoding(state["pvLoopData"].toString())&&bytes.getSize()<=128*1024*1024&&oldRate>=8000&&oldRate<=384000)
   dsp.restoreLoop(static_cast<const float*>(bytes.getData()),int(bytes.getSize()/(2*sizeof(float))),oldRate);
 }
}
void Effect::flushPluginStateToValueTree(){
 NativeBase::flushPluginStateToValueTree();
 if(spec.kind!=Looper||!dirty.exchange(false))return;
 auto data=dsp.captureLoop();
 if(!data.empty()){
  state.setProperty("pvLoopRate",sampleRate,nullptr);
  state.setProperty("pvLoopData",MemoryBlock(data.data(),data.size()*sizeof(float)).toBase64Encoding(),nullptr);
 }else state.removeProperty("pvLoopData",nullptr);
 if(dsp.display.run==1||dsp.display.run==3)dirty=true;
}
void Effect::applyToBuffer(const te::PluginRenderContext& ctx){
 if(!isEnabled()||!ctx.destBuffer||!dsp.core||ctx.bufferNumSamples<1)return;
 auto& b=*ctx.destBuffer;int nc=b.getNumChannels();if(nc<=0)return;
 ScopedNoDenormals denormals;
 auto v=read();
 if(source){int j=source->target.load();if(j>=0&&j<int(spec.controls.size())){
  auto& c=spec.controls[j];v[j]=c.at(c.pos(v[j])+source->delta.load());}}
 auto t=ctx.editTime.getStart();
 bool sc=side(spec.kind)&&getSidechainSourceID().isValid()&&nc>2;
 auto ptr=[&](int ch){return ch<nc?b.getWritePointer(ch,ctx.bufferStartSample):nullptr;};
 dsp.process(v,ptr(0),ptr(1),ctx.bufferNumSamples,float(edit.tempoSequence.getBpmAt(t)),edit.tempoSequence.toBeats(t).inBeats(),sc?ptr(2):nullptr,sc?ptr(3):nullptr,ctx.isPlaying||ctx.isRendering);
 if(mod(spec.kind)){
  const int k=spec.kind==Lfo?5:spec.kind==Shaper?3:4;
  if(routes){auto& b=*routes->bus;b.motion=dsp.display.motion.load();b.depth=v[spec.kind==Follower?3:1]*.01f;b.active=v[k]==4;}
  if(v[k]==3){link->delta=(dsp.display.motion.load()-.5f)*v[spec.kind==Follower?3:1]*.02f;link->target=int(v[k+1])-1;}
  else clearLink();
 }
 if(spec.kind==Looper&&(dsp.display.run==1||dsp.display.run==3))dirty=true;
}
}
