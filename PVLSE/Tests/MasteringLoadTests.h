#pragma once
void Main::runMasteringLoadTests(const File& dir,std::function<void(bool,String)> check) {
    auto path=SystemStats::getEnvironmentVariable("PVLSE_QA_VST3",{});
    if(path.isEmpty())return;
    AudioPluginFormatManager fm;fm.addDefaultFormats();OwnedArray<PluginDescription> types;
    for(auto* f:fm.getFormats()) f->findAllTypesForFile(types,path);
    if(types.isEmpty()){check(false,"Sonda de comprobacion de mastering disponible");return;}
    auto description=*types[0];
    auto family=description;family.manufacturerName="IK Multimedia";family.name="TR5 Master EQ-432";
    check(MasteringLoadCheck::applies(family),"Reconoce TR5 de IK Multimedia");
    family.name="TR6 Classic Clipper";check(MasteringLoadCheck::applies(family),"Reconoce TR6 de IK Multimedia");
    family.name="Trackspacer";family.manufacturerName="Wavesfactory";
    check(!MasteringLoadCheck::applies(family),"Otros efectos mantienen su apertura habitual");
    auto previous=SystemStats::getEnvironmentVariable("PVLSE_TEST_MASTERING_CASE",{});
    auto env=[](const char* key,const String& value) {
       #if JUCE_WINDOWS
        _wputenv_s(String(key).toWideCharPointer(),value.toWideCharPointer());
       #else
        if(value.isEmpty())unsetenv(key);else setenv(key,value.toRawUTF8(),1);
       #endif
    };
    auto mode=[&](const String& v){env("PVLSE_TEST_MASTERING_CASE",v);};
    auto trace=dir.getChildFile("mastering-restarts.txt");trace.deleteFile();
    auto oldTrace=SystemStats::getEnvironmentVariable("PVLSE_TEST_MASTERING_TRACE",{});
    struct Heartbeat:Timer{int ticks=0;void timerCallback()override{++ticks;}} heartbeat;
    heartbeat.startTimer(10);
    auto pump=[](int ms){MessageManager::getInstance()->runDispatchLoopUntil(ms);};
    auto wait=[&](MasteringLoadCheck& job,int ms=15000){
        const auto end=Time::getMillisecondCounterHiRes()+ms;
        while(job.running() && Time::getMillisecondCounterHiRes()<end)pump(20);
        return !job.running();
    };
    MasteringLoadCheck test;
    for (auto scenario:{"restart","exit","stall"}) {
        mode(scenario);env("PVLSE_TEST_MASTERING_TRACE",trace.getFullPathName());bool called=false,ok=false;String reason;
        const auto ticks=heartbeat.ticks;
        test.start(description,48000,256,[&](bool pass,String message){ok=pass;reason=message;called=true;},
                   String(scenario)=="stall"?1600:10000);
        mode(previous);env("PVLSE_TEST_MASTERING_TRACE",oldTrace);bool done=wait(test);if(!done)test.cancel();
        Logger::writeToLog("QA MASTER CHECK "+String(scenario)+" ok="+String(int(ok))+" / "+reason);
        if(String(scenario)=="restart")
            check(done&&called&&ok&&StringArray::fromLines(trace.loadFileAsString().trim()).size()>=2,"La peticion de E/S de un VST3 desde prepareToPlay se atiende sin preparar recursivamente");
        else if(String(scenario)=="exit")
            check(done&&called&&!ok&&reason.contains(juce::String::fromUTF8("preparación")),"El fallo de un VST3 en preparacion queda en el proceso de comprobacion");
        else check(done&&called&&!ok&&reason.contains("Tiempo agotado")&&heartbeat.ticks-ticks>5,"Un VST3 bloqueado agota el plazo y el hilo de interfaz sigue respondiendo");
    }
    mode(previous);newProject(true);selectMaster();edit->getTransport().play(false);pump(60);
    // Same binary and component ID, with a fixture label to use the normal browser insertion route.
    auto labelled=description;labelled.descriptiveName="T-RackS QA (PVLSE)";
    engine.getPluginManager().knownPluginList.addType(labelled);
    const int initial=currentPlugins().size();
    addDevice({labelled.name,te::ExternalPlugin::xmlTypeName,labelled,false});
    check(masteringCheck.running()&&currentPlugins().size()==initial,"Insertar el efecto en master deja la cadena intacta durante la comprobacion");
    bool complete=wait(masteringCheck);pump(100);
    auto* plugin=initial<currentPlugins().size()?dynamic_cast<te::ExternalPlugin*>(currentPlugins()[initial]):nullptr;
    bool clean=complete&&plugin&&plugin->getAudioPluginInstance()&&edit->getTransport().isPlaying();
    check(clean,"El VST3 comprobado entra en el master durante la reproduccion");
    if(clean){
        check(devicePanel&&dynamic_cast<ExternalDeviceModule*>(devicePanel->editor())&&!plugin->getAudioPluginInstance()->getActiveEditor(),"T-RackS espera apertura explicita del editor y conserva su DSP en el master");
        auto* original=devicePanel.getComponent();refreshChain(initial);
        check(devicePanel.getComponent()==original,"Refrescar la cadena conserva el panel de la instancia seleccionada");
        showDeviceParameters=true;refreshDevicePanel();bool pages=parameters&&parameters->sliders.size()==Params::pageSize;
        if(pages){
            parameters->next.onClick();pages=parameters->first==Params::pageSize&&parameters->sliders.size()==Params::pageSize;
            auto target=plugin->getAutomatableParameter(Params::pageSize);
            parameters->sliders[0]->setValue(.82,sendNotificationSync);
            pages=pages&&std::abs(target->getCurrentValue()-.82)<.001;
            parameters->previous.onClick();pages=pages&&parameters->first==0;
        }
        check(pages,"La vista de parametros de un rack grande limita los controles visibles y edita el parametro correcto al cambiar de pagina");
    }
    edit->getTransport().stop(false,false);newProject(false);selectMaster();
    mode("stall");addDevice({labelled.name,te::ExternalPlugin::xmlTypeName,labelled,false});mode(previous);
    newProject(false);pump(100);
    check(!masteringCheck.running()&&edit->getMasterPluginList().size()==0,"Cambiar de proyecto cancela la insercion pendiente");
    (void)dir;
    engine.getPluginManager().knownPluginList.addType(description);newProject(true);
}
