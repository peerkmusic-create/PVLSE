#include "Devices.h"
#include <algorithm>
#include <cmath>
#include <limits>
namespace pmidi {
using Msg=MidiMessage;
using Buffer=te::MidiMessageArray;
using Stamp=int64_t;
static int clamp7(int v){return jlimit(0,127,v);}
static int vel7(int v){return jlimit(1,127,v);}
static float bend(float x,int slope){
 return std::pow(jlimit(0.f,1.f,x),std::exp2(-slope/50.f));
}
int mapPitch(Kind k,const Values& v,int n){
 if(k==Pitch){
  int lo=jmin(v[1],v[2]),hi=jmax(v[1],v[2]);
  if(n<lo||n>hi){
   if(v[3]==0)return n;
   if(v[3]==1)return -1;
   while(n<lo)n+=12;
   while(n>hi)n-=12;
   if(n<lo)return -1;
  }
  n+=v[0]+12*v[4];
 }else if(k==Scale){
  if(n<jmin(v[3],v[4])||n>jmax(v[3],v[4]))return n;
  auto legal=[&](int p){return p>=0&&p<128&&v[5+(p+12-v[0])%12]!=0;};
  int dest=-1;
  for(int d=0;d<12;++d){
   if(v[1]!=2&&legal(n+d)){dest=n+d;break;}
   if(v[1]!=1&&legal(n-d)){dest=n-d;break;}
   if(v[1]==3)break;
  }
  if(dest<0)return -1;
  n=dest+v[2];
 }
 return n>=0&&n<=127?n:-1;
}
float velocity(const Values& v,int value){
 int lo=jmin(v[5],v[6]),hi=jmax(v[5],v[6]);
 if(value<lo||value>hi){if(v[7]==1)return float(value);if(v[7]==2)return 0;}
 float x=bend((value-lo)/float(jmax(1,hi-lo)),v[2]);
 x=.5f+.5f*std::copysign(std::pow(std::abs(2*x-1),std::exp2(-v[3]/50.f)),2*x-1);
 return v[0]+(v[1]-v[0])*x;
}
int arpIndex(int s,int count,int style){
 if(count<=1)return 0;
 int i=s%count,tri=s%(count*2-2);if(tri>=count)tri=2*count-2-tri;
 switch(style){case 1:return count-1-i;case 2:return tri;case 3:return count-1-tri;
  case 7:return i%2?count-1-i/2:i/2;
  case 8:{int j=count-1-i;return j%2?count-1-j/2:j/2;}
  default:return i;}
}
float shapeAt(const Values& v,float phase){
 const float x=jlimit(0.f,15.99999f,phase*16);int i=int(x);float t=x-i;
 return (v[8+i]+(v[8+((i+1)%16)]-v[8+i])*jlimit(0.f,1.f,1.f-(1.f-t)*100.f/jmax(1,v[4])))/127.f;
}
void Scope::record(const Msg& m,double time){
 if(m.getRawDataSize()==0)return;
 Record r;r.channel=m.getChannel();r.time=time;r.code=m.getRawData()[0];
 if(m.getRawDataSize()>1)r.key=m.getRawData()[1];
 if(m.getRawDataSize()>2)r.value=m.getRawData()[2];
 if(m.isPitchWheel())r.value=m.getPitchWheelValue();
 else if(m.isChannelPressure())r.value=m.getChannelPressureValue();
 if(m.isNoteOff())r.code=0x80+std::max(0,m.getChannel()-1);
 auto b=fifo.write(1);if(b.blockSize1)log[b.startIndex1]=r;else ++dropped;
}
struct Voice{
 int note=0,channel=1,v=0;uint32_t src=0;
};
struct Route{
 int n=0;int releaseVelocity=0;
 std::array<int,17> key;
 std::array<Stamp,17> offset;
 int channel=1;uint32_t src=0;
 void add(int k,Stamp d){if(n<17){key[n]=k;offset[n++]=d;}}
};
struct Event{
 Stamp at;uint64_t id;Voice voice;bool on;
 bool operator<(const Event& b)const{return at==b.at?id>b.id:at>b.at;}
};
class Core{
public:
 Scope& graph;
 double sr=48000,bpm=120;
 Buffer result;
 std::array<Route,2048> notes;
 std::array<int,2048> sounding{};
 std::array<int,16> origin{};
 std::array<bool,2048> pressed{};
 std::array<Voice,128> held{};
 std::array<Event,4096> events;
 int queued=0,nh=0,physical=0,sequence=0,seed=-1;uint64_t order=0;
 uint32_t rng=7;
 Stamp now=0,tick=-1,modTick=-1,baseTime=0,envClock=0;
 float envelope=0,envFrom=0,envGain=1;
 double phase=0;
 int channel=1,stage=0,lastCC=-1,ccNo=-1,ccChan=0;
 uint32_t source=0;
 std::array<int,8> sent{};
 Kind kind=Count;
 Values v{};
 bool holdMode=false;
 explicit Core(Scope& s):graph(s){result.reserve(4096);reset();}
 void reset(){
  for(auto& n:notes){n.n=0;n.releaseVelocity=0;}
  sounding.fill(0);pressed.fill(false);origin.fill(-1);sent.fill(-1);
  queued=nh=physical=sequence=stage=0;tick=modTick=-1;lastCC=-1;source=0;envClock=0;envelope=envGain=phase=0;
  graph.step=-1;graph.active=0;graph.phase=0;graph.level=0;graph.in=-1;graph.out=-1;seed=-1;
 }
 int draw(int n){rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;return int(rng%uint32_t(jmax(1,n)));}
 Stamp samples(double s)const{return std::max<Stamp>(1,std::llround(sr*s));}
 Stamp period(int d,int ms)const{return samples(d==13?ms*.001:beats(d)*60./bpm);}
 void emit(Msg m,Stamp at,uint32_t src){
  if(result.size()>=8192){result.clear();result.isAllNotesOff=true;reset();++graph.dropped;return;}
  if(m.isNoteOn()){graph.out=m.getNoteNumber();graph.vout=m.getVelocity();}
  result.addMidiMessage(std::move(m),double(at-baseTime)/sr,src);
 }
 void send(Voice w,Stamp at,bool on){
  auto& refs=sounding[(w.channel-1)*128+w.note];
  if(on){
   if(refs++)emit(Msg::noteOff(w.channel,w.note),at,w.src);
   emit(Msg::noteOn(w.channel,w.note,uint8(vel7(w.v))),at,w.src);
  }else if(refs>0&&!--refs)emit(Msg::noteOff(w.channel,w.note,uint8(clamp7(w.v))),at,w.src);
 }
 void queue(Voice w,Stamp at,bool on){
  if(queued==int(events.size())){++graph.dropped;reset();result.clear();result.isAllNotesOff=true;return;}
  events[queued++]={at,order++,w,on};std::push_heap(events.begin(),events.begin()+queued);
 }
 void off(Route& map,Stamp at,int release){
  for(int i=0;i<map.n;++i){
   Voice w{map.key[i],map.channel,release,map.src};
   if(map.offset[i])queue(w,at+map.offset[i],false);else send(w,at,false);
  }
  map.n=0;
 }
 void arpeggiate(Stamp at){
  if(!nh){tick=-1;return;}
  const auto duration=period(v[1],v[5]);
  const auto step=std::max<Stamp>(1,duration+duration*(sequence%2?-v[4]:v[4])/100);
  int style=v[0];std::array<Voice,640> sorted;
  int count=0;
  for(int octave=0;octave<v[3];++octave)for(int j=0;j<nh;++j){
   Voice w=held[j];w.note+=octave*v[6];if(v[12]&&w.note>=0&&w.note<=127){constexpr int major=0xab5;while(w.note<127&&!(major&(1<<(w.note%12))))++w.note;}if(w.note>=0&&w.note<=127)sorted[count++]=w;
  }
  if(style!=4)std::sort(sorted.begin(),sorted.begin()+count,[](auto x,auto y){return x.note<y.note;});
  int pos=style==5?draw(count):arpIndex(sequence/v[10],count,style);
  for(int j=0;j<(style==6?count:1);++j){
   auto w=sorted[style==6?j:pos];if(v[11])w.v=v[11];
   if(sequence%v[8]==0)w.v=vel7(w.v+(127-w.v)*v[7]/100);
   send(w,at,true);w.v=0;queue(w,at+std::max<Stamp>(1,step*v[2]/100),false);
  }
  graph.step=sequence%16;sequence=(sequence+1)%1000000;tick=at+step;
 }
 void triggerArp(Voice w,int key,bool on,Stamp at){
  if(on&&v[9]&&physical==0&&nh){nh=0;tick=-1;}
  if(pressed[key]!=on){physical+=on?1:-1;pressed[key]=on;}
  if(!on&&v[9])return;
  for(int i=0;i<nh;++i)if(held[i].note==w.note&&held[i].channel==w.channel){
    std::move(held.begin()+i+1,held.begin()+nh,held.begin()+i);--nh;break;
  }
  if(on&&nh<int(held.size())){if(!nh){tick=at;sequence=0;}held[nh++]=w;}
  if(!nh)tick=-1;
  graph.active=nh;
 }
 void beginEnv(int s,Stamp at){stage=s;envClock=at;envFrom=envelope;modTick=at;}
 void modulate(Stamp at){
  const int dest=kind==Env?v[6]:v[2],ch=kind==Env?(v[9]?v[9]:channel):(v[7]?v[7]:channel);
  float unit=0;
  if(kind==Env){
   for(int i=0;i<4;i++){
    auto len=std::llround(sr*.001*(stage==1?v[0]:stage==2?v[1]:v[3]));
    float goal=stage==1?1.f:stage==2||stage==3?v[2]*.01f:0.f;
    if(stage==3||stage==0){envelope=goal;break;}
    if(len>0&&at-envClock<len){envelope=envFrom+(goal-envFrom)*float(at-envClock)/float(len);break;}
    envelope=goal;beginEnv(stage==1?2:stage==2?(v[8]==2?4:3):0,envClock+len);
   }
   unit=envelope*envGain;
   graph.step=stage;
  }else{
   const auto len=period(v[0],v[1]);
   phase=double(at-envClock)/len;
   if(phase>=1&&v[3]==2){stage=0;phase=.999999;}else phase-=std::floor(phase);
   unit=shapeAt(v,float(phase));graph.phase=float(phase);graph.step=int(phase*16);
  }
  int j=kind==Env?4:5;
  int y=clamp7(roundToInt(v[j]+(v[j+1]-v[j])*unit));
  graph.level=y/127.f;
  if(y!=lastCC||dest!=ccNo||ch!=ccChan){emit(Msg::controllerEvent(ch,dest,y),at,source);lastCC=y;ccNo=dest;ccChan=ch;}
  modTick=stage?at+samples(.002):-1;
 }
 void advance(Stamp stop){
  for(;;){
   auto t=stop;
   if(queued)t=std::min(t,events[0].at);
   if(tick>=0)t=std::min(t,tick);
   if(modTick>=0)t=std::min(t,modTick);
   if(t>=stop)break;
   while(queued&&events[0].at==t){
    std::pop_heap(events.begin(),events.begin()+queued);auto e=events[--queued];send(e.voice,e.at,e.on);
   }
   if(tick==t)arpeggiate(t);
   if(modTick==t)modulate(t);
  }
 }
 void broadcast(Stamp at,bool noteOn,int ch,uint32_t src){
  for(int i=0;i<8;i++){
   int id=v[3+i*2],value=v[4+i*2];if(id<0)continue;
   int signature=(ch<<16)|(id<<8)|value;
   if(noteOn||sent[i]!=signature){emit(Msg::controllerEvent(ch,id,value),at,src);graph.controllers[id]=value;sent[i]=signature;}
  }
 }
 void input(const te::MidiMessageWithSource& m,Stamp t,double time){
  int ch=m.getChannel();auto src=m.mpeSourceID;
  if(m.isController())graph.controllers[m.getControllerNumber()]=m.getControllerValue();
  if(m.isPitchWheel())graph.wheel=m.getPitchWheelValue();
  if(m.isChannelPressure())graph.pressure=m.getChannelPressureValue();
  if(m.isAftertouch())graph.pressure=m.getAfterTouchValue();
  if(m.isControllerOfType(74))graph.slide=m.getControllerValue();
  bool on=m.isNoteOn(),offMsg=m.isNoteOff();
  int key=on||offMsg||m.isAftertouch()?m.getNoteNumber():0;
  int ix=(jmax(1,ch)-1)*128+key;const int vel=on||offMsg?m.getVelocity():0;
  if(on){graph.in=key;graph.vel=vel;}
  ++graph.events;
  if(on&&(kind==Monitor||kind==Env||kind==Shape||kind==CC||kind==Expression)){graph.out=key;graph.vout=vel;}
  if(kind==Monitor){
   bool expr=m.isAftertouch()||m.isChannelPressure()||m.isPitchWheel();
   if(!v[2]&&(!v[1]||v[1]==ch)&&(!v[0]||(v[0]==1&&(on||offMsg))||(v[0]==2&&m.isController())||(v[0]==3&&expr)||(v[0]==4&&!ch)))graph.record(m,time+m.getTimeStamp());
   result.add(m);return;
  }
  if(m.isAllNotesOff()||m.isAllSoundOff()){reset();result.isAllNotesOff=true;result.add(m);return;}
  if(!ch){result.add(m);return;}
  if(kind==CC){
   if(on&&v[1]!=0)broadcast(t,true,v[0]?v[0]:ch,src);
   if(m.isController()&&v[2])for(int j=0;j<8;++j)if(m.getControllerNumber()==v[3+j*2])return;
   result.add(m);return;
  }
  if(kind==Expression){
   int x=-1,a=0;
   if(on){x=0;a=vel;}else if(m.isChannelPressure()){x=2;a=m.getChannelPressureValue();}
   else if(m.isAftertouch()){x=2;a=m.getAfterTouchValue();}
   else if(m.isControllerOfType(74)){x=3;a=m.getControllerValue();}
   else if(m.isPitchWheel()){x=4;a=m.getPitchWheelValue()>>7;}
   else if(m.isControllerOfType(1)){x=5;a=m.getControllerValue();}
   if(x>=0)for(int j=x;j<=x+int(on);++j)if(v[j]>=0){
    int dest=clamp7(roundToInt(v[6]+(v[7]-v[6])*bend((j==1?key:a)/127.f,v[8])));
    graph.controllers[v[j]]=dest;emit(Msg::controllerEvent(v[9]?v[9]:ch,v[j],dest),t,src);
   }
   if(v[10]||x<0||on)result.add(m);
   return;
  }
  if(kind==MPE){
   auto scale=[](int value,int amount,int slope){
    int r=clamp7(roundToInt(bend(value/127.f,slope)*1.27f*std::abs(amount)));return amount<0?127-r:r;
   };
   int outCh=v[4]==0?ch:v[5];auto id=v[4]?0:src;
   if(on)origin[ch-1]=-1;
   if(m.isPitchWheel()||m.isChannelPressure()||m.isAftertouch()||m.isControllerOfType(74)){
    if(v[4]==2)return;
    if(m.isPitchWheel())emit(Msg::pitchWheel(outCh,jlimit(0,16383,8192+(m.getPitchWheelValue()-8192)*v[0]/100)),t,id);
    else if(m.isController()){
     int y=m.getControllerValue();if(origin[ch-1]<0)origin[ch-1]=y;
     if(v[3])y=clamp7(64+y-origin[ch-1]);
     emit(Msg::controllerEvent(outCh,74,scale(y,v[2],v[7])),t,id);
    }else if(m.isAftertouch())emit(Msg::aftertouchChange(outCh,key,scale(m.getAfterTouchValue(),v[1],v[6])),t,id);
    else emit(Msg::channelPressureChange(outCh,scale(m.getChannelPressureValue(),v[1],v[6])),t,id);
   }else if(on||offMsg){
    auto& route=notes[ix];if(on){off(route,t,0);route.add(key,0);route.channel=outCh;route.src=id;send({key,outCh,vel,id},t,true);}
    else off(route,t,vel);
   }else {auto copy=m;copy.setChannel(outCh);emit(copy,t,id);}
   return;
  }
  if(kind==Env||kind==Shape){
   if(on||offMsg){
    bool first=physical==0;
    if(pressed[ix]!=on){pressed[ix]=on;physical+=on?1:-1;}
    if(on){
     channel=ch;source=src;
     if(kind==Env){
      if(first||v[8]!=1){envGain=1.f-v[7]*.01f*(1.f-vel/127.f);if(v[8]!=1)envelope=0;beginEnv(1,t);}
     }else if(!stage||v[3]==1||v[3]==2){stage=1;envClock=modTick=t;}
    }else if(!physical){
     if(kind==Env&&v[8]!=2)beginEnv(4,t);
     if(kind==Shape&&v[3]<2){stage=0;modTick=-1;}
    }
    graph.active=physical;
   }
   result.add(m);return;
  }
  if(!on&&!offMsg){
   if(m.isAftertouch()&&kind!=Arp&&kind!=Length){
    auto& route=notes[ix];for(int j=0;j<route.n;++j)emit(Msg::aftertouchChange(ch,route.key[j],m.getAfterTouchValue()),t,src);
   }else result.add(m);
   return;
  }
  Voice w{key,ch,vel,src};
  if(kind==Arp){triggerArp(w,ix,on,t);return;}
  auto& route=notes[ix];
  if(kind==Length){
   if(on)route.releaseVelocity=vel;
   if((v[0]==0&&on)||(v[0]==1&&offMsg&&route.releaseVelocity>0)){
    if(offMsg)w.v=(route.releaseVelocity*(100-v[4])+vel*v[4])/100;
    w.v=vel7(w.v*v[5]/100);send(w,t,true);w.v=0;
    queue(w,t+std::max<Stamp>(1,period(v[1],v[2])*v[3]/100),false);
   }
   if(offMsg)route.releaseVelocity=0;
   return;
  }
  if(!on){
   int release=vel;
   if(kind==Velocity&&v[8]!=0)release=clamp7(roundToInt(velocity(v,vel)));
   off(route,t,release);return;
  }
  off(route,t,0);route.channel=ch;route.src=src;
  auto play=[&](int n,int value,Stamp delay=0){
    if(n<0||n>127||value<=0)return;
    route.add(n,delay);Voice voice{n,ch,vel7(value),src};if(delay)queue(voice,t+delay,true);else send(voice,t,true);
  };
  if(kind==Pitch||kind==Scale){play(mapPitch(kind,v,key),vel);return;}
  if(kind==Chord){
   std::array<Voice,7> voices{};int n=0;
   if(v[0])voices[n++]=w;
   for(int j=0;j<6;++j)if(v[4+j]){
    int a=key+v[4+j]+(j%2?12*v[3]:0);if(a<0||a>127)continue;
    bool duplicate=false;for(int u=0;u<n;++u)duplicate|=voices[u].note==a;
    if(!duplicate)voices[n++]={a,ch,vel7(vel*v[10+j]/100),src};
   }
   for(int j=0;j<n;++j){auto a=voices[v[2]?n-1-j:j];play(a.note,a.v,std::llround(sr*.001*v[1]*j));}
   return;
  }
  if(kind==Echo){
   if(v[5]!=1)play(key,vel);
   if(v[5]==2)return;
   double d=double(period(v[0],v[1])),delay=0,g=vel;
   for(int j=1;j<=v[2];++j){
    delay+=d;d=jlimit(1.,sr*6,d*(1+v[6]*.01));g*=v[3]*.01;
    if(g<.5)break;
    if(draw(100)<v[7])play(key+v[4]*j,roundToInt(g),Stamp(std::llround(delay)));
   }
   return;
  }
  if(kind==Randomize){
   int n=key;
   if(draw(100)<v[0]){
    int steps=v[4]==2?sequence%v[1]:draw(v[1]);int sign=v[3]==1?-1:v[3]==2?(draw(2)?-1:1):1;
    if(v[4]==1)sign=(sequence%2?-1:1)*(v[3]==1?-1:1);
    n+=(steps+1)*v[2]*sign;sequence=(sequence+1)%1000000;
   }
   play(clamp7(n),vel);return;
  }
  if(kind==Velocity){
   auto y=v[8]==1?vel:roundToInt(velocity(v,vel));
   if(y>0){if(v[4]&&v[8]!=1)y=v[4]==127?1+draw(127):vel7(y+draw(2*v[4]+1)-v[4]);play(key,y);}return;
  }
  result.add(m);
 }
 void run(Kind k,const Values& config,Buffer& midi,int frames,double rate,double tempo,double time){
  result.clear();sr=rate;bpm=tempo;v=config;baseTime=now;const Stamp end=now+frames;
  if(kind!=k||midi.isAllNotesOff||graph.panic.exchange(false)||(kind==Arp&&holdMode&&!v[9])){
    result.isAllNotesOff=kind!=Count||midi.isAllNotesOff;reset();kind=k;
  }
  if(k==Arp)holdMode=v[9]!=0;
  if(k==Randomize&&seed!=v[5])rng=uint32_t(seed=v[5]);
  if(k==CC&&v[1]!=1)broadcast(now,false,v[0]?v[0]:1,0);
  if(k==Shape&&v[3]!=3&&!physical&&stage&&v[3]!=2){stage=0;modTick=-1;}
  if(k==Shape&&v[3]==3&&!stage){stage=1;envClock=modTick=now;}
  for(auto& m:midi){
   auto t=now+jlimit(0,frames-1,roundToInt(m.getTimeStamp()*sr));
   advance(t);input(m,t,time);
  }
  advance(end);now=end;midi.swapWith(result);
 }
};
struct Runtime{
 double sr=48000;
 std::unique_ptr<Core> core;
 std::array<std::unique_ptr<Core>,4> slots{};
 Buffer second,first;
 int routing=-1;
 std::array<int,4> old{};
 std::array<unsigned char,2048> split{};
 bool wasPlaying=false;
 explicit Runtime(Device& dev){
  if(dev.def.kind!=Rack)core=std::make_unique<Core>(dev.scope);
  else{
   for(int i=0;i<4;i++)slots[i]=std::make_unique<Core>(dev.lanes[i]);
   second.reserve(2048);first.reserve(2048);
  }
  old.fill(-1);
 }
};
Device::Device(te::PluginCreationInfo info,const Spec& s):NativeBase(info),def(s),rt(std::make_unique<Runtime>(*this)){
 int i=0;
 for(auto& c:def.controls){
  add("m39_"+String(i++),c.name,float(c.lo),float(c.hi),float(c.init),1,1);
  auto p=params.back()->parameter;
  p->valueToStringFunction=[c](float x){return c.text(roundToInt(x));};
  p->stringToValueFunction=[c](const String& x){int index=StringArray::fromTokens(c.choices,"|","").indexOf(x,true);return float(index<0?c.bounded(x.getIntValue()):c.lo+index);};
 }
 if(def.kind==Rack){
  const Kind init[]={Chord,Arp,Scale,Velocity};
  for(int j=0;j<4;++j){
   auto slotName=String::charToString(char('A'+j));
   add("slot"+slotName,"Slot "+slotName,0,int(Count),int(init[j]),1,1);
   params.back()->parameter->valueToStringFunction=[](float x){int k=roundToInt(x);return k>=0&&k<Count&&k!=Rack?String(spec(Kind(k)).title):String("Off");};
   auto v=defaults(init[j]);
   for(int n=0;n<maxParams;++n)add("s"+slotName+String(n),slotName+" / "+String(n+1),-200,10000,v[n],1,1);
  }
 }
}
Device::~Device()=default;
void Device::set(int i,int value){
 if(isPositiveAndBelow(i,int(params.size())))params[i]->parameter->setParameter(float(value),sendNotification);
}
void Device::slot(int i,Kind k){
 if(def.kind!=Rack||i<0||i>3||k==Rack)return;
 getUndoManager()->beginNewTransaction();
 set(base(i),k);
 if(k!=Count){auto v=defaults(k);for(int j=0;j<maxParams;++j)set(base(i)+1+j,v[j]);}
}
void Device::patch(int index,int lane){
 Kind k=lane<0?def.kind:laneKind(lane);if(k==Count||k==Rack)return;
 auto& d=spec(k);if(index>=int(d.patches.size()))return;
 auto v=index<0?defaults(k):d.patches[index].values;
 getUndoManager()->beginNewTransaction();
 state.setProperty("pmidiPreset"+String(lane+1),index<0?String("Init"):d.patches[index].name,getUndoManager());
 for(int i=0;i<int(d.controls.size());++i)set((lane<0?0:base(lane)+1)+i,v[i]);
}
Values Device::read(int lane)const{
 Values a{};Kind k=lane<0?def.kind:laneKind(lane);if(k==Count||(k==Rack&&lane>=0))return a;
 auto& c=spec(k).controls;for(int j=0;j<int(c.size());++j)a[j]=c[j].bounded(roundToInt(val((lane<0?0:base(lane)+1)+j)));
 return a;
}
void Device::reset(){
 if(rt->core)rt->core->reset();
 for(auto& slot:rt->slots)if(slot)slot->reset();
 rt->split.fill(0);rt->routing=-1;rt->old.fill(-1);rt->wasPlaying=false;
}
void Device::initialise(const te::PluginInitialisationInfo& setup){rt->sr=jmax(8000.,setup.sampleRate);reset();}
void Device::deinitialise(){reset();}
void Device::applyToBuffer(const te::PluginRenderContext& rc){
 if(!rc.bufferForMidiMessages||!isEnabled()||rc.bufferNumSamples<=0)return;
 if(rt->wasPlaying&&!rc.isPlaying)rc.bufferForMidiMessages->isAllNotesOff=true;
 rt->wasPlaying=rc.isPlaying;
 process(*rc.bufferForMidiMessages,rc.bufferNumSamples,edit.tempoSequence.getTempoAt(rc.editTime.getStart()).getBpm(),rc.editTime.getStart().inSeconds());
}
void Device::process(Buffer& in,int frames,double tempo,double time){
 if(frames<=0)return;
 auto v=read();tempo=jlimit(10.,999.,tempo);
 if(rt->core){rt->core->run(def.kind,v,in,frames,rt->sr,tempo,time);return;}
 const int mode=v[0];
 bool change=rt->routing>=0&&mode!=rt->routing;
 rt->routing=mode;
 std::array<Kind,4> kinds;
 for(int i=0;i<4;++i){
  auto k=laneKind(i);if(!v[i+2]||k==Rack)k=Count;
  kinds[i]=k;change|=rt->old[i]>=0&&rt->old[i]!=int(k);rt->old[i]=int(k);
 }
 if(scope.panic.exchange(false)||change)in.isAllNotesOff=true;
 if(in.isAllNotesOff){for(auto& u:rt->slots)u->reset();rt->split.fill(0);}
 auto run=[&](int i,Buffer& m){if(kinds[i]!=Count)rt->slots[i]->run(kinds[i],read(i),m,frames,rt->sr,tempo,time);};
 if(!mode){for(int i=0;i<4;++i)run(i,in);return;}
 auto& a=rt->first;auto& b=rt->second;a.clear();b.clear();a.isAllNotesOff=b.isAllNotesOff=in.isAllNotesOff;
 for(auto& m:in){
  if(mode==1||!m.isNoteOnOrOff()){a.add(m);b.add(m);continue;}
  int index=(m.getChannel()-1)*128+m.getNoteNumber();
  if(m.isNoteOn())rt->split[index]=(mode==2?m.getNoteNumber():m.getVelocity())<v[1]?1:2;
  if(rt->split[index]==1)a.add(m);else b.add(m);
  if(m.isNoteOff())rt->split[index]=0;
 }
 run(0,a);run(1,a);run(2,b);run(3,b);
 a.mergeFrom(b);a.sortByTimestamp();in.swapWith(a);
}
double Device::getTailLength()const{
 switch(def.kind){
  case Echo:{auto v=read();double d=v[0]==13?v[1]*.001:beats(v[0])*60./jmax(10.,edit.tempoSequence.getTempo(0)->getBpm()),s=0;
             for(int j=0;j<v[2];++j){s+=d;d=jmin(6.,d*(1+v[6]*.01));}return s;}
  case Length:return val(1)==13?val(2)*.001*val(3)*.01:beats(roundToInt(val(1)))*60./jmax(10.,edit.tempoSequence.getTempo(0)->getBpm())*val(3)*.01;
  case Chord:return val(1)*.006;case Env:return val(3)*.001;case Rack:return 12.;case Arp:return 2.;default:return 0.;
 }
}
struct Factory final:te::PluginManager::BuiltInType{
 const Spec& def;explicit Factory(const Spec& s):BuiltInType(s.id),def(s){}
 te::Plugin::Ptr create(te::PluginCreationInfo i)override{return new Device(i,def);}
};
void registerTypes(te::PluginManager& pm){for(auto& s:bank())pm.registerBuiltInType(std::make_unique<Factory>(s));}
}
