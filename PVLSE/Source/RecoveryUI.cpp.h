void Main::backupEdit(bool force){
    if(!recovery||!recovery->ready()||restoringBackup||!edit)return;
    const auto now=Time::getMillisecondCounterHiRes();
    if(!force && (recovery->busy()||now-backupTime<1100))return;
    if(!recovery->result()){setStatus("Error de escritura del autoguardado");backupRevision=-1;}
    String clip=selected.isEmpty()?String():selected[0]->itemID.toString();
    const auto position=edit->getTransport().isPlaying()?edit->getTransport().getPosition().inSeconds():seconds(marker);
    // Keep position while playing without writing the entire project at the UI frame rate.
    const auto view=String(trackIndex)+"|"+String(masterSelected?1:0)+"|"+String(chain.getSelectedItemIndex())+"|"+clip+"|"+String(detailMidi?1:0)+"|"+String(leftBeat,1)+"|"+String(pxBeat,1)+"|"+String(position,1);
    auto revision=recovery->revision();
    const auto parameterRevision=recoveryParameterChanges.load(std::memory_order_relaxed);
    const bool running=edit->getTransport().isPlaying() || edit->getTransport().isRecording();
    const bool sameContent=revision==backupRevision && parameterRevision==backedUpParameters
                           && (running || !backupNeedsStoppedFlush);
    if(!force && sameContent && (view==backupView||now-backupTime<4500))return;
    ValueTree snapshot("PVLSE_BACKUP");
    snapshot.setProperty("project",project.getFullPathName(),nullptr);snapshot.setProperty("saved",everSaved,nullptr);
    snapshot.setProperty("track",trackIndex,nullptr);snapshot.setProperty("master",masterSelected,nullptr);snapshot.setProperty("device",chain.getSelectedItemIndex(),nullptr);
    snapshot.setProperty("clip",clip,nullptr);snapshot.setProperty("midiView",detailMidi,nullptr);snapshot.setProperty("detail",showDetail,nullptr);
    snapshot.setProperty("position",position,nullptr);snapshot.setProperty("leftBeat",leftBeat,nullptr);snapshot.setProperty("pxBeat",pxBeat,nullptr);
    if(!force && sameContent){
        if(recovery->commitView(snapshot)){backupTime=now;backupView=view;}
        return;
    }
    if(!force && !running){
        for(auto p:te::getAllPlugins(*edit,true))edit->flushPluginStateIfNeeded(*p);
    }
    const auto capturedRevision=recovery->revision();
    auto copied=edit->state.createCopy();
    // Recover host-facing values without suspending a playing instrument or invoking a VST.
    std::map<String,te::Plugin*> devices;
    for(auto* plugin:te::getAllPlugins(*edit,true))
        if(dynamic_cast<InstrumentBridge*>(plugin)||dynamic_cast<te::ExternalPlugin*>(plugin))devices.emplace(plugin->itemID.toString(),plugin);
    std::function<void(ValueTree)> capture=[&](ValueTree n){
        if(n.hasType(te::IDs::PLUGIN)){
            auto found=devices.find(n[te::IDs::id].toString());
            if(found!=devices.end()){
                auto* plugin=found->second;
                if(auto* native=dynamic_cast<InstrumentBridge*>(plugin)){
                    MemoryOutputStream values;
                    for(auto& p:native->params)values.writeFloat(p->parameter->getCurrentExplicitValue());
                    n.setProperty("pvlseRecoveryValues",values.getMemoryBlock(),nullptr);
                }else if(plugin->getNumAutomatableParameters()>0){
                    MemoryOutputStream values;
                    for(auto* param:plugin->getAutomatableParameters()){values.writeString(param->paramID);values.writeFloat(param->getCurrentExplicitValue());}
                    n.setProperty(te::IDs::parameters,values.getMemoryBlock(),nullptr);
                }
            }
        }
        for(auto child:n)capture(child);
    };
    capture(copied);snapshot.addChild(copied,-1,nullptr);
    if(recovery->commit(snapshot,force)){backupNeedsStoppedFlush=running || (force && backupNeedsStoppedFlush);backupTime=now;backupRevision=capturedRevision;backedUpParameters=parameterRevision;backupView=view;}
    else if(force)setStatus("Error de escritura del autoguardado");
}
void Main::newBackupSeries(){
    if(!recovery||restoringBackup)return;
    recovery->observe(edit->state);recovery->newSeries();backupTime=0;backupRevision=-1;backupNeedsStoppedFlush=false;backupView.clear();
    backupEdit(true);recovery->prune();
}
void Main::restoreSnapshot(ValueTree snapshot,bool safe){
    ScopedValueSetter<bool> guard(restoringBackup,true);
    auto tree=snapshot.getChildWithName(te::IDs::EDIT).createCopy();
    if(!tree.isValid())return;
    if(safe){
        std::function<void(ValueTree)> park=[&](ValueTree node){
            if(node.hasType(te::IDs::PLUGIN)&&node[te::IDs::type].toString()==te::ExternalPlugin::xmlTypeName&&bool(node.getProperty(te::IDs::process,true))){
                node.setProperty(te::IDs::process,false,nullptr);node.setProperty("recoveryParked",true,nullptr);
            }
            for(auto child:node)park(child);
        };park(tree);
    }
    load(File(snapshot["project"].toString()),tree);everSaved=false;recoveredSession=true;
    if(bool(snapshot["master"]))selectMaster(false);else selectTrack(int(snapshot["track"]));
    if(auto id=snapshot["clip"].toString();id.isNotEmpty())
        if(auto* c=te::findClipForID(*edit,te::EditItemID::fromString(id)))selectClip(c);
    auto selectedDevice=int(snapshot.getProperty("device",-1));
    if(isPositiveAndBelow(selectedDevice,currentPlugins().size())){chain.setSelectedItemIndex(selectedDevice,dontSendNotification);refreshDevicePanel();}
    showDetail=bool(snapshot.getProperty("detail",true));detailMidi=bool(snapshot["midiView"]);
    leftBeat=jmax(0.,double(snapshot["leftBeat"]));pxBeat=jlimit(1.,4096.,double(snapshot.getProperty("pxBeat",32.)));
    const auto position=jmax(0.,double(snapshot["position"]));marker=beats(TP(position));edit->getTransport().setPosition(TP(position));
    edit->markAsChanged();if(recovery)recovery->observe(edit->state);resized();repaint();
    setStatus(safe?"Sesion recuperada. VST en pausa. Activa ON para cargar cada uno.":"Sesion recuperada del ultimo autoguardado.");
}
void Main::startRecovery(const File& root){
    recovery=std::make_unique<SessionRecovery>(root);
    const bool interrupted=recovery->interrupted();
    auto snapshot=interrupted?recovery->latest():ValueTree{};
    auto attempt=recovery->file("restore-attempt");
    const auto id=snapshot["series"].toString();
    const bool safe=id.isNotEmpty()&&attempt.loadFileAsString().trim()==id;
    recovery->start();
    if(snapshot.isValid()){
        attempt.replaceWithText(id);recovery->resume(snapshot);restoreSnapshot(snapshot,safe);
        // Keep the original three checkpoints until the restore has finished.
        // A crash in a VST during loading leaves the retry marker in place.
        backupRevision=-1;backupTime=Time::getMillisecondCounterHiRes();
    }else newBackupSeries();
    recoveryBootTime=Time::getMillisecondCounterHiRes();if(!JUCEApplication::getInstance()->getCommandLineParameters().startsWith("--qa"))recovery->startMonitor();
}
