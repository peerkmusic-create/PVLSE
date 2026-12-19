auto& dm40=engine.getDeviceManager();auto& host40=dm40.getHostedAudioDeviceInterface();
te::HostedAudioDeviceInterface::Parameters config40;
config40.sampleRate=48000;config40.blockSize=256;config40.inputChannels=0;config40.outputChannels=2;
host40.initialise(config40);host40.prepareToPlay(48000,256);dm40.dispatchPendingUpdates();
auto pump40=[](int ms){MessageManager::getInstance()->runDispatchLoopUntil(ms);};
auto photo40=[&](Component& c,const String& name){
    FileOutputStream out(dir.getChildFile(name+".png"));out.setPosition(0);out.truncate();
    return PNGImageFormat().writeImageToStream(c.createComponentSnapshot(c.getLocalBounds(),true,1.f),out);
};
AudioBuffer<float> pcm40(2,256);MidiBuffer seq40;
auto run40=[&](int blocks){
    float peak=0;for(int j=0;j<blocks;++j){
        pcm40.clear();seq40.clear();host40.processBlock(pcm40,seq40);peak=jmax(peak,pcm40.getMagnitude(0,256));
        if(j%32==0){pump40(1);deck->tick();}
    }return peak;
};
setSize(1680,925);newProject(false,true);stopTimer();showBrowser=true;showRightLibrary=false;browserWidth=380;categoryWidth=146;
showConsole=false;showDetail=false;resized();auto& live40=*deck;
check(keyPressed(KeyPress(KeyPress::tabKey))&&live40.live&&live40.total()>=8,"Tab abre Live con ocho escenas");
auto* audio40=tracksList()[0];auto* kick40=tracksList()[1];
selectTrack(1);kick40->setName("02   KICK ENGINE");audio40->setName("01   AUDIO");
kick40->pluginList.insertPlugin(edit->getPluginCache().createNewPlugin(KickInstrument::xmlTypeName,{}),0,nullptr);
auto fill40=[&](te::AudioTrack* t,int i,String name,int step){
    auto* m=live40.blank(t,i);if(!m)return;
    for(int j=0;j<16;j+=step)m->getSequence().addNote(36,BP(j*.25),BD(.14),114,0,&edit->getUndoManager());
    m->setName(name);m->setColour(t->getColour());
};
fill40(kick40,0,"Four",4);fill40(kick40,1,"Double",2);
auto* slot40=live40.slot(kick40,0);auto* next40=live40.slot(kick40,1);
check(slot40&&next40&&slot40->getClip()&&slot40->getClip()->isLooping()&&kick40->getClips().size()==0,"MIDI en bucle sin ocupar Arrangement");
check(live40.importFile(audio40,0,dir.getChildFile("pulse.wav")),"Importar WAV en Live");
auto* w40=live40.slot(audio40,0)->getClip();if(w40)w40->setName("Pulse");
auto id40=live40.tid(kick40);auto scene40=live40.sceneKey(0);
auto& tr40=edit->getTransport();tr40.ensureContextAllocated();pump40(100);
live40.launch(kick40,0);pump40(30);float kickPeak40=run40(120);
auto playing40=[](te::Clip* c){return c&&c->getLaunchHandle()&&c->getLaunchHandle()->getPlayingStatus()==te::LaunchHandle::PlayState::playing;};
check(playing40(slot40->getClip())&&kickPeak40>.0001f,"Lanzamiento MIDI con audio "+String(kickPeak40,4));
live40.launch(kick40,1);run40(8);
check(playing40(slot40->getClip())&&!playing40(next40->getClip()),String::fromUTF8("Cuantización espera al siguiente compás"));
run40(280);
check(!playing40(slot40->getClip())&&playing40(next40->getClip()),"Cambio excluyente entre dos clips");
edit->getLaunchQuantisation().type=te::LaunchQType::none;
live40.launch(nullptr,0);run40(32);
check(playing40(w40)&&playing40(slot40->getClip()),"Escena activa dos pistas");
live40.back(kick40);run40(150);
check(!playing40(slot40->getClip())&&playing40(w40)&&!kick40->playSlotClips.get(),"Volver a Arrangement por pista");
auto wp40=run40(75);check(wp40>.0001f,String::fromUTF8("WAV en reproducción sin instrumento"));
check(run40(235)>.0001f&&run40(45)>.0001f,"Loop WAV durante dos compases");live40.launch(nullptr,-1);run40(160);check(!playing40(w40)&&run40(12)<.00001f,"Stop clips sin parar transporte");
live40.startCapture();live40.launch(kick40,0);run40(130);live40.launch(kick40,1);run40(110);live40.finishCapture();
check(kick40->getClips().size()==2,String::fromUTF8("REC L imprime dos tramos de interpretación"));
live40.back();tr40.stop(false,false);pump40(45);
auto lkey40=KeyPress('J',ModifierKeys::noModifiers,'j');
check(keyPressed(KeyPress('K',ModifierKeys::ctrlModifier,0))&&live40.mode==1,"Ctrl+K abre el mapa de teclas");
live40.pick("solo|"+id40,"Kick / Solo");live40.key(lkey40,this);live40.mapping(0);
live40.key(lkey40,this);check(kick40->isSolo(false),"Tecla asignada a Solo");live40.key(lkey40,this);
live40.mapping(2);live40.pick("gain|"+id40,"Kick / Volumen");auto cc40=MidiMessage::controllerEvent(3,74,96);
check(pvlseRemote::filter(cc40),"Aprendizaje CC");live40.tick();
live40.pick("slot|"+id40+"|"+scene40,"Kick / Four");pvlseRemote::filter(MidiMessage::noteOn(10,36,juce::uint8(99)));live40.tick();
live40.pick("scene||"+live40.sceneKey(1),"Escena 2");pvlseRemote::filter(MidiMessage::noteOn(10,37,juce::uint8(98)));live40.tick();
auto* pk40=dynamic_cast<KickInstrument*>(kick40->pluginList[0]);if(pk40&&pk40->getNumAutomatableParameters()>0){
    live40.pickParameter(pk40->getAutomatableParameter(0));live40.bind("CC 21 / 3",2048+256+21);}
live40.mapping(0);check(!pvlseRemote::filter(MidiMessage::controllerEvent(2,74,96))&&pvlseRemote::filter(cc40),"Se respeta canal y CC sin interceptar otros canales");
live40.tick();
check(std::abs(kick40->getVolumePlugin()->getVolumeDb()-mixfader::db(96./127))<.2,"CC ajusta volumen real");
check(pvlseRemote::filter(MidiMessage::noteOff(10,36)),"Note off de pad asignado");
live40.duplicate(kick40,0);check(live40.slot(kick40,2)->getClip()!=nullptr,"Duplicar en la siguiente celda libre");
addTrack(true);auto* build40=track();build40->setName("03   BUILDER");
build40->pluginList.insertPlugin(edit->getPluginCache().createNewPlugin(BuilderInstrument::xmlTypeName,{}),0,nullptr);
auto* builder40=dynamic_cast<BuilderInstrument*>(build40->pluginList[0]);
check(builder40&&pk40&&builder40->processor->getParameters().size()>20,"Dos generadores nativos independientes");
fill40(build40,1,"Builder 2.2",4);
if(builder40){
    auto editor=std::unique_ptr<AudioProcessorEditor>(builder40->processor->createEditor());pump40(85);
    check(editor&&photo40(*editor,"Builder"),"Interfaz original de Builder 2.2");
}
addTrack(false);track()->setName("04   AUDIO");selectTrack(1);
showDetail=false;showConsole=false;resized();browserSection.setSelectedId(2,sendNotificationSync);browser.refresh();
live40.list().getScenes()[0]->name="Intro";live40.list().getScenes()[1]->name="Groove";
edit->getLaunchQuantisation().type=te::LaunchQType::bar;
pump40(80);live40.launch(build40,1);float peakB40=run40(130);timerCallback();stopTimer();
check(playing40(live40.slot(build40,1)->getClip())&&peakB40>.00001f,"Lanzamiento de Builder");
live40.launch(nullptr,1);run40(215);timerCallback();run40(18);timerCallback();stopTimer();check(photo40(*this,"Live"),"Captura de Live");
live40.mapping(2);check(photo40(*this,"Map"),"Captura de mapa MIDI");live40.mapping(0);
tr40.stop(false,false);live40.back();live40.view(false);check(!live40.live&&photo40(*this,"Arrangement"),"Cambio a Arrangement");
live40.view(true);resized();auto song40=dir.getChildFile("Live40.pvlse");
check(te::EditFileOperations(*edit).saveAs(song40,true),"Guardar proyecto Live");load(song40);pump40(60);stopTimer();
kick40=live40.track(id40);check(live40.live&&live40.sceneKey(0)==scene40&&kick40&&live40.slot(kick40,0)->getClip(),"Recuperar pistas, escenas, vista y clips");
check(live40.maps.getNumChildren()>=4&&pvlseRemote::filter(cc40),"Recuperar asignaciones de proyecto");live40.tick();
live40.key(lkey40,this);check(kick40&&kick40->isSolo(false),String::fromUTF8("Atajo recuperado después de abrir"));
check(dynamic_cast<BuilderInstrument*>(tracksList()[2]->pluginList[0])!=nullptr,"Recuperar Kick Builder nativo");
newProject(false,false);check(!pvlseRemote::filter(cc40),"Proyecto nuevo sin capturar controles anteriores");
// A fresh, self-contained performance with no device- or user-specific routes.
newProject(true,true);stopTimer();live40.view(true);showDetail=false;showConsole=false;resized();
auto* dst40=tracksList()[0];auto* acid40=tracksList()[1];
live40.put(live40.slot(dst40,0),dst40->getClips()[0]->state);
live40.put(live40.slot(dst40,1),dst40->getClips()[0]->state);
live40.put(live40.slot(acid40,1),acid40->getClips()[0]->state);
live40.put(live40.slot(acid40,2),acid40->getClips()[0]->state);
addTrack(true);auto* bottom40=track();bottom40->setName("05   KICK BUILDER");
bottom40->pluginList.insertPlugin(edit->getPluginCache().createNewPlugin(BuilderInstrument::xmlTypeName,{}),0,nullptr);
fill40(bottom40,2,"Builder",4);fill40(bottom40,3,"Double",2);
live40.list().getScenes()[0]->name="Kick Engine";live40.list().getScenes()[1]->name="Engine + Acid";
live40.list().getScenes()[2]->name="Builder + Acid";live40.list().getScenes()[3]->name="Builder";
live40.mapping(1);for(int i=0;i<4;i++){live40.pick("scene||"+live40.sceneKey(i),"Escena "+String(i+1));live40.bind(String(i+1));}
live40.mapping(0);
auto demo40=dir.getChildFile("PVLSE_Live_140.pvlse");
check(te::EditFileOperations(*edit).saveAs(demo40,true),"Guardar ejemplo Live");
load(demo40);stopTimer();pump40(110);
check(live40.key(KeyPress('3',ModifierKeys::noModifiers,'3'),this)&&run40(130)>.0001f,"Escena desde teclado en ejemplo recargado");
edit->getTransport().stop(false,false);live40.back();pump40(40);
auto* src40=tracksList()[0];auto* dest40=newPrintTrack(*src40);pump40(75);
if(dest40){
    edit->dispatchPendingUpdatesSynchronously();edit->getTransport().ensureContextAllocated();run40(12);
    bool started40=live40.take(dest40,4);run40(228);live40.stopTakes();pump40(40);
    auto* out40=live40.slot(dest40,4);auto* take40=out40?dynamic_cast<te::WaveAudioClip*>(out40->getClip()):nullptr;
    check(started40&&take40&&take40->isLooping()&&dest40->getClips().isEmpty(),"Grabar audio interno directamente en una celda Live");
    if(take40){
        std::unique_ptr<AudioFormatReader> reader40(format.createReaderFor(take40->getOriginalFile()));
        AudioBuffer<float> data40(2,48000);data40.clear();
        check(reader40&&reader40->read(&data40,0,48000,0,true,true)&&data40.getMagnitude(0,48000)>.00001f,"Audio de la toma Live en disco");
    }
    edit->getTransport().stop(false,false);
}else check(false,"Crear ruta de audio a celda");
report.add("FAILURES "+String(fails));dir.getChildFile("validation.txt").replaceWithText(report.joinIntoString("\n"));return fails?1:0;
