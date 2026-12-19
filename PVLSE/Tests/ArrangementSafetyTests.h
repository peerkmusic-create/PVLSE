#pragma once
void Main::runArrangementSafetyTests(const File& dir, std::function<void(bool,String)> check) {
    Logger::writeToLog("QA BEGIN Arrangement safety");
    newProject(false);
    edit->tempoSequence.getTempo(0)->setBpm(120);
    automation=false;detailMidi=true;showDetail=true;detailHeight=280;
    arrangementGrid=GridSettings();arrangementGrid.step=.25;arrangementGrid.adaptive=false;
    leftBeat=0;pxBeat=40;trackScroll=verticalOffset=0;resized();
    const auto audio=dir.getChildFile("Delete_Loop.wav");
    AudioBuffer<float> samples(2,48000*2);
    for(int ch=0;ch<2;++ch)for(int n=0;n<samples.getNumSamples();++n)
        samples.setSample(ch,n,float(.2*std::sin(2*MathConstants<double>::pi*220*n/48000.)));
    editing::write(audio,samples,48000);
    auto insert=[&](int row){auto clip=tracksList()[row]->insertWaveClip("LOOP",audio,{{TP(0),TP(8)},TD(0)},false);clip->setAutoTempo(false);clip->setLoopRange({TP(0),TP(2)});return clip->itemID;};
    auto originalID=insert(0);insert(1);
    selectTrack(0);selectClip(te::findClipForID(*edit,originalID));
    auto pump=[](){MessageManager::getInstance()->runDispatchLoopUntil(35);};
    auto drag=[&](double from,double to,int first,int last){
        Point<float> down{xAt(from),float(trackY(first)+65)},up{xAt(to),float(trackY(last)+65)};
        auto event=[&](Point<float> p,bool held){return MouseEvent(Desktop::getInstance().getMainMouseSource(),p,ModifierKeys(held?ModifierKeys::leftButtonModifier:0),1,0,0,0,0,&timeline,&timeline,Time::getCurrentTime(),down,Time::getCurrentTime(),1,p!=down);};
        timeline.mouseDown(event(down,true));timeline.mouseDrag(event(up,true));timeline.mouseUp(event(up,false));
    };
    auto span=[&](te::Clip* c,double a,double b){return std::abs(beats(c->getPosition().getStart())-a)<1.e-6&&std::abs(beats(c->getPosition().getEnd())-b)<1.e-6;};
    auto middleDeleted=[&](int row){auto clips=tracksList()[row]->getClips();return clips.size()==2&&span(clips[0],0,5)&&span(clips[1],9,16);};
    edit->getUndoManager().clearUndoHistory();
    drag(5,9,0,0);
    check(focus==arrangement&&selectionIsRange&&selA==5&&selB==9&&rangeFirst==0&&rangeLast==0,"Raton selecciona un tramo interior y activa edicion del arrangement");
    if(getPeer())check(timeline.hasKeyboardFocus(true),"Seleccion devuelve foco real del sistema al arrangement");else Logger::writeToLog("SKIP OS keyboard focus: headless run");
    {FileOutputStream file(dir.getChildFile("PVLSE_0.5.6_Seleccion.png"));PNGImageFormat().writeImageToStream(createComponentSnapshot(getLocalBounds()),file);}
    check(keyPressed(KeyPress(KeyPress::backspaceKey),&timeline)&&middleDeleted(0),"Retroceso borra solo el tramo interior de un loop de audio");
    check(tracksList()[1]->getClips().size()==1&&span(tracksList()[1]->getClips()[0],0,16),"Borrar un tramo no modifica las demas pistas ni cierra el hueco");
    auto* right=dynamic_cast<te::WaveAudioClip*>(tracksList()[0]->getClips().getLast());
    check(right&&right->isLooping()&&std::abs(std::fmod(right->getPosition().getOffset().inSeconds(),2.)-.5)<1.e-6,"El fragmento derecho conserva el loop y su fase de lectura");
    check(!clipEditor.keep&&!piano.active&&timeline.dragging.isEmpty()&&!timeline.fadeClip,"Borrar libera las referencias del editor de clip y de arrastre");
    {FileOutputStream file(dir.getChildFile("PVLSE_0.5.6_Borrado.png"));PNGImageFormat().writeImageToStream(createComponentSnapshot(getLocalBounds()),file);}
    history(false);check(tracksList()[0]->getClips().size()==1&&span(tracksList()[0]->getClips()[0],0,16),"Un Deshacer recupera el loop completo tras borrar un tramo");
    history(true);check(middleDeleted(0),"Rehacer recupera exactamente el hueco borrado");history(false);
    drag(9,5,1,0);check(selA==5&&selB==9&&rangeFirst==0&&rangeLast==1,"Seleccion inversa abarca solo las pistas recorridas");
    check(keyPressed(KeyPress(KeyPress::deleteKey),&timeline)&&middleDeleted(0)&&middleDeleted(1),"Supr borra el rango en varias pistas sin eliminar sus clips completos");history(false);
    selectTimeRange(0,2,0,0);erase();check(tracksList()[0]->getClips().size()==1&&span(tracksList()[0]->getClips()[0],2,16),"Borrado al inicio recorta solo el principio del loop");history(false);
    selectTimeRange(14,16,0,0);erase();check(tracksList()[0]->getClips().size()==1&&span(tracksList()[0]->getClips()[0],0,14),"Borrado al final recorta solo el final del loop");history(false);
    selectTimeRange(20,24,0,0);erase();check(tracksList()[0]->getClips().size()==1,"Borrar un rango vacio no elimina el clip cercano");
    selectClip(tracksList()[0]->getClips()[0]);focus=arrangement;timeline.grabKeyboardFocus();
    check(keyPressed(KeyPress(KeyPress::deleteKey),&timeline)&&tracksList()[0]->getClips().isEmpty()&&!clipEditor.keep,"Supr sobre un clip completo lo elimina y vacia su editor");history(false);
    auto* restored=tracksList()[0]->getClips()[0];selectClip(restored);focus=arrangement;
    browser.search.grabKeyboardFocus();check(!keyPressed(KeyPress(KeyPress::backspaceKey),&browser.search)&&tracksList()[0]->getClips().size()==1,"Retroceso en un campo de texto no borra clips");timeline.grabKeyboardFocus();
    edit->getTransport().play(false);bool stable=true;
    for(int n=0;n<24;++n){selectTimeRange(5,9,0,0);keyPressed(KeyPress(n%2?KeyPress::backspaceKey:KeyPress::deleteKey),&timeline);stable&=middleDeleted(0);history(false);stable&=tracksList()[0]->getClips().size()==1;pump();}
    check(stable&&edit->getTransport().isPlaying(),"24 ciclos de borrar y deshacer conservan el audio durante reproduccion");edit->getTransport().stop(false,false);
    newProject(false);selectTrack(1);createMidi(0,16);midiClip()->getSequence().addNote(60,BP(1),BD(.5),100,0,&edit->getUndoManager());midiClip()->getSequence().addNote(64,BP(10),BD(.5),100,0,&edit->getUndoManager());
    selectTimeRange(4,8,1,1);timeline.grabKeyboardFocus();keyPressed(KeyPress(KeyPress::backspaceKey),&timeline);
    check(track()->getClips().size()==2&&span(track()->getClips()[0],0,4)&&span(track()->getClips()[1],8,16),"Retroceso elimina tambien tramos de clips MIDI");history(false);
    selectClip(track()->getClips()[0]);focus=notes;piano.selection.add(midiClip()->getSequence().getNotes()[0]->state);keyPressed(KeyPress(KeyPress::backspaceKey),&piano);check(midiClip()->getSequence().getNotes().size()==1,"Retroceso elimina las notas seleccionadas del piano roll");
    selectTrack(0);addDevice({"EQ 8",EQ8::xmlTypeName});
    autoParam=currentPlugins()[0]->getAutomatableParameter(0);timeline.automationDrag=autoParam;automation=true;focus=device;
    keyPressed(KeyPress(KeyPress::deleteKey),&pluginStrip);
    check(!autoParam&&!timeline.automationDrag&&!dynamic_cast<EQ8*>(currentPlugins()[0]),"Eliminar un efecto libera su parametro de automatizacion antes del procesador");pump();createComponentSnapshot(getLocalBounds());
    history(false);check(dynamic_cast<EQ8*>(currentPlugins()[0])&&devicePanel,"Deshacer recupera el efecto y su interfaz tras eliminarlo");
    autoParam=currentPlugins()[0]->getAutomatableParameter(0);timeline.automationDrag=autoParam;removeFx.onClick();
    check(!autoParam&&!timeline.automationDrag,"El boton Quitar usa la misma limpieza segura de automatizacion");
    heldKeys['A']={track(),60};focus=tracks;deleteTracks();check(heldKeys.empty()&&!piano.auditionTrack,"Eliminar una pista libera las notas mantenidas del teclado MIDI");
    newProject(true);selectTrack(0);Component::SafePointer<Component> editor=devicePanel->editor();selectTrack(0);check(editor&&devicePanel->editor()==editor.getComponent(),"Seleccionar de nuevo la misma pista conserva el editor del instrumento");heldKeys['A']={track(),60};resetSelection();check(heldKeys.empty(),"Cerrar o cambiar proyecto libera las referencias MIDI antes de destruir el proyecto");
    automation=false;newProject(true);Logger::writeToLog("QA END Arrangement safety");
}
