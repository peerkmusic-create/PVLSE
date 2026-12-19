#include "MidiClip.h"
#include "TranceBank.h"
#include <deque>
#include <map>
#include <stdexcept>
namespace pae {
namespace {
struct Reader {
 const uint8_t* p;
 const uint8_t* end;
 void need(size_t n)const{if(n>size_t(end-p))throw std::runtime_error("Incomplete MIDI data");}
 int byte(){need(1);return *p++;}
 unsigned be(int n){unsigned v=0;while(n--)v=(v<<8)|byte();return v;}
 unsigned vlq(){
  unsigned v=0;
  for(int n=0;n<4;++n){int b=byte();v=(v<<7)|(b&127);if(b<128)return v;}
  throw std::runtime_error("Invalid MIDI delta or length");
 }
 Reader take(size_t n){need(n);Reader r{p,p+n};p+=n;return r;}
};
void readTrack(Reader r,MidiClip& clip,int index,const uint8_t* fileStart){
 int64_t tick=0;int running=0,order=0;
 while(r.p<r.end){
  tick+=r.vlq();r.need(1);const auto* raw=r.p;++order;
  int s=*r.p;
  if(s<128){if(!running)throw std::runtime_error("Invalid running status");s=running;}
  else ++r.p;
  if(s==255 || s==240 || s==247){
   running=0;
   int type=s==255?r.byte():-1;
   auto payload=r.take(r.vlq());
   if(type==0x51 && payload.end-payload.p==3){
    auto micros=payload.be(3);if(micros)clip.tempos.emplace_back(tick,60000000./micros);
   }
   if(type==0x2f)break;
   clip.extra.push_back({tick,index,order,int(raw-fileStart),int(r.p-raw)});
   continue;
  }
  if(s<128||s>=240)throw std::runtime_error("Invalid channel event");
  running=s;int a=r.byte();int b=(s>>4)==12||(s>>4)==13?0:r.byte();
  if(a>=128||b>=128)throw std::runtime_error("Invalid channel data");
  clip.events.push_back({tick,index,s,a,b,-1,order});
 }
 clip.trackEnds.push_back(tick);clip.length=std::max(clip.length,tick);
}
bool noteOn(const ClipEvent& e){return (e.status>>4)==9&&e.b>0;}
bool noteOff(const ClipEvent& e){return (e.status>>4)==8 || ((e.status>>4)==9 && !e.b);}
void indexClip(MidiClip& c){
 std::stable_sort(c.events.begin(),c.events.end(),[](auto& a,auto& b){return a.tick<b.tick;});
 std::stable_sort(c.tempos.begin(),c.tempos.end(),[](auto& a,auto& b){return a.first<b.first;});
 std::map<std::pair<int,int>,std::deque<int>> open;
 std::map<std::pair<int,int>,size_t> portamento;
 std::vector<ClipHeld> held;
 std::array<ClipChannel,16> channels{};
 for(size_t i=0;i<c.events.size();++i){
  auto& e=c.events[i];int ch=e.status&15;
  if(i==0 || (i>=c.checkpoints.back().event+512 && e.tick!=c.events[i-1].tick))
   c.checkpoints.push_back({i,channels,held});
  auto key=std::make_pair(ch,e.a);
  if(noteOn(e)){
   e.note=int(c.notes.size());
   c.notes.push_back({e.tick,c.length,c.length,e.a,e.b,ch,e.track});
   auto cc=portamento.find({e.track,ch});
   if(cc!=portamento.end()){
    auto& control=c.events[cc->second];c.notes.back().glideFrom=control.b;control.note=e.note;portamento.erase(cc);
   }
   open[key].push_back(e.note);held.push_back({e.note,true});
   c.low=std::min(c.low,e.a);c.high=std::max(c.high,e.a);
  }else if(noteOff(e)){
   auto it=open.find(key);
   if(it!=open.end()&&!it->second.empty()){
    auto& q=it->second;
    auto match=std::find_if(q.begin(),q.end(),[&](int n){return c.notes[n].track==e.track;});
    if(match==q.end())match=q.begin();
    e.note=*match;q.erase(match);if(q.empty())open.erase(it);
    c.notes[e.note].end=e.tick;
    for(auto& h:held)if(h.note==e.note)h.down=false;
   }
  }else{
   if((e.status>>4)==11 && e.a==84)portamento[{e.track,ch}]=i;
   channels[ch].apply(e);
   if((e.status>>4)==11 && (e.a==120 || e.a==123)){
    for(auto it=open.begin();it!=open.end();){
     if(it->first.first!=ch){++it;continue;}
     for(int n:it->second)c.notes[n].end=e.tick;
     it=open.erase(it);
    }
    for(auto& h:held)if(c.notes[h.note].channel==ch)h.down=false;
   }
  }
  held.erase(std::remove_if(held.begin(),held.end(),[&](const auto& h){
   auto& n=c.notes[h.note];
   const bool immediateOff=(e.status>>4)==11 && e.a==120 && n.channel==ch;
   if(immediateOff || (!h.down&&!channels[n.channel].sustain)){n.soundEnd=e.tick;return true;}
   return false;
  }),held.end());
  // An old note-off and a new note-on at the same tick do not overlap in audio,
  // whichever message the workstation happened to write first.
  if((i+1==c.events.size() || c.events[i+1].tick!=e.tick) && e.tick<c.length){
   c.polyphony=std::max(c.polyphony,int(held.size()));
   if(c.polyphony>MidiClip::maxVoices)throw std::runtime_error("Clip exceeds 64 simultaneous notes including sustain");
  }
 }
}
}
void ClipChannel::apply(const ClipEvent& e){
 if((e.status>>4)==14){wheel=e.a+(e.b<<7);return;}
 if((e.status>>4)!=11)return;
 switch(e.a){
 case 1:modulation=e.b;break;case 7:volume=e.b;break;case 10:pan=e.b;break;
 case 11:expression=e.b;break;case 64:sustain=e.b>=64;break;
 case 71:resonance=e.b;break;case 74:brightness=e.b;break;
 case 100:rpnLo=e.b;break;case 101:rpnHi=e.b;break;
 case 98:case 99:rpnHi=rpnLo=127;break;
 case 6:if(!rpnHi&&!rpnLo)bendRange=e.b;break;
 case 38:if(!rpnHi&&!rpnLo)bendCents=std::min(e.b,99);break;
 case 121:{int vol=volume,panValue=pan;*this={};volume=vol;pan=panValue;break;}
 }
}
std::shared_ptr<MidiClip> MidiClip::read(const void* data,size_t n,const juce::String& name,juce::String& error,int bank){
 try{
  if(!data||n<14||n>maxBytes)throw std::runtime_error("MIDI file is empty, incomplete or larger than 4 MiB");
  // This supplied file has a five-byte wrapped 32-bit delta before its first note.
  // Match the exact file; valid pickups and leading rests in other clips are untouched.
  if(isOriginalJale(data,n)){const auto& fixed=tranceBank[74];data=fixed.bytes;n=size_t(fixed.size);}
  Reader file{static_cast<const uint8_t*>(data),static_cast<const uint8_t*>(data)+n};
  if(file.be(4)!=0x4d546864)throw std::runtime_error("Standard MIDI File header missing");
  auto header=file.take(file.be(4));auto format=header.be(2);
  if(format>1)throw std::runtime_error("Independent type 2 songs require separate MIDI files");
  auto clip=std::make_shared<MidiClip>();
  clip->tracks=header.be(2);clip->ppq=header.be(2);
  if(!clip->tracks||!clip->ppq || (clip->ppq&0x8000))throw std::runtime_error("A musical PPQ timebase is required");
  int count=0;
  while(count<clip->tracks){auto tag=file.be(4);auto chunk=file.take(file.be(4));if(tag==0x4d54726b)readTrack(chunk,*clip,count++,static_cast<const uint8_t*>(data));}
  indexClip(*clip);
  int64_t maxEnd=0;
  for(const auto& note:clip->notes){maxEnd=std::max(maxEnd,note.end);clip->maxEnds.push_back(maxEnd);}
  if(clip->length<=0)throw std::runtime_error("The MIDI has zero duration");
  if(clip->notes.empty()){clip->low=36;clip->high=60;}
  clip->name=name;clip->bankIndex=bank;clip->original.replaceAll(data,n);error.clear();return clip;
 }catch(const std::exception& e){error=juce::String::fromUTF8(e.what());return {};}
}
double MidiClip::bpmAt(double tick,double fallback)const{
 auto it=std::upper_bound(tempos.begin(),tempos.end(),tick,[](double t,const auto& e){return t<e.first;});
 return it==tempos.begin()?fallback:std::prev(it)->second;
}
double MidiClip::seconds(double fallback)const{
 int64_t from=0;double result=0,bpm=tempos.empty()?fallback:120.;
 for(auto& t:tempos){result+=double(t.first-from)/ppq*60/bpm;from=t.first;bpm=t.second;}
 return result+double(length-from)/ppq*60/bpm;
}
ClipPlayer::ClipPlayer():pool(MidiClip::maxVoices){}
void ClipPlayer::prepare(double sr,int os){
 for(auto& v:pool){v.synth.configureVoice(sr,os);v.synth.reset();}
 reset();
}
void ClipPlayer::releaseAll(bool immediate){
 for(int i=0;i<count;++i){
  auto& v=pool[active[i]];v.down=v.sustained=false;v.synth.noteOff();
  if(immediate){v.synth.reset();v.note=-1;}
 }
 if(immediate)count=0;
}
void ClipPlayer::reset(){releaseAll(true);source=nullptr;cursor=0;playing=false;lastTick=-1;channels={};}
void ClipPlayer::applyChannel(Voice& v){
 const auto& c=channels[v.channel];
 v.synth.p=sound;
 if(c.brightness>=0)v.synth.p.cutoff=clamp(sound.cutoff*float(std::exp2((c.brightness-64)/32.)),25.f,16000.f);
 if(c.resonance>=0)v.synth.p.resonance=clamp(sound.resonance+(c.resonance-64)/160.f,0.f,.98f);
 v.bend=(c.wheel-8192)/8192.f*(c.bendRange+c.bendCents*.01f);
 v.vibrato=c.modulation/127.f*.35f;v.synth.p.pitchBend=v.bend;
 float gain=c.volume*c.expression/(127.f*127.f);
 v.left=gain*std::min(1.f,(127-c.pan)/63.f);v.right=gain*std::min(1.f,c.pan/64.f);
}
void ClipPlayer::begin(const MidiClip* clip,const Params& p,bool discontinuity){
 if(clip!=source || discontinuity){reset();source=clip;}
 sound=p;
 for(int i=0;i<count;++i)applyChannel(pool[active[i]]);
}
void ClipPlayer::start(int id,const MidiClip& c,bool down){
 const auto& note=c.notes[id];if(note.soundEnd<=note.start)return;int slot=0;
 if(c.polyphony==1 && count>0){slot=active[0];}
 else{
  while(slot<int(pool.size())&&pool[slot].note>=0)++slot;
  if(slot<int(pool.size()))active[count++]=slot;
  else{
   // A previous note ending on this exact tick may have its note-off later
   // in the source event order. It has no further audible samples.
   float quiet=2.f;slot=-1;
   for(int i=0;i<count;++i){auto& v=pool[active[i]];if((!v.synth.held||c.notes[v.note].soundEnd<=note.start)&&v.synth.amp<quiet){quiet=v.synth.amp;slot=active[i];}}
   if(slot<0)return;
  }
 }
 auto& v=pool[slot];v.note=id;v.channel=note.channel;v.down=down;v.sustained=!down;
 applyChannel(v);v.synth.noteOn(note.pitch,note.velocity/127.f);
 if(note.glideFrom>=0){v.synth.pitch=float(note.glideFrom);v.synth.slideActive=true;}
}
void ClipPlayer::event(const ClipEvent& e,const MidiClip& c){
 if(noteOn(e)){start(e.note,c,true);return;}
 const int ch=e.status&15;
 if(noteOff(e)){
  for(int i=0;i<count;++i){
   auto& v=pool[active[i]];if(v.note!=e.note)continue;
   v.down=false;v.sustained=channels[ch].sustain;if(!v.sustained)v.synth.noteOff();break;
  }
  return;
 }
 channels[ch].apply(e);
 for(int i=0;i<count;++i){
  auto& v=pool[active[i]];if(v.channel!=ch)continue;
  applyChannel(v);
  if((e.status>>4)==11 && (e.a==120||e.a==123)){v.down=false;v.sustained=e.a==123&&channels[ch].sustain;}
  if(!v.down && (!channels[ch].sustain||!v.sustained)){
   v.sustained=false;v.synth.noteOff();if((e.status>>4)==11&&e.a==120)v.synth.amp=0;
  }
 }
}
void ClipPlayer::seek(const MidiClip& c,double tick){
 releaseAll(true);
 if(c.checkpoints.empty()){cursor=0;channels={};return;}
 const size_t index=size_t(std::lower_bound(c.events.begin(),c.events.end(),tick,
   [](const ClipEvent& e,double t){return e.tick<t;})-c.events.begin());
 auto cp=std::upper_bound(c.checkpoints.begin(),c.checkpoints.end(),index,[](size_t i,const ClipCheckpoint& c){return i<c.event;});
 const auto& checkpoint=*std::prev(cp);
 channels=checkpoint.channels;cursor=checkpoint.event;
 for(const auto& held:checkpoint.held)start(held.note,c,held.down);
 while(cursor<index)event(c.events[cursor++],c);
 // Chase only notes which still sound at the destination.
 for(int i=count-1;i>=0;--i){auto& v=pool[active[i]];if(!v.synth.held){v.note=-1;active[i]=active[--count];}}
}
std::array<float,2> ClipPlayer::render(const MidiClip& c,double tick,double beat,bool running){
 tick+=1.e-8;
 if(running){
  if(!playing||tick<lastTick)seek(c,tick-1.e-8);
  while(cursor<c.events.size()&&double(c.events[cursor].tick)<=tick)event(c.events[cursor++],c);
 }else if(playing)releaseAll(false);
 playing=running;lastTick=tick;
 std::array<float,2> sum{};
 for(int i=count-1;i>=0;--i){
  auto& v=pool[active[i]];
  if(!v.synth.held&&v.synth.amp<1.e-6f){v.note=-1;active[i]=active[--count];continue;}
  float unused=0;
  if(v.vibrato)v.synth.p.pitchBend=v.bend+v.vibrato*std::sin(float(beat*2*pi*2));
  auto frame=v.synth.renderVoice(beat,unused);++v.synth.samples;
  sum[0]+=v.left*frame[0];sum[1]+=v.right*frame[1];
 }
 return sum;
}
int ClipPlayer::heldVoices()const{int n=0;for(int i=0;i<count;++i)n+=pool[active[i]].synth.held;return n;}
}
