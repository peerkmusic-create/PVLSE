#pragma once
void Main::runHarmonyTests(const File& dir,std::function<void(bool,String)> check){
    bool valid=true;for(int scale=0;scale<music_tables::scaleCount;++scale)for(int key=0;key<12;++key)for(int pitch=0;pitch<128;++pitch){int mapped=music_tables::snapToScale(pitch,key,scale);valid&=mapped>=0&&mapped<=127&&music_tables::inScale(mapped,key,scale);}
    check(valid&&music_tables::scaleCount==184&&music_tables::chordCount==95,"Tablas Qtractor/LMMS: todos los tonos y tonicas permanecen dentro de escala y limites MIDI");
    newProject(false);selectTrack(1);createMidi(0,8);auto* clip=midiClip();clip->getSequence().addNote(60,BP(0),BD(4),100,0,&edit->getUndoManager());piano.selection.clear();piano.harmonicTool(2,1);
    auto notes=clip->getSequence().getNotes();bool chord=notes.size()==3;for(int pitch:{60,64,67}){bool found=false;for(auto* note:notes)found|=note->getNoteNumber()==pitch;chord&=found;}check(chord,"Generador LMMS crea acorde mayor con duracion y velocidad originales");
    {
        auto& sequence = clip->getSequence();
        auto& undo = edit->getUndoManager();
        auto* pressure = sequence.addControllerEvent(BP(.25),te::MidiControllerEvent::aftertouchType,80<<7,60,&undo);
        piano.keySelector.setSelectedId(3,sendNotificationSync);
        std::vector<int> sounded;
        for (auto* note : sequence.getNotes()) sounded.push_back(note->getNoteNumber());
        std::sort(sounded.begin(),sounded.end());
        check(sounded==std::vector<int>{62,66,69} && pressure->getMetadata()==62 && piano.scaleKey()==2,
              "Cambiar de C a D transpone todo el acorde y la presion polifonica");
        keyPressed(KeyPress('z',ModifierKeys::ctrlModifier,0));
        check(piano.scaleKey()==0 && piano.keySelector.getSelectedId()==1 && pressure->getMetadata()==60,
              "Deshacer recupera las notas, el aftertouch y la tonica del selector");
    }
    piano.setSetting("pvlseFold",true);piano.updatePitches();check(piano.pitches.size()==3&&piano.pitchRow(64)>=0,"Fold muestra solo las notas utilizadas");
    noteGrid.step=1;noteGrid.adaptive=false;noteGrid.triplet=false;piano.harmonicTool(4,2);notes=clip->getSequence().getNotes();check(notes.size()==4&&notes[0]->getNoteNumber()==60&&notes[1]->getNoteNumber()==64&&notes[2]->getNoteNumber()==67&&notes[3]->getNoteNumber()==64,"Arpegiador ascendente-descendente respeta orden, rejilla y extension");
    keyPressed(KeyPress('z',ModifierKeys::ctrlModifier,0));check(clip->getSequence().getNotes().size()==3,"Deshacer arpegio recupera el acorde completo en un paso");
    check(midiClip()==clip,"Deshacer mantiene el clip MIDI activo para continuar editando");piano.selection.clear();piano.setSetting("pvlseScaleKey",2);piano.setSetting("pvlseScaleType",16);piano.harmonicTool(1);bool fit=true;for(auto* note:clip->getSequence().getNotes())fit&=music_tables::inScale(note->getNoteNumber(),2,16);check(fit,"Cuantizacion tonal aplica la tonica y escala elegidas a todas las notas");
    piano.setSetting("pvlseScaleOnly",true);piano.setSetting("pvlseSnapScale",true);auto id=clip->itemID;auto saved=dir.getChildFile("Harmony.pvlse");te::EditFileOperations(*edit).saveAs(saved,true);load(saved);selectTrack(1);selectClip(track()->getClips()[0]);piano.updatePitches();check(piano.setting("pvlseFold")&&piano.setting("pvlseScaleOnly")&&piano.setting("pvlseSnapScale")&&piano.scaleKey()==2&&piano.scaleType()==16,"Reabrir conserva Fold, escala, tonica y ajuste tonal por clip");
    showDetail=true;detailMidi=true;resized();{FileOutputStream out(dir.getChildFile("PVLSE_Harmony.png"));PNGImageFormat().writeImageToStream(createComponentSnapshot(getLocalBounds()),out);}
    newProject(false);selectTrack(1);createMidi(4,12);focus=Main::notes;detailMidi=true;showDetail=true;resized();
    auto* editClip=midiClip();auto& seq=editClip->getSequence();auto& undo=edit->getUndoManager();
    auto* first=seq.addNote(60,BP(.5),BD(.5),77,3,&undo);
    auto* second=seq.addNote(65,BP(1.5),BD(.25),91,0,&undo);
    auto* third=seq.addNote(60,BP(3),BD(.5),103,0,&undo);
    auto press=[&](int code,int flags=0){return keyPressed(KeyPress(code,ModifierKeys(flags),0),&piano);};
    const int ctrl=ModifierKeys::ctrlModifier,shift=ModifierKeys::shiftModifier,alt=ModifierKeys::altModifier;
    noteGrid=GridSettings();piano.selection.clear();piano.velocityLaneFocused=false;
    press(KeyPress::homeKey);check(std::abs(marker-4)<1.e-6&&midiClip()==editClip,"Inicio en piano roll lleva el cursor al clip situado en el compas dos");
    press(KeyPress::rightKey,ctrl);check(std::abs(marker-4.5)<1.e-6,"Ctrl+Derecha sin notas seleccionadas avanza al borde de nota");
    press(KeyPress::upKey,ctrl);check(piano.selection.size()==1&&piano.selection.contains(first->state)&&first->getVelocity()==77,"Ctrl+Arriba en notas selecciona nota cercana sin alterar velocidad");
    press(KeyPress::rightKey,ctrl);check(piano.selection.contains(third->state)&&piano.selection.size()==1,"Ctrl+Derecha con nota elegida navega dentro de la misma altura");
    press('a',ctrl|shift);check(piano.selection.size()==2&&piano.selection.contains(first->state)&&piano.selection.contains(second->state),"Ctrl+Mayus+A invierte la seleccion de notas");
    press(KeyPress::escapeKey);check(piano.selection.isEmpty()&&midiClip()==editClip&&focus==Main::notes,"Escape conserva el clip abierto y deselecciona solo las notas");
    piano.moveInsertMarker(*editClip,.5);press(KeyPress::rightKey,shift);press(KeyPress::rightKey,shift);
    check(piano.timeRangeFocused&&piano.selection.contains(first->state)&&first->getStartBeat()==BP(.5),"Mayus+flechas selecciona un tramo sin mover las notas");
    press(KeyPress::returnKey);check(!piano.timeRangeFocused&&piano.selection.contains(first->state),"Enter cambia el foco del tramo a sus notas");
    press(KeyPress::rightKey,alt);double nudge=first->getStartBeat().inBeats()-.5;
    check(nudge>0&&nudge<.25,"Alt+flecha desplaza notas con precision inferior a la rejilla");
    auto oldLength=first->getLengthBeats();press(KeyPress::rightKey,alt|shift);
    check(std::abs(first->getLengthBeats().inBeats()-oldLength.inBeats()-nudge)<1.e-6,"Mayus+Alt+Derecha alarga la nota en un incremento fino");
    first->setMute(true,&undo);press('d',ctrl);auto* duplicated=piano.selection.isEmpty()?nullptr:seq.getNoteFor(piano.selection[0]);
    check(duplicated&&duplicated!=first&&duplicated->isMute()&&duplicated->getVelocity()==77&&duplicated->getColour()==first->getColour(),"Ctrl+D preserva mute, color y velocidad de la nota duplicada");
    press(KeyPress::escapeKey);piano.moveInsertMarker(*editClip,.75);int before=seq.getNumNotes();press('e',ctrl);
    check(seq.getNumNotes()==before+1&&std::abs(first->getEndBeat().inBeats()-.75)<1.e-6,"Ctrl+E sin seleccion divide las notas que atraviesan el marcador");
    piano.selection.clear();piano.selection.add(second->state);piano.velocityLaneFocused=true;
    press('4');press('2');press(KeyPress::returnKey);check(second->getVelocity()==42,"Teclear 42 e Intro en el carril aplica la velocidad elegida");
    piano.velocityLaneFocused=false;int oldBase=piano.baseNote;press(KeyPress::pageUpKey,shift);
    check(piano.baseNote==jmin(128-piano.rows,oldBase+1),"Mayus+RePag desplaza el piano una fila");
    press(KeyPress::endKey);check(std::abs(marker-12)<1.e-6,"Fin en piano roll mueve el cursor al final del clip");
    // Start with a clip and note that survive the entire undo/redo jump.
    piano.selection.clear();piano.selection.add(first->state);undo.clearUndoHistory();
    transaction("Primer cambio");first->setVelocity(50,&undo);
    transaction("Segundo cambio");first->setVelocity(89,&undo);
    auto historyModel=HistorySnapshot::read(undo);
    check(historyModel.current==2&&historyModel.rows.size()==3&&historyModel.rows[1]=="Primer cambio"&&historyModel.rows[2]=="Segundo cambio", "Historial lista las transacciones reales en orden y el estado actual");
    press('z',ctrl|alt);auto* panel=dynamic_cast<UndoHistoryPanel*>(undoHistoryPanel.get());
    check(panel&&panel->isVisible(),"Ctrl+Alt+Z muestra el historial del proyecto");
    if(panel)panel->applyRow(2);
    check(panel&&panel->isVisible()&&undo.getUndoDescriptions().isEmpty()&&undo.getRedoDescriptions().size()==2&&midiClip()==editClip&&piano.selection.contains(first->state),"Saltar dos estados conserva el panel, el clip y la seleccion de nota");
    if(panel)panel->applyRow(0);
    check(first->getVelocity()==89&&undo.getRedoDescriptions().isEmpty()&&piano.selection.contains(first->state),"Saltar hacia delante reaplica dos cambios y restaura el valor real");
    history(false);transaction();first->setVelocity(83,&undo);historyModel=HistorySnapshot::read(undo);
    check(historyModel.rows[historyModel.rows.size()-1]=="Cambio sin nombre"&&historyModel.current==2&&undo.getRedoDescriptions().isEmpty(),"Nueva edicion tras deshacer reemplaza la rama futura y deja la transaccion anonima identificada");
    press('z',ctrl|alt);check(undoHistoryPanel&&!undoHistoryPanel->isVisible(),"Repetir Ctrl+Alt+Z oculta el mismo historial");
    newProject(true);noteGrid.step=.25;
}
