{
    newProject(false,false);
    stopTimer();
    project=dir.getChildFile("Acid_Ducking_140.pvlse");
    edit->tempoSequence.getTempo(0)->setBpm(140);
    auto* acidTrack=track();
    auto kickTrack=edit->insertNewAudioTrack(te::TrackInsertPoint::getEndOfTracks(*edit),nullptr);
    acidTrack->state.setProperty("pvlseMidi",true,nullptr);
    kickTrack->state.setProperty("pvlseMidi",true,nullptr);
    acidTrack->setName("ACID / 180 ms / 1-8");
    kickTrack->setName("KICK / SIDECHAIN");
    auto insert=[&](te::AudioTrack& row,const char* type,int index){
        auto plugin=edit->getPluginCache().createNewPlugin(type,{});
        if(plugin)row.pluginList.insertPlugin(plugin,index,nullptr);
        return plugin;
    };
    auto acidPlugin=insert(*acidTrack,AcidInstrument::xmlTypeName,0);
    auto kickPlugin=insert(*kickTrack,KickInstrument::xmlTypeName,0);
    auto dynamics=insert(*acidTrack,te::CompressorPlugin::xmlTypeName,1);
    auto* acid=dynamic_cast<AcidInstrument*>(acidPlugin.get());
    auto* compressor=dynamic_cast<te::CompressorPlugin*>(dynamics.get());
    auto setValue=[&](const String& id,float physical){
        if(!acid)return false;
        int index=0;
        for(auto* parameter:acid->processor->getParameters()){
            if(auto* p=dynamic_cast<RangedAudioParameter*>(parameter);p&&p->getParameterID()==id){
                acid->params[size_t(index)]->parameter->setParameter(p->convertTo0to1(physical),sendNotification);
                return true;
            }
            ++index;
        }
        return false;
    };
    const bool configured=setValue("mode",2)&&setValue("decay",.180f)&&setValue("delaySync",1)
                       &&setValue("delayTime",3)&&setValue("delayMix",.28f);
    check(configured&&kickPlugin&&compressor,"Acid Engine 180 ms decay, synced eighth-note echo and Kick Engine instantiated");
    if(configured&&kickPlugin&&compressor){
        const auto beat=60./140.;
        auto notes=acidTrack->insertMIDIClip("Acid MIDI",{TP(0),TP(4*beat)},nullptr);
        auto hits=kickTrack->insertMIDIClip("Kick MIDI",{TP(0),TP(4*beat)},nullptr);
        for(int i=0;i<8;++i)notes->getSequence().addNote(i%3==0?43:36,BP(.5*i),BD(.22),94+i%3*12,0,nullptr);
        for(int i=0;i<4;++i)hits->getSequence().addNote(36,BP(i),BD(.15),112,0,nullptr);
        compressor->setThreshold(.05f);compressor->setRatio(0);
        compressor->attackMs.setParameter(1,sendNotification);compressor->releaseMs.setParameter(90,sendNotification);
        compressor->useSidechainTrigger=true;compressor->setSidechainSourceID(kickTrack->itemID);compressor->guessSidechainRouting();
        edit->dispatchPendingUpdatesSynchronously();
        check(te::EditFileOperations(*edit).saveAs(project,true),"Editable MIDI-only 140 BPM Acid/Kick sidechain project saved");
        selectTrack(tracksList().indexOf(acidTrack));linkedPrintAction();
        auto* print=track();
        if(print&&print!=acidTrack&&print->getClips().size()==1){
            auto* initial=dynamic_cast<te::WaveAudioClip*>(print->getClips()[0]);
            const auto prior=initial->getOriginalFile();
            const auto originalLength=initial->getPosition().getLength().inSeconds();
            auto* tail=print->splitClip(*initial,TP(4*beat));
            if(tail)tail->setStart(TP(5*beat),false,true);
            auto* last=dynamic_cast<te::WaveAudioClip*>(print->splitClip(*initial,TP(3*beat)));
            if(last)last->setIsReversed(true);
            auto repeat=print->insertWaveClip("Repeat",prior,{{TP(4*beat),TP(5*beat)},TD(beat)},false);
            if(repeat){repeat->setAutoTempo(false);repeat->setSyncType(te::Clip::syncAbsolute);}
            notes->getSequence().getNote(0)->setNoteNumber(48,nullptr);
            hits->getSequence().addNote(36,BP(1.75),BD(.12),106,0,nullptr);
            edit->tempoSequence.getTempo(0)->setBpm(146);
            edit->dispatchPendingUpdatesSynchronously();
            for(auto* c:print->getClips())if(auto* w=dynamic_cast<te::WaveAudioClip*>(c)){
                auto pos=w->getPosition();
                Logger::writeToLog("Acid print segment "+w->getName()+" start/length/offset (s) "
                    +String(pos.getStart().inSeconds(),6)+"/"+String(pos.getLength().inSeconds(),6)+"/"+String(pos.getOffset().inSeconds(),6)
                    +" reversed "+String(int(w->getIsReversed()))+" sync "+String(int(w->getSyncType()))+" file "+w->getOriginalFile().getFileName());
            }
            linkedPrintAction();
            Logger::writeToLog("Acid print regeneration: "+status);
            const auto next=initial->getOriginalFile();
            AudioBuffer<float> before,after;double sr=0,srAfter=0;String error;
            bool readable=editing::read(prior,before,sr,error)&&editing::read(next,after,srAfter,error);
            double diff=0,rms=0;
            if(readable&&sr==srAfter){
                int n=std::min({int(sr*.75),before.getNumSamples(),after.getNumSamples()});
                for(int i=0;i<n;++i){double x=before.getSample(0,i)-after.getSample(0,i);diff+=x*x;}
                if(n>0){diff=std::sqrt(diff/n);rms=after.getRMSLevel(0,0,n);}
            }
            check(last&&repeat&&originalLength>4*beat&&prior!=next&&prior.existsAsFile()&&last->getIsReversed()
                      &&repeat->getOriginalFile()==next&&print->getClips().size()==4
                      &&std::abs(repeat->getPosition().getStart().inSeconds()-4*60./146)<.0001,
                  "Acid 140 to 146 BPM: edited MIDI and kick, repeated fragment and reversed beat retained");
            check(readable&&diff>.001&&rms>.001,"Native Acid/Kick regenerated audio. RMS and difference: "+String(rms,5)+" / "+String(diff,5));
        }else check(false,"Native Acid linked print was not created");
    }
}
newProject(false);stopTimer();
