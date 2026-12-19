#pragma once

static void runPianoKeyParityTests(Main& app, const std::function<void(bool, String)>& check) {
    app.newProject(false); app.selectTrack(1); app.createMidi(4,12);
    auto* clip=app.midiClip();
    if (!clip) {check(false,String::fromUTF8("Preparación de clip de pruebas del teclado MIDI"));return;}
    auto& p=app.piano; auto& seq=clip->getSequence(); auto& undo=app.edit->getUndoManager();
    app.focus=Main::notes; app.showDetail=true; app.detailMidi=true; app.resized();
    const auto oldQuant=app.quantization; const auto oldGrid=app.noteGrid;
    app.noteGrid=GridSettings{}; app.quantization=NoteQuantization{};
    auto press=[&](int code,int modifiers=0){return app.keyPressed(KeyPress(code,ModifierKeys(modifiers),0),&p);};
    const int ctrl=ModifierKeys::ctrlModifier,shift=ModifierKeys::shiftModifier,alt=ModifierKeys::altModifier;
    auto* outside=seq.addNote(41,BP(.12),BD(.5),75,2,&undo);
    auto* inside=seq.addNote(64,BP(1.13),BD(.25),63,4,&undo);
    const auto insideState=inside->state;
    p.rangeClipID=clip->itemID;p.rangeAnchor.reset();p.timeRangeFocused=false;
    p.selection.clear();p.selection.add(insideState);p.velocityLaneFocused=false;
    press('8');press('6');press(KeyPress::returnKey);
    check(inside->getVelocity()==86 && outside->getVelocity()==75,String::fromUTF8("Velocidad numérica en la rejilla sin enfocar el carril"));
    press(KeyPress::upKey,ctrl);press(KeyPress::downKey,ctrl|shift);press(KeyPress::downKey,ctrl|alt);
    check(inside->getVelocity()==96 && int(insideState.getProperty("pvlseVelocityDeviation",0))==-1 && int(insideState.getProperty("pvlseNoteChance",100))==90,
          String::fromUTF8("Velocidad, desviación y probabilidad usan valores independientes por nota"));
    p.selection.clear();p.moveInsertMarker(*clip,.9);p.rangeAnchor=.65;p.timeRangeFocused=true;
    press('u',ctrl);
    check(inside->getStartBeat()==BP(1.13) && outside->getStartBeat()==BP(.12),"Ctrl+U en un silencio conserva las notas fuera del tramo");
    p.moveInsertMarker(*clip,2);p.rangeAnchor=1;p.selection.add(insideState);
    press('u',ctrl);
    check(inside->getStartBeat()==BP(1.25) && outside->getStartBeat()==BP(.12),String::fromUTF8("Ctrl+U en un tramo desplaza únicamente sus notas"));
    press('d',ctrl);auto* copy=p.selection.size()==1?seq.getNoteFor(p.selection[0]):nullptr;
    check(copy && copy->getStartBeat()==BP(2.25) && copy->getLengthBeats()==BD(.25) && p.rangeAnchor && std::abs(*p.rangeAnchor-2)<1.e-6,
          String::fromUTF8("Duplicar un compás conserva silencios inicial y final y selecciona su copia"));
    p.selection.clear();p.selection.add(insideState);p.timeRangeFocused=false;p.rangeAnchor.reset();
    inside->setStartAndLength(BP(1.13),BD(.5),&undo);
    press(KeyPress::rightKey);check(inside->getStartBeat()==BP(1.25),String::fromUTF8("Flecha desde fuera de rejilla alcanza el siguiente límite"));
    inside->setStartAndLength(BP(3),BD(1),&undo);inside->setMute(true,&undo);
    te::MidiExpression::createAndAddExpressionToNote(inside->state,te::IDs::PRESSURE,BP(.375),.7f,nullptr);
    te::MidiExpression::createAndAddExpressionToNote(inside->state,te::IDs::PRESSURE,BP(.625),.3f,nullptr);
    app.noteGrid.step=.5;
    press('e',ctrl);
    auto* right=p.selection.size()==2?seq.getNoteFor(p.selection[1]):nullptr;
    check(right && right->isMute() && right->getVelocity()==96 && right->getColour()==4 && right->getStartBeat()==BP(3.5)
          && std::abs(double(right->state[te::IDs::pres])-.7)<1.e-5 && std::abs(double(right->state.getChild(0)[te::IDs::b])-.125)<1.e-7,
          String::fromUTF8("Ctrl+E retiene color, mute, velocidad y desplaza la presión MPE del fragmento derecho"));
    press(KeyPress::upKey,ctrl);check(p.selection.size()==3,String::fromUTF8("Ctrl mantenido y flecha aumenta el número de fragmentos"));
    press(KeyPress::downKey,ctrl);check(p.selection.size()==2,String::fromUTF8("Ctrl mantenido y flecha reduce el número de fragmentos"));
    press('j',ctrl);auto* joined=p.selection.size()==1?seq.getNoteFor(p.selection[0]):nullptr;
    bool restored=false;
    if(joined)for(auto event:joined->state)if(event.hasType(te::IDs::PRESSURE) && std::abs(double(event[te::IDs::b])-.625)<1.e-7)restored=true;
    check(joined && restored && joined->getStartBeat()==BP(3) && joined->getLengthBeats()==BD(1) && joined->isMute() && joined->getVelocity()==96,
          String::fromUTF8("Unir fragmentos recompone el tiempo de la expresión y mantiene los datos de la nota"));
    p.selection.clear();p.timeRangeFocused=true;p.rangeAnchor=2;p.rangeClipID=clip->itemID;
    p.moveInsertMarker(*clip,4);const int beforeSplit=app.track()->getClips().size();
    press('e',ctrl|shift);
    check(app.track()->getClips().size()==beforeSplit+2,String::fromUTF8("Ctrl+Mayús+E divide el clip de Arrangement por los bordes del tramo del piano roll"));
    p.stopAudition();p.rangeAnchor.reset();p.timeRangeFocused=false;p.chopSources.clear();
    app.quantization=oldQuant;app.noteGrid=oldGrid;
}
