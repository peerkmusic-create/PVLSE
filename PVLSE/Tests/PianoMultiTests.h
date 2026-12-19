#pragma once
static void runPianoMultiTests(Main& app,std::function<void(bool,String)> check) {
    auto& p=app.piano;
    const auto oldBounds=p.getBounds();
    const auto oldDraw=app.draw;
    app.newProject(false);
    app.selectTrack(0);app.createMidi(4,20);auto* first=app.midiClip();
    app.selectTrack(1);app.createMidi(8,20);auto* second=app.midiClip();
    if(!first||!second){check(false,"Preparar dos clips MIDI para editar en capas");return;}
    app.draw=false;first->setName("Base");second->setName("Respuesta");
    auto* chord=first->getSequence().addNote(52,BP(1),BD(1),100,0,nullptr);
    auto* echo=second->getSequence().addNote(62,BP(3),BD(.5),90,0,nullptr);
    second->getSequence().addNote(71,BP(7),BD(.5),80,0,nullptr);
    second->setLoopRangeBeats({BP(2),BP(6)});second->setOffset(TD(app.seconds(1)));
    app.selectClip(first);
    auto click=[&](Component& target,Point<float> pt,int modifiers){
        auto now=Time::getCurrentTime();
        return MouseEvent(Desktop::getInstance().getMainMouseSource(),pt,ModifierKeys(modifiers|ModifierKeys::leftButtonModifier),
                         1,0,0,0,0,&target,&target,now,pt,now,1,false);
    };
    auto r=app.clipRect(*second,1);
    auto ctrl=click(app.timeline,{r.getX()+12,r.getY()+9},ModifierKeys::ctrlModifier);
    app.timeline.mouseDown(ctrl);app.timeline.mouseUp(ctrl);
    check(app.selected.size()==2 && app.midiClip()==first && app.track()==first->getTrack(),
          "Ctrl+clic en Arrangement mantiene los dos clips MIDI y el canal de edicion");
    p.setSize(856,436);p.viewStart=0;p.viewBeats=16;p.rows=30;p.baseNote=45;p.updatePitches();
    std::vector<double> positions;
    bool hiddenNote=false;
    pianoLayers::visit(p,p.getLocalBounds(),[&](const pianoLayers::ProjectedNote& event){
        if(&event.note==echo)positions.push_back((event.bounds.getX()-56.)/p.pixels()+p.viewStart);
        else hiddenNote=true;
    });
    check(positions.size()==3 && std::abs(positions[0]-4)<.001 && std::abs(positions[1]-8)<.001 &&
          std::abs(positions[2]-12)<.001 && !hiddenNote,
          "Capas MIDI proyectan las tres repeticiones por compas, con offset y limites de loop");
    auto notePoint=Point<float>(float(56+(8.2-p.viewStart)*p.pixels()),51.f+(p.pitchRow(62)+.5f)*p.noteHeight());
    auto selectEcho=click(p,notePoint,0);p.mouseDown(selectEcho);p.mouseUp(selectEcho);
    check(app.selected.size()==2&&app.midiClip()==second&&app.track()==second->getTrack()&&p.selection.contains(echo->state),
          "Clic en una nota de otra capa enfoca su pista y conserva la multiseleccion");
    if(app.midiClip()==second){
        app.keyPressed(KeyPress(KeyPress::upKey,ModifierKeys(),0));
        check(echo->getNoteNumber()==63&&chord->getNoteNumber()==52&&first->getSequence().getNotes().size()==1,
              "Flecha edita exclusivamente la nota del clip enfocado");
        check(std::abs(pianoLayers::activeOrigin(p,*second)+3-12)<.001 && p.minimumViewStart()<0,
              "Cambiar foco mantiene la repeticion pulsada y permite navegar hasta el clip anterior");
    }
    app.timeline.mouseDown(ctrl);app.timeline.mouseUp(ctrl);
    check(app.selected.size()==1&&app.midiClip()==first&&app.track()==first->getTrack(),
          "Segundo Ctrl+clic retira una capa y recupera el foco del clip restante");
    app.draw=oldDraw;p.setBounds(oldBounds);
}
