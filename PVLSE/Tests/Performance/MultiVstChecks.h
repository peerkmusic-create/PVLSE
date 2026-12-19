const File probe(SystemStats::getEnvironmentVariable("PVLSE_QA_VST3",{}));
if(probe.exists()){
    runExternalAutomationTests(dir,check);
    newProject(false);stopTimer();edit->getTransport().stop(false,false);
    AudioPluginFormatManager finder;finder.addDefaultFormats();OwnedArray<PluginDescription> found;
    for(auto* f:finder.getFormats())f->findAllTypesForFile(found,probe.getFullPathName());
    check(found.size()==1,"Probe has one VST3 class");
    if(found.size()==1){
        engine.getPluginManager().knownPluginList.addType(*found[0]);
        std::vector<te::AutomatableParameter::Ptr> controls;
        const auto tone=dir.getChildFile("program.wav");
        auto renderSum=[&](String suffix){
            edit->dispatchPendingUpdatesSynchronously();WavAudioFormat wav;te::Renderer::Parameters p(*edit);
            p.tracksToDo.setRange(0,te::getAllTracks(*edit).size(),true);p.destFile=dir.getChildFile("VST3-"+suffix+".wav");
            p.audioFormat=&wav;p.sampleRateForAudio=48000;p.blockSizeForAudio=256;p.bitDepth=32;p.canRenderInMono=false;
            p.usePlugins=true;p.useMasterPlugins=true;p.checkNodesForAudio=false;p.time={TP(0),TP(.75)};p.endAllowance=TD(0);
            auto f=renderDetached("VST3 QA",p);AudioBuffer<float> data;double rate=0;String err;
            if(!editing::read(f,data,rate,err)||data.getNumSamples()<18000)return 0.f;
            return data.getRMSLevel(0,10000,8000);
        };
        std::array<float,3> cohortRms{};
        for(int i=0;i<8;++i){
            auto t=edit->insertNewAudioTrack(te::TrackInsertPoint::getEndOfTracks(*edit),nullptr);
            t->getVolumePlugin()->setVolumeDb(0);auto wave=t->insertWaveClip("Input",tone,{{TP(0),TP(1)},TD(0)},false);
            if(!wave)break;
            wave->setAutoTempo(false);selectTrack(tracksList().indexOf(t.get()));
            addDevice({found[0]->name,te::ExternalPlugin::xmlTypeName,*found[0],false});
            auto* p=t->pluginList.findFirstPluginOfType<te::ExternalPlugin>();
            for(int j=0;p&&p->isInitialisingAsync()&&j<400;++j)MessageManager::getInstance()->runDispatchLoopUntil(10);
            auto parameter=p?p->getAutomatableParameterForPluginIndex(0):te::AutomatableParameter::Ptr{};
            if(!parameter)break;
            parameter->setParameter(float(i+1)/16.f,sendNotification);controls.push_back(parameter);
            const int count=i+1;
            if(count==1||count==2||count==4){
                auto index=count==1?0:count==2?1:2;
                cohortRms[size_t(index)]=renderSum("Count-"+String(count));
            }
        }
        check(controls.size()==8,"Eight actual VST3 instances loaded on independent tracks");
        if(controls.size()==8){
            for(int i=0;i<8;++i)check(std::abs(controls[size_t(i)]->getCurrentValue()-float(i+1)/16.f)<1.e-6f,"Gain by instance "+String(i+1));
            const float a=renderSum("A");
            controls[0]->setParameter(.5625f,sendNotification);
            const float b=renderSum("B");
            // Measure unity through the same track and master pan law as the sum.
            for(auto& parameter:controls)parameter->setParameter(0.f,sendNotification);
            const float silence=renderSum("Silence");
            controls[0]->setParameter(1.f,sendNotification);
            const float unity=renderSum("Unity");
            for(int index=0;index<3;++index){
                const int count=1<<index;
                const float expected=unity*float(count*(count+1))/32.f;
                const float measured=cohortRms[size_t(index)];
                check(unity>.03f&&std::abs(measured-expected)<.001f,"Measured sum with "+String(count)+" VST3 at 48 kHz/256: "+String(measured,5)+" RMS");
            }
            const bool sumMatches=std::abs(a-2.25f*unity)<.002f;
            const bool deltaMatches=std::abs(b-a-.5f*unity)<.001f;
            check(silence<.001f&&unity>.03f&&sumMatches&&deltaMatches,
                  "Eight VST3 gains and isolated change at 48 kHz/256 offline. A/B/unity/silence: "
                  +String(a,5)+" / "+String(b,5)+" / "+String(unity,5)+" / "+String(silence,5));
        }
    }
}
