auto& dm42=engine.getDeviceManager();auto& host42=dm42.getHostedAudioDeviceInterface();
te::HostedAudioDeviceInterface::Parameters config42;
config42.sampleRate=48000;config42.blockSize=256;config42.inputChannels=0;config42.outputChannels=2;
host42.initialise(config42);host42.prepareToPlay(48000,256);dm42.dispatchPendingUpdates();
auto pump42=[](int ms){MessageManager::getInstance()->runDispatchLoopUntil(ms);};
auto photo42=[&](Component& c,const String& name){
    FileOutputStream out(dir.getChildFile(name+".png"));out.setPosition(0);out.truncate();
    return PNGImageFormat().writeImageToStream(c.createComponentSnapshot(c.getLocalBounds(),true,1.f),out);
};
AudioBuffer<float> pcm42(2,256);MidiBuffer seq42;
auto run42=[&](int blocks){
    float peak=0;for(int j=0;j<blocks;++j){
        pcm42.clear();seq42.clear();host42.processBlock(pcm42,seq42);peak=jmax(peak,pcm42.getMagnitude(0,256));
        if(j%32==0){pump42(1);deck->tick();}
    }return peak;
};
setSize(1800,1020);newProject(false,true);selectTrack(0);deleteTracks();stopTimer();showBrowser=true;showRightLibrary=false;
showConsole=false;showDetail=false;resized();project=dir.getChildFile("PVLSE_F_Loops_140.pvlse");
tempo.setValue(140,sendNotificationSync);auto& f42=*fl;showFLoops();
check(f42.isVisible()&&f42.count()==4&&f42.scene()<0,"Vista nueva con cuatro pasos sin escena extra");
auto sounds42=f42.defaultKit().findChildFiles(File::findFiles,false,"*.wav");sounds42.sort();
check(sounds42.size()==12,"Kit de 12 sonidos");
if(sounds42.size()<12)return 1;
auto snapshot42=[&]{return f42.createComponentSnapshot(f42.getLocalBounds(),true,1.f);};
auto hit42=[&](String key){for(auto h:f42.hits)if(h.key==key)return h.r.getCentre();return Point<int>(-1,-1);};
snapshot42();
f42.filesDropped({sounds42[0].getFullPathName()},hit42("channel").x,hit42("channel").y);
auto* kick42=f42.rows().getFirst();
check(kick42&&dynamic_cast<te::SamplerPlugin*>(f42.synth(kick42)),"Soltar un WAV sobre el canal MIDI");
if(!kick42){check(false,"Cargar kick "+f42.hint);return 1;}
kick42->setName("Kick");kick42->setColour(f42.lane(0));String key42=f42.id(kick42);
check(f42.writeStep(kick42,0,true)&&f42.noteAt(kick42,0),"Primer paso en el Sampler");
edit->getTransport().ensureContextAllocated();pump42(170);f42.startPattern();pump42(55);
auto onset42=run42(77),more42=run42(190);
check(onset42>.0001f,"PAT primer golpe "+String(onset42,5));
check(more42>.0001f,"PAT en bucle "+String(more42,5));f42.stop();
for(auto n42:{8,128,364}){
    f42.setSteps(n42);check(f42.count()==n42&&f42.writeStep(kick42,n42-1,true)&&f42.noteAt(kick42,n42-1)
        &&std::abs(beats(f42.clip(kick42)->getPosition().getEnd())-.25*n42)<.001,
        "Ultimo paso y longitud "+String(n42));
    check(f42.writeStep(kick42,n42-1,false)&&!f42.noteAt(kick42,n42-1),"Borrar paso "+String(n42));
}
f42.setSteps(16);f42.fillEvery(kick42,4);
check(f42.clip(kick42)->getSequence().getNumNotes()==4,"Rellenar cada cuatro");
auto first42=f42.scene();auto firstId42=f42.patternKey;
std::vector<std::vector<int>> rhythm42={{},{4,12},{0,2,4,6,8,10,12,14},{2,6,10,14},{3,6,11,15},{1,3,7,9,10,13,15},{3,10,14},{1,6,12,15},{7,15},{2,10}};
for(int i42=1;i42<int(rhythm42.size());++i42){
    snapshot42();auto dest42=hit42("rackspace");auto before42=f42.rows().size();
    for(auto entry42:f42.files)if(entry42.file==sounds42[i42]){f42.accept(entry42,dest42);break;}
    auto* t42=f42.rows().size()==before42+1?f42.rows().getLast():nullptr;
    if(!t42){check(false,"Nuevo sampler "+f42.hint);return 1;}
    t42->setName(sounds42[i42].getFileNameWithoutExtension().substring(3));t42->setColour(f42.lane(i42));f42.graphType=0;
    f42.volume(t42)->setVolumeDb(-float((3*i42)%7+3));
    f42.volume(t42)->setPan(float((i42%5)-2)*.08f);
    for(int j42:rhythm42[i42])f42.graphEdit(t42,j42,.38+((j42*11+i42*3)%37)*.011);
}
check(f42.rows().size()==10,"Nueve canales nuevos desde el navegador");
auto* hat42=f42.rows()[2];
f42.graphType=1;f42.graphEdit(hat42,2,.75);
f42.graphType=2;f42.graphEdit(hat42,2,.625);
f42.graphType=3;f42.graphEdit(hat42,2,.11);
f42.graphType=4;f42.graphEdit(hat42,2,.35);
auto* note42=f42.noteAt(hat42,2);
check(note42&&int(note42->state["flPan"])==32&&note42->getNoteNumber()==66&&note42->getStartBeat().inBeats()>.5
    &&std::abs(note42->getLengthBeats().inBeats()-.35)<.00001,"Pan, afinacion, desplazamiento y duracion por paso");
f42.graphType=0;f42.stamp(0);f42.stamp(4);f42.writeStep(kick42,14,true);
auto linked42=[&](int n){int hits=0;for(auto* c:kick42->getClips())if(auto* m=dynamic_cast<te::MidiClip*>(c))
    if(m->state["flSource"].toString()==firstId42&&m->getSequence().getNumNotes()==n)++hits;return hits;};
check(linked42(5)==2,"Dos copias de Playlist vinculadas al anadir");
f42.writeStep(kick42,14,false);check(linked42(4)==2,"Dos copias vinculadas al borrar");
int second42=f42.makePattern(true);
check(second42>first42&&f42.noteAt(kick42,4),"Duplicar patron");
f42.writeStep(kick42,14,true);f42.writeStep(hat42,15,true);f42.stamp(8);f42.stamp(12);
f42.selectPattern(first42);check(!f42.noteAt(kick42,14),"Variacion independiente");f42.stamp(16);
f42.selectPattern(second42);f42.stamp(20);f42.stamp(24);f42.stamp(28);
f42.selectPattern(first42);pxBeat=18;f42.choose(kick42);
addDevice({"EQ Eight",EQ8::xmlTypeName});addDevice({"Utility",Utility::xmlTypeName});
f42.fxID=key42;f42.selected=key42;f42.firstTrack=0;
f42.hint="";f42.heard=sounds42[0];f42.waveform(sounds42[0]);f42.song(true);
f42.tr().setPosition(TP(0));pump42(220);f42.play();pump42(100);
auto out42=run42(430);check(out42>.00001f,"SONG audio "+String(out42,5));
for(int i42=0;i42<218;++i42){run42(6);timerCallback();stopTimer();}
check(!kick42->playSlotClips.get(),"SONG libera el bombo del lanzador");
check(photo42(*this,"PVLSE_0.5.42_F_Loops"),"Captura");
f42.stop();f42.closeDock();f42.firstTrack=0;scrollVertical(0);leftBeat=0;marker=0;lastTransportX=-1;
check(photo42(*this,"PVLSE_0.5.44_F_Loops"),"Playlist con diez canales y mezclador de F Loops");
f42.song(false);f42.selected=f42.id(hat42);
f42.toggle(FLoops::PianoPane,true);f42.panels[FLoops::PianoPane].r={431,100,1320,434};
f42.toggle(FLoops::Graph,true);f42.panels[FLoops::Graph].r={431,550,1000,295};
check(photo42(*this,"PVLSE_0.5.42_Editor"),"Captura de edicion");f42.resetPanels();
auto& tempoRect42=f42.panels[FLoops::Tempo].r;tempoRect42.translate(30,97);auto moved42=tempoRect42;
f42.savePanels();f42.leave(true);check(deck->live&&!f42.isVisible(),"Volver a Live");
showFLoops();check(tempoRect42==moved42,"Posicion de tempo al reabrir");
f42.leave(false);check(!deck->live&&!f42.isVisible(),"Volver a Arrangement");showFLoops();
auto song42=dir.getChildFile("FLoops042.pvlse");
check(te::EditFileOperations(*edit).saveAs(song42,true),"Guardar proyecto");
load(song42);stopTimer();pump42(125);kick42=f42.channel(key42);
check(f42.isVisible()&&tempoRect42==moved42,"Vista y posicion de tempo al cargar");
check(f42.count()==16&&f42.patterns().size()==2&&kick42&&f42.noteAt(kick42,4)&&linked42(4)==3,"Patrones y notas al cargar");
f42.resetPanels();f42.savePanels();f42.startPattern();pump42(90);auto again42=run42(440);
check(again42>.0001f,"PAT tras cargar "+String(again42,5));f42.stop();
auto dest42=dir.getChildFile("Demo");dest42.createDirectory();
auto ex42=dest42.getChildFile("PVLSE_F_Loops_140.pvlse");

f42.fxID=f42.selected=key42;f42.selectPattern(f42.patterns().getFirst());f42.tr().setPosition(TP(0));
check(saveCollected(ex42)&&ex42.existsAsFile(),"Recoger samples en el nuevo directorio");
auto movedDir42=dir.getChildFile("Portable");check(dest42.moveFileTo(movedDir42),"Mover carpeta de ejemplo");
load(movedDir42.getChildFile(ex42.getFileName()));pump42(170);stopTimer();
kick42=f42.channel(key42);
if(kick42)kick42->setSolo(true);
f42.startPattern();pump42(80);auto port42=run42(440);f42.stop();
check(kick42&&port42>.0001f,"Bombo despues de mover el proyecto "+String(port42,5));
f42.song(true);pump42(75);f42.play();pump42(75);run42(72);f42.pulse();auto mono42=run42(460);
check(kick42&&mono42>.0001f,"Bombo solo en SONG tras PAT "+String(mono42,5));
f42.stop();
report.add("FAILURES "+String(fails));dir.getChildFile("validation.txt").replaceWithText(report.joinIntoString("\n"));return fails?1:0;
