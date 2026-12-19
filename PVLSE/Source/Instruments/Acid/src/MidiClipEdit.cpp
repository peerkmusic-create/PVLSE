#include "MidiClip.h"
#include <tuple>
#include <stdexcept>
namespace pae {
namespace {
struct Message {
 int64_t tick,order;
 int status,a,b;
 const ClipExtra* extra=nullptr;
};
void delta(juce::MemoryOutputStream& out,int64_t n){
 if(n<0||n>0x0fffffff)throw std::runtime_error("MIDI delta exceeds SMF range");
 uint8_t data[4];int i=3;data[i]=uint8_t(n&127);
 while((n>>=7)>0)data[--i]=uint8_t((n&127)|128);
 out.write(data+i,4-i);
}
auto key(const ClipNote& n){return std::make_tuple(n.track,n.channel,n.pitch,n.start,n.end,n.velocity,n.glideFrom);}
}
std::shared_ptr<MidiClip> MidiClip::edited(const std::vector<ClipChange>& changes,int64_t newLength,juce::String& error)const{
 try{
  if(newLength<=0)throw std::runtime_error("A sequence must contain at least one tick");
  std::vector<const ClipChange*> replace(notes.size(),nullptr);
  for(auto& edit:changes){
   if(edit.id>=0){
    if(size_t(edit.id)>=notes.size()||replace[edit.id])throw std::runtime_error("Invalid note selection");
    replace[edit.id]=&edit;
   }
   if(edit.note){
    const auto& n=*edit.note;
    if(n.track<0||n.track>=tracks||n.channel<0||n.channel>15||n.pitch<0||n.pitch>127||n.velocity<1||n.velocity>127||
       n.start<0||n.end<=n.start||n.end>newLength||n.glideFrom < -1||n.glideFrom>127)throw std::runtime_error("Note outside the clip or MIDI range");
   }
  }
  std::vector<std::vector<Message>> rows(tracks);
  std::vector<bool> off(notes.size(),false),glide(notes.size(),false);
  auto put=[&](int t,int64_t tick,int64_t order,int status,int a,int b){rows[t].push_back({tick,order,status,a,b});};
  // Space adjacent to each original event keeps controllers, meta and same-tick
  // events in their source order. New releases precede new attacks at a boundary.
  constexpr int64_t last=int64_t(1)<<40;
  std::vector<int> onOrder(notes.size());
  for(const auto& e:events){
   const auto order=int64_t(e.order)*4;auto* edit=e.note>=0?replace[e.note]:nullptr;
   if(!edit){if(e.tick<=newLength)put(e.track,e.tick,order,e.status,e.a,e.b);continue;}
   if(!edit->note)continue;
   const auto& n=*edit->note;int type=e.status>>4;
   if(type==11){ // Portamento source explicitly associated with this note.
    if(n.glideFrom>=0){
     const auto& old=notes[e.note];
     put(n.track,n.start==old.start && n.track==old.track?e.tick:n.start,order,0xb0+n.channel,84,n.glideFrom);
     glide[e.note]=true;
    }
   }else if(type==9&&e.b){
    onOrder[e.note]=e.order;put(n.track,n.start,order,0x90+n.channel,n.pitch,n.velocity);
   }else{
    int dest=n.track==notes[e.note].track?e.track:n.track;
    put(dest,n.end,order,(e.status&0xf0)+n.channel,n.pitch,e.b);off[e.note]=true;
   }
  }
  for(const auto& edit:changes)if(edit.note){
   auto& n=*edit.note;auto id=edit.id;auto order=id<0?last:int64_t(onOrder[id])*4;
   if(n.glideFrom>=0&&(id<0||!glide[id]))put(n.track,n.start,order-1,0xb0+n.channel,84,n.glideFrom);
   if(id<0)put(n.track,n.start,order,0x90+n.channel,n.pitch,n.velocity);
   if(id<0||!off[id])put(n.track,n.end,id<0?-1:order,0x80+n.channel,n.pitch,0);
  }
  for(auto& e:extra)if(e.tick<=newLength)rows[e.track].push_back({e.tick,int64_t(e.order)*4,0,0,0,&e});
  const auto* raw=static_cast<const uint8_t*>(original.getData());
  juce::MemoryOutputStream file;
  // Preserve the original header (including type and PPQ).
  uint32_t headerSize=(uint32_t(raw[4])<<24)|(uint32_t(raw[5])<<16)|(uint32_t(raw[6])<<8)|raw[7];
  file.write(raw,size_t(headerSize)+8);
  size_t longest=size_t(std::max_element(trackEnds.begin(),trackEnds.end())-trackEnds.begin());
  for(int t=0;t<tracks;++t){
   auto& items=rows[t];std::stable_sort(items.begin(),items.end(),[](auto& a,auto& b){return std::tie(a.tick,a.order)<std::tie(b.tick,b.order);});
   juce::MemoryOutputStream track;int64_t previous=0;
   for(const auto& m:items){
    delta(track,m.tick-previous);previous=m.tick;
    if(m.extra){track.write(raw+m.extra->offset,size_t(m.extra->size));continue;}
    track.writeByte(char(m.status));track.writeByte(char(m.a));
    if((m.status>>4)!=12&&(m.status>>4)!=13)track.writeByte(char(m.b));
   }
   int64_t end=size_t(t)==longest?newLength:std::min(trackEnds[t],newLength);
   delta(track,std::max(previous,end)-previous);track.writeByte(char(255));track.writeByte(0x2f);track.writeByte(0);
   file.write("MTrk",4);file.writeIntBigEndian(int(track.getDataSize()));file.write(track.getData(),track.getDataSize());
  }
  auto result=read(file.getData(),file.getDataSize(),name,error,bankIndex);if(!result)return {};
  std::vector<decltype(key(ClipNote{}))> expected,actual;
  for(size_t i=0;i<notes.size();++i)if(!replace[i])expected.push_back(key(notes[i]));
  for(auto& edit:changes)if(edit.note)expected.push_back(key(*edit.note));
  for(auto& n:result->notes)actual.push_back(key(n));
  std::sort(expected.begin(),expected.end());std::sort(actual.begin(),actual.end());
  if(actual!=expected)throw std::runtime_error("The edit would change another note on the same MIDI channel");
  return result;
 }catch(const std::exception& e){error=juce::String::fromUTF8(e.what());return {};}
}
}
