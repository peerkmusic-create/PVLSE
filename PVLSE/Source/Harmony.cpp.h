bool Piano::setting(const char* name)const{auto* clip=app.midiClip();if(clip&&!app.flLayout&&String(name)=="pvlseHideScaleHighlight"&&!clip->state.hasProperty(name))return true;return clip&&bool(clip->state[name]);}
int Piano::scaleKey()const{auto* clip=app.midiClip();return clip?jlimit(0,11,int(clip->state["pvlseScaleKey"])):0;}
int Piano::scaleType()const{auto* clip=app.midiClip();return clip?jlimit(0,music_tables::scaleCount-1,int(clip->state.getProperty("pvlseScaleType",1))):1;}
void Piano::setSetting(const char* key,var value){if(auto* clip=app.midiClip()){if(String(key)=="pvlseScaleKey"&&!setting("pvGuideOnly")){transposeToKey(int(value));return;}app.transaction();clip->state.setProperty(key,value,&app.edit->getUndoManager());refreshKeySelector();updatePitches();app.repaint();app.timeline.repaint();if(app.livePiano)app.livePiano->repaint();repaint();}}
Array<int> Piano::candidatePitches() const {
    Array<int> choices;
    const bool fold=setting("pvlseFold"), scale=setting("pvlseScaleOnly");
    bool used[128]={}, hasNotes=false;
    if(fold||scale) for(const auto& item:app.selected) if(auto* clip=dynamic_cast<te::MidiClip*>(item.get()))
        for(auto* note:clip->getSequence().getNotes()){used[note->getNoteNumber()]=true;hasNotes=true;}
    const int key=scaleKey(), mode=scaleType();
    for(int n=0;n<128;++n)
        if((!fold||!hasNotes||used[n])&&(!scale||used[n]||music_tables::inScale(n,key,mode)))choices.add(n);
    return choices;
}
void Piano::updatePitches(){
    if(active)return;
    if(!setting("pvlseFold")&&!setting("pvlseScaleOnly")){
        const int first=jlimit(0,128-rows,baseNote);
        if(pitches.size()!=rows||pitches.getFirst()!=first||pitches.getLast()!=first+rows-1){
            pitches.clearQuick();for(int n=first;n<first+rows;++n)pitches.add(n);
        }
        return;
    }
    const auto choices=candidatePitches();
    int first=int(std::lower_bound(choices.begin(),choices.end(),baseNote)-choices.begin());
    first=jlimit(0,jmax(0,choices.size()-rows),first);
    pitches.clearQuick();
    for(int i=first;i<jmin(first+rows,choices.size());++i)pitches.add(choices[i]);
}
int Piano::pitchAt(float y)const{if(pitches.isEmpty())return 60;return pitches[jlimit(0,pitches.size()-1,pitches.size()-1-int((y-51)/noteHeight()))];}
int Piano::pitchRow(int note)const{int index=pitches.indexOf(note);return index<0?-1000:pitches.size()-1-index;}
Piano::Piano(Main& owner) : app(owner) {
    setWantsKeyboardFocus(true);
    addAndMakeVisible(keySelector);
    addAndMakeVisible(scaleSelector);addAndMakeVisible(guideMode);
    for(int i=0;i<music_tables::scaleCount;++i)
        scaleSelector.addItem(String::fromUTF8(music_tables::scales[i].name),i+1);
    scaleSelector.setTooltip("Escala del clip MIDI");
    scaleSelector.onChange=[this]{
        if(app.clipsEditable()&&scaleSelector.getSelectedId()>0)setSetting("pvlseScaleType",scaleSelector.getSelectedId()-1);
        app.focus=Main::notes;grabKeyboardFocus();
    };
    guideMode.onClick=[this]{
        if(app.clipsEditable())setSetting("pvGuideOnly",!setting("pvGuideOnly"));
        app.focus=Main::notes;grabKeyboardFocus();
    };
    guideMode.setTooltip("Solo guía cambia el resaltado. Transportar mueve las notas al cambiar la tónica.");
    guideMode.setWantsKeyboardFocus(false);
    for (int n = 0; n < 12; ++n)
        keySelector.addItem(MidiMessage::getMidiNoteName(n, true, false, 3), n + 1);
    keySelector.setTextWhenNothingSelected("-");
    keySelector.setTooltip(String::fromUTF8("Transponer todas las notas del clip desde la tónica de la guía de escala"));
    keySelector.onChange = [this] { transposeToKey(keySelector.getSelectedId() - 1);app.focus=Main::notes;grabKeyboardFocus(); };
    addAndMakeVisible(previewButton);
    addAndMakeVisible(overview);
    addAndMakeVisible(laneButton);
    laneButton.setWantsKeyboardFocus(false);
    laneButton.setMouseClickGrabsKeyboardFocus(false);
    laneButton.setTooltip("Velocidad / Probabilidad");
    laneButton.onClick = [this] {
        setChanceLane(!chanceLane);
        velocityLaneFocused = true;
        app.focus = Main::notes;
        grabKeyboardFocus();
    };
    previewButton.setWantsKeyboardFocus(false);
    previewButton.setMouseClickGrabsKeyboardFocus(false);
    previewButton.setTooltip("Escuchar las notas con el instrumento del clip");
    previewButton.setToggleState(previewEnabled, dontSendNotification);
    previewButton.onClick = [this] { togglePreview(); };
}

void Piano::refreshKeySelector() {
    auto* clip = app.midiClip();
    keySelector.setSelectedId(clip ? scaleKey() + 1 : 0, dontSendNotification);
    keySelector.setEnabled(clip && !app.isFrozen(dynamic_cast<te::AudioTrack*>(clip->getTrack())));
    scaleSelector.setSelectedId(clip?scaleType()+1:0,dontSendNotification);
    scaleSelector.setEnabled(keySelector.isEnabled());guideMode.setEnabled(keySelector.isEnabled());
    guideMode.setButtonText(setting("pvGuideOnly")?"Solo guía":"Transportar");
}

void Piano::transposeToKey(int target) {
    auto* clip = app.midiClip();
    if (!clip || target < 0 || target > 11 || !app.clipsEditable()) { refreshKeySelector(); return; }
    if(setting("pvGuideOnly")){setSetting("pvlseScaleKey",target);return;}
    const int root = scaleKey();
    if (root == target) return;
    int minimum = -127, maximum = 127;
    const int takes = clip->getNumTakes(true);
    auto includePitch = [&](int note) {
        minimum = jmax(minimum, -note);
        maximum = jmin(maximum, 127 - note);
    };
    for (int i = 0; i < takes; ++i) {
        auto& take = *clip->getTakeSequence(i);
        for (auto* note : take.getNotes()) includePitch(note->getNoteNumber());
        for (auto* event : take.getControllerEvents())
            if (event->getType() == te::MidiControllerEvent::aftertouchType) includePitch(event->getMetadata());
    }
    const auto shift = clipTonality::targetPitch(root, target, 0, minimum, maximum);
    if (!shift) {
        app.setStatus("El cambio supera el rango MIDI del clip (0-127)");
        refreshKeySelector(); return;
    }
    stopAudition();
    app.transaction("Cambiar tonalidad del clip MIDI");
    auto& undo = app.edit->getUndoManager();
    for (int i = 0; i < takes; ++i) {
        auto& take = *clip->getTakeSequence(i);
        for (auto* note : take.getNotes())
            note->setNoteNumber(note->getNoteNumber() + int(*shift), &undo);
        for (auto* event : take.getControllerEvents())
            if (event->getType() == te::MidiControllerEvent::aftertouchType)
                event->setMetadata(event->getMetadata() + int(*shift), &undo);
    }
    clip->state.setProperty("pvlseScaleKey", target, &undo);
    baseNote=jlimit(0,128-rows,baseNote+int(*shift));
    refreshKeySelector(); updatePitches(); repaint(); app.timeline.repaint();app.repaint();if(app.livePiano)app.livePiano->repaint();
}

void Piano::setChanceLane(bool enabled) {
    chanceLane = enabled;
    pointerVelocity = -1;
    velocityDigits.clear();
    laneButton.setButtonText(enabled ? "PROB %" : "VEL");
    laneButton.setTooltip(enabled ? "Probabilidad. Cambiar a velocidad" : "Velocidad. Cambiar a probabilidad");
    repaint();
}

int Piano::laneValue(const te::MidiNote& note) const {
    return chanceLane ? jlimit(0, 100, int(note.state.getProperty("pvlseNoteChance", 100))) : note.getVelocity();
}

void Piano::setLaneValue(te::MidiNote& note, int value, UndoManager* undo) {
    if (chanceLane)
        note.state.setProperty("pvlseNoteChance", jlimit(0, 100, value), undo);
    else
        note.setVelocity(jlimit(0, 127, value), undo);
}

void Piano::setPreviewEnabled(bool enabled) {
    if (!enabled) stopAudition();
    previewEnabled = enabled;
    previewButton.setToggleState(enabled, dontSendNotification);
}

void Piano::togglePreview() {
    setPreviewEnabled(!previewEnabled);
    app.saveUI();
}

void Piano::stopAudition() {
    if (auditionTrack)
        for (auto pitch : soundingPitches)
            auditionTrack->injectLiveMidiMessage(MidiMessage::noteOff(auditionChannel, pitch), {});
    soundingPitches.clearQuick();
    auditionTrack = nullptr;
    auditionPitch = -1;
    auditionTicks = 0;
}

void Piano::startAuditionNote(te::MidiClip& clip, int pitch, int velocity) {
    if (!previewEnabled || !isPositiveAndBelow(pitch, 128) || velocity <= 0 ||
        !clip.getAudioTrack() || soundingPitches.contains(pitch))
        return;

    auditionTrack = clip.getAudioTrack();
    auditionChannel = clip.getMidiChannel().getChannelNumber();
    auditionPitch = pitch;
    soundingPitches.add(pitch);
    auditionTrack->injectLiveMidiMessage(
        MidiMessage::noteOn(auditionChannel, pitch, uint8(jmin(127, velocity))), {});
}

void Piano::audition(int pitch, int velocity) {
    stopAudition();
    if (auto* clip = app.midiClip())
        startAuditionNote(*clip, pitch, velocity);
}

void Piano::auditionSelection(te::MidiClip& clip, int durationTicks) {
    stopAudition();
    if (!previewEnabled) return;
    const auto& sequence = clip.getSequence().state;
    for (const auto& state : selection) {
        if (state.getParent() != sequence || !state.hasType(te::IDs::NOTE)) continue;
        te::MidiNote note(state);
        if (!note.isMute()) startAuditionNote(clip, note.getNoteNumber(), note.getVelocity());
        if (soundingPitches.size() == 128) break;
    }
    if (!soundingPitches.isEmpty()) auditionTicks = jmax(0, durationTicks);
}

void Piano::scaleMenu(){
    if(!app.midiClip())return;PopupMenu menu;menu.addItem(1,"Fold / notas utilizadas",true,setting("pvlseFold"));menu.addItem(2,"Mostrar notas de la escala",true,setting("pvlseScaleOnly"));menu.addItem(3,"Ajustar nuevas notas a la escala",true,setting("pvlseSnapScale"));menu.addItem(4,"Cuantizar tonos a la escala");
    PopupMenu keys;for(int n=0;n<12;++n)keys.addItem(100+n,MidiMessage::getMidiNoteName(n,true,false,3),true,n==scaleKey());menu.addSubMenu("Tonica",keys);
    PopupMenu scales;for(int n=0;n<music_tables::scaleCount;++n)scales.addItem(200+n,music_tables::scales[n].name,true,n==scaleType());menu.addSubMenu("Escala / Qtractor",scales);
    PopupMenu chords;for(int n=0;n<music_tables::chordCount;++n)chords.addItem(500+n,String(n+1)+" / "+music_tables::chords[n].name);menu.addSubMenu("Generar acorde / LMMS",chords);
    menu.addItem(5,"Arpegiar seleccion...");menu.addItem(6,"Invertir seleccion en el tiempo");menu.addSeparator();menu.addItem(7,"Bloquear altura al dibujar",true,setting("pvlseLockDrawPitch"));int result=pvlseui::showMenu(menu);
    if(result==7)setSetting("pvlseLockDrawPitch",!setting("pvlseLockDrawPitch"));
    if(result==1)setSetting("pvlseFold",!setting("pvlseFold"));if(result==2)setSetting("pvlseScaleOnly",!setting("pvlseScaleOnly"));if(result==3)setSetting("pvlseSnapScale",!setting("pvlseSnapScale"));if(result==4)harmonicTool(1);if(result==6)harmonicTool(3);
    if(result>=100&&result<112)setSetting("pvlseScaleKey",result-100);if(result>=200&&result<200+music_tables::scaleCount)setSetting("pvlseScaleType",result-200);if(result>=500&&result<500+music_tables::chordCount)harmonicTool(2,result-500);
    if(result==5){PopupMenu direction;direction.addItem(1,"Ascendente");direction.addItem(2,"Descendente");direction.addItem(3,"Ascendente / descendente");int value=direction.show();if(value)harmonicTool(4,value-1);}
}
void Piano::harmonicTool(int action,int option){
    auto* clip=app.midiClip();if(!clip)return;Array<ValueTree> sources=selection;if(sources.isEmpty())for(auto* note:clip->getSequence().getNotes())sources.add(note->state);if(sources.isEmpty())return;
    app.transaction();active=nullptr;Array<ValueTree> result;auto& undo=app.edit->getUndoManager();auto& sequence=clip->getSequence();double start=1.e9,end=0;for(auto state:sources){te::MidiNote note(state);start=jmin(start,note.getStartBeat().inBeats());end=jmax(end,note.getEndBeat().inBeats());}
    if(action==4){
        double step=app.noteGrid.quantum(pixels());if(step<=0||end-start>step*16384){app.setStatus("Arpegio demasiado largo para la rejilla seleccionada");return;}
        Array<int> notes;int velocity=0;for(auto state:sources){te::MidiNote note(state);notes.addIfNotAlreadyThere(note.getNoteNumber());velocity+=note.getVelocity();}notes.sort();if(notes.isEmpty())return;velocity=jlimit(1,127,velocity/sources.size());
        for(auto state:sources)if(auto* note=sequence.getNoteFor(state))sequence.removeNote(*note,&undo);
        for(int i=0;start+i*step<end-1.e-9;++i){int count=notes.size(),position=i%count;if(option==1)position=count-1-position;if(option==2&&count>1){int cycle=i%(2*count-2);position=cycle<count?cycle:2*count-2-cycle;}auto* note=sequence.addNote(notes[position],BP(start+i*step),BD(jmin(step*.9,end-start-i*step)),velocity,0,&undo);result.add(note->state);}
    }else for(auto state:sources)if(auto* note=sequence.getNoteFor(state)){
        if(action==1)note->setNoteNumber(music_tables::snapToScale(note->getNoteNumber(),scaleKey(),scaleType()),&undo);
        if(action==3)note->setStartAndLength(BP(jmax(0.,start+end-note->getEndBeat().inBeats())),note->getLengthBeats(),&undo);
        result.add(note->state);if(action==2){auto& chord=music_tables::chords[jlimit(0,music_tables::chordCount-1,option)];for(int interval:chord.intervals){if(interval<=0||note->getNoteNumber()+interval>127)continue;int pitch=note->getNoteNumber()+interval;bool exists=false;for(auto* other:sequence.getNotes())if(other->getNoteNumber()==pitch&&other->getStartBeat()==note->getStartBeat()&&other->getLengthBeats()==note->getLengthBeats()){exists=true;break;}if(!exists){auto* added=sequence.addNote(pitch,note->getStartBeat(),note->getLengthBeats(),note->getVelocity(),0,&undo);result.add(added->state);}}}
    }
    selection=result;updatePitches();repaint();app.timeline.repaint();
}
