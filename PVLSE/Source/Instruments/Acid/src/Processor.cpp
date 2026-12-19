#include "Processor.h"
#include <cstring>
#include "Editor.h"
#include "InitialPattern.h"
#include "PatternGeneration.h"
#include "AcidPhrase.h"
#include "Fm1AcidSongs.h"
#include <string_view>
using namespace juce;
const std::vector<Spec>&specs(){static const std::vector<Spec>s={
#define P(id,label,lo,hi,def,skew,integral) {#id,label,lo,hi,def,skew,integral,[](pae::Params&p,float x){p.id=decltype(p.id)(x);}},
 P(cutoff,"CUTOFF",25,16000,420,.28f,false) P(resonance,"RESONANCE",0,.98f,.63f,1,false) P(env,"ENV MOD",0,7,3.5f,1,false)
 P(decay,"DECAY",.02f,2,.22f,.4f,false) P(accent,"ACCENT",0,1,.65f,1,false) P(slide,"SLIDE",.002f,.5f,.06f,.45f,false)
 P(intensity,"INTENSITY",0,1,.2f,1,false) P(drive,"DRIVE",0,1,.18f,1,false) P(body,"BODY",0,1,0,1,false) P(output,"OUTPUT",-36,0,-9,1,false)
 P(wave,"SAW / PULSE",0,1,0,1,false) P(pulse,"PULSE WIDTH",.1f,.9f,.5f,1,false) P(retro,"DRIFT",0,1,.15f,1,false)
 P(oscB,"OSC B",0,1,0,1,false) P(tuneB,"B TUNE",-24,24,0,1,true) P(detune,"DETUNE",0,40,9,1,false)
 P(width,"WIDTH",0,1,.5f,1,false) P(voices,"UNISON",1,7,1,1,true) P(phaseReset,"PHASE RESET",0,1,0,1,true) P(model,"FILTER MODEL",0,1,0,1,true)
 P(accDecay,"ACC DECAY",.02f,1,.16f,.45f,false) P(accSweep,"ACC SWEEP",0,1,.65f,1,false) P(attack,"ATTACK",.0003f,.2f,.0008f,.3f,false) P(release,"RELEASE",.002f,.5f,.012f,.4f,false)
 P(mode,"MODE",0,2,0,1,true) P(length,"LENGTH",1,64,16,1,true) P(pattern,"PATTERN",0,15,0,1,true) P(direction,"DIRECTION",0,3,0,1,true)
 P(root,"TRANSPOSE",-24,24,0,1,true) P(rate,"RATE",0,5,2,1,true) P(quality,"QUALITY",0,3,1,1,true) P(swing,"SWING",0,.6f,0,1,false) P(gate,"GATE",.05f,.99f,.6f,1,false) P(bpm,"TEMPO",40,240,130,1,false)
 P(lowDrive,"LOW DRIVE",0,1,.2f,1,false) P(midDrive,"MID DRIVE",0,1,.3f,1,false) P(highDrive,"HIGH DRIVE",0,1,.15f,1,false) P(character,"CHARACTER",0,1,.3f,1,false)
 P(distMix,"DIST MIX",0,1,.7f,1,false) P(loCross,"LOW CROSS",50,1200,240,.4f,false) P(hiCross,"HIGH CROSS",1400,12000,2600,.5f,false)
 P(lowGain,"LOW GAIN",-18,12,0,1,false) P(midGain,"MID GAIN",-18,12,0,1,false) P(highGain,"HIGH GAIN",-18,12,0,1,false) P(autoGain,"COMPENSATE",0,1,1,1,true) P(solo,"SOLO BAND",0,3,0,1,true)
 P(delayMix,"ECHO MIX",0,.8f,.12f,1,false) P(delayTime,"ECHO TIME",0,7,3,1,true) P(delayFeedback,"FEEDBACK",0,.9f,.3f,1,false)
 P(delayLow,"ECHO LOWCUT",20,1500,180,.5f,false) P(delayHigh,"ECHO HIGHCUT",1800,18000,5600,.5f,false) P(delayWidth,"ECHO WIDTH",0,1.5f,1,1,false) P(duck,"ECHO DUCK",0,1,.1f,1,false) P(delaySync,"ECHO SYNC",0,1,1,1,true)
 P(intDrive,"INT > DRIVE",0,1,.8f,1,false) P(intRes,"INT > RESO",0,.5f,.18f,1,false) P(intEnv,"INT > ENV",0,4,1.5f,1,false) P(intChar,"INT > CHAR",0,1,.6f,1,false)
 P(genDensity,"GEN DENSITY",0,1,.82f,1,false) P(genAccent,"GEN ACCENT",0,1,.3f,1,false) P(genSlide,"GEN SLIDE",0,1,.25f,1,false) P(genScale,"GEN SCALE",0,3,0,1,true) P(genRoot,"GEN ROOT",0,11,0,1,true) P(genRange,"GEN RANGE",0,24,12,1,true)
 P(lowMono,"LOW MONO",20,300,100,.6f,false) P(reducedMotion,"REDUCE MOTION",0,1,0,1,true) P(repeatMode,"REPEAT MODE",0,1,0,1,true)
#undef P
#define L(id,field,i,label,lo,hi,def,integral) {id,label,lo,hi,def,1,integral,[](pae::Params&p,float x){p.field[i]=decltype(p.field[i]+0)(x);}},
 L("lfo1rate",lfoRate,0,"LFO 1 RATE",-2,6,2,false) L("lfo2rate",lfoRate,1,"LFO 2 RATE",-2,6,3,false)
 L("lfo1depth",lfoDepth,0,"LFO 1 DEPTH",-1,1,0,false) L("lfo2depth",lfoDepth,1,"LFO 2 DEPTH",-1,1,0,false)
 L("lfo1shape",lfoShape,0,"LFO 1 SHAPE",0,9,0,true) L("lfo2shape",lfoShape,1,"LFO 2 SHAPE",0,9,1,true)
 L("lfo1dest",lfoDest,0,"LFO 1 DEST",0,5,0,true) L("lfo2dest",lfoDest,1,"LFO 2 DEST",0,5,0,true)
 L("lfo1phase",lfoPhase,0,"LFO 1 PHASE",0,1,0,false) L("lfo2phase",lfoPhase,1,"LFO 2 PHASE",0,1,0,false)
 L("lfo1sync",lfoSync,0,"LFO 1 SYNC",0,1,1,true) L("lfo2sync",lfoSync,1,"LFO 2 SYNC",0,1,1,true)
 L("bandTypeLow",bandType,0,"LOW TYPE",0,5,0,true) L("bandTypeMid",bandType,1,"MID TYPE",0,5,0,true) L("bandTypeHigh",bandType,2,"HIGH TYPE",0,5,0,true)
 L("bandBiasLow",bandBias,0,"LOW BIAS",-1,1,0,false) L("bandBiasMid",bandBias,1,"MID BIAS",-1,1,0,false) L("bandBiasHigh",bandBias,2,"HIGH BIAS",-1,1,0,false)
 L("bandShapeLow",bandShape,0,"LOW SHAPE",0,1,.5f,false) L("bandShapeMid",bandShape,1,"MID SHAPE",0,1,.5f,false) L("bandShapeHigh",bandShape,2,"HIGH SHAPE",0,1,.5f,false)
#undef L
#define P(id,label,lo,hi,def,skew,integral) {#id,label,lo,hi,def,skew,integral,[](pae::Params&p,float x){p.id=decltype(p.id)(x);}},
 P(distBypass,"DIST BYPASS",0,1,0,1,true)
 P(scaleEnabled,"SCALE LOCK",0,1,1,1,true) P(scaleMask,"CUSTOM SCALE",0,4095,0,1,true)
 P(delayMode,"ECHO MODE",0,2,1,1,true) P(delayMod,"ECHO MOTION",0,1,0,1,false) P(delayColour,"ECHO COLOUR",0,1,0,1,false)
 P(reverbMix,"REVERB MIX",0,1,0,1,false) P(reverbDecay,"DECAY",.15f,15,2.5f,.4f,false) P(reverbSize,"SIZE",0,1,.55f,1,false)
 P(reverbPredelay,"PREDELAY",0,.25f,.02f,.5f,false) P(reverbDamping,"DAMPING",0,1,.55f,1,false) P(reverbLow,"LOWCUT",20,1500,180,.5f,false)
 P(reverbHigh,"HIGHCUT",1500,18000,8500,.5f,false) P(reverbWidth,"WIDTH",0,1.5f,1,1,false) P(reverbDuck,"DUCKING",0,1,.3f,1,false)
 P(reverbMod,"MOTION",0,1,.15f,1,false) P(reverbDiffusion,"DIFFUSION",0,1,.7f,1,false) P(reverbEarly,"EARLY",0,1,.4f,1,false)
 P(engineMode,"ENGINE",0,1,0,1,true) P(preDrive,"PRE DRIVE",0,1,.18f,1,false) P(postDrive,"POST DRIVE",0,1,.18f,1,false)
 P(feedback,"FILTER FEEDBACK",0,1,0,1,false) P(envCurve,"ENV CURVE",.4f,2.5f,1,1,false) P(slideCurve,"SLIDE CURVE",.5f,1.5f,1,1,false) P(envMemory,"ENV MEMORY",0,1,0,1,false)
 P(accentLength,"ACCENT LENGTH",0,64,0,1,true) P(slideLength,"SLIDE LENGTH",0,64,0,1,true) P(timbreLength,"TIMBRE LENGTH",0,64,0,1,true)
 P(morphEnabled,"MORPH ON",0,1,0,1,true) P(morphAmount,"MORPH A > B",0,1,0,1,false)
 P(morphNotes,"MORPH NOTES",0,1,1,1,true) P(morphAccent,"MORPH ACCENT",0,1,1,1,true) P(morphSlide,"MORPH SLIDE",0,1,1,1,true) P(morphTimbre,"MORPH TIMBRE",0,1,1,1,true)

#undef P
 };return s;}
AudioProcessorValueTreeState::ParameterLayout PeerkProcessor::layout(){AudioProcessorValueTreeState::ParameterLayout l;for(auto&s:specs()){NormalisableRange<float>r(s.lo,s.hi,s.integral?1.f:0.f,s.skew);l.add(std::make_unique<AudioParameterFloat>(ParameterID(s.id,1),s.label,r,s.def));}return l;}
PeerkProcessor::PeerkProcessor():AudioProcessor(BusesProperties().withOutput("Stereo",AudioChannelSet::stereo(),true)),state(*this,nullptr,"PeerkAcidEngine",layout()){
 for(auto&s:specs())raw.push_back(state.getRawParameterValue(s.id));for(auto&m:ccMap)m=-1;for(size_t i=0;i<specs().size();++i){if(String(specs()[i].id)=="cutoff")ccMap[74]=int(i);if(String(specs()[i].id)=="resonance")ccMap[71]=int(i);}for(int slot=0;slot<2;++slot)for(int j=0;j<morphCount;++j)sceneTimbre[slot][j]=get(morphIds[j]);for(auto&e:engines)e=std::make_unique<pae::Engine>();for(auto& slot:bank)for(auto& cell:slot)cell.gate=0;loadPreset(0);history.clear();setLatencySamples(16);
}
bool PeerkProcessor::isBusesLayoutSupported(const BusesLayout&l)const{return l.getMainOutputChannelSet()==AudioChannelSet::stereo()&&l.getMainInputChannelSet().isDisabled();}
float PeerkProcessor::get(const char*id)const{auto*v=state.getRawParameterValue(id);return v?v->load():0;}
void PeerkProcessor::set(const char*id,float v){if(auto*p=state.getParameter(id)){p->beginChangeGesture();p->setValueNotifyingHost(p->convertTo0to1(v));p->endChangeGesture();}}
pae::Params PeerkProcessor::parameters()const{pae::Params p;for(size_t i=0;i<raw.size();++i)specs()[i].apply(p,raw[i]->load());p.seed=seed.load();return p;}
pae::Pattern PeerkProcessor::pattern(int n)const{pae::Pattern p;for(int i=0;i<64;++i)p[i]=bank[pae::clamp(n,0,15)][i].get();return p;}
void PeerkProcessor::putPattern(int n,const pae::Pattern&p){for(int i=0;i<64;++i)bank[pae::clamp(n,0,15)][i].set(p[i]);}
void PeerkProcessor::captureScene(int slot){
 slot=pae::clamp(slot,0,1);snapshot();sceneValid[slot]=false;
 auto pat=pattern(int(get("pattern")));for(int i=0;i<64;++i)scenes[slot][i].set(pat[i]);
 for(int j=0;j<morphCount;++j)sceneTimbre[slot][j]=get(morphIds[j]);sceneValid[slot]=true;
 status=slot?"B captured from editable pattern":"A captured from editable pattern";
}
pae::Pattern PeerkProcessor::effectivePattern(int index)const{
 auto settings=parameters();if(!settings.morphEnabled||!sceneValid[0]||!sceneValid[1])return pattern(index);
 pae::Pattern result;float t=pae::clamp(settings.morphAmount,0.f,1.f);int mask=pae::resolvedScaleMask(settings.scaleMask,settings.genScale);
 for(int i=0;i<64;++i){auto a=scenes[0][i].get(),b=scenes[1][i].get();auto& s=result[i];s=a;
  float threshold=(pae::hash(uint32_t(i)+19403)%65534+1)/65535.f;bool chooseB=t>=threshold;
  if(settings.morphNotes&&!morphLocks[i]){s.note=int(std::lround(a.note+(b.note-a.note)*t));if(t>0&&t<1&&settings.scaleEnabled)s.note=pae::nearestScaleNote(s.note,settings.genRoot,mask);s.gate=chooseB?b.gate:a.gate;s.repeat=chooseB?b.repeat:a.repeat;s.probability=int(std::lround(a.probability+(b.probability-a.probability)*t));}
  if(settings.morphAccent)s.accent=chooseB?b.accent:a.accent;
  if(settings.morphSlide)s.slide=chooseB?b.slide:a.slide;
  if(settings.morphTimbre){auto mix=[&](float x,float y,float fallback){if(t<=0)return x;if(t>=1)return y;if(x<0&&y<0)return -1.f;if(x<0)x=fallback;if(y<0)y=fallback;return x+(y-x)*t;};s.cutoff=mix(a.cutoff,b.cutoff,settings.cutoff);s.decay=mix(a.decay,b.decay,settings.decay);s.drive=mix(a.drive,b.drive,settings.engineMode?settings.postDrive:settings.drive);}
 }
 return result;
}
pae::Params PeerkProcessor::effectiveParameters()const{
 auto p=parameters();if(!p.morphEnabled||!sceneValid[0]||!sceneValid[1]||!p.morphTimbre)return p;
 float t=pae::clamp(p.morphAmount,0.f,1.f);
 for(int j=0;j<morphCount;++j){float a=sceneTimbre[0][j],b=sceneTimbre[1][j];float v=a+(b-a)*t;
  if(j==0||j==3||j==5)v=t<=0?a:t>=1?b:std::exp(std::log(std::max(.00001f,a))*(1-t)+std::log(std::max(.00001f,b))*t);
  for(auto& spec:specs())if(std::strcmp(spec.id,morphIds[j])==0){spec.apply(p,v);break;}
 }
 return p;
}
void PeerkProcessor::bakeMorph(){
 if(!get("morphEnabled")||!sceneValid[0]||!sceneValid[1]){status="Capture A and B, then enable MORPH";return;}
 snapshot();auto pat=effectivePattern(int(get("pattern")));auto settings=effectiveParameters();putPattern(int(get("pattern")),pat);
 if(get("morphTimbre")>.5f){float values[]={settings.cutoff,settings.resonance,settings.env,settings.decay,settings.accent,settings.slide,settings.wave,settings.pulse,settings.preDrive,settings.postDrive,settings.feedback,settings.envCurve,settings.slideCurve,settings.envMemory};for(int j=0;j<morphCount;++j)set(morphIds[j],values[j]);}
 set("morphEnabled",0);status="Morph written to editable pattern / undo available";
}
static ValueTree encodeMorphStep(const pae::Step& s){ValueTree v("Step");v.setProperty("n",s.note,nullptr);if(s.scaleGenerated)v.setProperty("scaleGen",true,nullptr);v.setProperty("g",s.gate,nullptr);v.setProperty("a",s.accent,nullptr);v.setProperty("s",s.slide,nullptr);v.setProperty("r",s.repeat,nullptr);v.setProperty("p",s.probability,nullptr);v.setProperty("c",s.cutoff,nullptr);v.setProperty("d",s.decay,nullptr);v.setProperty("v",s.drive,nullptr);return v;}
static pae::Step decodeMorphStep(const ValueTree& v){pae::Step s;s.scaleGenerated=bool(v.getProperty("scaleGen",false));s.note=pae::clamp(int(v.getProperty("n",36)),0,127);s.gate=pae::clamp(int(v.getProperty("g",1)),0,2);s.accent=bool(v["a"]);s.slide=bool(v["s"]);s.repeat=pae::clamp(int(v.getProperty("r",1)),1,8);s.probability=pae::clamp(int(v.getProperty("p",100)),0,100);auto value=[&](const char*key,float lo,float hi){float x=v.getProperty(key,-1.f);return !std::isfinite(x)||x<0?-1.f:pae::clamp(x,lo,hi);};s.cutoff=value("c",25,16000);s.decay=value("d",.02f,2);s.drive=value("v",0,1);return s;}

void PeerkProcessor::auditionStep(int bankIndex,int stepIndex){
 if(auditionEnabled.load() && bankIndex>=0 && bankIndex<16 && stepIndex>=0 && stepIndex<64)
  pendingAudition.store(bankIndex*64+stepIndex);
}
void PeerkProcessor::auditionMidi(int note,int velocity){
 if(auditionEnabled.load())pendingAudition=1024+pae::clamp(note,0,127)*128+pae::clamp(velocity,1,127);
}
void PeerkProcessor::beginAuditionBlock(const pae::Params& settings,const pae::Engine& mainVoice){
 const int request=pendingAudition.exchange(-1);
 if(isNonRealtime() || !auditionEnabled.load()){
  if(auditionActive){auditionVoice.reset();auditionActive=false;auditionGateSamples=0;}
  return;
 }
 if(!auditionActive && request<0)return;
 auditionVoice.p=settings;
 auditionVoice.p.pitchBend=mainVoice.p.pitchBend;
 if(auditionVoice.os!=mainVoice.os)auditionVoice.configureVoice(mainVoice.sr,mainVoice.os);
 if(request<0)return;
 const bool rawMidi=request>=1024;
 pae::Step edited;
 if(rawMidi){edited.note=(request-1024)/128;edited.gate=1;}
 else edited=bank[request/64][request%64].get();
 if(edited.gate!=1)return;
 if(!auditionActive){
  // Start cold voices at the current patch values, including modulation phase.
  auditionVoice.smoothCutoff=mainVoice.smoothCutoff;
  auditionVoice.smoothRes=mainVoice.smoothRes;
  auditionVoice.smoothEnv=mainVoice.smoothEnv;
  auditionVoice.smoothDrive=mainVoice.smoothDrive;
  auditionVoice.smoothIntensity=mainVoice.smoothIntensity;
  auditionVoice.smoothPre=mainVoice.smoothPre;
  auditionVoice.smoothPost=mainVoice.smoothPost;
  auditionVoice.smoothFeedback=mainVoice.smoothFeedback;
 }
 auditionVoice.lfoFree[0]=mainVoice.lfoFree[0];
 auditionVoice.lfoFree[1]=mainVoice.lfoFree[1];
 auditionVoice.samples=mainVoice.samples;
 auditionVoice.current=edited;
 auditionVoice.noteOn(rawMidi?edited.note:pae::sequencePitch(settings,edited),rawMidi?float((request-1024)%128)/127.f:(edited.accent?.98f:.62f));
 auditionGateSamples=std::max(1,int(mainVoice.sr*.18));
 auditionActive=true;
}
std::array<float,2> PeerkProcessor::renderAudition(double beat){
 if(!auditionActive)return {};
 float unusedOutputMod=0;
 auto sample=auditionVoice.renderVoice(beat,unusedOutputMod);
 ++auditionVoice.samples;
 if(auditionGateSamples>0 && --auditionGateSamples==0)auditionVoice.noteOff();
 if(!auditionVoice.held && auditionVoice.amp<1e-6f){
  auditionVoice.reset();
  auditionActive=false;
 }
 return sample;
}
void PeerkProcessor::readBlockState(){
 const auto revision=globalEditRevision.load();
 if(revision&1)return;
 const auto next=effectiveParameters();
 const auto target=effectivePattern(next.pattern);
 const bool differentBank=next.pattern!=activePattern;
 const auto active=differentBank?effectivePattern(activePattern):target;
 if(globalEditRevision.load()!=revision)return;
 blockSettings=next;targetSteps=target;activeSteps=active;
 if(renderedRevision!=revision){
  startPatchTransition(*engines[quality]);
  renderedRevision=revision;
 }
}
void PeerkProcessor::startPatchTransition(pae::Engine& voice){
 // Finish the current grid step on time. A ratchet or timbre lock from the
 // previous pattern must not fire again before the next written note.
 voice.current.repeat=1;voice.current.slide=0;
 voice.current.cutoff=voice.current.decay=voice.current.drive=-1;
 if(hasRendered){transitionStart=lastOutput;blendRemaining=blendSamples;}
}
void PeerkProcessor::prepareToPlay(double sr,int){
 clipQuality=pae::clamp(int(get("quality")),0,3);clipPlayer.prepare(sr,1<<clipQuality);clipChanged=true;clipEdited=false;clipPosition=-1;
 hasRendered=false;lastOutput={};blendRemaining=0;blendSamples=std::max(2,int(std::round(sr*.004)));
 blockSettings=effectiveParameters();activePattern=blockSettings.pattern;
 targetSteps=activeSteps=effectivePattern(activePattern);renderedRevision=globalEditRevision.load();
 auditionActive=false;auditionGateSamples=0;pendingAudition.store(-1);
 auditionVoice.configureVoice(sr,1<<pae::clamp(int(get("quality")),0,3));
 auditionVoice.reset();
 for(int i=0;i<4;++i)engines[i]->prepare(sr,1<<i);quality=pae::clamp(int(get("quality")),0,3);actualQuality=quality;freeBeat=0;stackN=0;keys.fill(false);pedal=false;lastMode=-1;}
void PeerkProcessor::midi(const MidiMessage&m,pae::Engine&e,int mode){
 if(m.isPitchWheel()){bend=(m.getPitchWheelValue()-8192)/8192.f*2;e.p.pitchBend=bend;return;}
 if(m.isController()){int cc=m.getControllerNumber();int learning=midiLearn.exchange(-1);if(learning>=0&&learning<int(specs().size()))ccMap[cc]=learning;int mapped=ccMap[cc];if(mapped>=0&&mapped<int(specs().size()))state.getParameter(specs()[mapped].id)->setValue(float(m.getControllerValue())/127);
  if(cc==64){pedal=m.getControllerValue()>=64;if(!pedal){for(int i=stackN-1;i>=0;--i)if(!keys[stack[i]]){for(int j=i;j<stackN-1;++j)stack[j]=stack[j+1];--stackN;}if(stackN==0){e.noteOff();keyRunning=false;}}}
  if(cc==123||cc==120){stackN=0;keys.fill(false);pedal=false;e.noteOff();keyRunning=false;}return;}
 if(m.isNoteOn()){int n=m.getNoteNumber();for(int i=0;i<stackN;++i)if(stack[i]==n){for(int j=i;j<stackN-1;++j)stack[j]=stack[j+1];--stackN;break;}bool legato=stackN>0;stack[stackN++]=n;keys[n]=true;velocity[n]=m.getFloatVelocity();keyRunning=true;if(mode==2)e.noteOn(n,m.getFloatVelocity(),legato);}
 if(m.isNoteOff()){int n=m.getNoteNumber();keys[n]=false;if(!pedal){for(int i=0;i<stackN;++i)if(stack[i]==n){for(int j=i;j<stackN-1;++j)stack[j]=stack[j+1];--stackN;break;}}if(!stackN){if(mode==2)e.noteOff();keyRunning=false;}else if(mode==2)e.noteOn(stack[stackN-1],velocity[stack[stackN-1]],true);}
}
void PeerkProcessor::processBlock(AudioBuffer<float>&b,MidiBuffer&m){ScopedNoDenormals nd;b.clear();if(b.getNumChannels()<2)return;readBlockState();if(importedClip){processClipBlock(*importedClip,b,m);return;}auto p=blockSettings;double beat=freeBeat;bool playing=preview.load();hostTempo=p.bpm;if(auto*ph=getPlayHead()){if(auto pos=ph->getPosition()){if(auto tempo=pos->getBpm())hostTempo=*tempo;if(auto q=pos->getPpqPosition()){if(pos->getIsPlaying())beat=*q;}playing|=pos->getIsPlaying();}}
 if(preview){hostTempo=p.bpm;if(!previewWas)beat=0;}previewWas=preview.load();p.bpm=float(hostTempo);if(!playing&&quality!=p.quality){quality=pae::clamp(p.quality,0,3);engines[quality]->reset();actualQuality=quality;}
 auto&e=*engines[quality];e.p=p;e.p.pitchBend=bend;if(lastMode!=p.mode){e.noteOff();e.serial=-1;e.wasPlaying=false;e.activeStep=-1;lastMode=p.mode;}
 if(refreshSequence.exchange(false)){activePattern=p.pattern;e.serial=-1;e.wasPlaying=false;
  e.capPos=e.prevLen=e.repeatPos=0;if(p.mode!=2)e.noteOff();}
 if(activePattern!=p.pattern&&(!playing||!e.wasPlaying))activePattern=p.pattern;const auto* pat=activePattern==p.pattern?&targetSteps:&activeSteps;
 beginAuditionBlock(p,e);
 auto it=m.begin();auto end=m.end();auto*l=b.getWritePointer(0);auto*r=b.getWritePointer(1);double inc=hostTempo/(60*getSampleRate());
 for(int i=0;i<b.getNumSamples();++i){while(it!=end&&(*it).samplePosition<=i){midi((*it).getMessage(),e,p.mode);++it;}if(keyRunning&&!wasKey)keyStartBeat=beat;wasKey=keyRunning;if(p.pattern!=activePattern&&p.mode!=2){double transportBeat=p.mode==1?beat-keyStartBeat:beat;double d=pae::Engine::stepDuration(p.rate),pair=std::floor(transportBeat/(2*d));int64_t id=int64_t(pair)*2+(transportBeat-pair*2*d>=d*(1+p.swing));int span=p.direction==2?std::max(1,2*p.length-2):p.length;if(id!=e.serial&&id%span==0){activePattern=p.pattern;pat=&targetSteps;}}if(p.mode!=2)e.sequence(p.mode==1?beat-keyStartBeat:beat,p.mode==1?keyRunning:playing,*pat,p.mode==1&&stackN?stack[stackN-1]-36:0);auto v=e.tick(beat,renderAudition(beat));
  if(blendRemaining>0){
   const float t=float(blendRemaining)/float(blendSamples);
   const float outgoing=t*t*(3.f-2.f*t);
   for(int c=0;c<2;++c)v[c]=outgoing*transitionStart[c]+(1.f-outgoing)*v[c];
   --blendRemaining;
  }
  l[i]=v[0];r[i]=v[1];lastOutput=v;beat+=inc;
 }
 if(b.getNumSamples()>0)hasRendered=true;
 freeBeat=beat;step=e.activeStep;soundingPattern=activePattern;double shownBeat=p.mode==1?beat-keyStartBeat:beat;double sd=pae::Engine::stepDuration(p.rate)*(e.serial%2?1-p.swing:1+p.swing);stepPhase=e.wasPlaying?float(pae::clamp((shownBeat-e.seqStart)/sd,0.,1.)):0;level=e.meter;anger=e.anger;accentLevel=e.accentMeter;slideLevel=e.slideMeter;for(int j=0;j<3;++j)bands[j]=e.bandEnergy[j];m.clear();
}
namespace {
enum class ParameterUse { sound, phrase, session, scale, morphSwitch };
ParameterUse parameterUse(std::string_view id){
 if(id=="mode" || id=="pattern" || id=="quality" || id=="bpm" || id=="reducedMotion")
  return ParameterUse::session;
 if(id=="genScale" || id=="genRoot" || id=="scaleEnabled" || id=="scaleMask")
  return ParameterUse::scale;
 if(id=="morphEnabled")return ParameterUse::morphSwitch;
 if(id=="length" || id=="direction" || id=="rate" || id=="root" || id=="swing" || id=="gate"
    || id=="repeatMode" || id=="accentLength" || id=="slideLength" || id=="timbreLength"
    || id.substr(0,3)=="gen" || id.substr(0,5)=="morph")
  return ParameterUse::phrase;
 return ParameterUse::sound;
}
// A generated physical value must survive the VST normalised -> physical
// conversion when a preset, undo or redo restores it.
float recallableValue(const RangedAudioParameter& parameter,float value){
 const float wanted=parameter.convertTo0to1(value);
 auto roundTrip=[&](float v){return parameter.convertFrom0to1(parameter.convertTo0to1(v));};
 for(int i=0;i<16;++i){
  const float restored=roundTrip(value);
  if(restored==value)return value;
  value=restored;
 }
 // A skewed range can land on a rounding cycle. Look for an adjacent
 // representable setting rather than snapping cutoff/decay to the range limit.
 float lower=wanted,upper=wanted;
 for(int i=0;i<64;++i){
  lower=std::nextafter(lower,0.f);upper=std::nextafter(upper,1.f);
  for(auto normalised:{lower,upper}){
   const auto candidate=parameter.convertFrom0to1(normalised);
   if(roundTrip(candidate)==candidate)return candidate;
  }
 }
 return parameter.convertFrom0to1(wanted);
}
}

static pae::Pattern factoryPattern(const AcidSong& song){
 pae::Pattern data;
 for(int i=0;i<int(data.size());++i){
  auto& step=data[i];step.note=48;step.gate=0;
  if(i>=song.length)continue;
  const auto* encoded=song.steps[i];
  step.note=encoded[0];step.gate=encoded[1]&3;
  step.accent=(encoded[1]>>2)&1;step.slide=(encoded[1]>>3)&1;
 }
 return data;
}

int PeerkProcessor::factoryStepCount(int n)const{return n>=0&&n<AC_SONG_COUNT?acid_songs[n].length:0;}
int PeerkProcessor::fm1PresetCount(){return AC_SONG_COUNT;}
int PeerkProcessor::getNumPrograms(){return fm1PresetCount()+int(std::size(pae::tranceBank));}
const String PeerkProcessor::getProgramName(int n){
 if(n<0 || n>=getNumPrograms())return {};
 if(n>=fm1PresetCount())return String::fromUTF8(pae::tranceBank[n-fm1PresetCount()].title);
 return String(n+1).paddedLeft('0',2)+" / "+String::fromUTF8(acid_songs[n].label);
}
void PeerkProcessor::loadPreset(int n){
 if(n<0 || n>=getNumPrograms())return;
 if(n>=fm1PresetCount()){loadTrance(n-fm1PresetCount(),false);return;}
 if(!lockPattern && currentClip())useClip({},false);
 const auto& song=acid_songs[n];
 const auto data=factoryPattern(song);
 {
  const ScopedLock edit(getCallbackLock());
  selectedPreset=n;legacySelection=false;catalogueSelection=n;
  for(const auto& spec:specs()){
   const auto use=parameterUse(spec.id);
   if((use==ParameterUse::sound&&!lockSound) || (use==ParameterUse::phrase&&!lockPattern))
    set(spec.id,spec.def);
  }
  if(!lockSound){
   set("wave",song.wave);
   // FM1 ac_factory keeps the default filter and envelope for its initial Blade patch.
   if(n!=0){
    set("cutoff",song.cutoff);set("resonance",song.resonance/100.f);
    set("env",song.env/10.f);set("decay",song.decay/100.f);
   }
  }
  if(!lockPattern){
   set("morphEnabled",0);sceneValid[0]=false;sceneValid[1]=false;
   for(auto& stepLock:morphLocks)stepLock=false;
   putPattern(int(get("pattern")),data);
   set("length",song.length);set("rate",song.rate);
   refreshSequence=true;
  }
 }
 status=getProgramName(n);
 updateHostDisplay(ChangeDetails().withProgramChanged(true));
}

void PeerkProcessor::loadAcidSequence(int index,bool adaptToScale){
 if(index<0||index>=AC_SONG_COUNT)return;
 if(lockPattern){status="Unlock LOCK PATTERN to load an acid sequence";return;}
 snapshot();if(currentClip())useClip({});const auto& entry=acid_songs[index];auto result=factoryPattern(entry);
 const ScopedLock edit(getCallbackLock());
 if(adaptToScale){
  int root=int(get("genRoot")),mask=pae::resolvedScaleMask(int(get("scaleMask")),int(get("genScale")));
  for(int i=0;i<entry.length;++i)result[i].note=pae::nearestScaleNote(result[i].note,root,mask);
  set("scaleEnabled",1);
 }else set("scaleEnabled",0);
 putPattern(int(get("pattern")),result);set("length",float(entry.length));set("rate",float(entry.rate));
 set("root",0);set("swing",0);set("direction",0);set("morphEnabled",0);
 // Previous independent lane lengths must not alter the imported accents/slides.
 set("accentLength",0);set("slideLength",0);set("timbreLength",0);
 refreshSequence=true;status=String("Acid library / ")+String::fromUTF8(entry.label)+(adaptToScale?" / adapted to scale":" / community notes");
}
void PeerkProcessor::randomise(bool mutate){
 const int bankIndex = int(get("pattern"));
 auto data = pattern(bankIndex);
 const auto settings = parameters();
 auto random = [&](int limit) { return generatorRandom.nextInt(limit); };
 if (mutate) {
  const int mask = settings.scaleEnabled ? pae::resolvedScaleMask(settings.scaleMask, settings.genScale) : 4095;
  const auto notes = pae::scaleCandidates(settings.genRoot,settings.genRange,mask);
  for (int i=0; i<settings.length; ++i) {
   auto& step = data[i];
   if (random(4)) {
    if (settings.scaleEnabled) step.note = pae::nearestScaleNote(step.note,settings.genRoot,mask);
    continue;
   }
   step.note = notes[random(int(notes.size()))];
   step.gate = random(10000) < settings.genDensity*10000;
   step.accent = random(10000) < settings.genAccent*10000;
   step.slide = random(10000) < settings.genSlide*10000;
  }
 } else {
  const auto location = File::getSpecialLocation(File::userApplicationDataDirectory)
      .getChildFile("Peerk").getChildFile("Acid Engine").getChildFile("Phrases-v1");
  const pae::PhraseHistory historyStore(std::filesystem::u8path(location.getFullPathName().toRawUTF8()));
  const auto result = pae::generatePhrase(data,settings,random,historyStore);
  if (result != pae::GenerationResult::fresh) {
   status = result == pae::GenerationResult::unavailable ? "Cannot save phrase history" : "No new phrase / increase length, range or density options";
   return;
  }
 }
 const auto savedSound=effectiveParameters();
 snapshot();if(currentClip())useClip({});
 const ScopedLock edit(getCallbackLock());
 if(settings.morphEnabled && settings.morphTimbre && sceneValid[0] && sceneValid[1]){
  const float values[]={savedSound.cutoff,savedSound.resonance,savedSound.env,savedSound.decay,savedSound.accent,
      savedSound.slide,savedSound.wave,savedSound.pulse,savedSound.preDrive,savedSound.postDrive,savedSound.feedback,
      savedSound.envCurve,savedSound.slideCurve,savedSound.envMemory};
  for(int j=0;j<morphCount;++j)set(morphIds[j],values[j]);
 }
 set("morphEnabled",0);
 seed = uint32_t(generatorRandom.nextInt());
 putPattern(bankIndex,data);
 status = mutate ? "Pattern mutated" : "New phrase generated";
}
void PeerkProcessor::randomiseAll(bool clipAlreadyEdited){
 const auto current=parameters();
 const auto phrase=pae::makeAcidPhrase(current,pattern(current.pattern),generatorRandom);
 auto between=[&](float lo,float hi){return lo+(hi-lo)*generatorRandom.nextFloat();};
 const float colour=generatorRandom.nextFloat();
 const float edge=generatorRandom.nextFloat();
 const bool pulse=generatorRandom.nextBool();
 const float drive=.12f+.4f*edge;
 const float cutoff=160.f*std::pow(9.f,colour);
 // Start from a known acid signal path so an earlier stutter, solo band,
 // pitch LFO or per-step lock cannot bleed through from the old patch.
 const std::pair<std::string_view,float> patch[]={
  {"cutoff",cutoff},{"resonance",between(.44f,.83f)},{"env",between(2.f,4.6f)-.6f*colour},
  {"decay",between(.105f,.34f)},{"accent",between(.43f,.78f)},{"accDecay",between(.09f,.23f)},
  {"slide",between(.026f,.085f)},{"accSweep",between(.35f,.73f)},
  {"attack",between(.0009f,.0038f)},{"release",between(.009f,.034f)},
  {"wave",pulse?between(.83f,1.f):between(0.f,.15f)},{"pulse",between(.38f,.62f)},
  {"retro",between(.02f,.22f)},{"oscB",between(0.f,.14f)},{"tuneB",generatorRandom.nextBool()?0.f:-12.f},
  {"body",between(.02f,.18f)},{"model",float(generatorRandom.nextInt(2))},
  {"engineMode",float(generatorRandom.nextInt(2))},{"drive",drive},{"preDrive",drive},
  {"postDrive",drive*.75f},{"feedback",between(.015f,.16f)},{"intensity",between(.05f,.24f)},
  {"lowDrive",drive*.55f},{"midDrive",drive},{"highDrive",drive*.70f},
  {"distMix",between(.28f,.57f)},{"character",.12f+.32f*edge},
  {"lfo1depth",between(0.f,.07f)},{"lfo1rate",float(2+generatorRandom.nextInt(3))},
  {"delayMix",between(.02f,.13f)},{"delayFeedback",between(.12f,.31f)},
  {"delayTime",current.delayTime},{"duck",between(.2f,.45f)},
  {"reverbMix",between(0.f,.085f)},{"reverbDecay",between(.42f,1.35f)},
  {"gate",between(.50f,.77f)}
 };
 std::vector<std::pair<const char*,float>> changes;
 for(const auto& spec:specs()){
  const std::string_view id=spec.id;
  const bool sound=parameterUse(id)==ParameterUse::sound && id!="output";
  const bool articulation=id=="direction" || id=="root" || id=="gate" || id=="repeatMode"
      || id=="accentLength" || id=="slideLength" || id=="timbreLength" || id=="morphEnabled";
  if(!sound && !articulation)continue;
  float value=spec.def;
  for(const auto& item:patch)if(id==item.first){value=item.second;break;}
  if(get(spec.id)==value)continue;
  value=recallableValue(*state.getParameter(spec.id),value);
  if(get(spec.id)!=value)changes.emplace_back(spec.id,value);
 }
 if(!clipAlreadyEdited){snapshot();if(currentClip())useClip({});}
 // Host notifications can be slow. The audio thread continues playing its
 // previous complete patch and phrase while the editor publishes this change.
 ++globalEditRevision;
 for(const auto& change:changes)set(change.first,change.second);
 seed=uint32_t(generatorRandom.nextInt());
 if(!clipAlreadyEdited)putPattern(current.pattern,phrase);
 ++globalEditRevision;
 status="New acid phrase + sound";
}

void PeerkProcessor::randomiseDist(){snapshot();uint32_t r=pae::hash(seed.load()+17);seed=r;set("lowDrive",(r%60)/100.f);set("midDrive",((r>>7)%100)/100.f);set("highDrive",((r>>15)%80)/100.f);set("character",((r>>23)%100)/100.f);const char*types[]={"bandTypeLow","bandTypeMid","bandTypeHigh"};const char*bias[]={"bandBiasLow","bandBiasMid","bandBiasHigh"};const char*shape[]={"bandShapeLow","bandShapeMid","bandShapeHigh"};for(int i=0;i<3;++i){r=pae::hash(r+1);set(types[i],float(r%6));set(bias[i],(int((r>>8)%101)-50)/100.f);set(shape[i],((r>>16)%101)/100.f);}status="Distortion generated";}
void PeerkProcessor::getStateInformation(MemoryBlock&b){auto s=state.copyState();
 s.removeChild(s.getChildWithName("MidiClip"),nullptr);
 if(auto clip=currentClip()){
  ValueTree v("MidiClip"); v.setProperty("name",clip->name,nullptr);v.setProperty("bank",clip->bankIndex,nullptr);
  v.setProperty("smf",var(clip->original),nullptr);s.addChild(v,-1,nullptr);
 }
 s.setProperty("catalogueProgram",catalogueSelection.load(),nullptr);
 s.setProperty("schema",1,nullptr);s.setProperty("fm1Bank",!legacySelection,nullptr);s.setProperty("auditionEnabled",auditionEnabled.load(),nullptr);s.setProperty("seed",int64(seed.load()),nullptr);s.setProperty("preset",selectedPreset,nullptr);s.setProperty("lockSound",lockSound,nullptr);s.setProperty("lockPattern",lockPattern,nullptr);ValueTree banks("Patterns");for(int k=0;k<16;++k){ValueTree pat("Pattern");for(int i=0;i<64;++i){auto st=bank[k][i].get();ValueTree v("Step");v.setProperty("n",st.note,nullptr);if(st.scaleGenerated)v.setProperty("scaleGen",true,nullptr);v.setProperty("g",st.gate,nullptr);v.setProperty("a",st.accent,nullptr);v.setProperty("s",st.slide,nullptr);v.setProperty("r",st.repeat,nullptr);v.setProperty("p",st.probability,nullptr);v.setProperty("c",st.cutoff,nullptr);v.setProperty("d",st.decay,nullptr);v.setProperty("v",st.drive,nullptr);pat.addChild(v,-1,nullptr);}banks.addChild(pat,-1,nullptr);}s.removeChild(s.getChildWithName("Patterns"),nullptr);s.addChild(banks,-1,nullptr);ValueTree map("MidiMap");for(int i=0;i<128;++i)if(ccMap[i]>=0)map.setProperty("cc"+String(i),ccMap[i].load(),nullptr);s.removeChild(s.getChildWithName("MidiMap"),nullptr);s.addChild(map,-1,nullptr);ValueTree evolution("Evolution");for(int slot=0;slot<2;++slot){ValueTree scene("Scene");scene.setProperty("valid",sceneValid[slot].load(),nullptr);for(int j=0;j<morphCount;++j)scene.setProperty(morphIds[j],sceneTimbre[slot][j].load(),nullptr);for(int i=0;i<64;++i)scene.addChild(encodeMorphStep(scenes[slot][i].get()),-1,nullptr);evolution.addChild(scene,-1,nullptr);}for(int i=0;i<64;++i)evolution.setProperty("lock"+String(i),morphLocks[i].load(),nullptr);s.removeChild(s.getChildWithName("Evolution"),nullptr);s.addChild(evolution,-1,nullptr);MemoryOutputStream out(b,false);s.writeToStream(out);}
void PeerkProcessor::setStateInformation(const void*d,int size){if(size<=0||size>pae::MidiClip::maxBytes+4*1024*1024)return;auto s=ValueTree::readFromData(d,size);if(!s.isValid()||s.getType()!=Identifier("PeerkAcidEngine")||int(s.getProperty("schema",1))!=1)return;
 std::shared_ptr<pae::MidiClip> restored;
 if(auto v=s.getChildWithName("MidiClip");v.isValid()){
  auto bytes=v.getProperty("smf");if(!bytes.isBinaryData())return;
  auto* raw=bytes.getBinaryData();String error;
  int index=int(v.getProperty("bank",-1));if(index<0||index>=int(std::size(pae::tranceBank)))index=-1;
  restored=pae::MidiClip::read(raw->getData(),raw->getSize(),v["name"].toString(),error,index);
  if(!restored)return;
  s.removeChild(v,nullptr);
 }
 const int clipSelection=restored?(restored->bankIndex<0?-1:fm1PresetCount()+restored->bankIndex):-1;
 const bool hasClip=bool(restored);
 if(restored||currentClip())useClip(std::move(restored),false);
 auditionEnabled=bool(s.getProperty("auditionEnabled",true));pendingAudition.store(-1);seed=uint32_t(int64(s.getProperty("seed",303)));legacySelection=!bool(s.getProperty("fm1Bank",false));selectedPreset=pae::clamp(int(s.getProperty("preset",0)),0,legacySelection?23:AC_SONG_COUNT-1);lockSound=s.getProperty("lockSound",false);lockPattern=s.getProperty("lockPattern",false);auto banks=s.getChildWithName("Patterns");for(int k=0;k<std::min(16,banks.getNumChildren());++k){auto pat=banks.getChild(k);for(int i=0;i<std::min(64,pat.getNumChildren());++i){auto v=pat.getChild(i);pae::Step st;st.scaleGenerated=bool(v.getProperty("scaleGen",false));st.note=pae::clamp(int(v["n"]),0,127);st.gate=pae::clamp(int(v["g"]),0,2);st.accent=bool(v["a"]);st.slide=bool(v["s"]);st.repeat=pae::clamp(int(v["r"]),1,8);st.probability=pae::clamp(int(v["p"]),0,100);st.cutoff=float(v["c"]);st.decay=float(v["d"]);st.drive=float(v["v"]);if(!std::isfinite(st.cutoff)||st.cutoff<0)st.cutoff=-1;else st.cutoff=pae::clamp(st.cutoff,25.f,16000.f);if(!std::isfinite(st.decay)||st.decay<0)st.decay=-1;else st.decay=pae::clamp(st.decay,.02f,2.f);if(!std::isfinite(st.drive)||st.drive<0)st.drive=-1;else st.drive=pae::clamp(st.drive,0.f,1.f);bank[k][i].set(st);}}auto map=s.getChildWithName("MidiMap");for(int i=0;i<128;++i)ccMap[i]=pae::clamp(int(map.getProperty("cc"+String(i),-1)),-1,int(specs().size())-1);for(auto&sp:specs()){bool found=false;for(auto child:s)if(child["id"].toString()==sp.id){found=true;break;}if(!found){ValueTree v("PARAM");v.setProperty("id",sp.id,nullptr);v.setProperty("value",sp.def,nullptr);s.addChild(v,-1,nullptr);}}auto evolution=s.getChildWithName("Evolution");for(int slot=0;slot<2;++slot){sceneValid[slot]=false;auto scene=evolution.getChild(slot);for(int i=0;i<64;++i)scenes[slot][i].set(decodeMorphStep(scene.getChild(i)));for(int j=0;j<morphCount;++j){float x=scene.getProperty(morphIds[j],0.f);for(auto&sp:specs())if(std::strcmp(sp.id,morphIds[j])==0){x=std::isfinite(x)?pae::clamp(x,sp.lo,sp.hi):sp.def;break;}sceneTimbre[slot][j]=x;}sceneValid[slot]=bool(scene.getProperty("valid",false))&&scene.getNumChildren()==64;}for(int i=0;i<64;++i)morphLocks[i]=bool(evolution.getProperty("lock"+String(i),false));state.replaceState(s);
 const int saved=int(s.getProperty("catalogueProgram",hasClip?clipSelection:selectedPreset));
 // With LOCK PATTERN a different FM1 sound can be selected over the active clip.
 const bool lockedFm1=hasClip && saved==selectedPreset;
 catalogueSelection=hasClip && !lockedFm1?clipSelection:selectedPreset;
 updateHostDisplay(ChangeDetails().withProgramChanged(true));
}
void PeerkProcessor::snapshot(){MemoryBlock b;getStateInformation(b);history.push_back(std::move(b));if(history.size()>32)history.erase(history.begin());future.clear();}
void PeerkProcessor::undo(){if(history.empty())return;MemoryBlock b;getStateInformation(b);future.push_back(std::move(b));auto old=std::move(history.back());history.pop_back();setStateInformation(old.getData(),int(old.getSize()));status="Undo";}
void PeerkProcessor::redo(){if(future.empty())return;MemoryBlock b;getStateInformation(b);history.push_back(std::move(b));auto old=std::move(future.back());future.pop_back();setStateInformation(old.getData(),int(old.getSize()));status="Redo";}
bool PeerkProcessor::savePreset(const File&f){MemoryBlock b;getStateInformation(b);return f.replaceWithData(b.getData(),b.getSize());}
bool PeerkProcessor::readPreset(const File&f){MemoryBlock b;if(!f.loadFileAsData(b))return false;auto v=ValueTree::readFromData(b.getData(),b.getSize());if(!v.isValid()||v.getType()!=Identifier("PeerkAcidEngine"))return false;snapshot();setStateInformation(b.getData(),int(b.getSize()));return true;}
String PeerkProcessor::exportMidi(const File&f){
 if(auto clip=currentClip())return f.replaceWithData(clip->original.getData(),clip->original.getSize())?"MIDI clip exported":"MIDI export failed";
 auto p=effectiveParameters();auto pat=effectivePattern(p.pattern);auto source=pat;for(int i=0;i<p.length;++i){if(p.accentLength>0)pat[i].accent=source[i%p.accentLength].accent;if(p.slideLength>0)pat[i].slide=source[i%p.slideLength].slide;}MidiMessageSequence seq;seq.addEvent(MidiMessage::tempoMetaEvent(int(60000000/p.bpm)));
 double d=960*pae::Engine::stepDuration(p.rate);
 auto startAt=[&](int i){return i*d+(i%2?d*p.swing:0);};
 for(int i=0;i<p.length;++i){auto&s=pat[i];if(s.gate!=1)continue;
  double start=startAt(i),dur=startAt(i+1)-start;int repeats=p.repeatMode?1:s.repeat;
  int end=i+1;while(end<p.length&&pat[end].gate==2)++end;
  for(int j=0;j<repeats;++j){int note=pae::sequencePitch(p,s);auto on=MidiMessage::noteOn(1,note,uint8(s.accent?124:80));on.setTimeStamp(start+j*dur/repeats);seq.addEvent(on);
   double finish=start+(j+(s.slide?1.03:p.gate))*dur/repeats;
   if(j==repeats-1&&end>i+1)finish=startAt(end);
   auto off=MidiMessage::noteOff(1,note);off.setTimeStamp(finish);seq.addEvent(off);
  }
 }
 auto end=MidiMessage::endOfTrack();end.setTimeStamp(p.length*d);seq.addEvent(end);seq.updateMatchedPairs();MidiFile mf;mf.setTicksPerQuarterNote(960);mf.addTrack(seq);
 auto out=f.createOutputStream();if(!out)return "Cannot create MIDI";out->setPosition(0);out->truncate();return mf.writeTo(*out)?"MIDI exported":"MIDI export failed";
}
std::shared_ptr<const pae::MidiClip> PeerkProcessor::currentClip()const{
 const ScopedLock lock(getCallbackLock());return importedClip;
}
void PeerkProcessor::useClip(std::shared_ptr<const pae::MidiClip> clip,bool notify){
 std::shared_ptr<const pae::MidiClip> old;
 {
  const ScopedLock lock(getCallbackLock());
  old=std::move(importedClip);importedClip=std::move(clip);pendingAudition=-1;
  clipChanged=true;clipEdited=false;clipPosition=-1;
  if(!importedClip&&old)refreshSequence=true;
  catalogueSelection=importedClip?(importedClip->bankIndex<0?-1:fm1PresetCount()+importedClip->bankIndex):selectedPreset;
 }
 if(notify)updateHostDisplay(ChangeDetails().withProgramChanged(true));
}
std::shared_ptr<const pae::MidiClip> PeerkProcessor::editClip(const std::shared_ptr<const pae::MidiClip>& source,
       const std::vector<pae::ClipChange>& edits,int64_t length){
 if(!source || currentClip()!=source)return {};
 String error;auto revised=source->edited(edits,length,error);
 if(!revised){status=error;return {};}
 snapshot();
 {
  const ScopedLock lock(getCallbackLock());
  if(source!=importedClip)return {};
  importedClip=revised;clipEdited=true;
 }
 status=revised->name+" / edited";updateHostDisplay(ChangeDetails().withNonParameterStateChanged(true));return revised;
}
void PeerkProcessor::leaveClip(){
 if(currentClip()){snapshot();useClip({});status="Step sequencer";}
}
String PeerkProcessor::loadClip(const void* data,size_t n,const String& name,int index,bool recordUndo){
 String error;auto clip=pae::MidiClip::read(data,n,name,error,index);
 if(!clip)return status=error;
 if(recordUndo)snapshot();
 useClip(clip);
 return status=clip->name+" / "+String(clip->notes.size())+" notes";
}
void PeerkProcessor::loadTrance(int index,bool recordUndo){
 if(index<0||index>=int(std::size(pae::tranceBank)))return;
 auto& entry=pae::tranceBank[index];
 loadClip(entry.bytes,size_t(entry.size),String::fromUTF8(entry.title),index,recordUndo);
}
String PeerkProcessor::importMidi(const File& file){
 if(file.getSize()>pae::MidiClip::maxBytes)return status="MIDI file exceeds 4 MiB";
 MemoryBlock raw;
 if(!file.loadFileAsData(raw))return status="Cannot open MIDI";
 return loadClip(raw.getData(),raw.getSize(),file.getFileNameWithoutExtension(),-1);
}
namespace {
double wrapBeat(double beat,double length){
 double pos=std::fmod(beat,length);return pos<0?pos+length:pos;
}
template<class Audition> void renderClipFrames(const pae::MidiClip& clip,pae::ClipPlayer& player,pae::Engine& fx,AudioBuffer<float>& buffer,
                      int samples,double& beat,bool running,double tempo,bool originalTempo,Audition audition){
 const double span=clip.beats();double local=wrapBeat(beat,span);
 auto* l=buffer.getWritePointer(0);auto* r=buffer.getWritePointer(1);
 const float smoothing=float(1-std::exp(-1/(fx.sr*.004)));
 for(int i=0;i<samples;++i){
  const double tick=local*clip.ppq;
  double bpm=originalTempo && !clip.tempos.empty()?clip.bpmAt(tick,120.):tempo;
  fx.p.bpm=float(bpm);
  auto dry=player.render(clip,tick,beat,running);auto preview=audition(beat);dry[0]+=preview[0];dry[1]+=preview[1];
  fx.smoothOutput+=smoothing*(pae::db(fx.p.output)-fx.smoothOutput);
  float outputMod=0;
  for(int lfo=0;lfo<2;++lfo)if(fx.p.lfoDest[lfo]==3 && fx.p.lfoDepth[lfo]!=0)
   outputMod+=fx.p.lfoDepth[lfo]*fx.lfo(lfo,beat);
  auto frame=fx.processEffects(dry,outputMod);l[i]=frame[0];r[i]=frame[1];
  if(running){const double delta=bpm/(60.*fx.sr);beat+=delta;local+=delta;if(local>=span)local=wrapBeat(local,span);}
 }
}
}
void PeerkProcessor::processClipBlock(const pae::MidiClip& clip,AudioBuffer<float>& audio,MidiBuffer& midiBuffer){
 auto p=blockSettings;double bpm=p.bpm,beat=freeBeat;bool hostRunning=false,hasHostBeat=false;
 if(auto* ph=getPlayHead())if(auto pos=ph->getPosition()){
  hostRunning=pos->getIsPlaying();if(auto t=pos->getBpm())bpm=*t;
  if(hostRunning)if(auto q=pos->getPpqPosition()){beat=*q;hasHostBeat=true;}
 }
 const bool local=preview.load()&&!hostRunning,running=local||hostRunning;
 const bool changed=clipChanged.exchange(false);
 if((local&&(!previewWas||changed))||(!local&&!hostRunning))beat=0;
 const bool jump=hasHostBeat && std::abs(beat-freeBeat)>std::max(.000001,2*bpm/(60*getSampleRate()));
 previewWas=local;
 if(!running&&quality!=p.quality){quality=pae::clamp(p.quality,0,3);engines[quality]->reset();actualQuality=quality;}
 if(clipQuality!=quality){clipPlayer.prepare(getSampleRate(),1<<quality);clipQuality=quality;}
 auto& fx=*engines[quality];fx.p=p;
 if(changed){stackN=0;keys.fill(false);keyRunning=wasKey=pedal=false;fx.noteOff();fx.amp=0;fx.wasPlaying=false;fx.serial=-1;auditionVoice.reset();auditionActive=false;auditionGateSamples=0;}
 if(clipEdited&&running&&hasRendered){transitionStart=lastOutput;blendRemaining=blendSamples;}
 const bool edited=clipEdited;clipEdited=false;
 beginAuditionBlock(p,fx);clipPlayer.begin(&clip,p,changed||jump||edited);
 renderClipFrames(clip,clipPlayer,fx,audio,audio.getNumSamples(),beat,running,local?p.bpm:bpm,local,[this](double b){return renderAudition(b);});
 // A live edit restarts the MIDI voice chase at the current tick. Smooth the handoff
 // using the same four-millisecond transition as the pattern engine.
 for(int i=0;i<audio.getNumSamples()&&blendRemaining>0;++i){
  const float t=float(blendRemaining--)/blendSamples,old=t*t*(3.f-2.f*t);
  for(int ch=0;ch<2;++ch)audio.setSample(ch,i,old*transitionStart[ch]+(1.f-old)*audio.getSample(ch,i));
 }
 if(audio.getNumSamples()>0){
  for(int ch=0;ch<2;++ch)lastOutput[ch]=audio.getSample(ch,audio.getNumSamples()-1);
  hasRendered=true;
 }
 freeBeat=beat;clipPosition=running?wrapBeat(beat,clip.beats()):-1.;step=-1;stepPhase=0;
 level=fx.meter;midiBuffer.clear();
}
String PeerkProcessor::exportClipWav(const pae::MidiClip& clip,const File& f,int cycles){
 auto p=effectiveParameters();constexpr int sr=48000;
 pae::ClipPlayer player;player.prepare(sr,1<<p.quality);player.begin(&clip,p);
 pae::Engine fx;fx.prepare(sr,1<<p.quality);fx.p=p;
 auto out=f.createOutputStream();if(!out)return "Cannot create WAV";
 const auto total=int64_t(std::ceil(clip.seconds(p.bpm)*cycles*sr));
 const auto tail=int64_t(std::ceil(std::max(3.f,p.reverbMix>0?p.reverbDecay*1.25f:3.f)*sr));
 if(total+tail>int64_t(0xfffffff0)/6)return "Clip exceeds WAV file size limit";
 out->setPosition(0);out->truncate();
 WavAudioFormat wav;std::unique_ptr<AudioFormatWriter> writer(wav.createWriterFor(out.release(),sr,2,24,{},0));
 if(!writer)return "Cannot create WAV writer";
 AudioBuffer<float> block(2,512);double beat=0;
 for(int64_t pos=0;pos<total+tail;){
  bool running=pos<total;int n=int(std::min<int64_t>(512,(running?total:total+tail)-pos));
  renderClipFrames(clip,player,fx,block,n,beat,running,p.bpm,true,[](double){return std::array<float,2>{};});
  if(!writer->writeFromAudioSampleBuffer(block,0,n))return "WAV write failed";
  pos+=n;
 }
 return "MIDI clip exported / 48 kHz / 24-bit / "+String(cycles)+" cycles + tail";
}
String PeerkProcessor::exportWav(const File&f,int cycles){if(auto clip=currentClip())return exportClipWav(*clip,f,cycles);auto p=effectiveParameters();p.mode=0;auto pat=effectivePattern(p.pattern);pae::Engine e;e.prepare(48000,1<<p.quality);e.p=p;double beats=p.length*pae::Engine::stepDuration(p.rate)*cycles;int total=int((beats*60/p.bpm+std::max(3.f,p.reverbMix>0?p.reverbDecay*1.25f:3.f))*48000);auto out=f.createOutputStream();if(!out)return "Cannot create WAV";out->setPosition(0);out->truncate();WavAudioFormat wav;std::unique_ptr<AudioFormatWriter>w(wav.createWriterFor(out.release(),48000,2,24,{},0));if(!w)return "WAV writer failed";AudioBuffer<float>b(2,512);for(int pos=0;pos<total;pos+=512){int n=std::min(512,total-pos);for(int i=0;i<n;++i){double beat=double(pos+i)*p.bpm/(60*48000);e.sequence(beat,beat<beats,pat);auto v=e.tick(beat);b.setSample(0,i,v[0]);b.setSample(1,i,v[1]);}if(!w->writeFromAudioSampleBuffer(b,0,n))return "WAV write failed";}return "WAV exported / 48 kHz / 24-bit / "+String(cycles)+" cycles + tail";}
AudioProcessorEditor*PeerkProcessor::createEditor(){return new PeerkEditor(*this);}
AudioProcessor*JUCE_CALLTYPE createPluginFilter(){return new PeerkProcessor();}
