// Drive the live device callback, exercising real disk recording and the normal REC button.
{
    auto& dm=engine.getDeviceManager();
    auto& driver=dm.getHostedAudioDeviceInterface();
    te::HostedAudioDeviceInterface::Parameters config;
    config.sampleRate=48000;config.blockSize=256;config.inputChannels=0;config.outputChannels=2;
    driver.initialise(config);driver.prepareToPlay(48000,256);dm.dispatchPendingUpdates();
    newProject(false,false);
    selectTrack(0);
    browser.refresh();
    const auto externalBundle=SystemStats::getEnvironmentVariable("PVLSE_QA_PRINT_VST3",{});
    if(externalBundle.isNotEmpty()){
        AudioPluginFormatManager fm;fm.addDefaultFormats();OwnedArray<PluginDescription> types;
        for(auto* f:fm.getFormats())f->findAllTypesForFile(types,externalBundle);
        if(!types.isEmpty()){
            engine.getPluginManager().knownPluginList.addType(*types[0]);
            addDevice({types[0]->name,te::ExternalPlugin::xmlTypeName,*types[0],true});
            MessageManager::getInstance()->runDispatchLoopUntil(120);
        }
        auto* hosted=dynamic_cast<te::ExternalPlugin*>(currentPlugins()[0]);
        check(hosted&&hosted->getAudioPluginInstance(),"VST3 externo cargado por el host de PVLSE");
    }else{
        for(const auto& item:browser.items)
            if(item.type=="pvlse_circuit338"){addDevice(item);break;}
    }
    auto* synth=track();synth->setName("Circuit QA");
    check(synth->getClips().isEmpty(),"Origen sin clip ni notas MIDI");
    auto* printA=newPrintTrack(*synth);
    auto* printB=newPrintTrack(*synth);
    if(printB)printB->setName("Segunda toma");
    auto* off=newPrintTrack(*synth);
    if(off){off->setName("Desarmada");arm();}
    check(printA&&printB&&off,String::fromUTF8("Creación y armado desde el menú de pista"));
    if(printA&&printB&&off){
        check(!canPrint(*printA,*printA)&&!canPrint(*printA,*synth),"Se bloquean las rutas circulares");
        const auto srcID=synth->itemID,aID=printA->itemID,bID=printB->itemID,offID=off->itemID;
        auto file=dir.getChildFile("TrackCapture.pvlse");
        te::EditFileOperations(*edit).saveAs(file,true);load(file);
        auto resolve=[&](auto id){return dynamic_cast<te::AudioTrack*>(te::findTrackForID(*edit,id));};
        synth=resolve(srcID);printA=resolve(aID);printB=resolve(bID);off=resolve(offID);
        auto* ctx=edit->getCurrentPlaybackContext();
        auto* in=synth&&ctx?ctx->getInputFor(&synth->getWaveInputDevice()):nullptr;
        bool ready=in&&in->isRecordingEnabled(aID)&&in->isRecordingEnabled(bID)&&!in->isRecordingEnabled(offID);
        check(ready,"Origen, dos destinos armados y un destino desarmado al reabrir");
        auto capture=[&](){
            auto& tr=edit->getTransport();
            tr.stop(false,false);tr.looping=false;tr.setPosition(TP(0));
            edit->dispatchPendingUpdatesSynchronously();tr.ensureContextAllocated();
            AudioBuffer<float> block(2,256);MidiBuffer midi;
            for(int j=0;j<12;++j){block.clear();driver.processBlock(block,midi);}
            toggleRecord();
            const bool recording=tr.isRecording();
            for(int j=0;j<375;++j){
                block.clear();driver.processBlock(block,midi);
                if(j%16==0)Thread::sleep(1);
            }
            tr.stop(false,true);edit->dispatchPendingUpdatesSynchronously();
            return recording;
        };
        auto audio=[&](te::AudioTrack* t){
            AudioBuffer<float> buffer;
            if(t&&!t->getClips().isEmpty())
                if(auto* clip=dynamic_cast<te::WaveAudioClip*>(t->getClips().getLast())){
                    auto f=clip->getSourceFileReference().getFile();
                    std::unique_ptr<AudioFormatReader> reader(format.createReaderFor(f));
                    if(reader && f.hasFileExtension("wav") && reader->numChannels==2 && reader->lengthInSamples<500000){
                        buffer.setSize(2,int(reader->lengthInSamples));reader->read(&buffer,0,buffer.getNumSamples(),0,true,true);
                    }
                }
            return buffer;
        };
        if(ready&&capture()){
            auto a=audio(printA),b=audio(printB);
            float peakDiff=0;
            if(a.getNumSamples()==b.getNumSamples()&&a.getNumSamples()>0){
                for(int ch=0;ch<2;ch++)for(int s=0;s<a.getNumSamples();s++)
                    peakDiff=std::max(peakDiff,std::abs(a.getSample(ch,s)-b.getSample(ch,s)));
            }else peakDiff=1;
            const auto rms=a.getNumSamples()?a.getRMSLevel(0,0,a.getNumSamples()):0.f;
            bool valid=rms>.001f&&std::abs(a.getNumSamples()-96000)<=512;
            check(valid,String::fromUTF8("Grabación del secuenciador sin MIDI en WAV estéreo, muestras ")+String(a.getNumSamples())+", RMS "+String(rms,5));
            check(peakDiff<.00001f&&valid,"Dos pistas graban el mismo pase sin duplicar bloques");
            check(off&&off->getClips().isEmpty(),"La pista desarmada no recibe toma");
            if(valid){
                auto* copy=newPrintTrack(*printA); 
                if(copy){
                    check(!canPrint(*copy,*printA),"Se bloquea realimentar dos pistas de audio");
                    for(auto* target:{printA,printB}){
                        selectTrack(tracksList().indexOf(target));arm();
                    }
                    auto* after=edit->getCurrentPlaybackContext();
                    auto* first=after->getInputFor(&synth->getWaveInputDevice());
                    check(first&&!first->isRecordingEnabled(aID)&&!first->isRecordingEnabled(bID),"Armado independiente al cambiar de pasada");
                    bool started=capture();auto bounced=audio(copy);
                    float level=bounced.getNumSamples()?bounced.getRMSLevel(0,0,bounced.getNumSamples()):0;
                    check(started&&level>.001f,String::fromUTF8("Grabación de pista de audio a pista de audio, RMS ")+String(level,5));
                }else check(false,"Preparar captura de pista de audio");
            }
        }else check(false,String::fromUTF8("Transporte en grabación con las pistas armadas"));
    }
}
