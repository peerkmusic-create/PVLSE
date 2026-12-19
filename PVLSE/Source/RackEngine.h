#pragma once
#include <juce_audio_formats/juce_audio_formats.h>
#include <array>
// Independent ADG interpreter. It never loads code or downloads dependencies from a preset.
class RackEngine {
public:
 struct Instrument{
     virtual ~Instrument()=default;
     virtual const std::vector<std::pair<juce::String,float>>& parameters()const=0;
     virtual void set(int,float)=0;
     virtual void prepare(double,int)=0;
     virtual void reset()=0;
     virtual void process(juce::AudioBuffer<float>&,juce::MidiBuffer&,double,double,double,bool)=0;
 };
 using Maker=std::unique_ptr<Instrument>(*)(const juce::String&);
 inline static Maker makeInstrument=nullptr;
 struct Impl;
 std::unique_ptr<Impl> impl;
 std::array<float,16> macros{};
 juce::StringArray macroNames, report;
 juce::String originalXML, name;
 double bpm=120,beats=0,seconds=0;bool playing=false;
 float outputDb=0,stereoWidth=1;
 float selector=0;
 bool synth=false, midiEffect=false;
 int approximated=0, blocked=0;
 RackEngine();~RackEngine();
 bool load(const juce::String&,const juce::File& base);
 static juce::String readADG(const juce::File&,juce::String& error);
 void prepare(double,int);
 void reset();
 void process(juce::AudioBuffer<float>&,juce::MidiBuffer&);
 juce::String description()const;
};
