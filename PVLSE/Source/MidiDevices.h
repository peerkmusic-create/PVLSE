#pragma once
#include "NativeDevices.h"
// Per-channel note maps preserve note-offs when a MIDI transform changes while notes are held.
class MidiTools:public NativeBase{
public:
 static constexpr const char* xmlTypeName="pvlse_midi_tools";
 static const char* getPluginName(){return "PVLSE MIDI Tools";}
 juce::String getName()const override{return getPluginName();}juce::String getPluginType()override{return xmlTypeName;}
 bool takesMidiInput()override{return true;}bool takesAudioInput()override{return false;}bool isSynth()override{return false;}
 int map[16][128][4]{};int counts[16][128]{};te::MidiMessageArray result;
 MidiTools(te::PluginCreationInfo i):NativeBase(i){add("pitch","Pitch semitonos",-48,48,0);add("velocity","Velocity %",1,200,100);add("scale","Escala: 0 libre / 1 mayor / 2 menor",0,2,0);add("root","Raiz: 0 Do - 11 Si",0,11,0);add("chord","Acorde: 0 off / 1 mayor / 2 menor",0,2,0);for(auto& p:params){p->parameter->valueToStringFunction=[](float v){return juce::String(juce::roundToInt(v));};}result.reserve(8192);}
 void initialise(const te::PluginInitialisationInfo&)override{std::memset(counts,0,sizeof(counts));}
 void applyToBuffer(const te::PluginRenderContext& c)override{
  auto* input=c.bufferForMidiMessages;if(!input||!isEnabled())return;result.clear();result.isAllNotesOff=input->isAllNotesOff;if(input->isAllNotesOff)std::memset(counts,0,sizeof(counts));
  for(auto& m:*input){if(!m.isNoteOnOrOff()){result.add(m);continue;}int ch=m.getChannel()-1,n=m.getNoteNumber();
   if(m.isNoteOn()){
    for(int k=0;k<counts[ch][n];k++){auto off=juce::MidiMessage::noteOff(ch+1,map[ch][n][k]);result.addMidiMessage(off,m.getTimeStamp(),m.mpeSourceID);}
    int p=juce::jlimit(0,127,n+juce::roundToInt(val(0))),scale=juce::roundToInt(val(2)),root=juce::roundToInt(val(3));
    if(scale){const int maj[]={0,2,4,5,7,9,11},min[]={0,2,3,5,7,8,10};auto* steps=scale==1?maj:min;int best=p,dist=99;for(int d=-6;d<=6;d++){int test=p+d,pc=((test-root)%12+12)%12;for(int k=0;k<7;k++)if(pc==steps[k]&&test>=0&&test<=127&&std::abs(d)<dist){best=test;dist=std::abs(d);}}p=best;}
    int chord=juce::roundToInt(val(4));int off[]={0,chord==2?3:4,7};counts[ch][n]=0;for(int k=0;k<(chord?3:1);k++){int note=p+off[k];if(note>127)continue;map[ch][n][counts[ch][n]++]=note;auto out=m;out.setNoteNumber(note);out.setVelocity(juce::jlimit(.01f,1.f,m.getFloatVelocity()*val(1)*.01f));result.add(out);}
   }else{for(int k=0;k<counts[ch][n];k++){auto out=m;out.setNoteNumber(map[ch][n][k]);result.add(out);}counts[ch][n]=0;}
  }input->swapWith(result);
 }
};
