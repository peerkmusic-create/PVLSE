namespace voiceActions {
static bool refuse(Main& app,const String& message) {
    app.setStatus(message);
    return false;
}

static bool insertSelection(Main& app) {
    const bool right=app.voiceLibrarySide==2;
    if(right && app.showRightLibrary && app.rightLibrary) {
        const auto files=app.rightLibrary->selectedFiles();
        if(files.isEmpty())return refuse(app,"Selecciona un archivo en la biblioteca de samples");
        for(const auto& path:files) {
            const auto kind=Discovery::kindFor(File(path));
            if(kind!="audio" && kind!="midi" && kind!="rack" && kind!="device")
                return refuse(app,"Tipo de archivo no compatible: "+File(path).getFileName());
        }
        const int before=app.tracksList().size();
        app.dropFilesNew(files,app.marker);
        return app.tracksList().size()>=before+files.size();
    }
    if(!right && app.showBrowser) {
        auto* node=dynamic_cast<Browser::Node*>(app.browser.tree.getSelectedItem(0));
        if(node && node->item) {
            const auto item=*node->item;
            if(!app.masterSelected && app.isFrozen(app.track()))
                return refuse(app,"Descongela la pista antes de insertar un dispositivo");
            const int trackCount=app.tracksList().size(), deviceCount=app.currentPlugins().size();
            const auto clipCount=app.track()?app.track()->getClips().size():0;
            if(app.masteringCheck.running() && MasteringLoadCheck::applies(item.description))
                return refuse(app,String::fromUTF8("Ya hay una comprobación de T-RackS en curso"));
            app.addDevice(item);
            return app.tracksList().size()>trackCount || app.currentPlugins().size()>deviceCount
                || (app.track() && app.track()->getClips().size()>clipCount) || app.masteringCheck.running();
        }
    }
    return refuse(app,String::fromUTF8("Selecciona un sonido o un dispositivo en una biblioteca visible"));
}

static bool addBass(Main& app,int pitch) {
    auto& edit=*app.edit;
    auto bass=edit.getPluginCache().createNewPlugin("pvlse_bass",{});
    if(!bass)return refuse(app,"No se pudo cargar PEERK BASS 01");
    app.transaction("Crear bajo");
    auto destination=edit.insertNewAudioTrack(te::TrackInsertPoint::getEndOfTracks(edit),nullptr);
    if(!destination)return refuse(app,"No se pudo crear la pista de bajo");
    auto& undo=edit.getUndoManager();
    const auto at=jmax(0.,app.marker);
    auto clip=destination->insertMIDIClip("Bajo",{TP(app.seconds(at)),TP(app.seconds(at+1.))},nullptr);
    if(!clip || !clip->getSequence().addNote(pitch,BP(0.),BD(1.),100,0,&undo)) {
        undo.undoCurrentTransactionOnly();
        return refuse(app,"No se pudo crear la nota de bajo");
    }
    destination->setName("PEERK BASS 01");
    destination->setColour(palette::accent);
    destination->state.setProperty("pvlseMidi",true,&undo);
    destination->pluginList.insertPlugin(bass,0,nullptr);
    app.selectTrack(app.tracksList().indexOf(destination.get()));
    app.selectClip(clip.get()); app.detailMidi=true; app.showDetail=true;
    if(app.timeline.getHeight()>150)app.scrollVertical(std::numeric_limits<double>::max());
    app.focus=Main::notes; app.resized(); app.piano.repaint(); app.timeline.repaint();
    return true;
}

static bool cut(Main& app,bool highCut,float frequency) {
    if(!app.masterSelected && (!app.track()||app.isFrozen(app.track())))
        return refuse(app,"Selecciona un canal editable para aplicar el filtro");
    auto& plugins=app.currentPlugins();
    EQ8* eq=nullptr;
    for(auto plugin:plugins)
        if(auto* existing=dynamic_cast<EQ8*>(plugin); existing && existing->isEnabled()
           && bool(existing->state["pvlseVoiceEQ"]) && existing->val(EQ8::modeIndex)==0.f)
            eq=existing;
    app.transaction(highCut?"Recorte de agudos":"Recorte de graves");
    if(!eq) {
        auto plugin=app.edit->getPluginCache().createNewPlugin(EQ8::xmlTypeName,{});
        eq=dynamic_cast<EQ8*>(plugin.get());
        if(!eq)return refuse(app,"No se pudo cargar EQ 8");
        eq->state.setProperty("pvlseVoiceEQ",true,nullptr);
        int index=plugins.size();
        if(!app.masterSelected)
            for(int i=0;i<plugins.size();++i)
                if(dynamic_cast<te::VolumeAndPanPlugin*>(plugins[i]) || dynamic_cast<te::AuxSendPlugin*>(plugins[i])){index=i;break;}
        plugins.insertPlugin(plugin,index,nullptr);
    }
    const int band=highCut?7:0;
    std::vector<DeviceParameterAction::Change> changes;
    auto change=[&](EQ8::Field field,float value){
        auto parameter=eq->params[EQ8::index(0,band,field)]->parameter;
        if(!parameter)return;
        const auto current=parameter->getCurrentValue();
        if(current!=value)changes.push_back({parameter->getOwnerID(),parameter->paramID,current,value});
    };
    change(EQ8::shape,float(highCut?pvlseEq::lowPass12:pvlseEq::highPass12));
    change(EQ8::frequency,frequency);change(EQ8::enabled,1.f);
    if(!changes.empty() && !app.edit->getUndoManager().perform(new DeviceParameterAction(*app.edit,std::move(changes))))
        return refuse(app,"No se pudo ajustar el filtro");
    app.detailMidi=false;app.showDetail=true;app.refreshChain(plugins.indexOf(eq));
    return true;
}
}

bool Main::performVoiceCommand(const pvlseVoice::Command& command) {
    using namespace pvlseVoice;
    if(!edit || !std::isfinite(command.value))return false;
    auto& transport=edit->getTransport();
    switch(command.action) {
        case Action::tempo:
            if(command.value<20 || command.value>300)return voiceActions::refuse(*this,"Tempo permitido: 20 a 300 BPM");
            if(bpm()!=command.value) {
                transaction("Cambiar tempo");
                edit->tempoSequence.getTempo(0)->setBpm(command.value);
                tempo.setValue(command.value,dontSendNotification);
                timeline.repaint();piano.repaint();
            }
            return true;
        case Action::insertSelected: return voiceActions::insertSelection(*this);
        case Action::bass:
            if(command.value<0 || command.value>127 || std::floor(command.value)!=command.value)return false;
            return voiceActions::addBass(*this,int(command.value));
        case Action::lowPass: case Action::highPass:
            if(command.value<20 || command.value>20000)return voiceActions::refuse(*this,"Frecuencia permitida: 20 a 20 000 Hz");
            return voiceActions::cut(*this,command.action==Action::lowPass,float(command.value));
        case Action::play: if(!transport.isPlaying())togglePlay(); return true;
        case Action::stop: transport.stop(false,false); return true;
        case Action::record: if(!transport.isRecording())toggleRecord(); return true;
        case Action::undo:
            if(transport.isRecording() || !edit->getUndoManager().canUndo())return voiceActions::refuse(*this,"Deshacer no disponible");
            history(false); tempo.setValue(bpm(),dontSendNotification); return true;
        default: return false;
    }
    return false;
}
