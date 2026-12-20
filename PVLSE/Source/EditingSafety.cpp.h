void Main::releaseHeldNotes() {
    for (auto& [key, held] : heldKeys)
        if (edit && te::findAudioTrackForID(*edit, held.first->itemID) == held.first.get())
            held.first->injectLiveMidiMessage(MidiMessage::noteOff(1, held.second), te::notMPE);
    heldKeys.clear();
}

void Main::cancelClipInteraction() {
    piano.stopAudition();
    piano.active = nullptr;
    piano.dragOrigins.clear();
    piano.gestureNote = {};
    piano.strokeCuts.clear();
    piano.stretchPoints.clear();
    piano.stretching = Piano::StretchHandle::none;
    piano.stretchHover = -1;
    piano.drawnSteps.clear();
    piano.marqueeBase.clear();
    piano.drawing = piano.paintingVelocity = piano.splitStroke = piano.createdNote = piano.copiedDrag = false;
    piano.navigationDrag = 0;
    piano.pointerVelocity = -1;
    piano.velocityDigits.clear();
    piano.rangeAnchor.reset();
    piano.timeRangeFocused = piano.velocityLaneFocused = false;
    piano.selection.clear();
    piano.marquee = piano.velocityDrag = false;
    clipEditor.refresh(nullptr);
    timeline.cancelMove();
    timeline.sourceTracks.clear();
    timeline.fadeClip = nullptr;
    timeline.fadeDrag = timeline.edge = timeline.controlDrag = timeline.loopDrag = 0;
    timeline.headerDrag = timeline.resizeTrack = -1;
    timeline.navigationDrag=0;timeline.resizeHeights.clear();timeline.sendTarget=nullptr;
    timeline.rangeDrag = false;
    timeline.automationDrag = nullptr;
    timeline.automationPoint = -1;
    timeline.automationCurve = timeline.automationRange = false;
    takeDragging = false;
}

void Main::disconnectDeviceUI(te::Plugin::Ptr plugin) {
    // Parameters hold a raw owner pointer. Release UI references before its deletion.
    if (autoParam && autoParam->getPlugin() == plugin.get()) { autoParam = nullptr; autoPoint = -1; }
    if (timeline.automationDrag && timeline.automationDrag->getPlugin() == plugin.get()) {
        timeline.automationDrag = nullptr;
        timeline.automationPoint = -1;
        timeline.automationCurve = timeline.automationRange = false;
    }
    if(touchedOwner.load(std::memory_order_relaxed)==plugin->itemID.getRawID())
        pendingTouchedParameter.exchange(nullptr,std::memory_order_acq_rel);
    pendingExternalWindows.removeFirstMatchingValue(plugin->itemID);
    for(int i=windows.size();--i>=0;)if(!windows[i]->keep||windows[i]->keep==plugin)windows.remove(i);
    clearDevicePanel();
}

// Only an explicit drop onto an occupied MIDI track changes its instrument.
// Keep the original connected until the new instance has actually entered the chain.
int Main::placeInstrument(te::Plugin::Ptr incoming, bool dropped) {
    auto* target=track();
    if(!edit || masterSelected || !target || isFrozen(target)
       || target->state.hasProperty("pvlseReturn") || bool(target->state["pvlseGroupBus"])){
        setStatus("Suelta el instrumento en una pista MIDI editable");
        return -1;
    }
    te::Plugin::Ptr old;
    for(auto* p:target->pluginList)if(p->isSynth()){old=p;break;}
    const bool replace=dropped && old && bool(target->state["pvlseMidi"]);
    if(replace){
        auto* vst=dynamic_cast<te::ExternalPlugin*>(incoming.get());
        if(!incoming->isSynth() || (vst && !vst->getAudioPluginInstance())){
            setStatus("No se pudo cargar el instrumento. Se conserva "+old->getName());
            return -1;
        }
    }else if(old){
        addTrack(true);
        if(!track()||track()==target)return -1;
        target=track();
    }
    auto& list=target->pluginList;
    int index=0;
    if(replace)index=list.indexOf(old.get());
    else while(index<list.size()&&midiPlugin(list[index]))++index;
    if(index<0||!list.canInsertPlugin()){
        setStatus("No se puede insertar el instrumento en esta pista");
        return -1;
    }
    if(replace)old->flushPluginStateToValueTree();
    transaction(replace?"Sustituir instrumento":"Insertar instrumento");
    list.insertPlugin(incoming,index,nullptr);
    if(list.indexOf(incoming.get())<0){
        setStatus("No se pudo insertar "+incoming->getName());
        return -1;
    }
    if(replace){
        piano.stopAudition();
        for(auto it=heldKeys.begin();it!=heldKeys.end();){
            if(it->second.first.get()!=target){++it;continue;}
            target->injectLiveMidiMessage(MidiMessage::noteOff(1,it->second.second),te::notMPE);
            it=heldKeys.erase(it);
        }
        disconnectDeviceUI(old);
        old->deleteFromParent();
    }
    target->state.setProperty("pvlseMidi",true,&edit->getUndoManager());
    timeline.repaint();
    if(deck)deck->repaint();
    return list.indexOf(incoming.get());
}

void Main::removeDevice(int index) {
    if (!edit || !isPositiveAndBelow(index, currentPlugins().size())) return;
    te::Plugin::Ptr plugin = currentPlugins()[index];
    if (dynamic_cast<te::VolumeAndPanPlugin*>(plugin.get())
        || dynamic_cast<te::LevelMeterPlugin*>(plugin.get())
        || dynamic_cast<te::AuxReturnPlugin*>(plugin.get())) return;
    if (!masterSelected && isFrozen(track())) return;
    transaction("Eliminar dispositivo");
    Logger::writeToLog("REMOVE DEVICE " + plugin->getName());
    disconnectDeviceUI(plugin);
    plugin->deleteFromParent();
    refreshChain();
    timeline.repaint();
}

void Main::erase() {
    if (!edit) return;
    if (focus == device) { removeDevice(chain.getSelectedItemIndex()); return; }
    if (focus == tracks) { deleteTracks(); return; }
    if (!clipsEditable()) return;
    transaction("Eliminar");
    if (focus == notes && midiClip()) {
        auto* clip = midiClip();
        auto states = piano.selection;
        piano.stopAudition();
        piano.active = nullptr;
        piano.selection.clear();
        for (auto state : states)
            if (auto* note = clip->getSequence().getNoteFor(state))
                clip->getSequence().removeNote(*note, &edit->getUndoManager());
    } else if (focus == arrangement && selectionIsRange && selB > selA) {
        const auto range = te::TimeRange(TP(seconds(selA)), TP(seconds(selB)));
        auto rows = tracksList();
        const int first = jmax(0, rangeFirst), last = jmin(rows.size()-1, rangeLast);
        cancelClipInteraction();
        selected.clear();
        Logger::writeToLog("DELETE RANGE " + String(selA,6) + " " + String(selB,6)
                           + " TRACKS " + String(first) + " " + String(last));
        for (int i = first; i <= last; ++i){
            Array<te::Clip::Ptr> affected;
            for (auto* c:rows[i]->getClips()) if(c->getPosition().time.overlaps(range))affected.add(c);
            for (auto c:affected)te::deleteRegion(*c,range);
        }
        setStatus("Tramo eliminado; el resto del arrangement conserva su posicion. Ctrl+Z: deshacer");
    } else {
        auto clips = selected;
        cancelClipInteraction();
        selected.clear();
        for (auto clip : clips) clip->removeFromParent();
    }
    refreshEditing();
    timeline.repaint();
    piano.repaint();
}
