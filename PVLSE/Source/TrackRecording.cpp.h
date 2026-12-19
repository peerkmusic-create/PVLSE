// Track outputs are sampled after the channel chain, fader and mute. The audio
// callback writes through Tracktion's normal recorder, including punch and takes.
bool Main::canPrint(te::AudioTrack& source, te::AudioTrack& dest)
{
    if (bool(dest.state["pvlseMidi"]) || isFrozen(&dest)) return false;
    Array<te::AudioTrack*> pending{&dest}, visited;
    const auto tracks = tracksList();
    auto* context = edit->getCurrentPlaybackContext();
    while (!pending.isEmpty()) {
        auto* t = pending.removeAndReturn(pending.size()-1);
        if (t == &source) return false;
        if (visited.contains(t)) continue;
        visited.add(t);
        if (auto* output=t->getOutput().getDestinationTrack()) pending.add(output);
        auto* input = context ? context->getInputFor(&t->getWaveInputDevice()) : nullptr;
        const auto targets = input ? input->getTargets() : Array<te::EditItemID>();
        for (auto* candidate : tracks) {
            if (targets.contains(candidate->itemID)
                || (candidate->state.hasProperty("pvlseReturn") && t->getAuxSendPlugin(int(candidate->state["pvlseReturn"]))))
                pending.add(candidate);
        }
    }
    return true;
}

bool Main::assignRecordingInput(te::AudioTrack& dest, te::InputDevice& device, bool internal)
{
    if (edit->getTransport().isRecording() || isFrozen(&dest)) return false;
    auto& undo = edit->getUndoManager();
    edit->getTransport().ensureContextAllocated();
    auto* context = edit->getCurrentPlaybackContext();
    if (!context) return false;
    Array<te::InputDevice*> previous;
    for (auto* input : edit->getAllInputDevices())
        if (&input->getInputDevice()!=&device && input->getTargets().contains(dest.itemID))
            previous.add(&input->getInputDevice());

    bool assigned = false;
    if (auto* current=context->getInputFor(&device))
        assigned=current->getTargets().contains(dest.itemID);
    if (internal) {
        auto* source=dynamic_cast<te::AudioTrack*>(te::findTrackForID(*edit,te::EditItemID::fromString(device.getName())));
        if (!source || !canPrint(*source,dest)) return false;
        auto state=edit->getEditInputDevices().getInstanceStateForInputDevice(device);
        state.setProperty("pvlsePrint",true,&undo);
    }
    auto* input=context->getInputFor(&device);
    if (!input) return false;
    if (!assigned) {
        auto result=input->setTarget(dest.itemID,false,&undo,0);
        if (!result || !*result) return false;
    }
    if (internal)
        static_cast<te::WaveInputDevice&>(device).setOutputFormat(WavAudioFormat().getFormatName());
    input->setRecordingEnabled(dest.itemID,true);
    for (auto* old : previous)
        if (auto* instance=context->getInputFor(old)) instance->removeTarget(dest.itemID,&undo);
    dest.state.setProperty("pvlseArmed",true,&undo);
    timeline.repaint();
    return true;
}

void Main::chooseInput()
{
    auto* dest=track();
    if (!dest || isFrozen(dest)) return;
    if (edit->getTransport().isRecording()) {setStatus(String::fromUTF8("Detén la grabación antes de cambiar la entrada"));return;}
    configureInputs();
    PopupMenu menu, hardware, internal;
    struct Option {te::InputDevice* device;bool internal;String name;};
    std::vector<Option> options;
    auto append=[&](PopupMenu& submenu,te::InputDevice& device,bool print,String name){
        options.push_back({&device,print,name});
        auto* instance=edit->getCurrentPlaybackContext()->getInputFor(&device);
        bool assigned=instance && instance->getTargets().contains(dest->itemID);
        submenu.addItem(int(options.size()),name,true,assigned);
    };
    for (auto* in : edit->getAllInputDevices()) {
        auto& device=in->getInputDevice();
        if (!device.isTrackDevice()) append(hardware,device,false,device.getName());
    }
    auto all=tracksList();
    for (int i=0;i<all.size();++i)
        if (canPrint(*all[i],*dest))
            append(internal,all[i]->getWaveInputDevice(),true,trackBadge(i)+"   "+all[i]->getName());
    if (internal.getNumItems()) menu.addSubMenu("Audio de otra pista",internal);
    if (hardware.getNumItems()) menu.addSubMenu("Entradas de audio / MIDI",hardware);
    if (!menu.getNumItems()) {setStatus("No hay entradas disponibles para esta pista");return;}
    const int choice=pvlseui::showMenu(menu);
    if (choice<=0 || choice>int(options.size())) return;
    auto selected=options[size_t(choice-1)];
    transaction(String::fromUTF8("Asignar entrada de grabación"));
    if (assignRecordingInput(*dest,*selected.device,selected.internal))
        setStatus("Entrada de "+dest->getName()+"  /  "+selected.name+String::fromUTF8("   ·   REC armado"));
    else setStatus(String::fromUTF8("No se pudo asignar la entrada de grabación"));
}

void Main::arm()
{
    auto* dest=track();
    if (!dest) return;
    if (isFrozen(dest)) {setStatus("Descongela la pista antes de grabar");return;}
    bool on=!bool(dest->state["pvlseArmed"]), found=false;
    for (auto* input : edit->getAllInputDevices())
        if (input->getTargets().contains(dest->itemID)) {
            input->setRecordingEnabled(dest->itemID,on);
            found=true;
        }
    if (!found && on) {chooseInput();return;}
    dest->state.setProperty("pvlseArmed",on,&edit->getUndoManager());
    timeline.repaint();
}

te::AudioTrack* Main::newPrintTrack(te::AudioTrack& source)
{
    if (edit->getTransport().isRecording()) return nullptr;
    transaction("Grabar salida en nueva pista de audio");
    auto place=source.state.hasProperty("pvlseReturn") ? lastRegularTrack() : te::TrackInsertPoint(source.getParentTrack(),&source);
    auto dest=edit->insertNewAudioTrack(place,nullptr);
    if (!dest) return nullptr;
    dest->setName(source.getName()+" - REC");
    dest->setColour(source.getColour());
    dest->state.setProperty("pvlseMidi",false,&edit->getUndoManager());
    dest->getVolumePlugin()->setVolumeDb(0);
    if (!assignRecordingInput(*dest,source.getWaveInputDevice(),true)) {
        edit->deleteTrack(dest.get());
        setStatus(String::fromUTF8("No se pudo preparar la grabación de la pista"));
        return nullptr;
    }
    selected.clear();selectedTracks.clear();selectedTracks.add(dest->itemID);
    selectTrack(tracksList().indexOf(dest.get()));focus=tracks;
    resized();updateScrollRanges();timeline.repaint();
    setStatus(dest->getName()+" armada. Pulsa REC en el transporte para grabar.");
    return dest.get();
}
