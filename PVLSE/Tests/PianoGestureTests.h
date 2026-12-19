#pragma once
static void testPianoGestures(Main& app, std::function<void(bool,String)> check) {
    auto& p = app.piano;
    const auto oldBounds = p.getBounds();
    auto oldGrid = app.noteGrid;
    bool oldDraw = app.draw;
    app.newProject(false); app.selectTrack(1); app.createMidi(0., 8.);
    auto* clip = app.midiClip();
    if (!clip) { check(false, "Preparar clip para gestos del piano"); return; }
    auto& seq = clip->getSequence();
    auto& undo = app.edit->getUndoManager();
    p.setSize(856,436); p.viewBeats = 8; p.viewStart = 0; p.rows = 20; p.baseNote = 48;
    p.active = nullptr; p.updatePitches();
    app.draw = false; app.noteGrid = GridSettings();
    auto at = [&](double beat, int pitch) {
        return Point<float>{float(56. + (beat - p.viewStart) * p.pixels()), 51.f + (p.pitchRow(pitch) + .5f) * p.noteHeight()};
    };
    Point<float> origin;
    auto event = [&](Point<float> point, int mods) {
        return MouseEvent(Desktop::getInstance().getMainMouseSource(), point, ModifierKeys(mods | ModifierKeys::leftButtonModifier),
            1,0,0,0,0,&p,&p,Time::getCurrentTime(),origin,Time::getCurrentTime(),1,point != origin);
    };
    auto begin = [&](Point<float> point,int mods=0) {origin=point;p.mouseDown(event(point,mods));};
    auto drag = [&](Point<float> point,int mods=0) {p.mouseDrag(event(point,mods));};
    auto release = [&](Point<float> point,int mods=0) {p.mouseUp(event(point,mods));};
    auto twice = [&](Point<float> point) {begin(point);p.mouseDoubleClick(event(point,0));release(point);};
    auto near = [](double a,double b) {return std::abs(a-b)<1.e-5;};
    auto find = [&](double beat,int pitch)->te::MidiNote* {
        for(auto* n:seq.getNotes()) if(n->getNoteNumber()==pitch && near(n->getStartBeat().inBeats(),beat)) return n;
        return nullptr;
    };
    twice(at(.24,60));
    check(find(0,60)&&near(find(0,60)->getLengthBeats().inBeats(),.25),"Doble clic crea en el paso bajo el puntero incluso cerca de su final");
    twice(at(.12,60));
    check(seq.getNumNotes()==0,"Doble clic borra la nota");
    auto* first=seq.addNote(60,BP(1),BD(.5),72,0,&undo);
    auto* second=seq.addNote(64,BP(1),BD(.25),100,0,&undo);
    p.selection.clear();p.selection.add(first->state);p.selection.add(second->state);
    auto point=at(1.48,60);
    begin(point);drag(point.translated(25.f,0));release(point);
    check(near(first->getLengthBeats().inBeats(),.75)&&near(second->getLengthBeats().inBeats(),.5),
        "El borde derecho cambia ambas duraciones conservando sus diferencias");
    point=at(1.01,60);
    begin(point);drag(point.translated(-25.f,0));release(point);
    check(near(first->getStartBeat().inBeats(),.75)&&near(second->getStartBeat().inBeats(),.75)&&near(first->getEndBeat().inBeats(),1.75),
        "El borde izquierdo conserva el final del grupo");
    point=at(.95,60);
    begin(point);drag(point.translated(50.f,0));drag(point.translated(200.f,0),ModifierKeys::ctrlModifier);release(point);
    check(find(.75,60)&&find(.75,64)&&find(2.75,60)&&find(2.75,64)&&p.selection.size()==2,
        "Ctrl al arrastrar tarde devuelve los originales a su inicio y selecciona sus copias");
    auto* loose=seq.addNote(57,BP(4.10),BD(.5),86,0,&undo);
    point=at(4.3,57);begin(point);drag(point.translated(5.f,0));
    bool beforeLine=near(loose->getStartBeat().inBeats(),4.15);
    drag(point.translated(21.f,0));release(point);
    check(beforeLine&&near(loose->getStartBeat().inBeats(),4.25),"Una nota desplazada se mueve libre hasta cruzar la primera linea");
    point=at(4.44,57);begin(point);drag(point.translated(7.f,0),ModifierKeys::altModifier);release(point);
    check(near(loose->getStartBeat().inBeats(),4.32),"Alt horizontal desactiva la rejilla durante el gesto");
    point=at(4.5,57);begin(point);drag(point.translated(0,-12.f),ModifierKeys::altModifier);release(point);
    check(loose->getNoteNumber()==57&&loose->getVelocity()==98,"Alt vertical ajusta velocidad y conserva la altura");
    // Aligned notes with different velocities must have independent handles.
    point={float(56+.75*p.pixels()), p.velocityBottom()-6-second->getVelocity()*48.f/127};
    begin(point);drag(point.translated(0,6.f));release(point);
    check(second->getVelocity()<100&&first->getVelocity()==72,"Clic en marcadores de un acorde distingue las alturas de velocidad");
    app.draw=true;
    point=at(5.05,60);begin(point);drag(at(5.80,60));release(point);
    bool line=find(5,60)&&find(5.25,60)&&find(5.5,60)&&find(5.75,60);
    point=at(5.001,60);begin(point);release(point);
    check(line&&!find(5,60),"B dibuja cada paso intermedio y puede borrar desde el borde izquierdo");
    point=at(6.03,62);begin(point,ModifierKeys::altModifier);drag(at(6.8,65),ModifierKeys::altModifier);
    drag(at(6.3,65),ModifierKeys::altModifier);release(point);
    check(find(6,62)&&find(6.25,62)&&!find(6.5,62)&&!find(6.75,62)&&!find(6.25,65),
        "Alt bloquea altura al dibujar y el retroceso retrae los pasos de ese trazo");
    app.draw=false; p.selection.clear();
    auto* victim=seq.addNote(54,BP(0.),BD(1.),80,0,&undo);
    auto* incoming=seq.addNote(54,BP(2.),BD(.5),85,0,&undo);
    point=at(2.20,54);begin(point);drag(at(.95,54));release(point);
    check(near(victim->getLengthBeats().inBeats(),.75)&&near(incoming->getStartBeat().inBeats(),.75),
        "Al soltar una nota sobre la cola de otra de la misma altura se recorta la anterior");
    auto* cut=seq.addNote(51,BP(2.),BD(2.),95,0,&undo);
    point=at(2.82,51);p.lastStroke=point;p.strokeCuts.clear();p.splitNotesTo(*clip,point,true);
    p.splitNotesTo(*clip,at(3.21,51),true);
    check(near(cut->getLengthBeats().inBeats(),1.25)&&find(3.25,51)&&!find(2.75,51),
        "La cuchilla usa Ctrl para cuantizar y permite reposicionar un corte horizontal");
    p.strokeCuts.clear();
    auto* a=seq.addNote(50,BP(1),BD(.5),75,0,&undo);
    auto* b=seq.addNote(53,BP(2),BD(1),85,0,&undo);
    auto* cc=seq.addControllerEvent(BP(1.5),74,4096,&undo);
    p.selection.clear();p.selection.add(a->state);p.selection.add(b->state);
    p.timeRangeFocused=false;
    auto ruler=[&](double beat) {return Point<float>{at(beat,50).x,46.f};};
    point=ruler(3);begin(point);drag(ruler(5));release(ruler(5));
    check(near(a->getStartBeat().inBeats(),1)&&near(a->getLengthBeats().inBeats(),1)&&
          near(b->getStartBeat().inBeats(),3)&&near(b->getLengthBeats().inBeats(),2)&&near(cc->getBeatPosition().inBeats(),2),
          "El marcador fijo escala posiciones, duraciones y controlador MIDI del clip");
    undo.undo();
    check(near(a->getLengthBeats().inBeats(),.5)&&near(b->getStartBeat().inBeats(),2)&&near(cc->getBeatPosition().inBeats(),1.5),
          "Un paso de deshacer restaura todo el estiramiento");
    p.selection.clear();p.selection.add(a->state);p.selection.add(b->state);
    point=ruler(1);begin(point);drag(ruler(5));release(ruler(5));
    check(near(a->getStartBeat().inBeats(),4.5)&&near(a->getEndBeat().inBeats(),5)&&
          near(b->getStartBeat().inBeats(),3)&&near(b->getEndBeat().inBeats(),4),
          "Cruzar un marcador fijo invierte el orden y conserva duraciones positivas");
    undo.undo();p.selection.clear();p.selection.add(a->state);p.selection.add(b->state);
    point=ruler(2);begin(point);drag(ruler(2.5));release(ruler(2.5));
    check(near(a->getStartBeat().inBeats(),1)&&near(a->getEndBeat().inBeats(),1.75)&&
          near(b->getStartBeat().inBeats(),2.5)&&near(b->getEndBeat().inBeats(),3),
          "El tirador intermedio redistribuye los tiempos manteniendo ambos extremos");
    auto frozen=ValueTree(Identifier("PVLSE_FREEZE"));
    app.track()->state.addChild(frozen,-1,nullptr);
    point=ruler(3);begin(point);drag(ruler(6));release(ruler(6));
    check(near(b->getEndBeat().inBeats(),3)&&near(a->getEndBeat().inBeats(),1.75),
          "La pista congelada bloquea los marcadores de estiramiento");
    app.track()->state.removeChild(frozen,nullptr);
    p.stopAudition();app.draw=oldDraw;app.noteGrid=oldGrid;
    p.setBounds(oldBounds);app.newProject(true);
}
