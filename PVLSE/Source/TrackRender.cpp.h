// Freeze/bounce integration informed by OpenDaw EditManager.cpp (GPL-3.0).
// PVLSE adaptation: isolated pre-fader render, persistent undoable backup,
// no deletion of audio referenced by undo, and restoration of original IDs.
namespace trackRender {
static const Identifier frozenTree{"PVLSE_FREEZE"};
static bool mixerPlugin(te::Plugin* p) {
    return dynamic_cast<te::VolumeAndPanPlugin*>(p) || dynamic_cast<te::LevelMeterPlugin*>(p)
        || dynamic_cast<te::AuxSendPlugin*>(p);
}

}

bool Main::isFrozen(te::AudioTrack* t) const {
    return t && t->state.getChildWithName(trackRender::frozenTree).isValid();
}
bool Main::clipsEditable() {
    bool locked = !masterSelected && selected.isEmpty() && isFrozen(track());
    for (auto c : selected) locked |= isFrozen(dynamic_cast<te::AudioTrack*>(c->getTrack()));
    if (selectionIsRange) for (int i=rangeFirst;i<=rangeLast&&i<tracksList().size();++i)
        if (i>=0) locked |= isFrozen(tracksList()[i]);
    if (locked) setStatus("Descongela la pista para editar sus clips o dispositivos");
    return !locked;
}

File Main::renderTrackAudio(te::AudioTrack& source, bool preFader, String suffix) {
    if (edit->getTransport().isRecording()) {setStatus("Deten la grabacion antes de renderizar");return {};}
    if (preview) preview->stop();
    edit->getTransport().stop(false,false);
    edit->flushState();
    const auto needed = audioExport::requiredSources(*edit,source,false);
    std::set<String> excluded;
    for(auto* row:te::getAudioTracks(*edit))
        if(!needed.count(row))excluded.insert(row->itemID.toString());
    auto snapshot=edit->state.createCopy();
    // Remove unrelated instruments before constructing the render edit. Constructing
    // them first can load their sample libraries for a render that will never use them.
    std::function<void(ValueTree)> prune=[&](ValueTree parent){
        for(int i=parent.getNumChildren();--i>=0;){
            auto child=parent.getChild(i);
            if(child.hasType(te::IDs::TRACK) && excluded.count(child[te::IDs::id].toString()))
                parent.removeChild(i,nullptr);
            else if(child.hasType(te::IDs::FOLDERTRACK))prune(child);
        }
    };
    prune(snapshot);
    te::Edit::Options options{engine,snapshot,edit->getProjectItemID(),te::Edit::forRendering};
    options.editFileRetriever=[file=project]{return file;};
    auto isolated=te::Edit::createEdit(options);
    if (!isolated) {setStatus("No se pudo preparar el render de la pista");return {};}
    auto* target=te::findAudioTrackForID(*isolated,source.itemID);
    if (!target) return {};
    if(!audioExport::configureStem(*isolated,*target,false)){
        setStatus("No se pudo aislar el retorno o sidechain");return {};
    }
    // Resolve sources against the live edit before the isolated edit changes paths.
    for (auto* t:te::getAudioTracks(*isolated)) for (auto* c:t->getClips())
        if (auto* wave=dynamic_cast<te::WaveAudioClip*>(c))
            if (auto* original=dynamic_cast<te::WaveAudioClip*>(te::findClipForID(*edit,c->itemID)))
                wave->getSourceFileReference().setToDirectFileReference(original->getSourceFileReference().getFile(),false);
    target->getOutput().setOutputToDefaultDevice(false);
    target->setMute(false);target->setSolo(false);
    double tail=0;
    for (auto* t:te::getAudioTracks(*isolated)) {
        t->setSolo(false);
        for (auto* p:t->pluginList) if(p->isEnabled()) tail+=jlimit(0.,120.,p->getTailLength());
    }
    auto plugins=target->pluginList.getPlugins();
    for (auto p:plugins) if (dynamic_cast<te::AuxSendPlugin*>(raw(p))
        || (preFader&&dynamic_cast<te::VolumeAndPanPlugin*>(raw(p)))) p->deleteFromParent();
    isolated->getMasterPluginList().clear();isolated->getMasterVolumePlugin()->setVolumeDb(0);
    double end=isolated->getLength().inSeconds();
    if (!(end>0) || !std::isfinite(end)) {setStatus("La pista no tiene material para renderizar");return {};}
    auto media=project.getParentDirectory().getChildFile(project.getFileNameWithoutExtension()+"_Media");
    if(media.createDirectory().failed()){setStatus("No se pudo crear la carpeta de audio");return {};}
    auto file=media.getNonexistentChildFile(File::createLegalFileName(source.getName())+suffix,".wav",true);
    WavAudioFormat wav;te::Renderer::Parameters p(*isolated);
    p.tracksToDo.setRange(0,te::getAllTracks(*isolated).size(),true);
    p.destFile=file;p.audioFormat=&wav;p.sampleRateForAudio=engine.getDeviceManager().getSampleRate();
    if(p.sampleRateForAudio<=0)p.sampleRateForAudio=48000;p.bitDepth=32;
    p.blockSizeForAudio=engine.getDeviceManager().getBlockSize();
    if(p.blockSizeForAudio<=0)p.blockSizeForAudio=512;p.canRenderInMono=false;p.usePlugins=true;p.useMasterPlugins=false;
    p.time={TP(0),TP(end)};p.endAllowance=TD(jlimit(2.,120.,tail));p.checkNodesForAudio=false;
    auto result=renderDetached("Renderizando "+source.getName(),p);
    if(!result.existsAsFile()){file.deleteFile();setStatus("Render cancelado o fallido; pista conservada");return {};}
    return result;
}

bool Main::freezeTrack(te::AudioTrack& t) {
    if(isFrozen(&t))return true;
    if(bool(t.state["pvlseBus"])||t.state.hasProperty("pvlseReturn")||!t.getInputTracks().isEmpty()||t.getClips().isEmpty()){
        setStatus("Congelar requiere una pista con clips sin otras pistas de entrada; usa Bounce para buses");return false;
    }
    auto rendered=renderTrackAudio(t,true,"_Freeze");if(rendered==File())return false;
    te::AudioFile audio(engine,rendered);if(!audio.isValid()){setStatus("El render de congelacion no es valido");return false;}
    closeTrackWindows(&t);resetSelection();transaction();auto& undo=edit->getUndoManager();
    ValueTree backup(trackRender::frozenTree);backup.setProperty("midi",t.state["pvlseMidi"],nullptr);
    backup.setProperty("file",rendered.getFullPathName(),nullptr);
    ValueTree clips("CLIPS"),plugins("PLUGINS");
    for(auto* c:t.getClips())clips.addChild(c->state.createCopy(),-1,nullptr);
    for(int i=0;i<t.pluginList.size();++i)if(!trackRender::mixerPlugin(t.pluginList[i])){
        ValueTree slot("SLOT");slot.setProperty("index",i,nullptr);slot.addChild(t.pluginList[i]->state.createCopy(),-1,nullptr);plugins.addChild(slot,-1,nullptr);
    }
    backup.addChild(clips,-1,nullptr);backup.addChild(plugins,-1,nullptr);
    auto originalClips=t.getClips();for(auto* c:originalClips)c->removeFromParent();
    auto originalPlugins=t.pluginList.getPlugins();for(auto p:originalPlugins)if(!trackRender::mixerPlugin(raw(p)))p->deleteFromParent();
    auto wave=t.insertWaveClip("[FREEZE] "+t.getName(),rendered,{{TP(0),TP(audio.getLength())},TD(0)},false);
    if(!wave){undo.undoCurrentTransactionOnly();setStatus("No se pudo crear el clip congelado");return false;}
    wave->setAutoTempo(false);wave->setAutoCrossfade(false);wave->state.setProperty("pvlseFrozenRender",true,&undo);
    for(auto* input:edit->getAllInputDevices())for(auto* destination:input->destinations)if(destination->targetID==t.itemID)destination->recordEnabled.setValue(false,&undo);
    t.state.setProperty("pvlseArmed",false,&undo);
    t.state.addChild(backup,-1,&undo);t.state.setProperty("pvlseMidi",false,&undo);
    refreshChain();refreshEditing();setStatus("Pista congelada: "+t.getName());return true;
}
bool Main::unfreezeTrack(te::AudioTrack& t) {
    auto backup=t.state.getChildWithName(trackRender::frozenTree);if(!backup.isValid())return false;
    if(edit->getTransport().isRecording())return false;
    edit->getTransport().stop(false,false);closeTrackWindows(&t);resetSelection();transaction();auto& undo=edit->getUndoManager();
    auto clips=backup.getChildWithName("CLIPS").createCopy();auto plugins=backup.getChildWithName("PLUGINS").createCopy();
    auto rendered=t.getClips();for(auto* c:rendered)c->removeFromParent();
    for(auto state:clips)t.insertClipWithState(state.createCopy());
    for(auto slot:plugins)t.pluginList.insertPlugin(slot.getChild(0).createCopy(),int(slot["index"]));
    t.state.setProperty("pvlseMidi",backup["midi"],&undo);t.state.removeChild(backup,&undo);
    refreshChain();refreshEditing();setStatus("Pista descongelada: "+t.getName());return true;
}
bool Main::flattenTrack(te::AudioTrack& t) {
    if(!isFrozen(&t)&&!freezeTrack(t))return false;
    transaction();t.state.removeChild(t.state.getChildWithName(trackRender::frozenTree),&edit->getUndoManager());
    for(auto* c:t.getClips()){c->state.removeProperty("pvlseFrozenRender",&edit->getUndoManager());c->setName(t.getName()+" / Audio");}
    refreshChain();refreshEditing();setStatus("Pista convertida a audio; Deshacer recupera la congelacion");return true;
}
bool Main::bounceTrack(te::AudioTrack& t) {
    auto file=renderTrackAudio(t,false,"_Bounce");if(file==File())return false;
    te::AudioFile audio(engine,file);if(!audio.isValid())return false;
    transaction();auto added=edit->insertNewAudioTrack(te::TrackInsertPoint(t.getParentTrack(),&t),nullptr);
    added->setName(t.getName()+" / Bounce");added->setColour(t.getColour());added->getVolumePlugin()->setVolumeDb(0);
    added->getOutput().setOutputToTrack(t.getOutput().getDestinationTrack());
    if(!t.getOutput().getDestinationTrack())added->getOutput().setOutputToDefaultDevice(false);
    auto clip=added->insertWaveClip(added->getName(),file,{{TP(0),TP(audio.getLength())},TD(0)},false);
    if(!clip){edit->getUndoManager().undoCurrentTransactionOnly();return false;}
    clip->setAutoTempo(false);selectTrack(tracksList().indexOf(added.get()));selectClip(clip.get());
    setStatus("Bounce creado en una pista nueva: "+added->getName());return true;
}
bool Main::bounceTrackInPlace(te::AudioTrack& t) {
    if(edit->getTransport().isRecording())return false;
    if(bool(t.state["pvlseBus"])||t.state.hasProperty("pvlseReturn")||!t.getInputTracks().isEmpty()){
        setStatus("Para buses y retornos usa Bounce a pista nueva");return false;
    }
    // Finish and validate the render before touching any live clips or processors.
    auto file=renderTrackAudio(t,false,"_Audio");if(file==File())return false;
    te::AudioFile audio(engine,file);if(!audio.isValid()||audio.getLength()<=0)return false;
    auto volume=edit->getPluginCache().createNewPlugin(te::VolumeAndPanPlugin::xmlTypeName,{});
    if(!volume)return false;
    closeTrackWindows(&t);resetSelection();transaction();auto& undo=edit->getUndoManager();
    auto original=t.getClips();for(auto* c:original)c->removeFromParent();
    auto processors=t.pluginList.getPlugins();
    for(auto p:processors)if(!dynamic_cast<te::LevelMeterPlugin*>(raw(p))&&!dynamic_cast<te::AuxSendPlugin*>(raw(p)))p->deleteFromParent();
    t.pluginList.insertPlugin(volume,0,nullptr);
    auto wave=t.insertWaveClip(t.getName()+" / Audio",file,{{TP(0),TP(audio.getLength())},TD(0)},false);
    if(!wave){undo.undoCurrentTransactionOnly();refreshChain();refreshEditing();setStatus("Volcado cancelado: pista original recuperada");return false;}
    wave->setAutoTempo(false);wave->setAutoCrossfade(false);
    for(auto* input:edit->getAllInputDevices())for(auto* destination:input->destinations)
        if(destination->targetID==t.itemID)destination->recordEnabled.setValue(false,&undo);
    t.state.setProperty("pvlseArmed",false,&undo);t.state.setProperty("pvlseMidi",false,&undo);
    if(auto frozen=t.state.getChildWithName(trackRender::frozenTree);frozen.isValid())t.state.removeChild(frozen,&undo);
    selectTrack(tracksList().indexOf(&t));selectClip(wave.get());detailMidi=true;refreshChain();refreshEditing();
    setStatus("Volcado a audio: instrumento, FX, automatizacion y fader. Deshacer recupera el original.");return true;
}
void Main::freezeSelected() {
    if(masterSelected)return;
    auto selection=selectedTrackObjects();if(selection.isEmpty()&&track())selection.add(track());
    bool unfreeze=!selection.isEmpty();for(auto* t:selection)unfreeze&=isFrozen(t);
    for(auto* t:selection){if(unfreeze)unfreezeTrack(*t);else if(!isFrozen(t))freezeTrack(*t);}
}
