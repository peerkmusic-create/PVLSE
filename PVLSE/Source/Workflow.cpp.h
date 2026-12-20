// Arrangement workflow. Included after Main so all commands share one edit/undo context.
Array<int> Main::visibleTracks()const{
 if(paintLayout)return paintLayout->visible;
 Array<int> result;auto all=tracksList();for(int i=0;i<all.size();i++){if(all[i]->state.hasProperty("pvlseReturn"))continue;bool hidden=false;auto parent=all[i]->state["pvlseGroup"].toString();for(int depth=0;parent.isNotEmpty()&&depth<32;depth++){te::AudioTrack* group=nullptr;for(auto* t:all)if(t->itemID.toString()==parent){group=t;break;}if(!group)break;if(bool(group->state["pvlseCollapsed"])){hidden=true;break;}parent=group->state["pvlseGroup"].toString();}if(!hidden)result.add(i);}return result;
}
int Main::trackAtY(int y)const{if(onReturnDock(y)){int top=returnDockTop()-returnScrollPosition();for(int i:returnRows()){top+=trackHeight(i);if(y<top)return i;}return -1;}if(y<36||y>=trackAreaBottom())return -1;auto visible=visibleTracks();int top=36-verticalOffset;for(int row=trackScroll;row<visible.size();++row){int h=trackHeight(visible[row]);if(y<top+h)return visible[row];top+=h;}return -1;}
int Main::trackY(int index)const{if(paintLayout&&isPositiveAndBelow(index,paintLayout->top.size()))return paintLayout->top[index];auto all=tracksList();if(isPositiveAndBelow(index,all.size())&&all[index]->state.hasProperty("pvlseReturn"))return returnRowTop(index);auto visible=visibleTracks();int row=visible.indexOf(index);if(row<0)return -10000;int y=36-verticalOffset;for(int n=trackScroll;n<row;++n)y+=trackHeight(visible[n]);for(int n=row;n<trackScroll&&n<visible.size();++n)y-=trackHeight(visible[n]);return y;}
Array<te::AudioTrack*> Main::selectedTrackObjects()const{Array<te::AudioTrack*> result;if(masterSelected)return result;for(auto* t:tracksList())if(selectedTracks.contains(t->itemID))result.add(t);if(result.isEmpty()&&track())result.add(track());return result;}
void Main::selectHeader(int index,const ModifierKeys& mods){auto all=tracksList();if(!isPositiveAndBelow(index,all.size()))return;int old=trackIndex;bool was=selectedTracks.contains(all[index]->itemID);if(mods.isShiftDown()){selectedTracks.clear();auto displayed=all[index]->state.hasProperty("pvlseReturn")?returnRows():visibleTracks();auto first=displayed.indexOf(old),last=displayed.indexOf(index);if(first<0||last<0)selectedTracks.add(all[index]->itemID);else for(int n=jmin(first,last);n<=jmax(first,last);++n)selectedTracks.add(all[displayed[n]]->itemID);}else if(mods.isCtrlDown()){if(was)selectedTracks.removeFirstMatchingValue(all[index]->itemID);else selectedTracks.add(all[index]->itemID);}else if(!mods.isPopupMenu()||!was){selectedTracks.clear();selectedTracks.add(all[index]->itemID);}selected.clear();piano.selection.clear();auto selection=selectedTracks;selectTrack(index);selectedTracks=selection;focus=tracks;}
void Main::selectMaster(bool openDetail){releaseHeldNotes();cancelClipInteraction();autoParam=nullptr;autoPoint=-1;selected.clear();selectedTracks.clear();masterSelected=true;focus=device;detailMidi=false;if(openDetail)reopenDetail();syncing=true;volume.setValue(channelVolume()->getVolumeDb(),dontSendNotification);pan.setValue(channelVolume()->getPan(),dontSendNotification);syncing=false;refreshChain();resized();timeline.repaint();}
static Array<te::AudioTrack*> withGroupChildren(const Array<te::AudioTrack*>& selected,const Array<te::AudioTrack*>& all){auto result=selected;for(int depth=0;depth<32;depth++){bool changed=false;for(auto* t:all)if(!result.contains(t))for(auto* g:result)if(t->state["pvlseGroup"].toString()==g->itemID.toString()){result.add(t);changed=true;break;}if(!changed)break;}Array<te::AudioTrack*> ordered;for(auto* t:all)if(result.contains(t))ordered.add(t);return ordered;}
void Main::duplicateTracks(){auto sources=withGroupChildren(selectedTrackObjects(),tracksList());if(sources.isEmpty())return;transaction("Duplicar pistas");edit->flushState();std::map<String,te::AudioTrack*> copies;std::map<int,int> returns;te::Track::Ptr previous=sources.getLast();Array<te::EditItemID> ids;
 for(auto* source:sources){auto copied=edit->copyTrack(source,te::TrackInsertPoint(nullptr,raw(previous)));auto* audio=dynamic_cast<te::AudioTrack*>(raw(copied));if(!audio)continue;audio->setName(source->getName()+" copia");audio->state.setProperty("pvlseArmed",false,&edit->getUndoManager());copies[source->itemID.toString()]=audio;ids.add(audio->itemID);previous=audio;if(source->state.hasProperty("pvlseReturn")){int bus=0;while(true){bool used=false;for(auto* t:tracksList())if(t->state.hasProperty("pvlseReturn")&&int(t->state["pvlseReturn"])==bus)used=true;if(!used)break;++bus;}returns[int(source->state["pvlseReturn"])]=bus;audio->state.setProperty("pvlseReturn",bus,&edit->getUndoManager());for(auto p:audio->pluginList)if(auto* r=dynamic_cast<te::AuxReturnPlugin*>(raw(p)))r->busNumber=bus;edit->setAuxBusName(bus,audio->getName());}}
 for(auto* source:sources){auto i=copies.find(source->itemID.toString());if(i==copies.end())continue;auto* copy=i->second;auto group=source->state["pvlseGroup"].toString();if(copies.count(group))copy->state.setProperty("pvlseGroup",copies[group]->itemID.toString(),&edit->getUndoManager());auto* output=source->getOutput().getDestinationTrack();if(output)routeTrack(copy,copies.count(output->itemID.toString())?copies[output->itemID.toString()]:output);for(auto p:copy->pluginList)if(auto* send=dynamic_cast<te::AuxSendPlugin*>(raw(p)))if(returns.count(send->getBusNumber()))send->busNumber=returns[send->getBusNumber()];}
 selected.clear();selectTrack(tracksList().indexOf(dynamic_cast<te::AudioTrack*>(raw(previous))));selectedTracks=ids;focus=tracks;timeline.repaint();setStatus("Duplicadas "+String(ids.size())+" pistas con clips, dispositivos y automatizacion");}
void Main::deleteTracks(){auto removal=withGroupChildren(selectedTrackObjects(),tracksList());if(removal.isEmpty())return;transaction("Eliminar pistas");for(auto* t:removal)closeTrackWindows(t);resetSelection();Array<te::AudioTrack::Ptr> keep;for(auto* t:removal)keep.add(t);for(auto* t:tracksList())if(!removal.contains(t)){if(removal.contains(t->getOutput().getDestinationTrack()))routeTrack(t,nullptr);for(auto* doomed:removal){if(t->state["pvlseGroup"].toString()==doomed->itemID.toString())t->state.removeProperty("pvlseGroup",&edit->getUndoManager());if(doomed->state.hasProperty("pvlseReturn")){auto plugins=t->pluginList.getPlugins();for(auto p:plugins)if(auto* send=dynamic_cast<te::AuxSendPlugin*>(raw(p)))if(send->getBusNumber()==int(doomed->state["pvlseReturn"]))send->deleteFromParent();}}}for(auto t:keep)edit->deleteTrack(raw(t));selectedTracks.clear();if(tracksList().isEmpty())selectMaster();else selectTrack(jmin(trackIndex,tracksList().size()-1));timeline.repaint();}
void Main::moveSelectedTracks(int afterIndex){auto all=tracksList();auto moving=withGroupChildren(selectedTrackObjects(),all);if(moving.isEmpty()||afterIndex>=all.size())return;te::Track::Ptr previous=afterIndex>=0?all[afterIndex]:nullptr;if(previous&&moving.contains(dynamic_cast<te::AudioTrack*>(raw(previous))))return;transaction();Array<te::AudioTrack::Ptr> keep;for(auto* t:moving)keep.add(t);for(auto t:keep){edit->moveTrack(t,te::TrackInsertPoint(nullptr,raw(previous)));previous=t;}selectTrack(tracksList().indexOf(keep[0].get()));timeline.repaint();}
static bool routingWouldCycle(te::AudioTrack* from,te::AudioTrack* to,const Array<te::AudioTrack*>& tracks){if(!from||!to)return false;std::set<te::AudioTrack*> visited;std::function<bool(te::AudioTrack*)> visit=[&](te::AudioTrack* node){if(node==from)return true;if(!node||!visited.insert(node).second)return false;if(visit(node->getOutput().getDestinationTrack()))return true;for(auto plugin:node->pluginList)if(auto* send=dynamic_cast<te::AuxSendPlugin*>(plugin))for(auto* ret:tracks)if(ret->state.hasProperty("pvlseReturn")&&int(ret->state["pvlseReturn"])==send->getBusNumber())if(visit(ret))return true;return false;};return visit(to);}
bool Main::routeTrack(te::AudioTrack* from,te::AudioTrack* to){if(!from||isFrozen(to)||routingWouldCycle(from,to,tracksList()))return false;if(to)from->getOutput().setOutputToTrack(to);else from->getOutput().setOutputToDefaultDevice(false);return true;}
te::AudioTrack* Main::createBus(bool group){auto sources=selectedTrackObjects();auto initial=tracksList();auto selectedRoots=sources;for(auto* t:sources){auto parent=t->state["pvlseGroup"].toString();for(int depth=0;parent.isNotEmpty()&&depth<32;depth++){te::AudioTrack* ancestor=nullptr;for(auto* a:initial)if(a->itemID.toString()==parent){ancestor=a;break;}if(!ancestor)break;if(sources.contains(ancestor)){selectedRoots.removeFirstMatchingValue(t);break;}parent=ancestor->state["pvlseGroup"].toString();}}sources=selectedRoots;transaction();auto created=edit->insertNewAudioTrack(te::TrackInsertPoint::getEndOfTracks(*edit),nullptr);if(!created)return nullptr;created->setName(group?"Grupo":"Bus");created->state.setProperty("pvlseBus",true,&edit->getUndoManager());created->state.setProperty("pvlseGroupBus",group,&edit->getUndoManager());created->setColour(Colour(0xffb59be5));if(group&&!sources.isEmpty()){auto all=tracksList();int first=all.indexOf(sources[0]);edit->moveTrack(created,te::TrackInsertPoint(nullptr,first>0?all[first-1]:nullptr));for(auto* t:sources){if(t->state.hasProperty("pvlseReturn"))continue;routeTrack(t,raw(created));t->state.setProperty("pvlseGroup",created->itemID.toString(),&edit->getUndoManager());}te::Track::Ptr previous=created;for(auto* t:withGroupChildren(sources,tracksList())){edit->moveTrack(t,te::TrackInsertPoint(nullptr,raw(previous)));previous=t;}}selectedTracks.clear();selectedTracks.add(created->itemID);selected.clear();selectTrack(tracksList().indexOf(raw(created)));focus=tracks;return raw(created);}
void Main::ungroup(){if(!track()||!bool(track()->state["pvlseGroupBus"]))return;transaction();auto* group=track();auto parent=group->state["pvlseGroup"].toString();auto* destination=group->getOutput().getDestinationTrack();te::AudioTrack* first=nullptr;for(auto* t:tracksList())if(t!=group){if(t->getOutput().getDestinationTrack()==group)routeTrack(t,destination);if(t->state["pvlseGroup"].toString()==group->itemID.toString()){if(!first)first=t;if(parent.isEmpty())t->state.removeProperty("pvlseGroup",&edit->getUndoManager());else t->state.setProperty("pvlseGroup",parent,&edit->getUndoManager());}}closeTrackWindows(group);resetSelection();edit->deleteTrack(group);selectedTracks.clear();if(first)selectTrack(tracksList().indexOf(first));else if(tracksList().isEmpty())selectMaster();else selectTrack(jmin(trackIndex,tracksList().size()-1));focus=tracks;timeline.repaint();}
te::AudioTrack* Main::createReturn(bool selectNew){transaction();int bus=0;for(;;bus++){bool used=false;for(auto* t:tracksList())if(t->state.hasProperty("pvlseReturn")&&int(t->state["pvlseReturn"])==bus)used=true;if(!used)break;}auto created=edit->insertNewAudioTrack(te::TrackInsertPoint::getEndOfTracks(*edit),nullptr);if(!created)return nullptr;created->setName("Retorno "+channelui::letter(bus));created->state.setProperty("pvlseReturn",bus,&edit->getUndoManager());created->setColour(Colour(0xffe8ae68));edit->setAuxBusName(bus,created->getName());auto plugin=edit->getPluginCache().createNewPlugin(te::AuxReturnPlugin::xmlTypeName,{});if(auto* r=dynamic_cast<te::AuxReturnPlugin*>(raw(plugin)))r->busNumber=bus;created->pluginList.insertPlugin(plugin,0,nullptr);if(selectNew)showReturns=true;resized();if(mixer)mixer->refresh();if(!selectNew){timeline.repaint();return raw(created);}selectTrack(tracksList().indexOf(raw(created)));selectedTracks.clear();selectedTracks.add(created->itemID);focus=tracks;return raw(created);}
bool Main::setSend(te::AudioTrack* source,te::AudioTrack* ret,float db,bool pre){if(!source||!ret||source==ret||source->state.hasProperty("pvlseReturn")||!ret->state.hasProperty("pvlseReturn")||routingWouldCycle(source,ret,tracksList()))return false;int bus=int(ret->state["pvlseReturn"]);auto* send=source->getAuxSendPlugin(bus);if(!send){auto p=edit->getPluginCache().createNewPlugin(te::AuxSendPlugin::xmlTypeName,{});send=dynamic_cast<te::AuxSendPlugin*>(raw(p));if(!send)return false;send->busNumber=bus;int index=source->pluginList.indexOf(source->getVolumePlugin());source->pluginList.insertPlugin(p,jmax(0,index+(pre?0:1)),nullptr);}send->setGainDb(db);send->state.setProperty("pvlsePre",pre,&edit->getUndoManager());auto parent=send->state.getParent();int at=parent.indexOf(source->getVolumePlugin()->state);int old=parent.indexOf(send->state);int dest=pre?(old<at?at-1:at):(old<at?at:at+1);parent.moveChild(old,dest,&edit->getUndoManager());return true;}
void Main::sendMenu(){if(!track()||track()->state.hasProperty("pvlseReturn"))return;Array<te::AudioTrack*> returns;PopupMenu m;for(auto* t:tracksList())if(t->state.hasProperty("pvlseReturn")){returns.add(t);m.addItem(returns.size(),t->getName());}if(returns.isEmpty()){setStatus("Crea primero un retorno con Ctrl+Alt+T");return;}int result=pvlseui::showMenu(m);if(result<1)return;auto* ret=returns[result-1];auto* send=track()->getAuxSendPlugin(int(ret->state["pvlseReturn"]));AlertWindow dialog("Envio a "+ret->getName(),"Nivel de envio y posicion respecto al fader",AlertWindow::NoIcon);dialog.addTextEditor("db",String(send?send->getGainDb():-12,1),"dB (-100 = silencio)");dialog.addComboBox("mode",{"Post-fader","Pre-fader"});dialog.getComboBoxComponent("mode")->setSelectedId(send&&bool(send->state["pvlsePre"])?2:1);dialog.addButton("Aplicar",1,KeyPress(KeyPress::returnKey));dialog.addButton("Cancelar",0,KeyPress(KeyPress::escapeKey));if(dialog.runModalLoop()==1){transaction();setSend(track(),ret,jlimit(-100.f,12.f,dialog.getTextEditorContents("db").getFloatValue()),dialog.getComboBoxComponent("mode")->getSelectedId()==2);refreshChain();}}
void Main::channelOutputMenu(){if(!track())return;PopupMenu m;m.addItem(1,"Master",true,track()->getOutput().usesDefaultAudioOut());auto all=tracksList();for(int i=0;i<all.size();i++)if(all[i]!=track())m.addItem(100+i,all[i]->getName(),!all[i]->getOutput().feedsInto(track()),track()->getOutput().getDestinationTrack()==all[i]);int n=pvlseui::showMenu(m);if(n==1){transaction();routeTrack(track(),nullptr);}else if(n>=100){transaction();if(!routeTrack(track(),all[n-100]))setStatus("Ruta circular no admitida");}timeline.repaint();}
void Main::openInstrument(){reopenDetail();detailMidi=false;auto& list=currentPlugins();int index=0;for(int i=0;i<list.size();i++)if(list[i]->isSynth()){index=i;break;}refreshChain();if(list.size()){chain.setSelectedItemIndex(index,sendNotificationSync);refreshDevicePanel();}resized();}
void Main::openChannelDevice(bool floatingOnly)
{
    if (!edit || (!masterSelected && !track())) return;
    const auto order = deviceOrder();
    if (!floatingOnly || order.isEmpty()) {
        detailMidi = false;
        showConsole = false;
        reopenDetail();
    }
    if (order.isEmpty()) {
        if (!masterSelected && !bool(track()->state["pvlseMidi"])) {
            te::WaveAudioClip* target=nullptr;
            const auto playhead=edit->getTransport().getPosition();
            for(auto* clip:track()->getClips()) {
                auto* wave=dynamic_cast<te::WaveAudioClip*>(clip);
                if (!wave) continue;
                if (!target) target=wave;
                const auto bounds=wave->getPosition();
                if (playhead>=bounds.getStart() && playhead<bounds.getEnd()) {target=wave;break;}
            }
            if (target) {selectClip(target);detailMidi=true;clipEditor.refresh(target);}
        }
        resized();
        return;
    }

    auto& devicesOnTrack = currentPlugins();
    int index = chain.getSelectedItemIndex();
    if (!order.contains(index)) index = order.getFirst();
    if (!masterSelected)
        for (int candidate : order)
            if (devicesOnTrack[candidate]->isSynth()) { index = candidate; break; }
    chain.setSelectedItemIndex(index, sendNotificationSync);
    resized();
    openDevice();
}

// Mixer plumbing is controlled by the channel headers; the device chain contains user devices.
Array<int> Main::deviceOrder()const{
 Array<int> indices;if(!edit)return indices;auto& list=currentPlugins();
 for(int i=0;i<list.size();++i){auto* p=list[i];if(dynamic_cast<te::VolumeAndPanPlugin*>(p)||dynamic_cast<te::LevelMeterPlugin*>(p)||dynamic_cast<te::AuxReturnPlugin*>(p)||dynamic_cast<te::AuxSendPlugin*>(p))continue;indices.add(i);}return indices;
}
bool Main::reorderDevice(int index,int insertionSlot){
 if(!edit||(!masterSelected&&isFrozen(track())))return false;auto indices=deviceOrder();int oldSlot=indices.indexOf(index);if(oldSlot<0)return false;
 insertionSlot=jlimit(0,indices.size(),insertionSlot);int finalSlot=insertionSlot-(oldSlot<insertionSlot?1:0);if(finalSlot==oldSlot)return false;
 auto& list=currentPlugins();te::Plugin::Ptr moved=list[index];auto parent=moved->state.getParent();indices.remove(oldSlot);if(indices.isEmpty())return false;
 // Reordering cannot cross a MIDI/instrument/audio boundary.
 auto role=[](te::Plugin* p){return midiPlugin(p)?0:p->isSynth()?1:2;};
 for(int s=0;s<indices.size();++s){
     const int neighbour=role(list[indices[s]]), rank=role(moved.get());
     if((s<finalSlot&&neighbour>rank)||(s>=finalSlot&&neighbour<rank)){
         setStatus("Orden compatible: MIDI, instrumento, efectos de audio");return false;
     }
 }
 int destination=finalSlot<indices.size()?parent.indexOf(list[indices[finalSlot]]->state):parent.indexOf(list[indices.getLast()]->state)+1;
 int old=parent.indexOf(moved->state);if(old<destination)--destination;
 transaction();parent.moveChild(old,destination,&edit->getUndoManager());
 // Keep the actual processor/editor instance. A reorder must not reload its preset or VST window.
 chain.clear(dontSendNotification);for(int n=0;n<list.size();++n)chain.addItem(list[n]->getName(),n+1);chain.setSelectedItemIndex(list.indexOf(moved.get()),dontSendNotification);refreshDevicePanel();
 pluginStrip.repaint();setStatus("Orden de dispositivos actualizado: "+moved->getName());return true;
}
void Main::moveDevice(int index,int direction){auto indices=deviceOrder();int slot=indices.indexOf(index);if(slot<0)return;int target=slot+direction;if(!isPositiveAndBelow(target,indices.size()))return;reorderDevice(index,direction<0?target:target+1);}

void Main::openSamplerExtract(te::SamplerPlugin& sampler,int layer){
    if(!edit || &sampler.edit!=edit.get())return;
    auto* owner=dynamic_cast<te::AudioTrack*>(sampler.getOwnerTrack());
    if(!owner||!tracksList().contains(owner)||owner->pluginList.indexOf(&sampler)<0)return;
    if(isFrozen(owner)){setStatus("Descongela la pista antes de abrir Peerk MIDI Extract.");return;}
    auto& list=owner->pluginList;
    ValueTree sound;
    int position=0;
    for(auto child:sampler.state)
        if(child.hasType(te::IDs::SOUND)&&position++==layer){sound=child;break;}
    const bool hasSource=sound.isValid();
    const auto sourceRef=sound[te::IDs::source].toString();
    const auto file=hasSource?te::SourceFileReference::findFileFromString(*edit,sourceRef):File();
    if(hasSource&&!file.existsAsFile()){setStatus("No se encuentra el archivo de la capa seleccionada.");return;}
    const double start=hasSource?sampler.getSoundStartTime(layer):0.0;
    const double length=hasSource?double(sound[te::IDs::length]):0.0;
    auto ownerId=sampler.itemID.toString();te::Plugin::Ptr instance;
    for(auto plugin:list)if(plugin->getPluginType()=="pvlse_midi_extract" && plugin->state["extractSampler"].toString()==ownerId &&
        plugin->state["extractSound"].toString()==sourceRef && double(plugin->state["extractStart"])==start && double(plugin->state["extractLength"])==length){instance=plugin;break;}
    if(!instance){
        instance=edit->getPluginCache().createNewPlugin("pvlse_midi_extract",{});
        auto* bridge=dynamic_cast<CatalogPlugin*>(instance.get());auto* extractor=bridge?dynamic_cast<ExtractProcessor*>(bridge->processor.get()):nullptr;
        if(!extractor){setStatus("No se pudo abrir Peerk MIDI Extract.");return;}
        transaction("Peerk MIDI Extract");
        instance->state.setProperty("extractSampler",ownerId,nullptr);instance->state.setProperty("extractSound",sourceRef,nullptr);
        instance->state.setProperty("extractStart",start,nullptr);instance->state.setProperty("extractLength",length,nullptr);
        list.insertPlugin(instance,list.indexOf(&sampler)+1,nullptr);
        extractor->hostTempo.store(bpm());
        if(hasSource)extractor->analyse(file,extract::Mode::chords,.5f,start,length);
    }
    if(track()!=owner||masterSelected)selectTrack(tracksList().indexOf(owner));
    reopenDetail();detailMidi=false;refreshChain(list.indexOf(instance.get()));
}

void Main::pluginMenu(int index){auto& list=currentPlugins();if(!isPositiveAndBelow(index,list.size()))return;chain.setSelectedItemIndex(index);PopupMenu menu;menu.addItem(1,"Abrir interfaz");menu.addItem(2,"Activar",list[index]->canBeDisabled(),list[index]->isEnabled());auto slots=deviceOrder();int slot=slots.indexOf(index);menu.addItem(3,"Mover a la izquierda",slot>0);menu.addItem(4,"Mover a la derecha",slot>=0&&slot+1<slots.size());bool removable=!dynamic_cast<te::VolumeAndPanPlugin*>(list[index])&&!dynamic_cast<te::LevelMeterPlugin*>(list[index])&&!dynamic_cast<te::AuxReturnPlugin*>(list[index]);menu.addItem(5,"Eliminar dispositivo",removable);menu.addItem(6,"Copiar dispositivo   Ctrl+C",removable);menu.addItem(7,"Pegar dispositivo   Ctrl+V",deviceClipboard.isValid());menu.addItem(8,"Duplicar dispositivo   Ctrl+D",removable);te::Plugin::Ptr target=list[index];auto* sampler=dynamic_cast<te::SamplerPlugin*>(target.get());if(sampler){menu.addSeparator();menu.addItem(9,"Peerk MIDI Extract");menu.addItem(10,voiceEnglish()?"Extract vocals":"Extraer vocal");menu.addItem(11,voiceEnglish()?"Separate stems":"Separar stems");}auto n=pvlseui::showMenu(menu);if(n==1)openDevice();if(n==2){transaction();list[index]->setEnabled(!list[index]->isEnabled());}if(n==3)moveDevice(index,-1);if(n==4)moveDevice(index,1);if(n==5&&removable)removeDevice(index);if(n==6)copyDevice();if(n==7)pasteDevice();if(n==8)duplicateDevice();if((n==10||n==11)&&sampler)openStems({},nullptr,sampler,int(sampler->state["pvlseSamplerLayer"]),n==10);if(n==9&&sampler)openSamplerExtract(*sampler,int(sampler->state["pvlseSamplerLayer"]));pluginStrip.repaint();}
void Main::gridMenu(bool midi){auto& g=midi?noteGrid:arrangementGrid;PopupMenu menu;g.addMenu(menu);if(g.apply(pvlseui::showMenu(menu))){saveUI();timeline.repaint();piano.repaint();}}
void Main::quantizeNotes(){
    auto* clip=midiClip();
    if (!clip || !clipsEditable()) return;
    auto& seq=clip->getSequence();
    const bool range=focus==notes && piano.timeRangeFocused && piano.rangeAnchor && piano.rangeClipID==clip->itemID;
    const auto cursor=piano.insertBeat(*clip);
    const double from=range ? jmin(cursor,*piano.rangeAnchor) : clip->getLoopStartBeats().inBeats();
    const double to=range ? jmax(cursor,*piano.rangeAnchor) : from+clip->getLoopLengthBeats().inBeats();
    const double grid=noteGrid.quantum(piano.pixels());
    const bool selectedNotes=focus==notes && !piano.selection.isEmpty();
    auto& undo=edit->getUndoManager(); bool changed=false;
    const auto notes=seq.getNotes();
    for(auto* n:notes){
        const double start=n->getStartBeat().inBeats(),length=n->getLengthBeats().inBeats();
        if(range && (start<from || start+length>to))continue;
        if(!range && selectedNotes && !piano.selection.contains(n->state))continue;
        if(!range && !selectedNotes && clip->isLooping() && (start<from || start>=to))continue;
        auto result=quantization.apply(start,length,grid);
        if(std::abs(result.first-start)<1.e-10 && std::abs(result.second-length)<1.e-10)continue;
        if(!changed){transaction("Cuantizar notas");changed=true;}
        n->setStartAndLength(BP(result.first),BD(result.second),&undo);
    }
    if(changed){piano.pauseFollowForEdit();piano.repaint();timeline.repaint();}
}
void Main::quantizeSettings(){AlertWindow dialog("Cuantizacion MIDI",String::fromUTF8("Cuantiza las notas del tramo o la selección. Sin selección, se aplica al bucle activo o al clip."),AlertWindow::NoIcon);StringArray values{"Rejilla actual"};auto sizes=GridSettings::sizes();for(auto s:sizes){values.add(GridSettings::name(s));values.add(GridSettings::name(s)+" T");}dialog.addComboBox("grid",values);int index=1;if(!quantization.currentGrid)for(int i=0;i<sizes.size();i++){if(std::abs(quantization.step-sizes[i])<1e-10)index=2+i*2;else if(std::abs(quantization.step-sizes[i]*2/3)<1e-10)index=3+i*2;}dialog.getComboBoxComponent("grid")->setSelectedId(index);dialog.addComboBox("start",{"Inicio: si","Inicio: no"});dialog.getComboBoxComponent("start")->setSelectedId(quantization.starts?1:2);dialog.addComboBox("end",{"Final: no","Final: si"});dialog.getComboBoxComponent("end")->setSelectedId(quantization.ends?2:1);dialog.addTextEditor("amount",String(quantization.amount*100,0),"Cantidad %");dialog.addTextEditor("swing",String(quantization.swing*100,0),"Swing % (100 = tresillo)");dialog.addButton("Aplicar",1,KeyPress(KeyPress::returnKey));dialog.addButton("Cancelar",0,KeyPress(KeyPress::escapeKey));if(dialog.runModalLoop()!=1)return;int n=dialog.getComboBoxComponent("grid")->getSelectedId();quantization.currentGrid=n==1;if(n>1)quantization.step=sizes[(n-2)/2]*((n-2)%2?2.0/3:1.0);quantization.starts=dialog.getComboBoxComponent("start")->getSelectedId()==1;quantization.ends=dialog.getComboBoxComponent("end")->getSelectedId()==2;quantization.amount=jlimit(0.,1.,dialog.getTextEditorContents("amount").getDoubleValue()/100);quantization.swing=soundcraft::unit(dialog.getTextEditorContents("swing").getDoubleValue()/100.);saveUI();quantizeNotes();}
void Main::trackMenu(int index){if(index<0){selectMaster();PopupMenu m;m.addItem(1,"Mostrar cadena del Master");m.addItem(2,"Abrir efecto seleccionado",currentPlugins().size()>0);m.addItem(3,"Automatizacion del Master...");int n=pvlseui::showMenu(m);if(n==1){detailMidi=false;showDetail=true;resized();}if(n==2)openDevice();if(n==3)automationMenu(-1);return;}auto all=tracksList();if(!isPositiveAndBelow(index,all.size()))return;if(!selectedTracks.contains(all[index]->itemID))selectHeader(index,ModifierKeys());else{selectTrack(index);focus=tracks;selected.clear();}PopupMenu m;m.addItem(2,"Duplicar pistas   Ctrl+D");m.addItem(3,"Eliminar pistas   Supr");m.addSeparator();m.addItem(4,"Agrupar en bus   Ctrl+G");m.addItem(5,"Desagrupar   Ctrl+Shift+G",bool(track()->state["pvlseGroupBus"]));m.addItem(6,"Plegar / desplegar grupo   U",bool(track()->state["pvlseBus"]));const auto menuTrackID=all[index]->itemID;if(bool(all[index]->state["pvlseGroupBus"]))m.addItem(29,String::fromUTF8("−6 dB total"));m.addItem(7,"Mover arriba");m.addItem(8,"Mover abajo");m.addSeparator();m.addItem(9,"Activar pista   0",true,!track()->isMuted(false));m.addItem(10,"Solo   S",true,track()->isSolo(false));m.addItem(11,"Armar para grabar   C",!isFrozen(track()),bool(track()->state["pvlseArmed"]));m.addItem(12,"Entrada de audio / MIDI...");m.addItem(28,"Grabar salida en nueva pista de audio",!edit->getTransport().isRecording());m.addItem(13,"Salida de audio...");m.addItem(14,"Envios...");m.addItem(15,"Abrir instrumento / efectos");PopupMenu plugins;for(int i=0;i<currentPlugins().size();i++)plugins.addItem(200+i,currentPlugins()[i]->getName());m.addSubMenu("Dispositivos del canal",plugins);PopupMenu colours;StringArray names{"Lima","Azul","Naranja","Violeta","Rojo","Turquesa"};for(int i=0;i<names.size();i++)colours.addItem(300+i,names[i]);m.addSubMenu("Color de pista",colours);m.addSeparator();m.addItem(16,"Insertar pista de audio   Ctrl+T");m.addItem(17,"Insertar pista MIDI   Ctrl+Shift+T");m.addItem(18,"Insertar retorno   Ctrl+Alt+T");m.addItem(19,"Carriles y automatizacion...");m.addSeparator();m.addItem(20,isFrozen(track())?"Descongelar   Ctrl+Alt+Shift+F":"Congelar   Ctrl+Alt+Shift+F");m.addItem(21,"Flatten / convertir a audio",isFrozen(track()));m.addItem(22,"Bounce a pista nueva   Ctrl+B");m.addItem(27,"Volcar pista a audio (misma pista)",!edit->getTransport().isRecording());m.addSeparator();m.addItem(23,"Mostrar / ocultar tomas   Ctrl+Alt+U",true,bool(track()->state["pvlseShowTakes"]));m.addItem(24,"Guardar clips del canal como tomas",!isFrozen(track()));m.addItem(25,"Nuevo carril de toma   Shift+Alt+T",!isFrozen(track()));m.addItem(26,"Ajustes de grabacion...");int n=pvlseui::showMenu(m);if(n==29){matchGroupToMaster(menuTrackID);return;}if(n==2)duplicateTracks();if(n==3)deleteTracks();if(n==4)createBus(true);if(n==5)ungroup();if(n==6){transaction();track()->state.setProperty("pvlseCollapsed",!bool(track()->state["pvlseCollapsed"]),&edit->getUndoManager());}if(n==7)moveSelectedTracks(jmax(-1,index-2));if(n==8)moveSelectedTracks(jmin(all.size()-1,index+1));if(n==9){transaction();bool mute=!track()->isMuted(false);for(auto* t:selectedTrackObjects())t->setMute(mute);}if(n==10){transaction();bool solo=!track()->isSolo(false);for(auto* t:selectedTrackObjects())t->setSolo(solo);}if(n==11)arm();if(n==12)chooseInput();if(n==28&&track())newPrintTrack(*track());if(n==13)channelOutputMenu();if(n==14)sendMenu();if(n==15)openInstrument();if(n==16)addTrack(false);if(n==17)addTrack(true);if(n==18)createReturn();if(n==19)automationMenu(index);if(n==20)freezeSelected();if(n==21&&track())flattenTrack(*track());if(n==22&&track())bounceTrack(*track());if(n==23)toggleTakes();if(n==24)captureTrackTakes();if(n==25)addTakeLane();if(n==26)recordSettings();if(n==27&&track())bounceTrackInPlace(*track());if(n>=200&&n<300){detailMidi=false;showDetail=true;chain.setSelectedItemIndex(n-200);openDevice();resized();}if(n>=300&&n<306){Colour colours[]{palette::accent,Colour(0xff7ebcdd),palette::orange,Colour(0xffb59be5),Colour(0xffe67285),Colour(0xff71c9bc)};transaction();for(auto* t:selectedTrackObjects())t->setColour(colours[n-300]);}timeline.repaint();}
void Main::clipMenu(){PopupMenu m;bool any=!selected.isEmpty();m.addItem(1,"Cortar   Ctrl+X",any);m.addItem(2,"Copiar   Ctrl+C",any);m.addItem(3,"Pegar   Ctrl+V",!clipboard.isEmpty());m.addItem(4,"Duplicar   Ctrl+D",any);m.addItem(5,"Dividir   Ctrl+E",any);m.addItem(6,"Consolidar   Ctrl+J",any);m.addItem(7,"Renombrar   Ctrl+R",any);m.addItem(8,"Eliminar tramo / clip   Supr o Retroceso",any);m.addItem(9,"Activar / desactivar   0",any);m.addItem(10,"Crear clip MIDI   Ctrl+Shift+M",track()!=nullptr);m.addItem(11,"Loop de seleccion   Ctrl+L");bool audio=any&&dynamic_cast<te::WaveAudioClip*>(selected[0].get());m.addItem(23,voiceEnglish()?"Extract vocals":"Extraer vocal",audio);m.addItem(24,voiceEnglish()?"Separate stems":"Separar stems",audio);m.addItem(12,"Ajustar sample al tempo...",audio);m.addItem(13,"Cargar sample en instrumento nuevo",audio);m.addItem(14,"Opciones de importacion...");m.addItem(15,"Procesar audio...",audio);m.addItem(16,"Reverse",audio,audio&&audioClip()->getIsReversed());m.addItem(17,"Editor de clip",any);m.addItem(18,"Crear crossfade entre clips",audio&&selected.size()==2);m.addItem(19,"Editar tiempo en todas las pistas...");m.addItem(20,"Marcadores Warp...",audio);m.addItem(21,"Zoom a la seleccion   Z",any||(selectionIsRange&&selB>selA));m.addItem(22,"Volver al zoom anterior   X");m.addSeparator();arrangementGrid.addMenu(m);int n=pvlseui::showMenu(m);if(arrangementGrid.apply(n)){saveUI();timeline.repaint();return;}if(n==1){copy();erase();}if(n==2)copy();if(n==3)paste();if(n==4)duplicate();if(n==5)split();if(n==6)consolidate();if(n==7)rename();if(n==8)erase();if(n==9&&clipsEditable()){transaction();for(auto c:selected)c->setMuted(!c->isMuted());}if(n==10)createMidi(selA,selB>selA?selB:selA+4);if(n==11)setLoop();if((n==23||n==24)&&audio)openStems({},audioClip(),nullptr,0,n==23);if(n==12&&audio){AlertWindow dialog("Tempo del sample","Indica el BPM original. El ajuste conserva el tono mediante SoundTouch.",AlertWindow::NoIcon);dialog.addTextEditor("bpm",String(bpm(),2),"BPM original");dialog.addButton("Aplicar",1,KeyPress(KeyPress::returnKey));dialog.addButton("Cancelar",0,KeyPress(KeyPress::escapeKey));if(dialog.runModalLoop()==1){transaction();for(auto c:selected)if(auto* wave=dynamic_cast<te::WaveAudioClip*>(c.get()))stretchClip(*wave,dialog.getTextEditorContents("bpm").getDoubleValue());}}if(n==13&&audio)loadSampleInstrument(dynamic_cast<te::WaveAudioClip*>(selected[0].get())->getAudioFile().getFile());if(n==14)importOptions();if(n==15)audioToolsMenu();if(n==16&&clipsEditable()){transaction();for(auto c:selected)if(auto* wave=dynamic_cast<te::WaveAudioClip*>(c.get()))wave->setIsReversed(!wave->getIsReversed());refreshEditing();}if(n==17){detailMidi=true;showDetail=true;refreshEditing();}if(n==18)crossfadeSelection();if(n==19)timeMenu();if(n==20)openWarp();if(n==21)zoomSelection();if(n==22)zoomBack();timeline.repaint();}
void Main::pianoMenu(){PopupMenu m;m.addItem(1,"Cortar   Ctrl+X",!piano.selection.isEmpty());m.addItem(2,"Copiar   Ctrl+C",!piano.selection.isEmpty());m.addItem(3,"Pegar   Ctrl+V",!clipboardDevices&&!clipboardTracks&&!clipboard.isEmpty()&&clipboard[0].hasType(te::IDs::NOTE));m.addItem(4,"Duplicar   Ctrl+D",!piano.selection.isEmpty());m.addItem(5,"Eliminar notas   Supr o Retroceso",!piano.selection.isEmpty());m.addItem(6,"Seleccionar todas   Ctrl+A",midiClip()!=nullptr);m.addItem(7,"Cuantizar   Ctrl+U",midiClip()!=nullptr);m.addItem(8,"Ajustes de cuantizacion   Ctrl+Shift+U",midiClip()!=nullptr);m.addItem(9,"Dividir por rejilla   Ctrl+E",!piano.selection.isEmpty());m.addItem(10,"Unir notas del mismo tono   Ctrl+J",!piano.selection.isEmpty());m.addItem(11,"Humanizar, legato y mas...",midiClip()!=nullptr);m.addItem(12,"Escalas, Fold, acordes y arpegios...");PopupMenu time;
 double first=0,last=0;
 const bool hasTime=midiClip()&&piano.timeSelection(*midiClip(),first,last);
 time.addItem(41,"Insertar silencio   Ctrl+I",hasTime);
 time.addItem(42,String::fromUTF8("Copiar tiempo   Ctrl+Mayús+C"),hasTime);
 time.addItem(43,String::fromUTF8("Cortar tiempo   Ctrl+Mayús+X"),hasTime);
 time.addItem(44,String::fromUTF8("Pegar tiempo   Ctrl+Mayús+V"),piano.timeBuffer.duration>0);
 time.addItem(45,String::fromUTF8("Duplicar tiempo   Ctrl+Mayús+D"),hasTime);
 time.addItem(46,String::fromUTF8("Eliminar tiempo   Ctrl+Mayús+Supr"),hasTime);
 m.addSubMenu("Tiempo del clip",time);
 noteGrid.addMenu(m);int n=pvlseui::showMenu(m);if(n>=41&&n<=46){piano.editClipTime(static_cast<Piano::TimeAction>(n-40));return;}if(noteGrid.apply(n)){saveUI();piano.repaint();return;}if(n==1){copy();erase();}if(n==2)copy();if(n==3)paste();if(n==4)duplicate();if(n==5)erase();if(n==6&&midiClip()){piano.selection.clear();for(auto* note:midiClip()->getSequence().getNotes())piano.selection.add(note->state);}if(n==7)quantizeNotes();if(n==8)quantizeSettings();if(n==9)split();if(n==10)consolidate();if(n==11)advancedMidiTools();if(n==12)piano.scaleMenu();piano.repaint();}
void Main::importOptions(){PopupMenu m;m.addItem(1,"Cuantizar al importar: posicion y transitorios de loops",true,quantizeImport);m.addItem(2,"Adaptar loops automaticamente al tempo",true,warpLoops);m.addItem(3,"Ajustes de cuantizacion MIDI...");int n=pvlseui::showMenu(m);if(n==1)quantizeImport=!quantizeImport;if(n==2)warpLoops=!warpLoops;if(n==3)quantizeSettings();saveUI();}
var Main::itemDescription(const Browser::Item& item)const{auto* o=new DynamicObject;o->setProperty("kind","browser");o->setProperty("name",item.name);o->setProperty("type",item.type);o->setProperty("synth",item.synth);o->setProperty("patch",item.patch);o->setProperty("file",item.asset.getFullPathName());if(item.type=="vst")o->setProperty("plugin",item.description.createXml()->toString());return var(o);}
void Main::handleDrop(const var& description,bool newTrack,double beat,bool toMaster){if(description.isString()){auto text=description.toString();if(text=="library:RIGHT"&&rightLibrary)dropSurfaceFiles(rightLibrary->selectedFiles(),newTrack,beat,toMaster);return;}auto* o=description.getDynamicObject();if(!o||o->getProperty("kind").toString()!="browser")return;Browser::Item item;item.name=o->getProperty("name");item.type=o->getProperty("type");item.synth=bool(o->getProperty("synth"));if(o->hasProperty("patch"))item.patch=int(o->getProperty("patch"));auto file=o->getProperty("file").toString();if(file.isNotEmpty())item.asset=File(file);if(auto xml=parseXML(o->getProperty("plugin").toString()))item.description.loadFromXml(*xml);if(item.type.startsWith("file:")){dropSurfaceFiles({item.asset.getFullPathName()},newTrack,beat,toMaster);return;}if(toMaster){selectMaster();addDevice(item);return;}if(newTrack){addTrack(item.synth||midiKind(item.type));track()->setName(item.name);marker=quantizeImport?arrangementGrid.quantize(beat,pxBeat):beat;}addDevice(item,!newTrack);}
void Main::dropSurfaceFiles(const StringArray& paths,bool newTrack,double beat,bool master){
    if(newTrack&&!master){dropFilesNew(paths,beat);return;}
    if(master&&!masterSelected)selectMaster();
    const int row=trackIndex;
    const bool audioBus=master||(track()&&track()->state.hasProperty("pvlseReturn"));
    bool firstMedia=true;
    for(const auto& path:paths){
        File file(path);auto kind=Discovery::kindFor(file);
        if(kind=="rack"||kind=="device"){importRack(file,row,true);continue;}
        if(kind=="audio"||kind=="midi"){
            if(audioBus){setStatus("Suelta el clip en una pista del arreglo");continue;}
            if(firstMedia){importFiles({path},row,beat);firstMedia=false;}
            else dropFilesNew({path},beat);
            continue;
        }
        if(kind=="vst3"){
            auto type=engine.getPluginManager().knownPluginList.getTypeForFile(path);
            if(type){if(master)selectMaster();else selectTrack(row);addDevice({type->name,"vst",*type,type->isInstrument},!master);continue;}
        }
        dropFilesNew({path},beat);
    }
}
void Main::dropFilesNew(const StringArray& files,double beat){double start=importBeat(beat);Array<File> folders;int loaded=0;for(auto path:files){File file(path);if(file.isDirectory()&&!file.hasFileExtension("vst3")){folders.add(file);continue;}auto kind=Discovery::kindFor(file);if(kind=="rack"||kind=="device"){String error;auto xml=RackEngine::readADG(file,error);RackEngine parsed;if(!parsed.load(xml,file.getParentDirectory())){setStatus("Preset no compatible: "+file.getFileName());continue;}addTrack(parsed.synth||parsed.midiEffect);track()->setName(file.getFileNameWithoutExtension());importRack(file,trackIndex);++loaded;}else if(kind=="audio"||kind=="midi"){if(kind=="audio"&&!te::AudioFile(engine,file).isValid()){setStatus("Audio no compatible: "+file.getFileName());continue;}if(kind=="midi"){FileInputStream in(file);MidiFile mf;if(!mf.readFrom(in)){setStatus("MIDI no valido: "+file.getFileName());continue;}}addTrack(kind=="midi");track()->setName(file.getFileNameWithoutExtension());importFiles({path},trackIndex,start);++loaded;}else if(kind=="vst3"){auto type=engine.getPluginManager().knownPluginList.getTypeForFile(path);if(type){Browser::Item item{type->name,"vst",*type,type->isInstrument};addTrack(item.synth);track()->setName(item.name);addDevice(item);++loaded;}else{discovery->addFolder(file.getParentDirectory());discovery->start();setStatus("VST3 enviado a deteccion. Aparecera en Plugins VST3 si es compatible.");}}else setStatus("Formato detectado sin importador: "+file.getFileName());}if(!folders.isEmpty()&&rightLibrary){showRightLibrary=true;resized();rightLibrary->pinFolders(folders);}if(loaded)setStatus(String(loaded)+" recursos cargados en pistas nuevas");timeline.repaint();}
void Main::loadSampleInstrument(const File& file)
{
    te::AudioFile audio(engine, file);
    if (!audio.isValid()) return;
    auto name = file.getFileNameWithoutExtension();
    auto media = project.getParentDirectory().getChildFile(project.getFileNameWithoutExtension() + "_Media");
    if (!media.createDirectory()) { setStatus("No se pudo crear la carpeta de samples"); return; }
    double duration = audio.getLength();
    auto copy = media.getNonexistentChildFile(name, file.getFileExtension());
    if (!file.copyFileTo(copy)) { setStatus("No se pudo recoger el sample"); return; }
    sampletempo::Analysis analysis;
    auto playable=prepareSample(file,copy,bpm(),analysis);
    if (duration > 8. && audio.getNumChannels() <= 2)
    {
        setStatus("Preparando Sampler: " + name);
        sampleLoads.start(playable, {}, {0., duration}, {}, [this, name, tempo=analysis.bpm](SamplerPreloader::Audio& prepared)
        {
            if (prepared.error.isNotEmpty()) { setStatus(prepared.error); return; }
            installSampler(prepared.file, name, prepared.frames / prepared.sampleRate, &prepared,tempo);
        });
        return;
    }
    installSampler(playable, name, duration, nullptr,analysis.bpm);
}

void Main::installSampler(const File& file, const String& name, double duration, SamplerPreloader::Audio* prepared,double tempo)
{
    transaction();
    auto p = edit->getPluginCache().createNewPlugin(te::SamplerPlugin::xmlTypeName, {});
    auto* sampler = dynamic_cast<te::SamplerPlugin*>(p.get());
    if (!sampler) return;
    auto error = sampler->addSound(file.getFullPathName(), name, 0., duration, 0.);
    if (error.isNotEmpty()) { setStatus(error); return; }
    sampler->state.getChildWithName(te::IDs::SOUND).setProperty("pvlseLoopTempo",tempo,&edit->getUndoManager());
    sampler->setSoundParams(0, 60, 0, 127);
    if (prepared) sampler->applyPreparedSample(file, prepared->startFrame, prepared->frames, prepared->pcm);
    addTrack(true);
    track()->setName(name + " / Sampler");
    track()->pluginList.insertPlugin(p, 0, nullptr);
    refreshChain();
    chain.setSelectedItemIndex(0, sendNotificationSync);
    detailMidi = false;
    showDetail = true;
    resized();
    setStatus("Sampler creado: nota raiz C3 / MIDI 60");
}
bool Main::stretchClip(te::WaveAudioClip& clip,double sourceBpm){
    if(isFrozen(dynamic_cast<te::AudioTrack*>(clip.getTrack())) || !std::isfinite(sourceBpm) || sourceBpm<20 || sourceBpm>999)return false;
    auto af=clip.getAudioFile();
    double lengthBeats=af.getLength()*sourceBpm/60.;
    const double exact=std::round(lengthBeats*2.)/2.;
    if(exact>0 && std::abs(lengthBeats-exact)*60./sourceBpm < 1./16000.)lengthBeats=exact;
    auto& info=clip.getLoopInfo();
    info.setInMarker(0);info.setOutMarker(-1);info.setNumerator(4);info.setDenominator(4);info.setNumBeats(lengthBeats);
    clip.setSyncType(te::Clip::syncBarsBeats);clip.setUsesProxy(false);
    clip.setTimeStretchMode(te::TimeStretcher::soundtouchBetter);clip.setAutoTempo(true);
    // Tracktion moves the source offset when preserveSync is false. Changing
    // tempo must resize the right edge without skipping the first attack.
    clip.setEnd(TP(seconds(beats(clip.getPosition().getStart())+lengthBeats)),true);
    return true;
}
bool Main::browserMatches(const Browser::Item& item)const{
 if(item.type.startsWith("file:"))return false;
 const auto section=browserSection.getSelectedId();
 if(section==1)return browser.favourite(item);
 if(item.type=="vst")return section==5;
 if(midiKind(item.type))return section==4;
 return section==(item.synth?2:3);
}
void Main::pasteTracks(){if(trackClipboard.isEmpty())return;transaction();std::map<String,te::AudioTrack*> copies;Array<te::AudioTrack*> added;std::map<int,int> returns;for(auto original:trackClipboard){auto state=cloned(original);state.removeProperty("pvlseClipboardID",nullptr);state.removeProperty("pvlseClipboardOutput",nullptr);auto created=edit->insertTrack(state.hasProperty("pvlseReturn")?te::TrackInsertPoint::getEndOfTracks(*edit):lastRegularTrack(),state,nullptr);auto* audio=dynamic_cast<te::AudioTrack*>(raw(created));if(!audio)continue;audio->setName(audio->getName()+" copia");audio->state.setProperty("pvlseArmed",false,&edit->getUndoManager());copies[original["pvlseClipboardID"].toString()]=audio;added.add(audio);if(audio->state.hasProperty("pvlseReturn")){int old=int(audio->state["pvlseReturn"]),bus=0;for(;;bus++){bool used=false;for(auto* t:tracksList())if(t->state.hasProperty("pvlseReturn")&&int(t->state["pvlseReturn"])==bus)used=true;if(!used)break;}returns[old]=bus;audio->state.setProperty("pvlseReturn",bus,&edit->getUndoManager());for(auto p:audio->pluginList)if(auto* ret=dynamic_cast<te::AuxReturnPlugin*>(p))ret->busNumber=bus;edit->setAuxBusName(bus,audio->getName());}}for(auto original:trackClipboard){auto id=original["pvlseClipboardID"].toString();if(!copies.count(id))continue;auto* copy=copies[id];auto parent=original["pvlseGroup"].toString();if(copies.count(parent))copy->state.setProperty("pvlseGroup",copies[parent]->itemID.toString(),&edit->getUndoManager());auto output=original["pvlseClipboardOutput"].toString();te::AudioTrack* destination=nullptr;if(copies.count(output))destination=copies[output];else for(auto* t:tracksList())if(t->itemID.toString()==output)destination=t;routeTrack(copy,destination);for(auto p:copy->pluginList)if(auto* send=dynamic_cast<te::AuxSendPlugin*>(p))if(returns.count(send->getBusNumber()))send->busNumber=returns[send->getBusNumber()];}if(!added.isEmpty()){selected.clear();selectTrack(tracksList().indexOf(added[0]));selectedTracks.clear();for(auto* t:added)selectedTracks.add(t->itemID);focus=tracks;}timeline.repaint();}

int Main::trackBaseHeight(int index)const {
 if(paintLayout&&isPositiveAndBelow(index,paintLayout->baseHeight.size()))return paintLayout->baseHeight[index];
 auto all=tracksList();if(!isPositiveAndBelow(index,all.size()))return rowHeight;return rowFolded(*all[index])?foldedHeight:jlimit(36,900,int(all[index]->state.getProperty("pvlseHeight",defaultLaneHeight())));
}
void Main::setTrackBaseHeight(int index,int height){
 auto all=tracksList();if(!isPositiveAndBelow(index,all.size()))return;
 if(rowFolded(*all[index]))all[index]->state.setProperty("pvlseRowFolded",false,&edit->getUndoManager());
 all[index]->state.setProperty("pvlseHeight",jlimit(36,900,height),&edit->getUndoManager());timeline.repaint();
}
String Main::trackBadge(int index)const{
 auto all=tracksList();if(!isPositiveAndBelow(index,all.size()))return{};auto* t=all[index];
 if(t->state.hasProperty("pvlseReturn"))return channelui::letter(int(t->state["pvlseReturn"]));
 if(bool(t->state["pvlseBus"])&&!bool(t->state["pvlseGroupBus"])){
  int n=0;for(int i=0;i<index;++i)if(bool(all[i]->state["pvlseBus"])&&!bool(all[i]->state["pvlseGroupBus"]))++n;return channelui::letter(n);
 }int ordinal=0;for(int i=0;i<=index;++i)if(!all[i]->state.hasProperty("pvlseReturn"))++ordinal;return String(ordinal);
}
void Main::fitHeight(){
 transaction();auto all=tracksList();if(!heightBeforeFit.empty()){
  for(int i=0;i<all.size();++i){auto it=heightBeforeFit.find(all[i]->itemID.toString());if(it!=heightBeforeFit.end())setTrackBaseHeight(i,it->second);}heightBeforeFit.clear();
 }else{
  auto visible=visibleTracks();int extra=0;
  for(int n=visible.size();--n>=0;){int i=visible[n];extra+=trackHeight(i)-trackBaseHeight(i);if(rowFolded(*all[i])){extra+=foldedHeight;visible.remove(n);}}
  int h=jlimit(36,900,(trackAreaBottom()-barRulerHeight-extra)/jmax(1,visible.size()));
  for(int i:visible){heightBeforeFit[all[i]->itemID.toString()]=trackBaseHeight(i);setTrackBaseHeight(i,h);}scrollVertical(0);
 }timeline.repaint();
}
void Main::fitWidth(){
 if(widthBeforeFit>=0){leftBeat=widthBeforeFit;pxBeat=widthScaleBeforeFit;widthBeforeFit=-1;timeline.repaint();navigator.repaint();}
 else{widthBeforeFit=leftBeat;widthScaleBeforeFit=pxBeat;fit();}
}

double Main::importBeat(double beat)const {
    const double step=arrangementGrid.quantum(pxBeat);
    return jmax(0.,quantizeImport?std::round(beat/step)*step:beat);
}
File Main::prepareSample(const File& original,const File& media,double reference,sampletempo::Analysis& analysis,bool arrangementImport){
    if(!warpLoops)return media;
    analysis=sampletempo::analyse(engine,format,original,reference);
    const double grid=arrangementGrid.quantum(pxBeat);
    if(!quantizeImport || !analysis.bpm)return media;
    const bool drums=arrangementImport && analysis.hits.size()>=3 && analysis.frames>0 && analysis.rate>0
                    && analysis.frames/analysis.rate<=60 && reference>0
                    && std::abs(analysis.bpm/reference-1.)<=.15;
    if(sampletempo::anchors(analysis,grid).empty() && (!drums || std::abs(analysis.bpm-reference)<.01))return media;
    const double target=drums ? reference : analysis.bpm;
    auto folder=project.getParentDirectory().getChildFile(project.getFileNameWithoutExtension()+"_Media");
    if(folder.createDirectory().failed())return media;
    auto output=folder.getNonexistentChildFile(original.getFileNameWithoutExtension()+"_Q",".wav");
    if(sampletempo::render(media,output,analysis,grid,target,[]{return false;})){
        analysis.renderedBpm=target;
        return output;
    }
    return media;
}
