#pragma once
#include "../NativeDevices.h"
#include "Bank.h"
#include "Mapping.h"
namespace pvfx {
struct Link {std::atomic<int> target{-1};std::atomic<float> delta{0};};
class Effect final:public NativeBase {
public:
 const Def& spec;
 pvfx::Engine dsp;
 std::shared_ptr<Link> link=std::make_shared<Link>(),source;
 std::atomic<bool> dirty{false};
 std::unique_ptr<mapping::Routes> routes;
 double sampleRate=48000;
 Effect(te::PluginCreationInfo,const Def&);
 juce::String getName()const override{return juce::String::fromUTF8(spec.title);}
 juce::String getPluginType()override{return spec.id;}
 int getNumOutputChannelsGivenInputs(int i)override{return side(spec.kind)?2:juce::jmin(2,i);}
 void getChannelNames(juce::StringArray*,juce::StringArray*)override;
 bool producesAudioWhenNoAudioInput()override{return true;}
 bool noTail()override{return false;}
 double getTailLength()const override;
 double getLatencySeconds()override{return dsp.latency(sampleRate)/sampleRate;}
 void initialise(const te::PluginInitialisationInfo&)override;
 void flushPluginStateToValueTree()override;
 void applyToBuffer(const te::PluginRenderContext&)override;
 void clearLink(){link->target=-1;link->delta=0;}
 void deinitialise()override{clearLink();source.reset();if(routes)routes->bus->active=false;}
 Values read()const;
 void command(int action){dsp.command=action;dirty=true;changed();}
};
using OnParameter=std::function<void(te::AutomatableParameter::Ptr)>;
void registerTypes(te::PluginManager&);
std::unique_ptr<juce::Component> makePanel(te::Plugin::Ptr,OnParameter);
juce::String textOf(const Control&,float,bool=true);
}
