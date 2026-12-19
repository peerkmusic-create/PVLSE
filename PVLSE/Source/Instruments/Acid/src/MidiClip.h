#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include "Engine.h"
#include <memory>
#include <optional>

namespace pae {
struct ClipEvent {
 int64_t tick=0;
 int track=0,status=0,a=0,b=0,note=-1,order=0;
};
struct ClipNote {
 int64_t start=0,end=0,soundEnd=0;
 int pitch=0,velocity=0,channel=0,track=0,glideFrom=-1;
};
struct ClipChange {int id=-1;std::optional<ClipNote> note;};
struct ClipExtra {int64_t tick;int track,order,offset,size;};
struct ClipChannel {
 int volume=127,expression=127,pan=64,wheel=8192,bendRange=2,bendCents=0,rpnHi=127,rpnLo=127;
 int sustain=0,modulation=0,brightness=-1,resonance=-1;
 void apply(const ClipEvent&);
};
struct ClipHeld { int note;bool down; };
struct ClipCheckpoint {
 size_t event=0;
 std::array<ClipChannel,16> channels{};
 std::vector<ClipHeld> held;
};
struct MidiClip {
 static constexpr int maxBytes=4*1024*1024;
 static constexpr int maxVoices=64;
 juce::String name;
 int bankIndex=-1,ppq=0,tracks=0,low=127,high=0,polyphony=0;
 int64_t length=0;
 juce::MemoryBlock original;
 std::vector<ClipEvent> events;
 std::vector<ClipExtra> extra;
 std::vector<int64_t> trackEnds;
 std::vector<ClipNote> notes;
 std::vector<int64_t> maxEnds;
 std::vector<ClipCheckpoint> checkpoints;
 std::vector<std::pair<int64_t,double>> tempos;
 static std::shared_ptr<MidiClip> read(const void*,size_t,const juce::String&,juce::String&,int bank=-1);
 std::shared_ptr<MidiClip> edited(const std::vector<ClipChange>&,int64_t newLength,juce::String& error)const;
 double beats()const{return double(length)/ppq;}
 double bpmAt(double tick,double fallback)const;
 double seconds(double fallback)const;
};

// One dry acid voice per sounding MIDI note, followed by the instrument's shared FX.
class ClipPlayer {
 struct Voice {Engine synth;int note=-1,channel=0;bool down=false,sustained=false;float left=1,right=1,bend=0,vibrato=0;};
 std::vector<Voice> pool;
 std::array<int,MidiClip::maxVoices> active{};
 std::array<ClipChannel,16> channels{};
 size_t cursor=0;
 int count=0;
 bool playing=false;
 double lastTick=-1;
 const MidiClip* source=nullptr;
 Params sound;
 void start(int,const MidiClip&,bool);
 void applyChannel(Voice&);
 void event(const ClipEvent&,const MidiClip&);
 void seek(const MidiClip&,double);
 void releaseAll(bool immediate);
public:
 ClipPlayer();
 void prepare(double,int);
 void reset();
 void begin(const MidiClip*,const Params&,bool discontinuity=false);
 std::array<float,2> render(const MidiClip&,double tick,double beat,bool running);
 int heldVoices()const;
};
}
