#include "Processor.h"
#include "Editor.h"
#include "LibraryDiscovery.h"
using namespace juce;
AudioProcessorValueTreeState::ParameterLayout WaveProcessor::layout(){
    AudioProcessorValueTreeState::ParameterLayout l;
    for(const auto& s:wave::specs())l.add(std::make_unique<AudioParameterFloat>(ParameterID{s.id,1},s.name,NormalisableRange<float>(s.lo,s.hi,s.step,s.skew),s.def,AudioParameterFloatAttributes().withLabel(s.unit)));
    return l;
}
WaveProcessor::WaveProcessor():AudioProcessor(BusesProperties().withOutput("Output",AudioChannelSet::stereo(),true)),state(*this,nullptr,"PEERK_WAVE",layout()){
    for(int i=0;i<wave::Count;i++){raw[i]=state.getRawParameterValue(wave::specs()[i].id);params[i]=state.getParameter(wave::specs()[i].id);}
    for(auto& s:scope)s.store(0);for(auto& m:motion)m.store(0);
    auto saved=JSON::parse(File::getSpecialLocation(File::userApplicationDataDirectory).getChildFile("PeerkWAVE/libraries.json"));if(saved.isArray())for(auto& path:*saved.getArray())if(path.isString()&&libraryRoots.size()<16384)libraryRoots.addIfNotAlreadyThere(path.toString());
    for(auto& path:wave::discoveredLibraryRoots())libraryRoots.addIfNotAlreadyThere(path);
    auto included=File::getSpecialLocation(File::commonApplicationDataDirectory).getChildFile("PeerkWAVE/Banks");if(included.isDirectory())libraryRoots.addIfNotAlreadyThere(included.getFullPathName());
}
void WaveProcessor::prepareToPlay(double rate,int size){
    wave::Values v;for(int i=0;i<wave::Count;i++)v[i]=value(i);engine.set(v,tempo);engine.prepare(rate);hybrid->set(v,tempo,getImportedAssets().get());hybrid->prepare(rate);reverb.setSampleRate(rate);reverb.reset();stereo.setSize(2,std::max(size,4096));displayRate.store(rate);capture=0;decimate=0;scopeWrite.store(0);active.store(0);peak.store(0);for(auto& m:motion)m.store(0);for(auto& s:scope)s.store(0);keyboard.reset();
}
void WaveProcessor::setLibraryRoots(const StringArray& paths){StringArray accepted;for(auto& path:paths)if(File::isAbsolutePath(path)&&accepted.size()<16384)accepted.addIfNotAlreadyThere(path);{const ScopedLock lock(libraryLock);libraryRoots=accepted;}Array<var> list;for(auto& path:accepted)list.add(path);auto file=File::getSpecialLocation(File::userApplicationDataDirectory).getChildFile("PeerkWAVE/libraries.json");if(file.getParentDirectory().createDirectory().wasOk())file.replaceWithText(JSON::toString(var(list)));}
void WaveProcessor::setValue(int i,float v,bool gesture){auto* p=params[i];if(gesture)p->beginChangeGesture();p->setValueNotifyingHost(p->convertTo0to1(v));if(gesture)p->endChangeGesture();}
void WaveProcessor::setCurrentProgram(int n){n=jlimit(0,11,n);auto p=wave::preset(n);for(int i=0;i<wave::Count;i++)if(i!=wave::Hue&&i!=wave::Gradient)setValue(i,p[i],false);program.store(n);importedActive.store(false);}
void WaveProcessor::installAssets(std::shared_ptr<const wave::ImportAssets> assets){
    auto old=std::atomic_exchange(&importedAssets,std::move(assets));if(old)retiredAssets.push_back(std::move(old));
    // Keep retired resources alive while any audio/UI snapshot still references them.
    retiredAssets.erase(std::remove_if(retiredAssets.begin(),retiredAssets.end(),[](const auto& a){return a.use_count()==1;}),retiredAssets.end());
}
void WaveProcessor::applyImport(const wave::ImportResult& result){if(!result.playable())return;
    auto next=std::make_unique<wave::HybridEngine>();next->set(result.values,tempo,result.assets.get());next->prepare(getSampleRate()>0?getSampleRate():48000);
    const ScopedLock lock(getCallbackLock());hybrid=std::move(next);installAssets(result.assets);for(int i=0;i<wave::Count;i++)if(i!=wave::Hue&&i!=wave::Gradient)setValue(i,result.values[i],false);panic.store(true);importedActive.store(true);
}
void WaveProcessor::editHybrid(const std::function<void(wave::HybridPatch&)>& edit,bool rebuild){auto old=getImportedAssets();auto next=old?std::make_shared<wave::ImportAssets>(*old):std::make_shared<wave::ImportAssets>();auto h=old&&old->hybrid?std::make_shared<wave::HybridPatch>(*old->hybrid):std::make_shared<wave::HybridPatch>();edit(*h);next->hybrid=h;if(rebuild){setHybridPatch(next);return;}const ScopedLock lock(getCallbackLock());installAssets(next);setValue(wave::HybridOn,1);}
void WaveProcessor::setHybridPatch(std::shared_ptr<const wave::ImportAssets> assets){wave::Values v;for(int i=0;i<wave::Count;i++)v[i]=value(i);v[wave::HybridOn]=1;auto next=std::make_unique<wave::HybridEngine>();next->set(v,tempo,assets.get());next->prepare(getSampleRate()>0?getSampleRate():48000);const ScopedLock lock(getCallbackLock());hybrid=std::move(next);installAssets(std::move(assets));setValue(wave::HybridOn,1);panic.store(true);}
void WaveProcessor::processBlock(AudioBuffer<float>& buffer,MidiBuffer& midi){
    const ScopedLock callbackLock(getCallbackLock());ScopedNoDenormals noDenormals;buffer.clear();int n=buffer.getNumSamples();if(!n)return;
    auto assets=getImportedAssets();engine.imported=assets.get();
    hybrid->hostPositionValid=false;if(auto* ph=getPlayHead())if(auto pos=ph->getPosition()){if(auto b=pos->getBpm())if(*b>0)tempo=*b;if(auto beat=pos->getPpqPosition()){hybrid->hostBeat=*beat;hybrid->hostPositionValid=true;hybrid->transportPlaying=pos->getIsPlaying();}}
    wave::Values values;for(int i=0;i<wave::Count;i++)values[i]=value(i);engine.set(values,tempo);bool extended=values[wave::HybridOn]>.5f;hybrid->set(values,tempo,assets.get());
    keyboard.processNextMidiBuffer(midi,0,n,true);
    if(panic.exchange(false)){engine.reset();hybrid->reset();reverb.reset();keyboard.reset();}
    auto* L=buffer.getWritePointer(0);auto* R=buffer.getNumChannels()>1?buffer.getWritePointer(1):nullptr;
    auto render=[&](int from,int to){for(int s=from;s<to;s++){float l,r;if(extended)hybrid->tick(l,r);else engine.tick(l,r);L[s]=R?l:(l+r)*.70710678f;if(R)R[s]=r;}};
    int from=0;
    for(const auto metadata:midi){int at=jlimit(0,n,metadata.samplePosition);render(from,at);from=at;auto m=metadata.getMessage();int ch=m.getChannel();
        if(m.isNoteOn()){if(extended)hybrid->noteOn(ch,m.getNoteNumber(),m.getFloatVelocity());else engine.noteOn(ch,m.getNoteNumber(),m.getFloatVelocity());}
        else if(m.isNoteOff()){if(extended)hybrid->noteOff(ch,m.getNoteNumber(),m.getFloatVelocity());else engine.noteOff(ch,m.getNoteNumber());}
        else if(m.isPitchWheel()){engine.wheel[ch-1]=(m.getPitchWheelValue()-8192)/8192.f;hybrid->wheel[ch-1]=engine.wheel[ch-1];}
        else if(m.isSustainPedalOn()||m.isSustainPedalOff()){engine.pedal(ch,m.isSustainPedalOn());hybrid->sustain(ch,m.isSustainPedalOn());}
        else if(m.isAllSoundOff()){engine.reset();hybrid->reset();reverb.reset();}
        else if(m.isAllNotesOff()){engine.allNotesOff(ch);hybrid->allNotesOff(ch);}
        else if(m.isController()&&m.getControllerNumber()==1)hybrid->modwheel[ch-1]=m.getControllerValue()/127.f;
        else if(m.isController()&&m.getControllerNumber()>=14&&m.getControllerNumber()<=21){int id=wave::MacroBase+m.getControllerNumber()-14;float amount=m.getControllerValue()/127.f;setValue(id,amount,false);hybrid->values[id]=amount;}
        else if(m.isController()&&m.getControllerNumber()==74)hybrid->timbre[ch-1]=m.getControllerValue()/127.f;
        else if(m.isChannelPressure())hybrid->pressure[ch-1]=m.getChannelPressureValue()/127.f;
        else if(m.isAftertouch()){for(auto& v:hybrid->voices)if(v.ch==ch&&v.note==m.getNoteNumber())v.polyPressure=m.getAfterTouchValue()/127.f;}
        else if(m.isController()&&m.getControllerNumber()==121){engine.pedal(ch,false);engine.wheel[ch-1]=0;hybrid->wheel[ch-1]=hybrid->modwheel[ch-1]=hybrid->pressure[ch-1]=0;hybrid->sustain(ch,false);}
    }render(from,n);midi.clear();
    Reverb::Parameters rp;rp.roomSize=values[wave::ReverbSize];rp.damping=.5f;rp.wetLevel=values[wave::ReverbMix]*.4f;rp.dryLevel=1;rp.width=1;rp.freezeMode=0;reverb.setParameters(rp);
    if(!extended){if(R)reverb.processStereo(L,R,n);else reverb.processMono(L,n);}
    float pk=0;
    auto protect=[](float x){if(!std::isfinite(x))return 0.f;float a=std::abs(x);if(a>.9f)return std::copysign(.9f+.1f*std::tanh((a-.9f)*10),x);return x;};
    for(int s=0;s<n;s++){L[s]=protect(L[s]);if(R)R[s]=protect(R[s]);pk=std::max(pk,std::max(std::abs(L[s]),R?std::abs(R[s]):0.f));
        {scope[capture&1023].store(R?(L[s]+R[s])*.5f:L[s],std::memory_order_relaxed);++capture;}}
    scopeWrite.store(capture,std::memory_order_release);peak.store(pk);active.store(extended?hybrid->activeCount():engine.activeCount());
    for(int i=0;i<16;i++){if(extended){const auto& v=hybrid->voices[i];motion[i].store(v.active?v.drift*v.env[1].value:0);}else{const auto& v=engine.voices[i];motion[i].store(v.active?v.drift*v.flight.value:0);}}
}
void WaveProcessor::getStateInformation(MemoryBlock& data){auto v=state.copyState();{auto c=getBrowserContext();v.setProperty("browserLibrary",c.library,nullptr);v.setProperty("browserBank",c.bank,nullptr);v.setProperty("browserQuery",c.query,nullptr);v.setProperty("browserFormat",c.format,nullptr);v.setProperty("browserFile",c.file,nullptr);}v.setProperty("program",program.load(),nullptr);{Array<var> roots;for(auto& root:getLibraryRoots())roots.add(root);v.setProperty("libraryRoots",JSON::toString(var(roots)),nullptr);}v.setProperty("imported",importedActive.load(),nullptr);v.setProperty("serumTablesRoot",tablesRoot.getFullPathName(),nullptr);v.removeChild(v.getChildWithName("IMPORT"),nullptr);
    if(auto a=getImportedAssets()){ValueTree imp("IMPORT");imp.setProperty("name",String(a->name),nullptr);imp.setProperty("report",String(a->report),nullptr);for(int i=0;i<4;i++)if(auto t=a->tables[i]){ValueTree node("TABLE");node.setProperty("osc",i,nullptr);node.setProperty("name",String(t->name),nullptr);node.setProperty("frameSize",wave::UserTable::size,nullptr);MemoryBlock bytes(t->base.data(),t->base.size()*sizeof(float));node.setProperty("data",bytes.toBase64Encoding(),nullptr);imp.addChild(node,-1,nullptr);}v.addChild(imp,-1,nullptr);}
    v.removeChild(v.getChildWithName("HYBRID"),nullptr);if(auto a=getImportedAssets())if(a->hybrid)v.addChild(saveHybrid(*a->hybrid),-1,nullptr);auto xml=v.createXml();copyXmlToBinary(*xml,data);
}
void WaveProcessor::setStateInformation(const void* data,int size){if(size<0||size>192*1024*1024)return;
    if(auto xml=getXmlFromBinary(data,size))if(xml->hasTagName(state.state.getType())){auto v=ValueTree::fromXml(*xml);if(!v.isValid())return;
        std::shared_ptr<wave::ImportAssets> assets;auto imp=v.getChildWithName("IMPORT");try{if(imp.isValid()){assets=std::make_shared<wave::ImportAssets>();assets->name=imp.getProperty("name").toString().toStdString();assets->report=imp.getProperty("report").toString().toStdString();if(imp.getNumChildren()>4)return;for(auto node:imp){int o=node.getProperty("osc",-1);if(o<0||o>3||assets->tables[o])return;MemoryBlock bytes;auto encoded=node.getProperty("data").toString();if(encoded.length()>3000000||!bytes.fromBase64Encoding(encoded)||bytes.getSize()==0||bytes.getSize()>256*2048*4||bytes.getSize()%(1024*4))return;std::vector<float> samples(bytes.getSize()/4);std::memcpy(samples.data(),bytes.getData(),bytes.getSize());assets->tables[o]=std::make_shared<wave::UserTable>(node.getProperty("name").toString().toStdString(),samples,(int)node.getProperty("frameSize",1024));}}if(v.getChildWithName("HYBRID").isValid()){if(!assets)assets=std::make_shared<wave::ImportAssets>();assets->hybrid=restoreHybrid(v.getChildWithName("HYBRID"));}}catch(...){return;}
        wave::Values loaded=wave::defaults();for(auto n:v){auto id=n.getProperty("id").toString();for(int i=0;i<wave::Count;i++)if(id==String(wave::specs()[i].id)){float x=n.getProperty("value",loaded[i]);if(!std::isfinite(x))return;auto spec=wave::specs()[i];loaded[i]=wave::clamp(x,spec.lo,spec.hi);if(spec.step==1)loaded[i]=std::round(loaded[i]);n.setProperty("value",loaded[i],nullptr);}}auto next=std::make_unique<wave::HybridEngine>();next->set(loaded,tempo,assets.get());next->prepare(getSampleRate()>0?getSampleRate():48000);
        const ScopedLock lock(getCallbackLock());hybrid=std::move(next);installAssets(assets);for(int i=wave::Tune1;i<wave::Count;i++)if(!v.getChildWithProperty("id",String(wave::specs()[i].id)).isValid())setValue(i,wave::specs()[i].def,false);
        state.replaceState(v);setBrowserContext({v.getProperty("browserLibrary").toString(),v.getProperty("browserBank").toString(),v.getProperty("browserQuery").toString(),v.getProperty("browserFormat").toString(),v.getProperty("browserFile").toString()});if(v.hasProperty("libraryRoots")){auto roots=JSON::parse(v.getProperty("libraryRoots").toString());if(roots.isArray()){const ScopedLock rootLock(libraryLock);for(auto& path:*roots.getArray())if(path.isString()&&File::isAbsolutePath(path.toString())&&libraryRoots.size()<16384)libraryRoots.addIfNotAlreadyThere(path.toString());}}program.store(jlimit(0,11,(int)v.getProperty("program",0)));importedActive.store(assets&&(bool)v.getProperty("imported",false));tablesRoot=File(v.getProperty("serumTablesRoot",String()).toString());panic.store(true);
    }
}
AudioProcessorEditor* WaveProcessor::createEditor(){return new WaveEditor(*this);}
AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new WaveProcessor;}
