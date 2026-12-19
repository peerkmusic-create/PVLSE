// Simulate drops through the same targets used by the browser and the Live grid.
auto& dm41=engine.getDeviceManager();
auto& driver41=dm41.getHostedAudioDeviceInterface();
te::HostedAudioDeviceInterface::Parameters config41;
config41.sampleRate=48000;config41.blockSize=256;config41.inputChannels=0;config41.outputChannels=2;
driver41.initialise(config41);driver41.prepareToPlay(48000,256);dm41.dispatchPendingUpdates();
setSize(1680,925);newProject(false,true);stopTimer();selectTrack(1);resized();
auto* t41=track();auto target41=t41->itemID;const auto initial41=tracksList().size();
auto synth41=[&]()->te::Plugin*{
    te::Plugin* result=nullptr;
    for(auto* p:t41->pluginList)if(p->isSynth()){if(result)return nullptr;result=p;}
    return result;
};
auto matches41=[&](String type){auto* p=synth41();return p&&p->getPluginType()==type;};
auto same41=[&]{return track()==t41&&track()->itemID==target41&&tracksList().size()==initial41;};
Browser::Item kick41{"Kick",KickInstrument::xmlTypeName,{},true},build41{"Builder",BuilderInstrument::xmlTypeName,{},true};
Browser::Item sampler41{"Sampler",te::SamplerPlugin::xmlTypeName,{},true};
t41->setName("DRUMS 41");t41->getVolumePlugin()->setVolumeDb(-8.5f);t41->getVolumePlugin()->setPan(.26f);
addDevice(kick41);addDevice({"Arpeggiator",pmidi::spec(pmidi::Arp).id});addDevice({"Utility",Utility::xmlTypeName});
te::Plugin::Ptr old41=synth41();int index41=t41->pluginList.indexOf(old41.get());
auto chain41=t41->pluginList.getPlugins();
auto retained41=[&]{
    if(t41->pluginList.size()!=chain41.size())return false;
    for(int i=0;i<chain41.size();++i)if(i!=index41&&chain41[i].get()!=t41->pluginList[i])return false;
    return index41==1&&synth41()&&synth41()==t41->pluginList[index41];
};
createMidi(0,4);auto* clip41=midiClip();
if(clip41)clip41->getSequence().addNote(36,BP(0),BD(.25),109,0,&edit->getUndoManager());
deck->ensure(8);
auto* slot41=deck->blank(t41,0);
if(slot41)slot41->getSequence().addNote(40,BP(0),BD(.5),96,0,&edit->getUndoManager());
auto clips41=[&]{
    return t41->getClips().size()==1&&t41->getClips()[0]==clip41&&clip41&&clip41->getSequence().getNumNotes()==1
       &&deck->slot(t41,0)&&deck->slot(t41,0)->getClip()==slot41&&slot41&&slot41->getSequence().getNumNotes()==1;
};
check(old41&&index41==1&&clips41()&&bool(t41->state["pvlseMidi"]),"Pista MIDI con dos clips y cadena MIDI / instrumento / audio");
selectTrack(0);resized();
timeline.itemDropped({itemDescription(build41),&browser.list,{50,trackY(1)+12}});
check(same41()&&matches41(BuilderInstrument::xmlTypeName),"Arrangement sustituye el instrumento en la pista de destino");
check(retained41()&&clips41(),"Mismos efectos, orden, notas y clips de Arrangement y Live");
check(t41->getName()=="DRUMS 41"&&std::abs(t41->getVolumePlugin()->getVolumeDb()+8.5f)<.01f
      &&std::abs(t41->getVolumePlugin()->getPan()-.26f)<.001f,"Nombre, volumen y panorama conservados");
check(chain.getSelectedItemIndex()==index41,"Nuevo instrumento seleccionado en su sitio");
history(false);
check(same41()&&matches41(KickInstrument::xmlTypeName)&&synth41()->itemID==old41->itemID&&retained41()&&clips41(),"Deshacer en un paso recupera el instrumento anterior");
history(true);
check(same41()&&matches41(BuilderInstrument::xmlTypeName)&&retained41()&&clips41(),"Rehacer en un paso");
selectTrack(0);if(!deck->live)keyPressed(KeyPress(KeyPress::tabKey));resized();
auto capture41=deck->createComponentSnapshot(deck->getLocalBounds(),true,1.f);
bool found41=false;
for(auto z:deck->zones)if(z.id=="select|"+deck->tid(t41)){
    found41=true;deck->itemDropped({itemDescription(sampler41),&browser.list,z.r.getCentre()});break;
}
check(found41&&same41()&&matches41(te::SamplerPlugin::xmlTypeName)&&retained41()&&clips41(),"Live sustituye por Sampler sin seleccionar antes la pista");
selectTrack(1);
pluginStrip.itemDropped({itemDescription(kick41),&browser.list,{2,2}});
check(same41()&&matches41(KickInstrument::xmlTypeName)&&retained41(),"Cadena de dispositivos sustituye Sampler");
auto rack41=dir.getChildFile("test.pvlserack");
rack41.replaceWithText("<PVLSERack version=\"1\" kind=\"InstrumentGroupDevice\" name=\"Rack\"><Macros/><Variations/><Chain name=\"A\"/></PVLSERack>");
dropSurfaceFiles({rack41.getFullPathName()},false,0,false);
check(same41()&&matches41(NativeRack::xmlTypeName)&&retained41(),"Rack de instrumento sustituye en la misma pista");
handleDrop(itemDescription(build41),false);
check(same41()&&matches41(BuilderInstrument::xmlTypeName)&&retained41(),"Se puede sustituir el rack");
auto bundle41=SystemStats::getEnvironmentVariable("PVLSE_QA_PRINT_VST3",{});
if(bundle41.isNotEmpty()){
    AudioPluginFormatManager fm41;fm41.addDefaultFormats();OwnedArray<PluginDescription> types41;
    for(auto* f:fm41.getFormats())f->findAllTypesForFile(types41,bundle41);
    check(!types41.isEmpty()&&types41[0]->isInstrument,"VST3 de prueba reconocido como instrumento");
    if(!types41.isEmpty()){
        auto d=*types41[0];engine.getPluginManager().knownPluginList.addType(d);
        handleDrop(itemDescription({d.name,te::ExternalPlugin::xmlTypeName,d,true}),false);
        auto* ext=dynamic_cast<te::ExternalPlugin*>(synth41());
        check(ext&&ext->getAudioPluginInstance()&&same41()&&retained41(),"VST3 externo cargado en el hueco original");
        handleDrop(itemDescription(kick41),false);
        check(same41()&&matches41(KickInstrument::xmlTypeName)&&retained41(),"Nativo sustituye al VST3");
        dropSurfaceFiles({bundle41},false,0,false);
        check(same41()&&dynamic_cast<te::ExternalPlugin*>(synth41())!=nullptr&&retained41(),"Arrastre de archivo VST3 detectado");
    }
}
if(deck->live)keyPressed(KeyPress(KeyPress::tabKey));
selectTrack(0);showConsole=true;showDetail=true;resized();mixConsole->refresh();
auto drag41=DragAndDropTarget::SourceDetails(itemDescription(sampler41),&browser.list,{20,20});
DragAndDropTarget* strip41=nullptr;
std::function<void(Component&)> find41=[&](Component& parent){
    for(auto* c:parent.getChildren()){
        if(auto* d=dynamic_cast<DragAndDropTarget*>(c);d&&d->isInterestedInDragSource(drag41)&&!strip41)strip41=d;
        find41(*c);
    }
};
find41(*mixConsole);
if(strip41)strip41->itemDropped(drag41);
check(strip41&&same41()&&matches41(te::SamplerPlugin::xmlTypeName)&&retained41(),"Soltar sobre la pista MIDI en el mezclador");
selectTrack(1);
auto* before41=synth41();
PluginDescription missing41;missing41.name="Missing41";missing41.pluginFormatName="VST3";missing41.isInstrument=true;
missing41.fileOrIdentifier=dir.getChildFile("Missing41.vst3").getFullPathName();
handleDrop(itemDescription({missing41.name,te::ExternalPlugin::xmlTypeName,missing41,true}),false);
check(before41&&synth41()==before41&&same41()&&retained41()&&clips41(),"Un VST3 que falla conserva el instrumento y los clips");
handleDrop(itemDescription({"Utility",Utility::xmlTypeName}),false);
check(same41()&&synth41()==before41&&t41->pluginList.size()==chain41.size()+1,"Soltar un efecto sigue sumando un efecto");
handleDrop(itemDescription(kick41),true);
check(tracksList().size()==initial41+1&&track()!=t41&&synth41()==before41,"Soltar en espacio libre crea pista nueva");
selectTrack(1);addDevice(kick41);
check(tracksList().size()==initial41+2&&track()!=t41&&synth41()==before41,"El doble clic mantiene la insercion anterior");
report.add("FAILURES "+String(fails));dir.getChildFile("validation.txt").replaceWithText(report.joinIntoString("\n"));return fails?1:0;
