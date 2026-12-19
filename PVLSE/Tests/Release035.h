// Run with PVLSE_QA_035=1 and --qa-headless <absolute-output-dir>.
auto picture=[&](String name){
    FileOutputStream out(dir.getChildFile(name+".png"));
    PNGImageFormat().writeImageToStream(createComponentSnapshot(getLocalBounds()),out);
};
auto& dm=engine.getDeviceManager();
auto& device=dm.getHostedAudioDeviceInterface();
te::HostedAudioDeviceInterface::Parameters config;
config.sampleRate=48000;config.blockSize=256;config.inputChannels=0;config.outputChannels=2;
device.initialise(config);device.prepareToPlay(config.sampleRate,config.blockSize);dm.dispatchPendingUpdates();
if(SystemStats::getEnvironmentVariable("PVLSE_QA_035","")!="bass"){
    const auto demo=File::getSpecialLocation(File::currentExecutableFile).getSiblingFile("Examples/PVLSE_Demo_140_BPM.pvlse");
    if(demo.existsAsFile()){
        load(demo);
        check(everSaved&&tracksList().size()>=2&&std::abs(bpm()-140)<.001&&tracksList()[0]->pluginList.findFirstPluginOfType<KickInstrument>()&&tracksList()[0]->getClips().size()>0,"Proyecto de ejemplo anterior, tempo, instrumento y clips");
    }else check(false,"Falta el proyecto de ejemplo");
    const auto duck=demo.getSiblingFile("Performance/Acid_Ducking_140.pvlse");
    if(duck.existsAsFile()){
        load(duck);
        auto* ch=tracksList()[0];
        check(everSaved&&tracksList().size()>=3&&std::abs(bpm()-140)<.001&&ch&&ch->pluginList.size()>1&&
              dynamic_cast<AcidInstrument*>(ch->pluginList[0])&&dynamic_cast<te::CompressorPlugin*>(ch->pluginList[1]),
              "Acid Ducking anterior conserva instrumento y compresor en orden");
    }else check(false,"Falta el segundo proyecto de ejemplo");
    runRulerTests(dir,check);runGuideTests(dir,check);
    newProject(true);stopTimer();setSize(1600,1000);showDetail=showBrowser=true;showConsole=detailMidi=automation=false;
    browserWidth=372;categoryWidth=133;detailHeight=320;leftBeat=0;pxBeat=4.8;resized();scrollVertical(0);
    browserSection.setSelectedId(2,sendNotificationSync);browser.refresh();
    check(browserSection.getNumItems()==5&&browser.root->getNumSubItems()==browser.shown.size()&&browser.shown.size()>=4,String::fromUTF8("Cinco categorías, instrumentos sin subcategorías repetidas"));
    auto savedFav=browser.favourites;browser.favourites.clear();
    Browser::Item fav{"Peerk Kick Engine",KickInstrument::xmlTypeName,{},true};
    browser.toggleFavourite(fav);browser.favourites.clear();restoreUI();browserSection.setSelectedId(1,sendNotificationSync);browser.refresh();
    check(browser.shown.size()==1&&browser.shown[0].type==fav.type,"El favorito persiste al restaurar la interfaz");
    browser.favourites=savedFav;browserSection.setSelectedId(4,sendNotificationSync);
    check(browser.shown.size()==pmidi::Count+1,"Efectos MIDI accesibles");
    browserSection.setSelectedId(3,sendNotificationSync);browser.refresh();
    check(!browserMatches({"MIDI","file:midi"})&&!browserMatches({"sample","file:audio"})&&!browserMatches({"VST","vst"}),"Sin archivos ni VST externos duplicados en nativos");
    selectTrack(0);addDevice({"EQ 8",EQ8::xmlTypeName});
    auto order=deviceOrder();
    check(order.size()==2&&devices.getViewedComponent()&&devices.getViewedComponent()->getNumChildComponents()==2&&devicePanel&&dynamic_cast<EQ8*>(devicePanel->plugin())&&devicePanel->editor()&&windows.isEmpty(),"Kick Engine y EQ 8 visibles a la vez sin ventana");
    if(order.size()==2){
        check(!reorderDevice(order[1],0)&&currentPlugins()[order[0]]->isSynth(),"Se rechaza mover EQ delante del instrumento");
        auto* row=devices.getViewedComponent();
        if(row&&row->getNumChildComponents()==2){
            auto* cell=row->getChildComponent(0);
            auto toggle=MouseEvent(Desktop::getInstance().getMainMouseSource(),{12,10},ModifierKeys(ModifierKeys::leftButtonModifier),1,0,0,0,0,row,row,Time::getCurrentTime(),{12,10},Time::getCurrentTime(),1,false);
            row->mouseDown(toggle);check(cell->getWidth()<50,"Plegar dispositivo");row->mouseDown(toggle);
            check(cell->getWidth()>300,"Desplegar dispositivo");
        }
    }
    setStatus("");MessageManager::getInstance()->runDispatchLoopUntil(80);picture("Cadena");
    addDevice({"Utility",Utility::xmlTypeName});
    if(auto* row=devices.getViewedComponent();row&&deviceOrder().size()==3){
        check(devices.getViewPositionX()>0&&row->getWidth()>devices.getWidth(),"Desplazamiento horizontal hacia el tercer dispositivo");
        auto* firstFx=currentPlugins()[deviceOrder()[1]];auto* lastFx=currentPlugins()[deviceOrder()[2]];
        const Point<float> start{float(row->getChildComponent(2)->getX()+100),10},end{float(row->getChildComponent(1)->getX()+60),10};
        auto dragEvent=[&](Point<float> pt,bool down){
            return MouseEvent(Desktop::getInstance().getMainMouseSource(),pt,ModifierKeys(down?ModifierKeys::leftButtonModifier:0),1,0,0,0,0,row,row,Time::getCurrentTime(),start,Time::getCurrentTime(),1,pt!=start);
        };
        row->mouseDown(dragEvent(start,true));row->mouseDrag(dragEvent(end,true));row->mouseUp(dragEvent(end,false));
        check(currentPlugins()[deviceOrder()[1]]==lastFx&&currentPlugins()[deviceOrder()[2]]==firstFx,"Arrastrar la cabecera de Utility cambia la cadena de procesamiento");
        removeDevice(currentPlugins().indexOf(lastFx));
    }else check(false,"Tercer dispositivo");
    setStatus("");
    bool marks=true;auto top=timeline.createComponentSnapshot({0,0,contentWidth(),24});
    for(int n=0;n<9;++n){
        const int x=roundToInt(xAt(16*n));
        marks&=arrangementGuides::position(16*n)==String(4*n+1)&&x<top.getWidth()&&top.getPixelAt(x,10)!=palette::panel;
    }
    check(marks&&arrangementGuides::Scale(pxBeat).label==16,String::fromUTF8("Marcas de compás 1 a 33 cada cuatro compases"));
    pxBeat=26;arrangementGrid=GridSettings();arrangementGrid.step=.25;resized();
    auto testMove=[&](int from,int to,bool snapping,String name){
        auto* original=tracksList()[from]->getClips()[0];auto old=original->getPosition().getStart();
        arrangementGrid.snap=snapping;
        Point<float> start{28,float(trackY(from)+12)},end{167,float(trackY(to)+12)};
        auto ev=[&](Point<float> pt,bool held){return MouseEvent(Desktop::getInstance().getMainMouseSource(),pt,ModifierKeys(held?ModifierKeys::leftButtonModifier:0),1,0,0,0,0,&timeline,&timeline,Time::getCurrentTime(),start,Time::getCurrentTime(),1,pt!=start);};
        auto drag=[&]{timeline.mouseDown(ev(start,true));timeline.mouseDrag(ev(end,true));};
        drag();check(!timeline.movePreview.isEmpty()&&original->getPosition().getStart()==old&&original->getTrack()==tracksList()[from],name+" conserva el origen durante la vista previa");
        picture(name);
        keyPressed(KeyPress(KeyPress::escapeKey),&timeline);timeline.mouseUp(ev(end,false));
        check(timeline.movePreview.isEmpty()&&original->getPosition().getStart()==old&&original->getTrack()==tracksList()[from],name+" se cancela con Esc");
        drag();const double expected=timeline.movePreview.isEmpty()?-10:timeline.movePreview[0].start;
        timeline.mouseUp(ev(end,false));
        const double placed=original->getPosition().getStart().inSeconds();
        check(original->getTrack()==tracksList()[to]&&std::abs(placed-expected)<1.e-7&&std::abs(beats(TP(placed))-(snapping?5.25:139./26))<1.e-5,name+" coincide al soltar");
    };
    testMove(0,1,true,"MIDI");
    {
        const Point<float> a{xAt(6),float(trackY(1)+12)}, b{xAt(8),float(trackY(0)+12)};
        auto ev=[&](Point<float> p,bool down){return MouseEvent(Desktop::getInstance().getMainMouseSource(),p,ModifierKeys(ModifierKeys::ctrlModifier|(down?ModifierKeys::leftButtonModifier:0)),1,0,0,0,0,&timeline,&timeline,Time::getCurrentTime(),a,Time::getCurrentTime(),1,p!=a);};
        auto lead=tracksList()[1]->getClips().size();
        timeline.mouseDown(ev(a,true));timeline.mouseDrag(ev(b,true));
        check(timeline.dragCopy&&tracksList()[0]->getClips().isEmpty()&&tracksList()[1]->getClips().size()==lead,"Ctrl no duplica el MIDI antes de soltar");
        timeline.mouseUp(ev(b,false));
        check(tracksList()[0]->getClips().size()==1&&tracksList()[1]->getClips().size()==lead,"Ctrl crea una copia al soltar y conserva el original");
    }
    newProject(false,false);stopTimer();pxBeat=26;leftBeat=0;trackScroll=0;resized();
    auto file=dir.getChildFile("Prueba.wav");AudioBuffer<float> sig(2,96000);
    for(int i=0;i<96000;++i)for(int ch=0;ch<2;++ch)sig.setSample(ch,i,.6f*std::sin(i*.042f)*std::exp(-float(i%12000)/3100));
    editing::write(file,sig,48000);auto wave=tracksList()[0]->insertWaveClip("Audio",file,{{TP(0),TP(2)},TD(0)},false);
    if(wave){wave->setAutoTempo(false);timeline.createComponentSnapshot(timeline.getLocalBounds());MessageManager::getInstance()->runDispatchLoopUntil(220);testMove(0,1,false,"Audio");}
    else check(false,String::fromUTF8("Importación WAV"));
    wave=nullptr;
    runDeviceOrderTests(dir,check);
    runDeviceEditorTests(dir,check);
    runExternalAutomationTests(dir,check);
}
for(int ms:{5,170,550}){
    newProject(false,false);stopTimer();selectTrack(1);edit->tempoSequence.getTempo(0)->setBpm(120);
    addDevice({"PEERK BASS 01","pvlse_bass",{},true});
    auto* bass=dynamic_cast<InstrumentBridge*>(currentPlugins()[0]);
    if(!bass){check(false,"Cargar bajo");break;}
    auto* release=dynamic_cast<AudioProcessorParameterWithID*>(bass->processor->getParameters()[21]);
    if(!release||release->paramID!="arel"){check(false,"AMP RELEASE");break;}
    auto* range=dynamic_cast<RangedAudioParameter*>(release);
    bass->params[21]->parameter->setParameter(range->convertTo0to1(ms*.001f),sendNotification);
    createMidi(0,8);
    auto note=[&](int start,int duration,int key,int vel){midiClip()->getSequence().addNote(key,BP(start*.002),BD(duration*.002),vel,0,&edit->getUndoManager());};
    note(125,93,36,117);note(219,141,36,79);note(510,40,36,105);note(760,800,31,116);
    note(1700,290,36,117);note(1830,240,43,78);
    for(int n=0;n<8;++n)note(2240+n*120,119,36,117);
    auto& transport=edit->getTransport();transport.looping=false;
    edit->dispatchPendingUpdatesSynchronously();transport.ensureContextAllocated();MessageManager::getInstance()->runDispatchLoopUntil(70);
    AudioBuffer<float> playAudio(2,192000),block(2,256);MidiBuffer midi;playAudio.clear();
    for(int i=0;i<10;++i){block.clear();midi.clear();device.processBlock(block,midi);}
    transport.setPosition(TP(0));transport.play(false);
    for(int i=0;i<192000;i+=256){
        block.clear();midi.clear();device.processBlock(block,midi);
        for(int ch=0;ch<2;++ch)playAudio.copyFrom(ch,i,block,ch,0,256);
    }
    transport.stop(false,false);
    const String suffix=String(ms)+".wav";
    check(playAudio.getMagnitude(0,192000)>.02f&&editing::write(dir.getChildFile("Play"+suffix),playAudio,48000),String::fromUTF8("Reproducción real del motor, bloques de 256, release ")+String(ms));
    audioExport::Settings out;out.rate=48000;out.bits=32;out.dither=audioExport::Dither::none;String statusText;
    auto dest=dir.getChildFile("Export"+suffix);
    auto ok=writeAudioExport(out,{TP(0),TP(4)},{nullptr},dest,statusText);
    std::unique_ptr<AudioFormatReader> reader(format.createReaderFor(dest));
    check(ok.wasOk()&&reader&&reader->lengthInSamples==192000&&reader->read(&playAudio,0,192000,0,true,true)&&playAudio.getMagnitude(0,192000)>.02f,String::fromUTF8("Exportación WAV 48 kHz, release ")+String(ms)+" "+ok.getErrorMessage());
}
report.add("FAILURES "+String(fails));dir.getChildFile("validation.txt").replaceWithText(report.joinIntoString("\n"));return fails?1:0;
