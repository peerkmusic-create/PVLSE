using namespace pmidi;
auto& dm39=engine.getDeviceManager();auto& host39=dm39.getHostedAudioDeviceInterface();
te::HostedAudioDeviceInterface::Parameters config39;
config39.sampleRate=48000;config39.blockSize=256;config39.inputChannels=0;config39.outputChannels=2;
host39.initialise(config39);host39.prepareToPlay(48000,256);dm39.dispatchPendingUpdates();
auto pump39=[](int ms){MessageManager::getInstance()->runDispatchLoopUntil(ms);};
setSize(1680,1010);newProject(false,false);stopTimer();selectTrack(1);browserWidth=427;categoryWidth=131;detailMidi=false;showConsole=false;showDetail=showBrowser=true;detailHeight=394;resized();
browserSection.setSelectedId(4,sendNotificationSync);browser.search.clear();browser.refresh();
auto photo39=[&](Component& c,const String& name){
 FileOutputStream out(dir.getChildFile(name+".png"));return PNGImageFormat().writeImageToStream(c.createComponentSnapshot(c.getLocalBounds(),true,1.5f),out);};
int children=0;
for(int j=0;j<browser.root->getNumSubItems();j++)children+=browser.root->getSubItem(j)->getNumSubItems();
check(children==118&&browser.shown.size()==pmidi::Count+1,"15 efectos MIDI, MIDI Tools y 118 presets desplegables");
auto audible=[](const te::MidiMessageArray& b){int n=0;for(auto& x:b)if(x.isNoteOn())++n;return n;};
auto findNote=[](const te::MidiMessageArray& b,int pitch,bool on){for(auto& x:b)if((on?x.isNoteOn():x.isNoteOff())&&x.getNoteNumber()==pitch)return true;return false;};
auto note39=[](te::MidiMessageArray& b,int n,bool on=true,int vel=92,double t=0.,int ch=2){b.addMidiMessage(on?MidiMessage::noteOn(ch,n,uint8(vel)):MidiMessage::noteOff(ch,n),t,73);};
auto& transport39=edit->getTransport();
for(auto& d:pmidi::bank()){
 Browser::Item item;for(auto& e:browser.shown)if(e.type==d.id)item=e;
 if(item.name.isEmpty()){check(false,d.title);continue;}
 addDevice(item);pump39(12);auto* p=dynamic_cast<pmidi::Device*>(devicePanel?devicePanel->plugin():nullptr);
 if(!p||!devicePanel->editor()){check(false,String(d.title)+" panel");continue;}
 transport39.stop(false,true);transport39.freePlaybackContext();p->initialise({TP(0),48000,256});
 te::MidiMessageArray b;auto run=[&](int size=256){p->process(b,size,120);};
 bool ok=true;
 for(int index=0;index<int(d.patches.size());++index){
  p->patch(index);ok=p->read()==d.patches[index].values;
  p->reset();b.clear();note39(b,60,true,50);note39(b,60,false,0,.001);run(960000);
  int held39[16][128]{};double last=-1;int count=0;
  for(auto& e:b){
   ok&=e.getTimeStamp()>=last&&e.getTimeStamp()<20.;last=e.getTimeStamp();
   if(e.isNoteOnOrOff()){int& n=held39[e.getChannel()-1][e.getNoteNumber()];if(e.isNoteOn()){++n;++count;}else --n;ok&=n>=0;}
  }
  for(auto& row:held39)for(int n:row)ok&=n==0;
  check(ok&&count>0,String(d.title)+" / "+d.patches[index].name);
 }
 if(d.kind!=pmidi::Rack)p->patch(-1);p->reset();b.clear();ok=true;
 note39(b,60);
 switch(d.kind){
  case pmidi::Arp:note39(b,64);note39(b,67);run(24000);ok=audible(b)==4&&findNote(b,64,true)&&findNote(b,67,true);break;
  case pmidi::CC:p->set(4,87);run();ok=false;for(auto& m:b)ok|=m.isControllerOfType(1)&&m.getControllerValue()==87;break;
  case pmidi::Chord:run();ok=audible(b)==3&&findNote(b,64,true)&&findNote(b,67,true);
    p->patch(19);b.clear();note39(b,60,false);run();ok&=findNote(b,64,false)&&!findNote(b,63,false);break;
  case pmidi::Env:run(12000);ok=audible(b)==1&&b.size()>15;break;
  case pmidi::Expression:b.addMidiMessage(MidiMessage::channelPressureChange(2,81),.001,73);run();ok=false;
    for(auto& m:b)ok|=m.isControllerOfType(11)&&m.getControllerValue()==81;break;
  case pmidi::Rack:run(18000);ok=audible(b)==3;
    p->slot(0,pmidi::Pitch);p->slot(1,pmidi::Count);p->slot(2,pmidi::Pitch);p->slot(3,pmidi::Count);
    p->set(pmidi::Device::base(0)+1,-12);p->set(pmidi::Device::base(2)+1,12);
    p->set(0,1);b.clear();note39(b,60);run();ok&=findNote(b,48,true)&&findNote(b,72,true);
    p->set(0,2);b.clear();note39(b,57);note39(b,64);run();ok&=findNote(b,45,true)&&findNote(b,76,true);
    p->set(0,3);b.clear();note39(b,60,true,30);note39(b,66,true,99);run();ok&=findNote(b,48,true)&&findNote(b,78,true);
    p->slot(0,pmidi::Chord);p->slot(1,pmidi::Arp);p->slot(2,pmidi::Scale);p->slot(3,pmidi::Velocity);p->set(0,0);break;
  case pmidi::Monitor:run();ok=b.size()==1&&b[0].mpeSourceID==73&&p->scope.events.load()>0;break;
  case pmidi::MPE:p->patch(3);b.addMidiMessage(MidiMessage::pitchWheel(2,12192),.001,73);run();
    ok=b.size()==2&&b[1].getPitchWheelValue()==9192&&b[1].mpeSourceID==73;break;
  case pmidi::Echo:p->set(4,7);run(256);b.clear();run(18000);
    ok=audible(b)==1&&findNote(b,67,true)&&std::abs(b[0].getTimeStamp()-(18000.-256)/48000)<.00001;break;
  case pmidi::Length:p->patch(2);run();b.clear();run();ok=b.size()==1&&findNote(b,60,false)&&std::abs(b[0].getTimeStamp()-224./48000)<.00001;break;
  case pmidi::Pitch:p->set(0,12);run();ok=findNote(b,72,true);p->set(0,-12);b.clear();note39(b,60,false);run();ok&=findNote(b,72,false);break;
  case pmidi::Randomize:p->set(0,100);p->set(1,1);p->set(2,7);p->set(3,0);run();ok=findNote(b,67,true);break;
  case pmidi::Scale:b.clear();note39(b,61);run();ok=findNote(b,62,true);break;
  case pmidi::Shape:run(21000);ok=audible(b)==1&&b.size()>25;break;
  case pmidi::Velocity:
    for(int fixed:{1,32,64,96,127}){
      int idx=-1;for(int j=0;j<int(d.patches.size());++j)if(d.patches[j].name=="Fix "+String(fixed)+".adv")idx=j;
      p->patch(idx);p->reset();b.clear();note39(b,60);run();ok&=idx>=0&&b.size()==1&&b[0].getVelocity()==fixed;
    }break;
  default:break;
 }
 check(ok,String(d.title)+" / MIDI");
 b.clear();b.isAllNotesOff=true;run(50000);check(b.isAllNotesOff&&audible(b)==0,String(d.title)+" / parada sin notas pendientes");
 p->reset();if(!d.patches.empty()){
  int idx=0;switch(d.kind){case pmidi::Chord:idx=12;break;case pmidi::Scale:idx=27;break;case pmidi::Velocity:idx=4;break;
  case pmidi::Env:idx=3;break;case pmidi::MPE:idx=6;break;case pmidi::Randomize:idx=2;break;case pmidi::Arp:idx=2;break;
  case pmidi::Echo:idx=7;break;default:break;}p->patch(idx);
 }
 b.clear();note39(b,48,true,117);note39(b,55,true,82,.002);note39(b,63,true,98,.005);
 b.addMidiMessage(MidiMessage::controllerEvent(2,74,89),.007,73);b.addMidiMessage(MidiMessage::pitchWheel(2,11100),.011,73);
 b.addMidiMessage(MidiMessage::channelPressureChange(2,87),.015,73);note39(b,55,false,0,.082);note39(b,67,true,86,.092);
 run(37200);pump39(84);
 check(photo39(*devicePanel->editor(),String(int(d.kind)+1).paddedLeft('0',2)+"_"+String(d.title).replaceCharacter(' ','_')),String(d.title)+" / captura");
 if(d.kind==pmidi::Chord){
  for(int n=0;n<browser.root->getNumSubItems();n++){auto* sub=browser.root->getSubItem(n);if(sub->getNumSubItems()==23)sub->setOpen(true);}
  pump39(100);
  check(browser.tree.getNumRowsInTree()>=39,"Desplegar las 23 entradas de Chord en el navegador");
  photo39(*this,"DAW_Chord");
 }
 p->flushPluginStateToValueTree();auto clone=edit->getPluginCache().createNewPlugin(p->state.createCopy());
 auto* p2=dynamic_cast<pmidi::Device*>(clone.get());ok=p2&&p2->read()==p->read();
 if(ok&&d.kind==pmidi::Rack)for(int i=0;i<4;i++)ok&=p2->laneKind(i)==p->laneKind(i)&&p2->read(i)==p->read(i);
 check(ok,String(d.title)+" / restaurar estado");
 {
  constexpr float positions[15][2]={{140,123},{47,139},{168,118},{650,73},{770,78},{232,67},{754,185},{74,156},{168,187},{290,207},{175,175},{125,123},{57,238},{213,142},{175,148}};
  auto* ui=devicePanel->editor();auto pos=Point<float>(positions[d.kind][0],positions[d.kind][1]);
  auto click=MouseEvent(Desktop::getInstance().getMainMouseSource(),pos,ModifierKeys(ModifierKeys::leftButtonModifier),1,0,0,0,0,ui,ui,Time::getCurrentTime(),pos,Time::getCurrentTime(),1,false);
  auto before=p->read();ui->mouseDown(click);ui->mouseUp(click);
  check(before!=p->read() && (d.kind!=pmidi::Echo||p->read()[3]==40),String(d.title)+" / gesto en panel");
 }
 removeFx.onClick();pump39(6);
}
browser.search.setText("House for to go",false);browser.refresh();
check(browser.shown.size()==1&&browser.shown[0].patch==12,"Buscar un preset por su nombre");
browser.search.clear();browser.refresh();
newProject(false,false);stopTimer();selectTrack(0);addDevice({"Peerk Kick Engine",KickInstrument::xmlTypeName,{},true});
auto* mTrack=track();auto clip39=mTrack->insertMIDIClip("MIDI 039",{TP(0),TP(2)},nullptr);
clip39->getSequence().addNote(48,BP(0),BD(3.5),105,0,nullptr);
clip39=nullptr; // The track owns this clip. Do not retain it across load(song39).
auto& chord39=pmidi::spec(pmidi::Chord);
handleDrop(itemDescription({chord39.patches[19].name,chord39.id,{},false,{},19}),false,0,false);
addDevice({"Arpeggiator",pmidi::spec(pmidi::Arp).id});addDevice({"MIDI Monitor",pmidi::spec(pmidi::Monitor).id});
auto& list39=currentPlugins();
auto* c39=dynamic_cast<pmidi::Device*>(list39[0]);
check(c39&&c39->read()[4]==3&&midiPlugin(list39[1])&&midiPlugin(list39[2])&&list39[3]->isSynth(),"Arrastrar preset y ordenar MIDI antes del instrumento");
check(!reorderDevice(0,4)&&reorderDevice(1,0)&&reorderDevice(0,2),"Reordenar dentro de MIDI y bloquear cruces");
auto* rx39=dynamic_cast<pmidi::Receiver*>(list39[3]);
 if(rx39&&rx39->numAssignable()>0){
  rx39->assignCC(0,74,&edit->getUndoManager());te::MidiMessageArray controller39;controller39.addMidiMessage(MidiMessage::controllerEvent(1,74,63),0.,0);
  rx39->receiveCC(&controller39);
  check(std::abs(rx39->mappedCC(0,.1f)-63/127.f)<.00001f,"MAP CC 74 a instrumento nativo");rx39->resetCC();
 }else check(false,"MAP / receptor nativo");
 auto song39=dir.getChildFile("Prueba39.pvlse");check(te::EditFileOperations(*edit).saveAs(song39,true),"Guardar proyecto MIDI");load(song39);selectTrack(0);
auto* loaded39=dynamic_cast<pmidi::Device*>(currentPlugins()[0]);check(loaded39&&loaded39->read()[4]==3,"Recuperar acorde tras abrir el proyecto");
auto* restoredCC39=dynamic_cast<pmidi::Receiver*>(currentPlugins()[3]);
 check(restoredCC39&&restoredCC39->assignedCC(0)==74,"Restaurar destino de MAP");
 auto& tx39=edit->getTransport();tx39.looping=false;tx39.ensureContextAllocated();pump39(65);tx39.setPosition(TP(0));tx39.play(false);
AudioBuffer<float> audio39(2,256);MidiBuffer seq39;float peak39=0;
for(int j=0;j<365;++j){audio39.clear();seq39.clear();host39.processBlock(audio39,seq39);peak39=jmax(peak39,audio39.getMagnitude(0,256));}
tx39.stop(false,false);auto* mon39=dynamic_cast<pmidi::Device*>(currentPlugins()[2]);
check(mon39&&mon39->scope.events>8&&std::isfinite(peak39)&&peak39>.0001f,"Clip a Chord, Arpeggiator, Monitor e instrumento con salida de audio");
audioExport::Settings export39;export39.rate=48000;export39.bits=24;export39.dither=audioExport::Dither::none;String status39;
auto wav39=dir.getChildFile("Cadena.wav");auto saved39=writeAudioExport(export39,{TP(0),TP(2)},{nullptr},wav39,status39);
std::unique_ptr<AudioFormatReader> reader39(format.createReaderFor(wav39));AudioBuffer<float> pcm39(2,96000);
check(saved39.wasOk()&&reader39&&reader39->read(&pcm39,0,96000,0,true,true)&&pcm39.getMagnitude(0,96000)>.0001f,"Exportar WAV con efectos MIDI");
report.add("FAILURES "+String(fails));dir.getChildFile("validation.txt").replaceWithText(report.joinIntoString("\n"));return fails?1:0;
