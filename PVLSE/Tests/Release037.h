auto& dm=engine.getDeviceManager();
auto& device=dm.getHostedAudioDeviceInterface();
te::HostedAudioDeviceInterface::Parameters config;
config.sampleRate=48000;config.blockSize=256;config.inputChannels=0;config.outputChannels=2;
device.initialise(config);device.prepareToPlay(config.sampleRate,config.blockSize);dm.dispatchPendingUpdates();
auto pump37=[](int ms){MessageManager::getInstance()->runDispatchLoopUntil(ms);};
setSize(1680,1010);
newProject(false,false);stopTimer();selectTrack(0);
detailMidi=false;showConsole=false;showDetail=true;showBrowser=true;detailHeight=392;resized();
auto photo=[&](Component& c,const String& name){
 FileOutputStream out(dir.getChildFile(name+".png"));return PNGImageFormat().writeImageToStream(c.createComponentSnapshot(c.getLocalBounds(),true,1.5f),out);};
AudioBuffer<float> sig(2,96000);
for(int i=0;i<96000;++i){
 double time=i/48000.,b=std::fmod(time,.42857),t=std::fmod(time,.10714);
 float s=float(.62*std::sin(6.283185*(51*b+2.7*(1-std::exp(-45*b))))*std::exp(-14*b)
             +.23*std::sin(6.283185*110*time)+.18*std::cos(time*6806)*std::exp(-12*t)+.21*std::sin(i*.887)*std::cos(i*1.231)*std::exp(-48*t));
 sig.setSample(0,i,s);sig.setSample(1,i,.78f*s+.14f*std::sin(450*time));
}
auto sample37=dir.getChildFile("Groove.wav");editing::write(sample37,sig,48000);
browserSection.setSelectedId(3,sendNotificationSync);browser.refresh();
#include "Span038.h"
StringArray names;
for(const auto& def:pvfx::list())names.add(String::fromUTF8(def.title));
names.add("EQ Eight");names.add("External Audio Effect");names.sortNatural();names.add("Sampler");
auto original=browser.shown;
for(int ii=0;ii<names.size();++ii){
 String name=names[ii];if(name=="Sampler"){browserSection.setSelectedId(2,sendNotificationSync);browser.refresh();original=browser.shown;}
 Browser::Item item;
 for(auto& q:original)if(q.name==name){item=q;break;}
 if(item.name.isEmpty()){check(false,"No aparece "+name);continue;}
 Logger::writeToLog("FX37 "+name);
 selectTrack(0);addDevice(item);pump37(12);
 auto* plugin=devicePanel?devicePanel->plugin():nullptr;
 auto* ui=devicePanel?devicePanel->editor():nullptr;
 if(!plugin||!ui){check(false,name+" / panel");continue;}
 bool good=true;
 auto* fx=dynamic_cast<pvfx::Effect*>(plugin);
 if(fx){
  good=fx->getNumAutomatableParameters()>=4;auto values=fx->read();fx->dsp.prepare(48000);
  if(fx->spec.kind==pvfx::Looper)fx->command(1);
  for(int j=0;j<320;j++){
   float l[256],r[256];
   for(int t=0;t<256;++t){int i=j*256+t;
    if(fx->spec.kind==pvfx::Tuner||fx->spec.kind==pvfx::AutoShift)l[t]=r[t]=.43f*std::sin(6.2831853*220.5*i/48000);
    else {l[t]=sig.getSample(0,i);r[t]=sig.getSample(1,i);}
   }
   fx->dsp.process(values,l,r,256,140,j*256./48000*140/60);
   for(auto f:l)good&=std::isfinite(f);
  }
  if(fx->spec.kind==pvfx::Tuner)good&=std::abs(fx->dsp.display.pitch.load()-220.5f)<.6f;
 }else if(auto* eq=dynamic_cast<EQ8*>(plugin)){
  eq->params[4]->parameter->setParameter(-7,sendNotification);eq->params[10]->parameter->setParameter(5,sendNotification);eq->params[16]->parameter->setParameter(-3,sendNotification);
  eq->initialise({TP(0),48000,256});eq->watching=true;AudioBuffer<float> input;input.makeCopyOf(sig);eq->process(input,0,8192);
 }else if(auto* panel=dynamic_cast<SamplerPanel*>(ui)){
  good=panel->loadSample(sample37,false);for(int i=0;i<40&&!panel->thumbnail.isFullyLoaded();i++)pump37(25);
  panel->commitExcerpt(.095,1.68);
  if(plugin->getNumAutomatableParameters()>=7){
   float levels[]={16,260,55,480,7500,1.4f,-3};for(int n=0;n<7;n++)plugin->getAutomatableParameter(n)->setParameter(levels[n],sendNotification);
  }pump37(80);good&=panel->total>1.99&&panel->sampler.getNumSounds()==1;
 }else good=dynamic_cast<te::InsertPlugin*>(plugin)!=nullptr;
 pump37(50);
 String stem=String(ii+1).paddedLeft('0',2)+"_"+name.replaceCharacter(' ','_');
 check(good&&photo(*ui,stem),name+" / editor y proceso");
 if(name=="Compressor"||name=="Sampler")photo(*this,"DAW_"+name);
 if(name=="Sampler"){
  auto* sampler=dynamic_cast<te::SamplerPlugin*>(plugin);
  if(sampler){
   check(sampler->getNumAutomatableParameters()==7,"Sampler / ADSR, filtro y salida");
   auto& tr=edit->getTransport();tr.stop(false,true);tr.freePlaybackContext();
   sampler->initialise({TP(0),48000,256});BigInteger keys;keys.setBit(60);sampler->playNotes(keys);
   AudioBuffer<float> block(2,256);float peak=0,tail=0;for(int n=0;n<150;n++){
    if(n==16)sampler->playNotes({});block.clear();
    te::PluginRenderContext z(&block,AudioChannelSet::stereo(),0,256,nullptr,0,{TP(0),TP(256./48000)},true,false,false,false);sampler->applyToBuffer(z);
    if(n<16)peak=jmax(peak,block.getMagnitude(0,256));else if(n==26)tail=block.getMagnitude(0,256);
   }
   check(peak>.001&&tail>.001&&block.getMagnitude(0,256)<.00001,"Sampler / nota, cola y silencio");
   sampler->allNotesOff();sampler->deinitialise();
  }
 }
 if(fx){
  auto& ck=fx->spec.controls[0];auto a=fx->params[0]->parameter;auto val=ck.at(.71f);
  a->setParameter(val,sendNotification);fx->flushPluginStateToValueTree();
  auto state=fx->state.createCopy();auto restored=edit->getPluginCache().createNewPlugin(state);
  auto* p2=dynamic_cast<pvfx::Effect*>(restored.get());
  check(p2&&std::abs(p2->val(0)-val)<.01f,name+" / restaurar valor");
 }
 removeFx.onClick();pump37(4);
}
#include "Host037.h"
report.add("FAILURES "+String(fails));dir.getChildFile("validation.txt").replaceWithText(report.joinIntoString("\n"));return fails?1:0;
