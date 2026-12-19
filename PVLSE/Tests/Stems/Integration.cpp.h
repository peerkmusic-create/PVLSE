void Main::runStemTests(const File& dir,std::function<void(bool,String)> check){
    newProject(false);project=dir.getChildFile("Prueba.pvlse");auto f=dir.getChildFile("Vocal.wav");auto target=track();
    auto duration=te::AudioFile(engine,f).getLength();auto c=target->insertWaveClip("Vocal",f,{{TP(2),TP(2+duration)},TD(0)},false);
    check(c!=nullptr,"Clip de referencia a dos segundos");if(!c)return;
    c->setAutoTempo(false);selectClip(c.get());auto id=c->itemID;
    openStems({},c.get(),nullptr,0,true);auto* p=stemWindow?dynamic_cast<stems::Panel*>(stemWindow->getContentComponent()):nullptr;check(p!=nullptr,"Panel vocal nativo sobre clip");if(!p)return;
    p->mode.setSelectedId(2,sendNotificationSync);
    auto wait=[&]{double until=Time::getMillisecondCounterHiRes()+120000;while(p->busy&&Time::getMillisecondCounterHiRes()<until){MessageManager::getInstance()->runDispatchLoopUntil(25);p->timerCallback();}};
    p->launch(false);auto job=p->job;check(p->busy,"Worker asincrono lanzado");wait();auto*r=p->result();check(r&&r->names.contains("vocals")&&r->names.contains("instrumental"),"Inferencia de CPU desde la interfaz: voz y complemento");if(!r){check(false,p->status.getText()+" / "+job.getFullPathName());return;}
    auto cache=r->cache;auto tracksBefore=tracksList().size();p->insertTracks();auto newCount=tracksList().size();
    check(newCount==tracksBefore+3&&c->isMuted(),"Un grupo y dos pistas; clip original silenciado");
    auto files=0;for(auto*t:tracksList())for(auto*cl:t->getClips())if(auto*wave=dynamic_cast<te::WaveAudioClip*>(cl))if(wave->getSourceFileReference().getFile().isAChildOf(cache)){++files;check(std::abs(wave->getPosition().getStart().inSeconds()-2.)<.0001,"Stem alineado al clip");}
    check(files==2,"Dos WAV persistentes en el arrangement");
    edit->getUndoManager().undo();check(tracksList().size()==tracksBefore&&!c->isMuted(),"Undo restaura clip y pistas en un paso");
    edit->getUndoManager().redo();check(tracksList().size()==newCount&&c->isMuted(),"Redo repone grupo y mute");
    check(te::EditFileOperations(*edit).saveAs(project,true),"Guardado de proyecto con stems");everSaved=true;
    auto saved=project;c=nullptr;load(saved);auto*restored=dynamic_cast<te::WaveAudioClip*>(te::findClipForID(*edit,id));check(restored&&tracksList().size()==newCount,"Reapertura de la sesion nueva con pistas");
    if(restored){openStems({},restored,nullptr,0,true);p=dynamic_cast<stems::Panel*>(stemWindow->getContentComponent());check(p&&p->result()&&p->result()->cache==cache,"Reapertura recupera WAV sin volver a inferir");}
    stemWindow.reset();openStems(f,nullptr,nullptr,0,false);p=dynamic_cast<stems::Panel*>(stemWindow->getContentComponent());p->mode.setSelectedId(2,sendNotificationSync);p->launch(false);p->stop();check(!p->busy&&!p->result(),"Cancelar no inserta ni publica un trabajo parcial");
    stemWindow.reset();
    auto before=tracksList().size();setVoiceEnabled(false);voiceState=VoiceState::listening;voiceLanguage.setSelectedId(1,sendNotificationSync);voiceState=VoiceState::listening;
    check(handleVoicePhrase("crea una pista de audio")&&tracksList().size()==before+1,"Orden de voz clasica en espanol");
    voiceLanguage.setSelectedId(2,sendNotificationSync);voiceState=VoiceState::listening;before=tracksList().size();
    check(handleVoicePhrase("new audio track")&&tracksList().size()==before+1,"Orden de voz clasica en ingles");setVoiceEnabled(false);
}
