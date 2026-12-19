#pragma once
void Main::runRecoveryEQTests(const File& dir,std::function<void(bool,String)> check){
    auto pump=[](){MessageManager::getInstance()->runDispatchLoopUntil(140);};
    newProject(true);selectMaster();addDevice({"EQ 8",EQ8::xmlTypeName});
    auto* eq=dynamic_cast<EQ8*>(currentPlugins()[0]);
    auto* panel=devicePanel?dynamic_cast<EqualiserPanel*>(devicePanel->editor()):nullptr;
    check(eq&&panel,"EQ 8 abre el editor grafico nativo en el master");if(!eq||!panel)return;
    const auto mode=SystemStats::getEnvironmentVariable("PVLSE_QA_CRASH_STAGE","");
    if(mode=="restore"){
        startRecovery(dir.getChildFile("restart"));
        eq=dynamic_cast<EQ8*>(edit->getMasterPluginList()[0]);
        check(eq&&roundToInt(eq->val(EQ8::index(0,0,EQ8::shape)))==pvlseEq::highPass48&&std::abs(eq->val(0)-30.3f)<.01f,"Otro proceso reabre el EQ del ultimo autoguardado");
        check(tracksList().size()>0&&tracksList()[0]->getName()=="TAKE RESTART"&&masterSelected&&!everSaved&&recoveredSession,"Recupera proyecto sin guardar, pista editada y seleccion del master");
        auto* native=dynamic_cast<InstrumentBridge*>(tracksList()[0]->pluginList[0]);check(native&&std::abs(native->val(0)-.41f)<.001f,"El instrumento recupera el ultimo parametro modificado");
        if(recovery)recovery->clean();recovery.reset();return;
    }
    auto& transport=edit->getTransport();
    transport.stop(false,true);transport.freePlaybackContext();
    eq->initialise({TP(0),48000,256});
    panel->applySubCut();pump();
    check(std::abs(panel->responseDb(15.15)+48.14)<.25,"La grafica presenta el corte real de unos 48 dB una octava por debajo de 30,3 Hz");
    check(std::abs(eq->val(EQ8::index(0,0,EQ8::quality))-.72f)<.001f&&eq->val(3)==100,"El ajuste SUB cambia solo la primera banda");
    if(mode=="write"){
        startRecovery(dir.getChildFile("restart"));tracksList()[0]->setName("TAKE RESTART");
        auto* instrument=dynamic_cast<InstrumentBridge*>(tracksList()[0]->pluginList[0]);instrument->params[0]->parameter->setParameter(.41f,sendNotification);
        backupTime-=2000;backupEdit(false);while(recovery->busy())Thread::sleep(10);
        dir.getChildFile("ready-to-kill").replaceWithText("ok");
        for(;;)Thread::sleep(200);
    }
    auto set=[&](int i,float x){eq->params[i]->parameter->setParameter(x,sendNotification);};
    set(EQ8::modeIndex,1);set(EQ8::index(1,0,EQ8::shape),pvlseEq::lowPass48);set(EQ8::index(1,0,EQ8::frequency),1000);
    auto render=[&](int channelMode,bool opposite){
        set(EQ8::modeIndex,float(channelMode));eq->initialise({TP(0),48000.,256});
        AudioBuffer<float> signal(2,8192);
        for(int i=0;i<8192;++i){const auto x=float(.5*std::sin(2*pvlseEq::pi*6000*i/48000.));signal.setSample(0,i,x);signal.setSample(1,i,opposite?-x:x);}
        eq->process(signal,0,8192);return std::pair(signal.getRMSLevel(0,4096,4096),signal.getRMSLevel(1,4096,4096));
    };
    auto lr=render(1,false),mid=render(2,false),side=render(2,true);
    check(lr.first>.34f&&lr.second<.001f,"L/R filtra el canal derecho de forma independiente");
    check(mid.first>.34f&&mid.second>.34f&&side.first<.001f&&side.second<.001f,"M/S conserva el centro y permite cortar solo los laterales");
    set(EQ8::modeIndex,0);set(EQ8::trimIndex,-6);auto trimmed=render(0,false);
    check(std::abs(trimmed.first/.353553f-.501187f)<.005f,"Salida global de -6 dB medida sobre audio");
    set(EQ8::trimIndex,0);set(EQ8::index(0,3,EQ8::gain),8);set(EQ8::scaleIndex,-100);
    check(panel->responseDb(600)<-7.9,"Una escala negativa invierte la ganancia de campana");
    set(EQ8::scaleIndex,100);set(EQ8::index(0,3,EQ8::gain),0);
    // Feed the actual master insert and take a native JUCE snapshot of its editor.
    EQ8::Frame discard;eq->takeFrame(discard);eq->initialise({TP(0),48000.,256});
    AudioBuffer<float> fixture(2,EQ8::fftSize);Random rng(231);double pink=0;
    for(int n=0;n<EQ8::fftSize;++n){
        pink=.965*pink+.035*(rng.nextDouble()*2-1);
        const auto x=float(.37*std::sin(2*pvlseEq::pi*47*n/48000.)+.16*std::sin(2*pvlseEq::pi*148*n/48000.)+1.6*pink+.035*(rng.nextDouble()*2-1));
        fixture.setSample(0,n,x);fixture.setSample(1,n,.8f*x);
    }
    eq->process(fixture,0,fixture.getNumSamples());MessageManager::getInstance()->runDispatchLoopUntil(60);
    auto picture=dir.getChildFile("PVLSE_0.5.10_EQ.png");picture.deleteFile();
    {FileOutputStream stream(picture);check(PNGImageFormat().writeImageToStream(panel->createComponentSnapshot(panel->getLocalBounds()),stream),"Captura del editor con espectro de audio procesado");}
    auto journal=dir.getChildFile("journal-"+Uuid().toString());startRecovery(journal);
    tracksList()[0]->setName("Toma A");backupEdit(true);tracksList()[0]->setName("Toma B");backupEdit(true);
    auto latest=recovery->latest();check(latest.isValid()&&latest.getChildWithName(te::IDs::EDIT).toXmlString().contains("Toma B"),"El ultimo punto valido contiene la ultima edicion");
    const auto id=latest["series"].toString();
    auto recentFile=journal.getChildFile(id+"-"+String(int(int64(latest["sequence"])%3))+".xml");
    recentFile.replaceWithText("<truncado");
    auto previous=recovery->latest();
    check(previous.isValid()&&previous.getChildWithName(te::IDs::EDIT).toXmlString().contains("Toma A"),"Un punto truncado recupera la generacion valida anterior");
    restoreSnapshot(previous,false);eq=dynamic_cast<EQ8*>(edit->getMasterPluginList()[0]);
    check(eq&&roundToInt(eq->val(EQ8::index(0,0,EQ8::shape)))==pvlseEq::highPass48&&masterSelected&&recoveredSession&&!everSaved,"Recupera el EQ, el master seleccionado y protege el archivo original");
    recovery->clean();check(!recovery->interrupted(),"Un cierre normal desarma la reapertura automatica");recovery.reset();
    newProject(false);
    const auto saved=dir.getChildFile("original.pvlse"),media=dir.getChildFile("Audio/toma.wav");
    media.getParentDirectory().createDirectory();AudioBuffer<float> wav(1,512);wav.clear();wav.setSample(0,10,.4f);editing::write(media,wav,48000);
    te::EditFileOperations(*edit).saveAs(saved,true);load(saved);auto wave=tracksList()[0]->insertWaveClip("Audio original",media,{{TP(0),TP(.01)},TD(0)},false);
    wave->getSourceFileReference().setToDirectFileReference(media,true);auto waveID=wave->itemID;selectClip(wave.get());wave=nullptr;
    auto original=saved.loadFileAsString();auto secondJournal=dir.getChildFile("media-"+Uuid().toString());
    startRecovery(secondJournal);backupEdit(true);auto mediaState=recovery->latest();restoreSnapshot(mediaState,false);
    auto* restoredWave=dynamic_cast<te::WaveAudioClip*>(te::findClipForID(*edit,waveID));
    check(restoredWave&&restoredWave->getSourceFileReference().getFile()==media&&saved.loadFileAsString()==original,"Recuperar audio relativo conserva la ruta de medios y el archivo original");
    recovery->clean();recovery.reset();
    newProject(true);
}
