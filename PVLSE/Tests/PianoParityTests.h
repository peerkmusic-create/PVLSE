#pragma once
#include "PianoGestureTests.h"
#include "PianoKeyParityTests.h"
#include "PianoNavigationParityTests.h"
#include "PianoPreviewParityTests.h"
#include "PianoMultiTests.h"

void Main::runPianoParityTests(const File& dir, std::function<void(bool,String)> check) {
    newProject(false);
    selectTrack(0); createMidi(0,16);
    auto* other=midiClip();
    other->getSequence().addNote(70,BP(10),BD(1),100,0,nullptr);
    auto otherBefore=other->state.createCopy();
    selectTrack(1); createMidi(8,24);
    auto* clip=midiClip();
    auto& seq=clip->getSequence();
    auto* held=seq.addNote(48,BP(1),BD(4),84,0,nullptr);
    held->setMute(true,nullptr);
    auto* shortNote=seq.addNote(60,BP(2.5),BD(.5),111,2,nullptr);
    shortNote->state.setProperty("pvlseNoteChance",75,nullptr);
    seq.addNote(55,BP(6),BD(1),100,0,nullptr);
    seq.addControllerEvent(BP(2.75),74,11000,7,nullptr);
    seq.addControllerEvent(BP(4),1,6500,3,nullptr);
    const uint8 sysEx[]{0x7d,0x15};
    seq.addSysExEvent(MidiMessage::createSysExMessage(sysEx,2),BP(3.5),nullptr);
    auto original=seq.state.createCopy();
    auto position=clip->getPosition();
    const auto loopStart=clip->getLoopStartBeats();
    const auto loopLength=clip->getLoopLengthBeats();
    focus=notes;
    auto range=[&](double first,double last) {
        piano.timeRangeFocused=true; piano.rangeClipID=clip->itemID; piano.rangeAnchor=first;
        piano.moveInsertMarker(*clip,last);
    };
    auto shortcut=[&](int code,bool shift=true) {
        return keyPressed(KeyPress(code,ModifierKeys(ModifierKeys::ctrlModifier|(shift?ModifierKeys::shiftModifier:0)),0),&piano);
    };
    auto findNote=[&](int pitch,double beat)->te::MidiNote* {
        for(auto* n:seq.getNotes())if(n->getNoteNumber()==pitch&&std::abs(n->getStartBeat().inBeats()-beat)<1.e-7)return n;
        return nullptr;
    };
    auto undo=[&] { return edit->getUndoManager().undo(); };
    range(2,4);
    check(shortcut('c')&&piano.timeBuffer.duration==2&&piano.timeBuffer.events.size()==4&&seq.state.isEquivalentTo(original),
          "Copiar tiempo captura notas parciales, CC y SysEx del clip sin modificar la secuencia");
    check(shortcut('d')&&seq.getNumNotes()==6&&findNote(60,4.5)&&findNote(55,8)
          &&int(findNote(60,4.5)->state["pvlseNoteChance"])==75
          &&seq.getControllerEventAt(BP(4.75),74)&&seq.getControllerEventAt(BP(6),1)&&seq.getNumSysExEvents()==2,
          String::fromUTF8("Duplicar tiempo inserta el fragmento después de la selección y desplaza eventos posteriores"));
    check(clip->getPosition()==position&&clip->getLoopStartBeats()==loopStart&&clip->getLoopLengthBeats()==loopLength
          &&other->state.isEquivalentTo(otherBefore), String::fromUTF8("Los comandos de tiempo del piano respetan el Arrangement, el otro clip y los límites del bucle"));
    check(undo()&&seq.state.isEquivalentTo(original),String::fromUTF8("Deshacer la duplicación del intervalo recupera eventos y propiedades en un solo paso"));
    range(2,4); shortcut('x');
    auto* trimmed=findNote(48,1);
    check(trimmed&&trimmed->isMute()&&std::abs(trimmed->getLengthBeats().inBeats()-2)<1.e-6&&findNote(55,4)
          &&seq.getNumSysExEvents()==0&&seq.getControllerEventAt(BP(2),1),"Cortar tiempo cierra el hueco, recorta notas sostenidas y respeta el extremo derecho");
    piano.moveInsertMarker(*clip,6); shortcut('v');
    auto* pasted=findNote(60,6.5);
    check(pasted&&pasted->getVelocity()==111&&seq.getControllerEventAt(BP(6.75),74)&&seq.getNumSysExEvents()==1
          &&std::abs(seq.getSysexEvent(0)->getBeatPosition().inBeats()-7.5)<1.e-7,"Pegar tiempo en el cursor de origen conserva velocidad, CC y SysEx");
    undo(); undo(); range(2,4); shortcut('i',false);
    auto* left=findNote(48,1); auto* right=findNote(48,4);
    check(left&&right&&left->getLengthBeats()==BD(1)&&right->getLengthBeats()==BD(3)&&right->isMute()&&findNote(60,4.5),
          "Ctrl+I abre silencio dentro del clip y separa una nota sostenida en sus dos extremos");
    undo(); range(2,4); shortcut(KeyPress::deleteKey);
    check(seq.getNumNotes()==2&&findNote(55,4)&&seq.getNumControllerEvents()==1,
          String::fromUTF8("Ctrl+Mayús+Supr elimina únicamente el intervalo temporal del clip en foco"));
    undo(); piano.rangeAnchor.reset(); piano.timeRangeFocused=false; piano.selection.clear();
    check(shortcut(KeyPress::backspaceKey)&&seq.state.isEquivalentTo(original)&&other->state.isEquivalentTo(otherBefore),
          String::fromUTF8("Suprimir tiempo sin una selección de notas o tiempo no altera el proyecto"));

    selectTrack(0); focus=tracks; copy();
    selectTrack(1); selectClip(clip); focus=notes;
    const auto count=tracksList().size();
    shortcut('v',false);
    check(tracksList().size()==count&&seq.state.isEquivalentTo(original),
          "Pegar en el piano roll con una pista en el portapapeles no crea pistas ni reemplaza notas");
    clipboardTracks=false; trackClipboard.clear();

    newProject(true); testPianoGestures(*this,check);
    newProject(true); runPianoKeyParityTests(*this,check);
    newProject(true); runPianoNavigationParityTests(*this,check);
    newProject(true); runPianoPreviewParityTests(*this,check);
    newProject(true); runPianoMultiTests(*this,check);

    newProject(true);
    selectTrack(1); selectClip(track()->getClips()[0]);
    auto* acid=midiClip(); acid->setName("PEERK ACID  /  04");
    auto& bass=acid->getSequence();
    bass.removeAllNotes(nullptr);
    const int pitches[]{36,43,48,39,46,43,51,48,36,43,46,41,48,39,43,46};
    for(int i=0;i<32;++i) {
        auto* n=bass.addNote(pitches[i%16],BP(i*.5),BD(i%4==0?.65:i%4==3?.35:.20),72+(i*19)%54,0,nullptr);
        if(i==10||i==11)piano.selection.add(n->state);
    }
    const auto oldHeight=detailHeight; const bool oldDetail=showDetail,oldMidi=detailMidi;
    const auto oldWidth=getWidth(),oldWindowHeight=getHeight();
    setSize(1600,1000); showDetail=detailMidi=true; detailHeight=460; focus=notes;
    piano.baseNote=33; piano.rows=23; piano.viewStart=0; piano.viewBeats=16;
    piano.moveInsertMarker(*acid,5); piano.updatePitches();
    resized();
    auto& transport=edit->getTransport();
    transport.setPosition(TP(seconds(5)));
    transport.play(false);
    MessageManager::getInstance()->runDispatchLoopUntil(80);
    piano.updatePlayback();
    const auto picture=dir.getChildFile("PVLSE_0.5.12_Piano_Roll.png");
    picture.deleteFile();
    {FileOutputStream stream(picture);
     check(stream.openedOk()&&piano.getWidth()>300&&piano.getHeight()>200&&PNGImageFormat().writeImageToStream(createComponentSnapshot(getLocalBounds()),stream),
           "Captura del piano roll nativo con clip, notas y velocidades visibles");}
    transport.stop(false,true);
    setSize(oldWidth,oldWindowHeight); detailHeight=oldHeight; showDetail=oldDetail; detailMidi=oldMidi;
    newProject(true); resized();
}
