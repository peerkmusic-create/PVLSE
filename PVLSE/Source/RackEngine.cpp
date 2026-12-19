#include "RackEngine.h"
#include "RackFormat.h"
#include "ExtendedRackDSP.h"
#include "RackVoices.h"
#include "RackBankEffects.h"
#include <cmath>
#include <map>
using namespace juce;
namespace {
const XmlElement* path(const XmlElement* e,const String& p){for(auto s:StringArray::fromTokens(p,"/","")){if(!e)return nullptr;e=e->getChildByName(s);}return e;}
String str(const XmlElement* e,const String& p,String def={}){auto* x=path(e,p);return x?x->getStringAttribute("Value",def):def;}
float number(String s,float def=0){if(s.isEmpty())return def;if(s=="true")return 1;if(s=="false")return 0;auto x=s.getFloatValue();return std::isfinite(x)?x:def;}
float num(const XmlElement* e,const String& p,float d=0){return number(str(e,p),d);}
const XmlElement* first(const XmlElement* e){return e?e->getFirstChildElement():nullptr;}
const XmlElement* find(const XmlElement* e,const String& name,int depth=0){if(!e||depth>64)return nullptr;if(e->hasTagName(name))return e;for(auto* c:e->getChildIterator())if(auto* x=find(c,name,depth+1))return x;return nullptr;}
struct Control{
 float value=0,lo=0,hi=1;int macro=-1;const std::array<float,16>* scope=nullptr;bool logarithmic=false,switcher=false;
 float anchor=-1;
 float get()const{
    if(!scope||macro<0||macro>15)return value;
    const float x=jlimit(0.f,127.f,(*scope)[macro]);
    if(switcher)return x>=lo?1.f:0.f;
    float start=lo,end=hi,t=x/127.f;
    if(anchor>=0){
        if(std::abs(x-anchor)<.00001f)return value;
        if(x<anchor){end=value;t=x/jmax(.00001f,anchor);}
        else{start=value;t=(x-anchor)/jmax(.00001f,127.f-anchor);}
    }
    if(logarithmic&&start>0&&end>0)return start*std::pow(end/start,t);
    return start+(end-start)*t;
 }
};
struct Zone{float lo=0,hi=127,fadeLo=0,fadeHi=127;float gain(float x)const{if(x<lo||x>hi)return 0;float g=1;if(fadeLo>lo&&x<fadeLo)g=(x-lo)/(fadeLo-lo);if(fadeHi<hi&&x>fadeHi)g=jmin(g,(hi-x)/(hi-fadeHi));return jlimit(0.f,1.f,g);}bool contains(float x)const{return x>=lo&&x<=hi;}};
Zone zone(const XmlElement* e){Zone z;if(e){z.lo=num(e,"Min",0);z.hi=num(e,"Max",127);z.fadeLo=num(e,"CrossfadeMin",z.lo);z.fadeHi=num(e,"CrossfadeMax",z.hi);}return z;}
struct Node;
struct Branch{
 std::vector<std::unique_ptr<Node>> devices;std::unique_ptr<Node> mixer;
 Zone key,vel,selector;bool solo=false;int receive=-1,send=60;
 std::array<std::array<int,128>,16> active{};
 AudioBuffer<float> audio;MidiBuffer midi;
};
struct Node{
 String type,label;enum Kind{unknown,rack,utility,eq,saturator,limiter,compressor,reverb,pitch,velocity,sampler,mixer,passthrough,randomPitch,chord,arp,fm,extendedFx}kind=unknown;
 std::unique_ptr<RackEngine::Instrument> instrument;
 std::vector<std::pair<int,Control*>> bindings;
 std::unique_ptr<RackVoices> bankVoice;std::unique_ptr<RackBankEffects> bankFx;uint32_t randomState=17;
 std::unique_ptr<ExtendedRackDSP> dsp;double bpm=120,beats=0,seconds=0;bool playing=false;bool wasOn=true;
 std::map<String,Control> controls;std::array<float,16> macroValues{};std::vector<std::unique_ptr<Branch>> branches;
 std::unique_ptr<XmlElement> xml;bool isSynth=false,isMidi=false;int maxBlock=8192;double sr=48000;
 IIRFilter filters[8][2][4];Reverb verb;float envelope=0,dcx[2]{},dcy[2]{};
 AudioBuffer<float> sum;MidiBuffer midiSum,transformed;std::array<std::array<int,128>,16> notes{};
 struct Sample{AudioBuffer<float> data;double rate=48000;Zone key,vel;int root=60;float gain=1;int start=0,end=0;};
 struct Voice{int sample=-1,note=0,channel=1;double pos=0,step=1;float gain=1;ADSR env;};
 std::vector<Sample> samples;std::array<Voice,64> voices;int nextVoice=0;
 float get(const String& n,float d=0)const{auto p=controls.find(n);return p==controls.end()?d:p->second.get();}
 void collect(const XmlElement* e,const String& prefix,const std::array<float,16>* scope,int depth=0){if(!e||depth>48)return;for(auto* c:e->getChildIterator()){String key=prefix+c->getTagName();if(auto* m=c->getChildByName("Manual")){Control p;p.value=number(m->getStringAttribute("Value"));auto* km=c->getChildByName("KeyMidi");if(num(km,"Channel",-1)==16&&num(km,"IsNote")==0){p.macro=int(num(km,"NoteOrController",-1));p.scope=scope;p.anchor=c->getDoubleAttribute("pvlseAnchor",scope&&isPositiveAndBelow(p.macro,16)?(*scope)[p.macro]:-1);p.lo=num(c,"MidiControllerRange/Min",0);p.hi=num(c,"MidiControllerRange/Max",127);p.switcher=c->getChildByName("MidiCCOnOffThresholds")!=nullptr;if(p.switcher)p.lo=num(c,"MidiCCOnOffThresholds/Min",64);if(type=="MidiArpeggiator"&&key=="Mode")p.hi=17;if(type=="Operator"&&key.endsWith("/WaveForm"))p.hi=25;p.logarithmic=(type=="Operator"&&key.endsWith("/Volume"))||key.endsWith("Freq")||key.endsWith("Frequency")||key.endsWith("Time")||(type=="StereoGain"&&key=="Gain");}controls[key]=p;}else if(c->hasAttribute("Value")){Control p;p.value=number(c->getStringAttribute("Value"));controls[key]=p;}else if(key!="Branches"&&key!="ReturnBranches")collect(c,key+"/",scope,depth+1);}}
 void prepare(double rate,int block){sr=rate;if(bankVoice)bankVoice->prepare(rate);if(bankFx)bankFx->prepare(rate,block);if(instrument)instrument->prepare(rate,block);if(dsp)dsp->prepare(rate,block,type=="Delay"||type=="Shifter"||type=="PhaserNew");maxBlock=jmax(8192,block);sum.setSize(2,maxBlock);midiSum.ensureSize(65536);transformed.ensureSize(65536);verb.setSampleRate(rate);for(auto& v:voices)v.env.setSampleRate(rate);for(auto& b:branches){b->audio.setSize(2,maxBlock);b->midi.ensureSize(65536);for(auto& d:b->devices)d->prepare(rate,block);if(b->mixer)b->mixer->prepare(rate,block);}reset();}
 void reset(){randomState=17;if(bankVoice)bankVoice->reset();if(bankFx)bankFx->reset();if(instrument)instrument->reset();if(dsp)dsp->reset();wasOn=get("On",1)>=.5f;envelope=0;verb.reset();for(auto& v:voices){v.sample=-1;v.env.reset();}for(auto& ch:notes)ch.fill(-1);for(auto& b:branches){for(auto& ch:b->active)ch.fill(0);for(auto& d:b->devices)d->reset();}for(auto& b:filters)for(auto& c:b)for(auto& f:c)f.reset();for(int c=0;c<2;c++)dcx[c]=dcy[c]=0;}
 void process(AudioBuffer<float>& a,MidiBuffer& m);
};
}
struct RackEngine::Impl{
 RackEngine& owner;float bankGain=1;bool useBankLevel=false;File base;std::unique_ptr<Node> root;int nodes=0;int64 totalSampleFrames=0;
 Impl(RackEngine& o):owner(o){}
 std::unique_ptr<Node> build(const XmlElement* preset,const std::array<float,16>* scope,int depth=0){
  auto n=std::make_unique<Node>();if(!preset||depth>16||++nodes>512){owner.blocked++;owner.report.add("BLOQUEADO: estructura ausente o limite de complejidad");return n;}
  auto* dev=first(path(preset,"Device"));if(!dev){owner.blocked++;owner.report.add("BLOQUEADO: preset sin Device");return n;}
  n->type=dev->getTagName();n->label=str(dev,"UserName",n->type);if(n->label.isEmpty())n->label=n->type;n->xml=std::make_unique<XmlElement>(*dev);n->collect(dev,"",scope);
  String prefix=String::repeatedString("  ",depth);
  if(n->type.endsWith("GroupDevice")){
   n->kind=Node::rack;n->isSynth=n->type=="InstrumentGroupDevice"||n->type=="DrumGroupDevice";n->isMidi=n->type=="MidiEffectGroupDevice";
   for(int i=0;i<16;i++)n->macroValues[i]=n->get("MacroControls."+String(i),0);
   owner.report.add(prefix+"ESTRUCTURA: "+n->type+" / "+n->label);
   if(auto* bp=path(preset,"BranchPresets"))for(auto* branch:bp->getChildIterator()){
    if(nodes>=512){owner.blocked++;owner.report.add("BLOQUEADO: limite global de nodos excedido");n->kind=Node::unknown;break;}++nodes;auto b=std::make_unique<Branch>();b->key=zone(path(branch,"ZoneSettings/KeyRange"));b->vel=zone(path(branch,"ZoneSettings/VelocityRange"));b->selector=zone(path(branch,"BranchSelectorRange"));b->solo=num(branch,"IsSoloed")>0;
    if(n->type=="DrumGroupDevice"){auto* settings=path(branch,"ZoneSettings");b->receive=int(num(settings,"ReceivingNote",num(branch,"ReceivingNote",-1)));b->send=int(num(settings,"SendingNote",num(branch,"SendingNote",60)));}
    owner.report.add(prefix+"  CADENA: "+str(branch,"Name","sin nombre"));
    if(auto* dp=path(branch,"DevicePresets"))for(auto* p:dp->getChildIterator()){if(nodes>=512){n->kind=Node::unknown;owner.blocked++;owner.report.add("BLOQUEADO: limite global de nodos excedido");break;}b->devices.push_back(build(p,&n->macroValues,depth+1));}
    if(auto* mx=first(path(branch,"MixerPreset")))b->mixer=build(mx,&n->macroValues,depth+1);
    if(n->type=="DrumGroupDevice"&&num(branch,"ZoneSettings/ChokeGroup")>0)owner.report.add(prefix+"  APROXIMADO: choke group pendiente");n->branches.push_back(std::move(b));
   }
   if(auto* ret=path(preset,"ReturnBranchPresets");ret&&ret->getNumChildElements()){owner.report.add(prefix+"BLOQUEADO: retornos internos de Drum Rack pendientes");owner.blocked++;n->kind=Node::unknown;}
  }else{
   static const std::map<String,Node::Kind> kinds={{"MidiRandom",Node::randomPitch},{"MxDeviceAudioEffect",Node::passthrough},{"MxDeviceMidiEffect",Node::passthrough},{"MidiChord",Node::chord},{"MidiArpeggiator",Node::arp},{"Operator",Node::fm},{"Amp",Node::extendedFx},{"PhaserNew",Node::extendedFx},{"Shifter",Node::extendedFx},{"MultibandDynamics",Node::extendedFx},{"Delay",Node::extendedFx},{"DrumBuss",Node::extendedFx},{"StereoGain",Node::utility},{"Eq8",Node::eq},{"Saturator",Node::saturator},{"Limiter",Node::limiter},{"Compressor2",Node::compressor},{"Reverb",Node::reverb},{"MidiPitcher",Node::pitch},{"MidiPitch",Node::pitch},{"MidiVelocity",Node::velocity},{"OriginalSimpler",Node::sampler},{"MultiSampler",Node::sampler},{"AudioBranchMixerDevice",Node::mixer},{"MidiBranchMixerDevice",Node::mixer}};
   if(auto i=kinds.find(n->type);i!=kinds.end())n->kind=i->second;
   if(n->kind==Node::chord||n->kind==Node::arp||n->kind==Node::fm||n->kind==Node::extendedFx)n->dsp=std::make_unique<ExtendedRackDSP>();
   n->isSynth=n->kind==Node::fm;
   n->isMidi=n->kind==Node::chord||n->kind==Node::arp||n->kind==Node::pitch||n->kind==Node::velocity;
   using F=RackVoices::Family;using E=RackBankEffects;
   static const std::map<String,F> families{{"Drift",F::drift},{"InstrumentVector",F::wavetable},{"InstrumentMeld",F::meld},{"StringStudio",F::string}};
   static const std::map<String,E::Kind> effects{{"Redux2",E::redux},{"Overdrive",E::overdrive},{"Echo",E::echo},{"Hybrid",E::hybrid},{"Vocoder",E::vocoder},{"Roar",E::roar},{"Pedal",E::pedal},{"AutoFilter",E::autofilter},{"ChannelEq",E::channelEq},{"FilterEQ3",E::eq3},{"GlueCompressor",E::glue},{"Corpus",E::corpus},{"Transmute",E::transmute},{"Spectral",E::spectral},{"Chorus2",E::chorus}};
   if(auto i=families.find(n->type);i!=families.end()){
       n->bankVoice=std::make_unique<RackVoices>(i->second,str(dev,"SpriteName1"),str(dev,"SpriteName2"));n->isSynth=true;
       if(auto* matrix=dev->getChildByName("ModulationConnections"))for(auto* entry:matrix->getChildIterator())
           for(int source=0;source<4;++source)n->bankVoice->setMod(str(entry,"TargetName"),source,num(entry,"ModulationAmounts."+String(source)));
   }
   if(auto i=effects.find(n->type);i!=effects.end())n->bankFx=std::make_unique<E>(i->second);
   if(n->kind==Node::passthrough){n->isMidi=n->type=="MxDeviceMidiEffect";owner.report.add(prefix+"BYPASS: "+n->type+" / el audio y las notas pasan sin ejecutar el patch de Max.");}
   if(n->kind==Node::randomPitch)n->isMidi=true;
   if(n->kind==Node::unknown&&RackEngine::makeInstrument&&(n->type=="PeerkKick"||n->type=="PeerkAcid")){
       n->instrument=RackEngine::makeInstrument(n->type);
       if(n->instrument){n->isSynth=true;int count=int(n->instrument->parameters().size());
           for(int i=0;i<count;++i){auto it=n->controls.find("p"+String(i));if(it!=n->controls.end())n->bindings.emplace_back(i,&it->second);}
           ++owner.approximated;owner.report.add(prefix+"NATIVO: "+n->type);
       }
   }
   if(n->kind==Node::unknown&&!n->instrument&&!n->bankVoice&&!n->bankFx){owner.blocked++;owner.report.add(prefix+"BLOQUEADO: "+n->type+" / requiere implementacion o plugin original");}
   else if(n->kind!=Node::mixer&&n->kind!=Node::passthrough&&!n->instrument){owner.approximated++;owner.report.add(prefix+"EMULACION APROXIMADA: "+n->type);}
   if(n->kind==Node::saturator)owner.report.add(prefix+"  Curva tanh; color, waveshaper y sobremuestreo pendientes.");
   if(n->kind==Node::eq)owner.report.add(prefix+"  Filtros IIR; Adaptive Q, sobremuestreo y audition pendientes.");
   if(n->kind==Node::compressor||n->kind==Node::limiter)owner.report.add(prefix+"  Detector de pico; sin lookahead, true peak ni sidechain externo.");
   if(n->kind==Node::reverb)owner.report.add(prefix+"  Red de reverberacion propia; difusion y reflexiones distintas.");
   if(n->kind==Node::sampler){
    n->isSynth=true;AudioFormatManager fm;fm.registerBasicFormats();auto* parts=find(dev,"SampleParts");if(parts)for(auto* p:parts->getChildIterator()){
     if(n->samples.size()>=128){owner.report.add("SAMPLES: limite de 128 zonas por sampler");owner.blocked++;break;}auto* fr=find(p,"FileRef");String abs=str(fr,"Path"),rel=str(fr,"RelativePath");File f=base.getChildFile(rel);if(!f.existsAsFile()&&File::isAbsolutePath(abs))f=File(abs);if(!f.existsAsFile()){auto leaf=abs.replaceCharacter('\\','/').fromLastOccurrenceOf("/",false,false);f=base.getChildFile(leaf);}
     std::unique_ptr<AudioFormatReader> reader(fm.createReaderFor(f));if(!reader||reader->lengthInSamples<2||reader->lengthInSamples>48000*120||totalSampleFrames+reader->lengthInSamples>48000*600){owner.report.add(prefix+"  SAMPLE AUSENTE / DEMASIADO GRANDE: "+abs);owner.blocked++;continue;}
     Node::Sample s;s.rate=reader->sampleRate;s.data.setSize(2,int(reader->lengthInSamples));reader->read(&s.data,0,s.data.getNumSamples(),0,true,true);totalSampleFrames+=reader->lengthInSamples;s.key=zone(path(p,"KeyRange"));s.vel=zone(path(p,"VelocityRange"));s.root=int(num(p,"RootKey",num(p,"RootNote",60)));s.gain=num(p,"Volume",1);s.start=jlimit(0,s.data.getNumSamples()-2,int(num(p,"SampleStart",0)));s.end=jlimit(s.start+1,s.data.getNumSamples(),int(num(p,"SampleEnd",float(s.data.getNumSamples()))));n->samples.push_back(std::move(s));
    }
    owner.report.add(prefix+"  Sampler basico: zonas, afinacion, ADSR. Sin warp, slices, loops, modulacion ni filtros.");
    if(n->samples.empty()){n->kind=Node::unknown;owner.blocked++;owner.report.add(prefix+"  BLOQUEADO: no hay muestras utilizables.");}
   }
  }
  return n;
 }
};
namespace {
void Node::process(AudioBuffer<float>& a,MidiBuffer& m){
 int size=a.getNumSamples();if(size>maxBlock){a.clear();m.clear();return;}const bool on=get("On",1)>=.5f;
 if(bankVoice&&on!=wasOn)bankVoice->reset();if(bankFx&&on!=wasOn)bankFx->reset();
 if(dsp&&on!=wasOn){dsp->reset();if(kind==arp||kind==chord){
    transformed.clear();for(int ch=1;ch<=16;++ch)transformed.addEvent(MidiMessage::allNotesOff(ch),0);
    transformed.addEvents(m,0,size,0);m.swapWith(transformed);}}
 wasOn=on;if(!on)return;
 if(bankVoice||bankFx){auto param=[this](const String& k,float fallback){return get(k,fallback);};
    if(bankVoice)bankVoice->process(a,m,param);else{bankFx->getBleed=get("Bleed",.15f);bankFx->process(a,bpm,param);}return;}
 if(kind==passthrough)return;
 if(instrument){for(auto [index,p]:bindings)instrument->set(index,p->get());instrument->process(a,m,bpm,beats,seconds,playing);return;}
 if(dsp){auto param=[this](const String& k,float fallback){return get(k,fallback);};
    if(kind==chord)dsp->chord(m,param);
    else if(kind==arp)dsp->arp(m,size,bpm,param);
    else if(kind==fm)dsp->fm(a,m,param);
    else{dsp->getCenter=get("CenterFrequency",800);dsp->fx(type,a,bpm,param);}return;
 }
 if(kind==unknown){a.clear();m.clear();return;}
 if(kind==rack){
  for(int i=0;i<16;i++)macroValues[i]=get("MacroControls."+String(i),macroValues[i]);
  float select=get("ChainSelector",0);sum.setSize(2,size,false,false,true);sum.clear();midiSum.clear();bool solo=false;for(auto& b:branches)solo|=b->solo;
  for(auto& bp:branches){auto& b=*bp;bool enabled=(!solo||b.solo);bool gate=enabled&&b.selector.contains(select);float gain=b.selector.gain(select);b.audio.setSize(2,size,false,false,true);for(int ch=0;ch<2;ch++){if(gate&&!isSynth)b.audio.copyFrom(ch,0,a,ch,0,size);else b.audio.clear(ch,0,size);}b.midi.clear();
   for(auto ev:m){auto msg=ev.getMessage();int ch=msg.getChannel()-1;if(msg.isNoteOn()&&ch>=0){int note=msg.getNoteNumber(),vel=msg.getVelocity();if(gate&&b.key.contains(float(note))&&b.vel.contains(float(vel))&&(b.receive<0||b.receive==note)){int out=b.receive>=0?b.send:note;b.active[ch][note]=out+1;msg.setNoteNumber(out);float v=msg.getFloatVelocity()*b.key.gain(float(note))*b.vel.gain(float(vel))*(isMidi?gain:1.f);msg.setVelocity(jlimit(1.f/127.f,1.f,v));b.midi.addEvent(msg,ev.samplePosition);}}
    else if(msg.isNoteOff()&&ch>=0){int& note=b.active[ch][msg.getNoteNumber()];if(note){msg.setNoteNumber(note-1);b.midi.addEvent(msg,ev.samplePosition);note=0;}}
    else if(msg.isAllNotesOff()||msg.isAllSoundOff()){for(auto& chn:b.active)chn.fill(0);b.midi.addEvent(msg,ev.samplePosition);}
    else if(enabled&&(get("ChainSelectorFilterMidiCtrl",0)<.5f||gate))b.midi.addEvent(msg,ev.samplePosition);
   }
   for(auto& d:b.devices){d->bpm=bpm;d->beats=beats;d->seconds=seconds;d->playing=playing;d->process(b.audio,b.midi);}if(b.mixer)b.mixer->process(b.audio,b.midi);
   if(!isMidi){float output=enabled?1.f:0.f;if(b.selector.fadeLo>b.selector.lo||b.selector.fadeHi<b.selector.hi)output*=gain;for(int ch=0;ch<2;ch++)sum.addFrom(ch,0,b.audio,ch,0,size,output);}
   else midiSum.addEvents(b.midi,0,size,0);
  }
  if(isMidi)m.swapWith(midiSum);else {for(int ch=0;ch<2;ch++)a.copyFrom(ch,0,sum,ch,0,size);if(isSynth)m.clear();}return;
 }
 if(kind==pitch||kind==velocity||kind==randomPitch){transformed.clear();for(auto ev:m){auto msg=ev.getMessage();int ch=msg.getChannel()-1;if(msg.isNoteOn()&&ch>=0){int original=msg.getNoteNumber(),out=jlimit(0,127,original+int(std::round(get("Pitch",get("Transpose",0)))));if(kind==randomPitch){out=original;randomState=randomState*1664525u+1013904223u;
    if((randomState>>8)*(1./16777216.)<get("Chance",0)){int choices=jlimit(1,24,int(get("Choices",1))),scale=jlimit(1,12,int(get("Scale",1))),sign=int(get("Sign",0));int step=1+int((randomState>>5)%unsigned(choices));int dir=(sign==1||(sign==2&&(randomState&8)))?-1:1;out=jlimit(0,127,original+dir*step*scale);}}
    notes[ch][original]=out;if(kind!=velocity)msg.setNoteNumber(out);else msg.setVelocity(jlimit(1.f/127.f,1.f,(get("OutLo",1)+(get("OutHi",127)-get("OutLo",1))*msg.getFloatVelocity())/127.f));}else if(msg.isNoteOff()&&ch>=0&&kind!=velocity){int& out=notes[ch][msg.getNoteNumber()];if(out<0)continue;msg.setNoteNumber(out);out=-1;}else if(msg.isAllNotesOff()||msg.isAllSoundOff())for(auto& c:notes)c.fill(-1);transformed.addEvent(msg,ev.samplePosition);}m.swapWith(transformed);return;}
 if(kind==sampler){
  a.clear();ADSR::Parameters env;env.attack=jmax(.0001f,get("VolumeAndPan/Envelope/AttackTime",get("VolumeAndPan/Envelope/Attack",.1f))*.001f);env.decay=jmax(.001f,get("VolumeAndPan/Envelope/DecayTime",1000)*.001f);env.sustain=jlimit(0.f,1.f,get("VolumeAndPan/Envelope/SustainLevel",1));env.release=jmax(.001f,get("VolumeAndPan/Envelope/ReleaseTime",50)*.001f);
  auto render=[&](int from,int to){for(int i=from;i<to;i++)for(auto& v:voices)if(v.sample>=0){auto& s=samples[v.sample];if(v.pos>=s.end-1||!v.env.isActive()){v.sample=-1;continue;}int pos=int(v.pos);float f=float(v.pos-pos),g=v.gain*v.env.getNextSample();for(int ch=0;ch<2;ch++){auto* data=s.data.getReadPointer(ch);a.addSample(ch,i,(data[pos]+f*(data[pos+1]-data[pos]))*g);}v.pos+=v.step;}};
  int from=0;for(auto ev:m){int at=jlimit(from,size,ev.samplePosition);render(from,at);from=at;auto msg=ev.getMessage();if(msg.isNoteOn())for(int k=0;k<int(samples.size());k++){auto& s=samples[k];if(!s.key.contains(float(msg.getNoteNumber()))||!s.vel.contains(float(msg.getVelocity())))continue;auto& v=voices[nextVoice++%int(voices.size())];v.sample=k;v.note=msg.getNoteNumber();v.channel=msg.getChannel();v.pos=s.start;v.step=s.rate/sr*std::pow(2.,(v.note-s.root+get("Pitch/TransposeKey",0)+get("Pitch/TransposeFine",0)/100.f)/12.);v.gain=s.gain*msg.getFloatVelocity()*Decibels::decibelsToGain(get("VolumeAndPan/Volume",0));v.env.reset();v.env.setParameters(env);v.env.noteOn();}else if(msg.isNoteOff()){for(auto& v:voices)if(v.note==msg.getNoteNumber()&&v.channel==msg.getChannel())v.env.noteOff();}else if(msg.isAllNotesOff()||msg.isAllSoundOff())for(auto& v:voices){v.sample=-1;v.env.reset();}}render(from,size);m.clear();return;
 }
 if(kind==utility||kind==mixer){float gain=kind==mixer?get("Volume",1):get("Gain",1);if(get("Mute",0)>.5f||get("Speaker",1)<.5f){a.clear();if(kind==mixer)m.clear();return;}float width=get("Mono",0)>.5f?0:get("StereoWidth",1),pan=jlimit(-1.f,1.f,get(kind==mixer?"Panorama":"Balance",0));auto low=IIRCoefficients::makeLowPass(sr,jlimit(20.,sr*.45,double(get("BassMonoFrequency",120))));for(int ch=0;ch<2;ch++)filters[0][ch][0].setCoefficients(low);
  int mode=int(get("ChannelMode",1));bool invL=get("PhaseInvertL",0)>.5f,invR=get("PhaseInvertR",0)>.5f,ms=get("MidSideBalanceOn",0)>.5f,bassMono=get("BassMono",0)>.5f,audition=get("BassMonoAudition",0)>.5f,dc=get("DcFilter",0)>.5f;float balance=get("MidSideBalance",1);for(int i=0;i<size;i++){float l=a.getSample(0,i),r=a.getSample(1,i);if(mode==0)r=l;else if(mode==2)l=r;else if(mode==3)std::swap(l,r);if(invL)l=-l;if(invR)r=-r;float mid=(l+r)*.5f,side=(l-r)*.5f*width;if(ms){mid*=jmin(1.f,2.f-balance);side*=jmin(1.f,balance);}if(bassMono){float bass=filters[0][0][0].processSingleSampleRaw(side);side-=bass;if(audition){mid=filters[0][1][0].processSingleSampleRaw(mid);side=0;}}float values[2]={(mid+side)*gain*(pan>0?1-pan:1),(mid-side)*gain*(pan<0?1+pan:1)};for(int ch=0;ch<2;ch++){float x=values[ch];if(dc){float y=x-dcx[ch]+.995f*dcy[ch];dcx[ch]=x;dcy[ch]=y;x=y;}a.setSample(ch,i,x);}}
 }else if(kind==eq){int mode=int(get("Mode",0));if(mode==2)for(int i=0;i<size;i++){float l=a.getSample(0,i),r=a.getSample(1,i);a.setSample(0,i,(l+r)*.5f);a.setSample(1,i,(l-r)*.5f);}for(int b=0;b<8;b++)for(int ch=0;ch<2;ch++){String p="Bands."+String(b)+"/Parameter"+String(mode==0||ch==0?"A/":"B/");if(get(p+"IsOn",0)<.5f)continue;double f=jlimit(10.,sr*.47,double(get(p+"Freq",1000))),q=jlimit(.1,20.,double(get(p+"Q",.707))),gain=Decibels::decibelsToGain(double(get(p+"Gain",0)*get("Scale",1)));int shape=int(get(p+"Mode",3)),stages=1;IIRCoefficients c;
   switch(shape){case 0:stages=4;[[fallthrough]];case 1:c=IIRCoefficients::makeHighPass(sr,f,q);break;case 2:c=IIRCoefficients::makeLowShelf(sr,f,q,gain);break;case 4:c=IIRCoefficients::makeNotchFilter(sr,f,q);break;case 5:c=IIRCoefficients::makeHighShelf(sr,f,q,gain);break;case 7:stages=4;[[fallthrough]];case 6:c=IIRCoefficients::makeLowPass(sr,f,q);break;default:c=IIRCoefficients::makePeakFilter(sr,f,q,gain);break;}for(int k=0;k<stages;k++){filters[b][ch][k].setCoefficients(c);filters[b][ch][k].processSamples(a.getWritePointer(ch),size);}}
  if(mode==2)for(int i=0;i<size;i++){float mid=a.getSample(0,i),side=a.getSample(1,i);a.setSample(0,i,mid+side);a.setSample(1,i,mid-side);}a.applyGain(Decibels::decibelsToGain(get("GlobalGain",0)));
 }else if(kind==saturator){float d=Decibels::decibelsToGain(get("PreDrive",0)),out=Decibels::decibelsToGain(get("PostDrive",0)),mix=jlimit(0.f,1.f,get("DryWet",1));for(int ch=0;ch<2;ch++)for(int i=0;i<size;i++){float x=a.getSample(ch,i),y=std::tanh(x*d)*out;if(get("PostClip",0)>.5f)y=jlimit(-1.f,1.f,y);a.setSample(ch,i,x+(y-x)*mix);}
 }else if(kind==limiter||kind==compressor){float ceiling=kind==limiter?Decibels::decibelsToGain(get("Ceiling",-.3f)):jmax(.00001f,get("Threshold",.5f));float ratio=kind==limiter?1000.f:jmax(1.f,get("Ratio",4));float attack=kind==limiter?0:std::exp(-1.f/float(sr*jmax(.01f,get("Attack",10))*.001)),release=std::exp(-1.f/float(sr*jmax(1.f,get("Release",100))*.001));float input=kind==limiter?Decibels::decibelsToGain(get("Gain",0)):1,output=kind==compressor?Decibels::decibelsToGain(get("Gain",0)):1,mix=get("DryWet",1);for(int i=0;i<size;i++){float peak=jmax(std::abs(a.getSample(0,i)),std::abs(a.getSample(1,i)))*input;float coefficient=peak>envelope?attack:release;envelope=coefficient*envelope+(1-coefficient)*peak;float g=envelope>ceiling?std::pow(ceiling/envelope,1-1/ratio):1;for(int ch=0;ch<2;ch++){float x=a.getSample(ch,i);a.setSample(ch,i,x*(1-mix+input*g*output*mix));}}
 }else if(kind==reverb){Reverb::Parameters p;p.roomSize=jlimit(0.f,1.f,get("DecayTime",1200)/10000.f);p.damping=jlimit(0.f,1.f,get("ShelfHiGain",.7f));p.wetLevel=jlimit(0.f,1.f,get("DryWet",get("MixDirect",.5f)));p.dryLevel=1-p.wetLevel;p.width=jlimit(0.f,1.f,get("StereoSeparation",100)/100.f);p.freezeMode=get("FreezeOn",0);verb.setParameters(p);verb.processStereo(a.getWritePointer(0),a.getWritePointer(1),size);}
}
}
RackEngine::RackEngine():impl(std::make_unique<Impl>(*this)){}RackEngine::~RackEngine()=default;
String RackEngine::readADG(const File& file,String& error){error.clear();if(!file.existsAsFile()||file.getSize()>16*1024*1024){error="Archivo ausente o mayor de 16 MB";return{};}auto in=file.createInputStream();if(!in){error="No se pudo abrir el rack";return{};}auto magic=in->readShort();in->setPosition(0);std::unique_ptr<GZIPDecompressorInputStream> gz;InputStream* stream=in.get();if((uint16)magic==0x8b1f){gz=std::make_unique<GZIPDecompressorInputStream>(in.get(),false,GZIPDecompressorInputStream::gzipFormat);stream=gz.get();}MemoryOutputStream out;char block[8192];while(!stream->isExhausted()){int n=stream->read(block,8192);if(n<=0)break;if(out.getDataSize()+size_t(n)>32*1024*1024){error="XML del rack mayor de 32 MB";return{};}out.write(block,size_t(n));}auto xml=out.toString();if(xml.containsIgnoreCase("<!DOCTYPE")||xml.containsIgnoreCase("<!ENTITY")){error="Declaraciones XML externas no admitidas";return{};}if(xml.isEmpty())error="Rack vacio o comprimido no valido";return xml;}
bool RackEngine::load(const String& xml,const File& base){report.clear();macroNames.clear();approximated=blocked=0;originalXML=xml;impl=std::make_unique<Impl>(*this);impl->base=base;auto doc=parseXML(xml);
 outputDb=0;stereoWidth=1;
 if(doc){std::optional<float> level;if(doc->hasTagName("PVLSERack")){if(doc->hasAttribute("bankTrim"))level=float(doc->getDoubleAttribute("bankTrim"));}
 else if(doc->hasTagName("Ableton"))level=pvlseRack::bankTrim(xml);
 if(level){impl->bankGain=Decibels::decibelsToGain(jlimit(-48.f,65.f,*level));impl->useBankLevel=true;}}

 if(doc&&doc->hasTagName("PVLSERack")){if(auto* out=doc->getChildByName("Output")){outputDb=jlimit(-48.f,18.f,float(out->getDoubleAttribute("trimDb")));stereoWidth=jlimit(0.f,3.f,float(out->getDoubleAttribute("width",1)));}
 doc=pvlseRack::expand(*doc);if(!doc){report.add("Formato de rack o dispositivo no compatible");return false;}}
 if(!doc||!doc->hasTagName("Ableton")){report.add("No es un preset XML de Ableton");return false;}auto* preset=doc->getChildByName("GroupDevicePreset");if(!preset)preset=doc->getChildByName("AbletonDevicePreset");if(!preset){report.add("Se requiere un preset .adg o .adv compatible");return false;}report.add("Origen: "+doc->getStringAttribute("Creator"));impl->root=impl->build(preset,nullptr);auto& root=*impl->root;synth=root.isSynth;midiEffect=root.isMidi;name=root.label;for(int i=0;i<16;i++){macros[i]=root.macroValues[i];macroNames.add(str(root.xml.get(),"MacroDisplayNames."+String(i),"Macro "+String(i+1)));}selector=root.get("ChainSelector",0);report.add("Curvas macro aproximadas. El rack nativo conserva los rangos y permite recuperar variaciones.");return true;}
void RackEngine::prepare(double sr,int n){if(impl->root)impl->root->prepare(sr,n);}
void RackEngine::reset(){if(impl->root)impl->root->reset();}
void RackEngine::process(AudioBuffer<float>& a,MidiBuffer& m){if(!impl->root){a.clear();m.clear();return;}auto& root=*impl->root;root.bpm=bpm;root.beats=beats;root.seconds=seconds;root.playing=playing;for(int i=0;i<16;i++){auto p=root.controls.find("MacroControls."+String(i));if(p!=root.controls.end())p->second.value=macros[i];root.macroValues[i]=macros[i];}if(auto p=root.controls.find("ChainSelector");p!=root.controls.end())p->second.value=selector;root.process(a,m);
 if(impl->useBankLevel&&!midiEffect){for(int ch=0;ch<a.getNumChannels();++ch){float* data=a.getWritePointer(ch);
    for(int i=0;i<a.getNumSamples();++i){float x=data[i]*impl->bankGain;float mag=std::abs(x);
        data[i]=mag<=.85f?x:std::copysign(.85f+.14f*std::tanh((mag-.85f)/.14f),x);}}}
 if(!midiEffect&&(outputDb!=0||stereoWidth!=1)&&a.getNumChannels()>=2){
    float gain=Decibels::decibelsToGain(outputDb);auto* l=a.getWritePointer(0);auto* r=a.getWritePointer(1);
    for(int i=0;i<a.getNumSamples();++i){float mid=(l[i]+r[i])*.5f,side=(l[i]-r[i])*.5f*stereoWidth;l[i]=(mid+side)*gain;r[i]=(mid-side)*gain;}
 }}
String RackEngine::description()const{return "RACK / "+name+"\n"+String(approximated)+" dispositivos emulados; "+String(blocked)+" pendientes.\nLa emulacion no garantiza identidad sonora con Live.\n\n"+report.joinIntoString("\n");}
