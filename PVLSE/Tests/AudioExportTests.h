#pragma once
float pvlseTestLateWaveReader(te::Edit&,const File&,const File&,bool);
void Main::runAudioExportTests(const File& dir,std::function<void(bool,String)> check) {
    using namespace audioExport;
    auto samples=[&](File f){
        AudioBuffer<float> b(2,1);b.clear();
        std::unique_ptr<AudioFormatReader> r(format.createReaderFor(f));if(!r)return b;
        b.setSize(int(r->numChannels),int(r->lengthInSamples));r->read(&b,0,b.getNumSamples(),0,true,true);return b;
    };
    newProject(true);stopTimer();
    auto pref=dir.getChildFile("export-prefs-test.xml");pref.deleteFile();
    Panel panel(tracksList(),true,{{"Proyecto completo",0,16},{String::fromUTF8("Selección del Arrangement"),4,8}},2,pref,edit->tempoSequence);
    check(panel.start.getText()=="2.1.1"&&panel.length.getText()=="2.0.0"&&panel.rate.getSelectedId()==48000,String::fromUTF8("Diálogo de exportación abre con la selección musical y ajustes PCM"));
    panel.source.setSelectedId(2,sendNotificationSync);panel.format.setSelectedId(3,sendNotificationSync);
    check(panel.wet.isEnabled()&&!panel.depth.isItemEnabled(32),String::fromUTF8("Stems habilitan retornos y máster; FLAC limita la profundidad"));
    panel.format.setSelectedId(1,sendNotificationSync);panel.depth.setSelectedId(32,sendNotificationSync);
    check(!panel.dither.isEnabled(),"WAV flotante desactiva el dither");
    panel.source.setSelectedId(1,sendNotificationSync);panel.depth.setSelectedId(24,sendNotificationSync);panel.range.setSelectedId(1,sendNotificationSync);
    {FileOutputStream out(dir.getChildFile("PVLSE_0.5.9_Exportar_audio.png"));PNGImageFormat().writeImageToStream(panel.createComponentSnapshot(panel.getLocalBounds()),out);}
    Settings o;o.dither=Dither::none;String statusText;
    auto demo=dir.getChildFile("PVLSE_0.5.9_Demo_140_BPM.wav");o.mp3=true;
    auto result=writeAudioExport(o,{TP(0),TP(seconds(16))},{nullptr},demo,statusText);
    auto audio=samples(demo);
    check(result.wasOk()&&audio.getMagnitude(0,audio.getNumSamples())>.01f&&demo.withFileExtension(".mp3").getSize()>5000,String::fromUTF8("Máster MIDI Kick + Acid a WAV y MP3 320 kb/s / ")+result.getErrorMessage()+" "+statusText);
    newProject(false);stopTimer();
    const auto source=dir.getChildFile("export-source.wav");AudioBuffer<float> tone(2,48000);
    for(int i=0;i<48000;++i){const float x=float(.3*std::sin(i*.057));tone.setSample(0,i,x);tone.setSample(1,i,x*.5f);}
    editing::write(source,tone,48000);
    for(bool ramp:{false,true}){
        float peak=pvlseTestLateWaveReader(*edit,source,dir,ramp);
        check(peak>.05f,String(ramp?"Fundido de velocidad":"Clip de audio")+String::fromUTF8(" con proxy creado después de preparar el render / pico ")+String(peak,6));
    }
    auto* t=tracksList()[0];auto wave=t->insertWaveClip("Muestra",source,{{TP(1),TP(2)},TD(0)},false);wave->setAutoTempo(false);
    t->getVolumePlugin()->setVolumeDb(0);edit->getMasterVolumePlugin()->setVolumeDb(-6);
    const te::TimeRange cut{TP(1.03125),TP(1.28125)};
    auto base=dir.getChildFile("export-stem.wav");o.mp3=false;o.bits=32;o.rate=96000;
    result=writeAudioExport(o,cut,{t},base,statusText);auto dry=samples(base);const float dryPeak=dry.getMagnitude(0,dry.getNumSamples());
    check(result.wasOk()&&dry.getNumSamples()==24000&&dryPeak>.05,"Pista de audio a 96 kHz y 32 bits con inicio distinto de cero / "+result.getErrorMessage());
    o.wet=true;result=writeAudioExport(o,cut,{t},dir.getChildFile("export-wet.wav"),statusText);
    auto wet=samples(dir.getChildFile("export-wet.wav"));const auto ratio=wet.getMagnitude(0,wet.getNumSamples())/std::max(.00001f,dryPeak);
    check(result.wasOk()&&std::abs(ratio-Decibels::decibelsToGain(-6.f))<.02,String::fromUTF8("El stem con máster respeta el fader de -6 dB / ")+String(ratio,5));
    o.wet=false;o.mono=true;o.normalise=true;o.bits=16;o.rate=44100;o.format=PCM::aiff;
    auto aiff=dir.getChildFile("export-mono.aif");
    result=writeAudioExport(o,cut,{nullptr},aiff,statusText);auto normalized=samples(aiff);
    check(result.wasOk()&&normalized.getNumChannels()==1&&normalized.getNumSamples()==11025&&normalized.getMagnitude(0,normalized.getNumSamples())>.999,String::fromUTF8("AIFF mono normalizado a 0 dBFS y duración exacta / ")+result.getErrorMessage());
    o.format=PCM::flac;o.bits=24;o.dither=Dither::rectangular;
    auto flac=dir.getChildFile("export-24.flac");
    result=writeAudioExport(o,cut,{nullptr},flac,statusText);check(result.wasOk()&&flac.getSize()>128,"FLAC 24 bits con dither rectangular / "+result.getErrorMessage());
    o=Settings();o.dither=Dither::none;
    MemoryBlock before,after;base.loadFileAsData(before);
    result=writeAudioExport(o,{TP(4),TP(4.2)},{nullptr},base,statusText);base.loadFileAsData(after);
    check(result.failed()&&result.getErrorMessage().contains("silencio")&&before==after,"Silencio digital detectado antes de publicar; se conserva el WAV anterior");
    auto* ret=createReturn(false);setSend(t,ret,-6,false);ret->getVolumePlugin()->setVolumeDb(0);
    auto returnFile=dir.getChildFile("export-return.wav");result=writeAudioExport(o,cut,{ret},returnFile,statusText);
    auto retAudio=samples(returnFile);float retRatio=retAudio.getMagnitude(0,retAudio.getNumSamples())/std::max(.00001f,dryPeak);
    check(result.wasOk()&&std::abs(retRatio-Decibels::decibelsToGain(-6.f))<.035,String::fromUTF8("El retorno contiene el envío de -6 dB sin sumar la pista seca / ")+String(retRatio,5)+" "+result.getErrorMessage());
    auto* bus=createBus(false);routeTrack(t,bus);const auto batch=dir.getChildFile("export-batch.wav");
    result=writeAudioExport(o,cut,{t,ret,bus,nullptr},batch,statusText);
    auto paths=destinations(batch,{t,ret,bus,nullptr},o);bool ready=paths.size()==4;
    for(auto& f:paths)ready&=f.getSize()>1000;
    check(result.wasOk()&&ready&&t->getOutput().getDestinationTrack()==bus,String::fromUTF8("Lote de pista, retorno, bus y máster con ruteo del proyecto intacto / ")+result.getErrorMessage());
    wave=nullptr;
    newProject(false);stopTimer();t=tracksList()[0];t->getVolumePlugin()->setVolumeDb(0);edit->getMasterVolumePlugin()->setVolumeDb(0);
    const auto pulseFile=dir.getChildFile("export-pulse.wav");AudioBuffer<float> impulse(2,12000);impulse.clear();
    for(int c=0;c<2;++c)for(int i=10560;i<10656;++i)impulse.setSample(c,i,.5f);
    editing::write(pulseFile,impulse,48000);wave=t->insertWaveClip("Pulso",pulseFile,{{TP(0),TP(.25)},TD(0)},false);wave->setAutoTempo(false);
    auto fx=edit->getPluginCache().createNewPlugin(te::DelayPlugin::xmlTypeName,{});
    auto* delay=dynamic_cast<te::DelayPlugin*>(raw(fx));
    // ExtendedDelay reads its automatable Time L control, not the legacy lengthMs.
    if (auto time = delay->getAutomatableParameterByID("pvDelay0"))
        time->setParameter(80.f, sendNotification);
    else
        delay->lengthMs = 80;
    delay->mixProportion->setParameter(.5f,sendNotification);t->pluginList.insertPlugin(fx,0,nullptr);
    auto first=dir.getChildFile("export-first.wav"),second=dir.getChildFile("export-loop.wav");
    result=writeAudioExport(o,{TP(0),TP(.25)},{nullptr},first,statusText);
    o.loop=true;auto loopResult=writeAudioExport(o,{TP(0),TP(.25)},{nullptr},second,statusText);
    auto b1=samples(first),b2=samples(second);
    check(result.wasOk()&&loopResult.wasOk()&&b2.getNumSamples()==12000&&b1.getNumSamples()==12000
        &&b1.getMagnitude(0,4800)<.00001&&b2.getMagnitude(2400,96)>.02,"Render como loop escribe la segunda pasada con el eco del final al principio / "+loopResult.getErrorMessage());
    fx=nullptr;wave=nullptr;
    newProject(false);stopTimer();selectTrack(0);t=track();
    auto missing=dir.getChildFile("fuente-reenlazada-"+Uuid().toString()+".wav");source.copyFileTo(missing);
    auto missingClip=t->insertWaveClip("Muestra ausente",missing,{{TP(0),TP(1)},TD(0)},false);
    missingClip->setAutoTempo(false);missing.deleteFile();
    auto missingResult=writeAudioExport(Settings{},cut.movedToStartAt(TP(0)),{nullptr},dir.getChildFile("incompleto.wav"),statusText);
    check(missingResult.failed()&&missingResult.getErrorMessage().contains("Muestra ausente"),"Un archivo fuente ausente identifica su clip antes de renderizar");
    auto probe=SystemStats::getEnvironmentVariable("PVLSE_QA_VST3",{});
    missingClip=nullptr;
    if(probe.isNotEmpty()){
        newProject(true);stopTimer();selectMaster();AudioPluginFormatManager fm;fm.addDefaultFormats();
        OwnedArray<PluginDescription> descriptions;
        for(auto* f:fm.getFormats())f->findAllTypesForFile(descriptions,probe);
        if(!descriptions.isEmpty()){
            engine.getPluginManager().knownPluginList.addType(*descriptions[0]);
            addDevice({descriptions[0]->name,te::ExternalPlugin::xmlTypeName,*descriptions[0],false});
        }
        auto* ext=currentPlugins().size()?dynamic_cast<te::ExternalPlugin*>(currentPlugins()[0]):nullptr;
        auto p=ext?ext->getAutomatableParameterForPluginIndex(0):te::AutomatableParameter::Ptr{};
        if(p){
            edit->getMasterVolumePlugin()->setVolumeDb(0);
            edit->getAutomationRecordManager().setReadingAutomation(true);p->getCurve().clear();
            p->getCurve().addPoint(TP(0),.2f,0);p->getCurve().addPoint(TP(.45),.8f,0);
            auto dest=dir.getChildFile("master-VST3-automatizado.wav");Settings wav;wav.dither=Dither::none;
            auto vstResult=writeAudioExport(wav,{TP(0),TP(.5)},{nullptr},dest,statusText);auto block=samples(dest);
            bool shape=block.getNumSamples()==24000 && block.getMagnitude(0,1200)>.005f
                       && block.getMagnitude(21600,1200)>block.getMagnitude(0,1200)*2;
            check(vstResult.wasOk()&&shape,String::fromUTF8("La automatización del VST3 del máster modifica el WAV exportado / ")+vstResult.getErrorMessage());
        }else check(false,String::fromUTF8("El VST3 de la prueba de exportación se ha cargado en el máster"));
    }
}
