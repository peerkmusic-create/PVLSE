auto& dm=engine.getDeviceManager();
auto& device=dm.getHostedAudioDeviceInterface();
te::HostedAudioDeviceInterface::Parameters config;
config.sampleRate=48000;config.blockSize=256;config.inputChannels=0;config.outputChannels=2;
device.initialise(config);device.prepareToPlay(48000,256);dm.dispatchPendingUpdates();
auto pump=[](int ms){MessageManager::getInstance()->runDispatchLoopUntil(ms);};
setSize(1700,980);setVisible(true);newProject(false,true);stopTimer();selectTrack(0);
detailMidi=false;showConsole=false;showDetail=true;showBrowser=true;browserWidth=380;categoryWidth=146;showRightLibrary=false;detailHeight=246;resized();
auto photo=[&](Component& c,const String& name,float scale=1.f){
 FileOutputStream out(dir.getChildFile(name+".png"));return PNGImageFormat().writeImageToStream(c.createComponentSnapshot(c.getLocalBounds(),true,scale),out);};
auto event=[](Component& c,Point<float> pt,Point<float> from,int flags){
 auto now=Time::getCurrentTime();
 return MouseEvent(Desktop::getInstance().getMainMouseSource(),pt,ModifierKeys(flags),1,0,0,0,0,&c,&c,now,from,now,1,pt!=from);
};
auto gesture=[&](Component& c,Point<float> from,Point<float> to,int flags=0){
 c.mouseDown(event(c,from,from,flags|ModifierKeys::leftButtonModifier));
 if(to!=from)c.mouseDrag(event(c,to,from,flags|ModifierKeys::leftButtonModifier));
 c.mouseUp(event(c,to,from,flags));
};
auto fx=[&](String id)->pvfx::Effect*{
 for(auto* p:te::getAllPlugins(*edit,true))if(auto* e=dynamic_cast<pvfx::Effect*>(p);e&&String(e->spec.id)==id)return e;
 return nullptr;
};
auto panel=[&](te::Plugin* plug)->Component*{
 std::function<Component*(Component*)> walk=[&](Component* c)->Component*{if(auto* host=dynamic_cast<DeviceEditorHost*>(c);host&&host->plugin()==plug)return host->editor();for(auto* child:c->getChildren())if(auto* result=walk(child))return result;return nullptr;};if(deviceRow)return walk(deviceRow.get());
 return nullptr;
};
AudioBuffer<float> sig(2,192000);
for(int i=0;i<sig.getNumSamples();++i)for(int ch=0;ch<2;ch++)
 sig.setSample(ch,i,float(.22*std::sin(MathConstants<double>::twoPi*220*i/48000.)*(1-.5*std::fmod(i/12000.,1.))));
auto file=dir.getChildFile("Tone.wav");editing::write(file,sig,48000);
edit->tempoSequence.getTempo(0)->setBpm(120);
track()->insertWaveClip("Audio",file,{{TP(0),TP(4)},TD(0)},false)->setAutoTempo(false);
auto run=[&](int count,auto cb){
 AudioBuffer<float> block(2,256);MidiBuffer seq;
 for(int i=0;i<count;i++){block.clear();seq.clear();device.processBlock(block,seq);if(i%40==0)pump(1);cb(block);}
};
auto play=[&]{
 auto& tr=edit->getTransport();tr.looping=false;tr.ensureContextAllocated();pump(65);tr.setPosition(TP(0));tr.play(false);pump(20);
};
selectTrack(1);addDevice({"Arpeggiator","pvlse_midi_arp"});resized();
check(detailHeight==246&&devicePanel&&devicePanel->plugin()->getName().contains("Arp"),"Arpeggiator respeta la altura del panel");
browserSection.setSelectedId(4,sendNotificationSync);browser.refresh();deck->view(true);photo(*this,"Live_01");
int y=deck->splitAt,x=deck->grid.getCentreX();
gesture(*deck,{float(x),float(y)},{float(x),float(y+92)});
photo(*this,"Live_02");check(deck->splitAt==y+92&&detailHeight==246,"Separador Live baja 92 px sin alterar dispositivos");
y=deck->splitAt;gesture(*deck,{float(x),float(y)},{float(x),float(y-145)});
photo(*this,"Live_03");check(deck->splitAt==y-145,"Separador Live aumenta los faders");
int prev=deck->shownFader;
for(auto z:deck->zones)if(z.id=="mixsplit"&&z.r.getHeight()==7){
 auto from=z.r.getCentre().toFloat();
 gesture(*deck,from,from.translated(0,30));break;
}
auto shot=deck->createComponentSnapshot(deck->getLocalBounds());
check(deck->shownFader==prev-30,"Ajuste desde la linea de envios");
deck->view(false);selectTrack(0);browserSection.setSelectedId(3,sendNotificationSync);browser.refresh();
addDevice({"Hybrid Reverb","pv37_hybrid"});addDevice({"Auto Filter","pv37_filter"});addDevice({"LFO","pv37_lfo"});
edit->dispatchPendingUpdatesSynchronously();pump(65);
auto* rev=fx("pv37_hybrid");auto* fil=fx("pv37_filter");auto* lfo=fx("pv37_lfo");
check(rev&&fil&&lfo&&panel(lfo)&&panel(rev),"Cadena con LFO al final");
if(rev&&fil&&lfo&&panel(lfo)&&panel(rev)){
 auto* m=panel(lfo)->findChildWithID("pv-map");
 if(m){
  gesture(*m,{60,12},{60,12});check(pvfx::mapping::learn.waiting(*lfo,0),"MAP armado por clic");
  gesture(*panel(rev),{680,246},{680,246});
  check(pvfx::mapping::destination(*lfo,0)==rev->params[7]->parameter&&lfo->val(5)==4,"Clic en Dry / Wet de un dispositivo anterior");
  gesture(*panel(lfo),{354,20},{354,20});gesture(*m,{60,36},{60,36});
  gesture(*panel(fil),{490,66},{490,66});
  check(pvfx::mapping::destination(*lfo,1)==fil->params[0]->parameter,"Segundo destino Frequency");
  gesture(*m,{355,37},{370,37});
  check(int(pvfx::mapping::route(*lfo,1)["amount"])==65,"Ajuste de cantidad independiente");
  gesture(*m,{208,12},{208,12});gesture(*m,{307,12},{323,12});gesture(*m,{365,12},{349,12});
  auto n=pvfx::mapping::route(*lfo,0);
  check(bool(n["remote"])&&int(n["low"])==16&&int(n["high"])==84,"REMOTE entre 16 y 84 por ciento");
  lfo->params[1]->parameter->setParameter(100,sendNotification);
  play();float lo=1e6f,hi=-1,lo2=1e6f,hi2=-1,peak=0;
  run(315,[&](auto& b){lo=jmin(lo,rev->val(7));hi=jmax(hi,rev->val(7));lo2=jmin(lo2,fil->val(0));hi2=jmax(hi2,fil->val(0));peak=jmax(peak,b.getMagnitude(0,256));});
  check(lo>15.9f&&hi<84.1f&&hi-lo>45.f&&peak>.001,"Audio REMOTE "+String(lo,2)+" ... "+String(hi,2)+" / pico "+String(peak,4));
  check(hi2>lo2*2&&std::abs(fil->params[0]->parameter->getCurrentExplicitValue()-1800)<.1f,"MOD mantiene la base / Hz "+String(lo2,1)+" ... "+String(hi2,1));
  photo(*panel(lfo),"MAP_08",1.5f);gesture(*panel(lfo),{354,20},{354,20});photo(*panel(lfo),"MAP_01",1.5f);photo(*this,"LFO_Chain");
  edit->getTransport().stop(false,false);
  for(int i=2;i<8;i++)pvfx::mapping::assign(*lfo,i,fil->params[i+1]->parameter);
  bool ok=true;for(int i=0;i<8;i++)ok&=bool(pvfx::mapping::destination(*lfo,i));
  check(ok,"Ocho destinos enlazados");for(int i=2;i<8;i++)pvfx::mapping::clear(*lfo,i);
 }else check(false,"Panel MAP");
}
auto saved=dir.getChildFile("MAP.pvlse");
edit->dispatchPendingUpdatesSynchronously();check(te::EditFileOperations(*edit).saveAs(saved,true),"Guardar proyecto MAP");
load(saved);stopTimer();selectTrack(0);pump(65);
rev=fx("pv37_hybrid");fil=fx("pv37_filter");lfo=fx("pv37_lfo");
if(rev&&fil&&lfo){
 check(deck->mixerPixels==prev-30,"Altura manual persistente tras abrir el proyecto");
 check(pvfx::mapping::destination(*lfo,0)==rev->params[7]->parameter&&pvfx::mapping::destination(*lfo,1)==fil->params[0]->parameter,"Restaurar dos rutas por ID");
 play();float lo=100,hi=0;run(220,[&](auto&){lo=jmin(lo,rev->val(7));hi=jmax(hi,rev->val(7));});
 check(hi-lo>45,"Modulacion tras reabrir "+String(lo,2)+" ... "+String(hi,2));
 lfo->setEnabled(false);pump(30);run(36,[](auto&){});
 check(std::abs(rev->val(7)-35)<.1f,"Bypass vuelve a Dry/Wet 35 / "+String(rev->val(7),2));
 edit->getTransport().stop(false,false);
 pvfx::mapping::clear(*lfo,1);check(!pvfx::mapping::destination(*lfo,1),"Quitar una ruta");
 edit->getUndoManager().undo();check(bool(pvfx::mapping::destination(*lfo,1)),"Deshacer el borrado de MAP");
}else check(false,"Recuperar LFO al abrir");
newProject(false,false);stopTimer();selectTrack(0);showDetail=false;resized();project=dir.getChildFile("Gesture.pvlse");
edit->tempoSequence.getTempo(0)->setBpm(120);leftBeat=0;pxBeat=48;arrangementGrid=GridSettings();arrangementGrid.step=.25;scrollVertical(0);
auto* source=track();source->insertWaveClip("Tono",file,{{TP(0),TP(4)},TD(0)},false)->setAutoTempo(false);
auto rowY=trackY(0);int count=tracksList().size();
auto pt=[&](double beat,int y){return Point<float>(xAt(beat),float(y));};
gesture(timeline,pt(2,rowY+39),pt(4,rowY+39));check(selectionIsRange&&selA==2&&selB==4,"Seleccion de un tramo de dos tiempos");
int empty=trackAreaBottom()-9;
gesture(timeline,pt(3,rowY+12),pt(3,empty));
check(tracksList().size()==count+1&&source->getClips().size()==2,"Extraer el tramo a una pista nueva conservando los extremos");
if(auto* w=audioClip();w&&tracksList().size()>count){
 check(w->getPosition().getOffset()==TD(1)&&w->getPosition().getLength()==TD(1),"Se conserva el offset del corte");
 focus=arrangement;consolidateArrangement();w=audioClip();
 check(w&&w->isLooping()&&std::abs(w->getLoopLengthBeats().inBeats()-2.)<.001,"Ctrl+J crea el loop completo");
 if(w){
  int cy=trackY(trackIndex)+12;
  auto grow=[&](double f,double t){
    auto from=pt(f,cy),to=pt(t,cy);
    timeline.mouseDown(event(timeline,from,from,ModifierKeys::shiftModifier|ModifierKeys::leftButtonModifier));
    timeline.mouseDrag(event(timeline,to,from,ModifierKeys::shiftModifier|ModifierKeys::leftButtonModifier));
    if(t==6)photo(*this,"Stretch");
    timeline.mouseUp(event(timeline,to,from,ModifierKeys::shiftModifier));
  };
  grow(4,6);
  check(std::abs(w->getLoopLengthBeats().inBeats()-4.)<.001&&w->getPosition().getLength()==TD(2),"Mayus estira el periodo y el clip");
  auto media=w->getOriginalFile();auto testFile=dir.getChildFile("Stretch.wav");audioExport::Settings out;out.rate=48000;out.bits=32;out.dither=audioExport::Dither::none;String status;
  auto result=writeAudioExport(out,{TP(1),TP(3)},{nullptr},testFile,status);
  std::unique_ptr<AudioFormatReader> reader(format.createReaderFor(testFile));AudioBuffer<float> pcm(2,96000);pcm.clear();
  if(reader)reader->read(&pcm,0,96000,0,true,true);
  int crossings=0;for(int i=24001;i<72000;i++)if(pcm.getSample(0,i)>0&&pcm.getSample(0,i-1)<=0)++crossings;
  check(result.wasOk()&&reader&&std::abs(crossings-220)<5&&pcm.getMagnitude(74000,12000)>.01,"WAV estirado a 2 s / tono de 220 Hz medido "+String(crossings)+" Hz");
  grow(6,3);check(w->getPosition().getLength()==TD(.5)&&std::abs(w->getLoopLengthBeats().inBeats()-1.)<.001,"Mayus encoge el clip y el loop");
  gesture(timeline,pt(3,cy),pt(7,cy));check(w->getPosition().getLength()==TD(2.5)&&std::abs(w->getLoopLengthBeats().inBeats()-1.)<.001&&media==w->getOriginalFile(),"Arrastre normal repite sin cambiar la fuente");
 }
}
runClipTrimTests(dir,check);
auto bundle=SystemStats::getEnvironmentVariable("PVLSE_QA_PRINT_VST3",{});
if(bundle.isNotEmpty()){
 newProject(false,false);stopTimer();selectTrack(1);
 AudioPluginFormatManager fm;fm.addDefaultFormats();OwnedArray<PluginDescription> types;
 for(auto* f:fm.getFormats())f->findAllTypesForFile(types,bundle);
 if(!types.isEmpty()){
  auto d=*types[0];engine.getPluginManager().knownPluginList.addType(d);
  handleDrop(itemDescription({d.name,te::ExternalPlugin::xmlTypeName,d,true}),false);
  addDevice({"LFO","pv37_lfo"});pump(60);lfo=fx("pv37_lfo");
  te::ExternalPlugin* ext=nullptr;for(auto* p:te::getAllPlugins(*edit,true))if(auto* ep=dynamic_cast<te::ExternalPlugin*>(p))ext=ep;
  if(ext&&ext->getAudioPluginInstance()&&lfo){
   auto* par=ext->getAudioPluginInstance()->getParameters()[0];
   pvfx::mapping::learn.arm(*lfo,0);par->beginChangeGesture();par->setValueNotifyingHost(.43f);par->endChangeGesture();pump(100);followTouchedParameter();
   auto dst=pvfx::mapping::destination(*lfo,0);
   check(dst&&dst->getParameterName().containsIgnoreCase("gain"),"VST3 aprende Gain desde su editor");
   play();float lo=1,hi=0;run(250,[&](auto& b){auto peak=b.getMagnitude(0,256);if(peak>.0001f)lo=jmin(lo,peak);hi=jmax(hi,peak);});
   check(hi-lo>.02f&&lo>0,"VST3 modulado en audio "+String(lo,4)+" ... "+String(hi,4));edit->getTransport().stop(false,false);
  }else check(false,"Cargar instrumento VST3");
 }else check(false,"Identificar instrumento VST3");
}
#include "Piano045.h"
report.add("FAILURES "+String(fails));dir.getChildFile("validation.txt").replaceWithText(report.joinIntoString("\n"));return fails?1:0;
