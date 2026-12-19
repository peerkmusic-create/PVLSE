#pragma once
static void runPianoNavigationParityTests(Main& app,std::function<void(bool,String)> check){
    app.newProject(false);
    app.selectTrack(1);app.createMidi(8,24);
    auto* clip=app.midiClip();
    check(clip!=nullptr,String::fromUTF8("QA de navegación tiene clip MIDI real"));
    if(!clip)return;
    auto& p=app.piano;
    app.showDetail=true;app.detailMidi=true;app.resized();app.focus=Main::notes;
    p.active=nullptr;p.selection.clear();p.resetNavigation();
    const auto near=[](double a,double b){return std::abs(a-b)<1.e-6;};
    const auto contentTime=[&](double b){return clip->getTimeOfContentBeat(BP(b));};

    clip->setLoopRangeBeats({BP(3),BP(7)});
    check(near(p.sourceBeatAt(*clip,contentTime(0)),3.)
          && near(p.sourceBeatAt(*clip,contentTime(1.25)),4.25)
          && near(p.sourceBeatAt(*clip,contentTime(9.25)),4.25),
          String::fromUTF8("El cabezal MIDI señala la nota fuente en la primera y las siguientes vueltas de un bucle desplazado"));
    check(near(clip->getContentBeatAtTime(p.timeAtSourceBeat(*clip,4.25,contentTime(8.5))).inBeats(),9.25),
          String::fromUTF8("El cursor selecciona la repetición accesible más cercana"));
    auto& seq=clip->getSequence();
    auto* loopNote=seq.addNote(93,BP(4.25),BD(.25),100,0,nullptr);
    int matched=0;
    for(auto* rendered:clip->getSequenceLooped().getNotes())
        if(rendered->getNoteNumber()==93&&near(p.sourceBeatAt(*clip,contentTime(rendered->getStartBeat().inBeats())),4.25))++matched;
    check(matched>=2,"El cursor coincide con los ataques MIDI que genera el motor en repeticiones sucesivas");
    seq.removeNote(*loopNote,nullptr);
    p.fitClipWidth(*clip);
    check(near(p.viewStart,3)&&near(p.viewBeats,4),"Abrir el editor encuadra el bucle y su origen real");
    clip->setLoopRangeBeats({});
    clip->setStart(contentTime(2),true,false);
    check(near(p.sourceBeatAt(*clip,clip->getPosition().getStart()),2.),
          String::fromUTF8("Un recorte por la izquierda conserva la posición del material MIDI"));
    auto& sequence=clip->getSequence();
    auto* note=sequence.addNote(76,BP(4),BD(.5),100,0,nullptr);
    auto* other=sequence.addNote(79,BP(6),BD(1.),100,0,nullptr);
    p.selection.add(note->state);p.selection.add(other->state);
    p.baseNote=35;p.rows=18;p.viewStart=0;p.viewBeats=16;p.updatePitches();
    p.zoomPitchSelection();
    check(p.pitches.contains(76)&&p.pitches.contains(79)&&p.pitches.size()==4&&near(p.viewBeats,16),
          "El zoom en la regla de notas encuadra solo las alturas elegidas");
    p.zoomTimeSelection();
    check(near(p.viewStart,4)&&near(p.viewBeats,3)&&p.pitches.size()==4,
          String::fromUTF8("El zoom en la regla de tiempo encuadra el primer ataque y el último final seleccionados"));
    p.zoomBack();p.zoomBack();
    check(near(p.viewBeats,16)&&p.baseNote==35&&p.rows==18,"X restaura las dos vistas previas en orden");
    p.rangeAnchor=5.5;p.rangeClipID=clip->itemID;p.timeRangeFocused=true;p.moveInsertMarker(*clip,5.75);
    p.zoomTimeSelection();
    check(near(p.viewStart,5.5)&&near(p.viewBeats,.25),"Z utiliza el intervalo local seleccionado aun con otras notas en el clip");
    p.selection.clear();p.rangeAnchor.reset();p.timeRangeFocused=false;
    const auto viewSize=p.getBounds();
    p.setSize(360,250);p.viewStart=3;p.viewBeats=1024;
    check(near(p.viewBeats*p.pixels(),304.),String::fromUTF8("La escala sigue siendo exacta por debajo de un píxel por pulso"));
    p.viewStart=4;p.viewBeats=8;p.baseNote=48;p.rows=24;p.updatePitches();
    auto event=[&](int mods,Point<float> pt){
        return MouseEvent(Desktop::getInstance().getMainMouseSource(),pt,ModifierKeys(mods),1,0,0,0,0,
                          &p,&p,Time::getCurrentTime(),pt,Time::getCurrentTime(),1,false);
    };
    const Point<float> at{132,90};
    const double beatUnderPointer=p.viewStart+(at.x-56.)/p.pixels();
    MouseWheelDetails wheel{};wheel.deltaY=.5f;
    p.mouseWheelMove(event(ModifierKeys::ctrlModifier,at),wheel);
    check(near(p.viewBeats,4)&&near(p.viewStart+(at.x-56.)/p.pixels(),beatUnderPointer),
          String::fromUTF8("Ctrl y rueda mantienen el pulso bajo el ratón al ampliar"));
    const int pitch=p.pitchAt(at.y);
    p.mouseWheelMove(event(ModifierKeys::altModifier,at),wheel);
    check(p.rows==12&&std::abs(p.pitchAt(at.y)-pitch)<=1,
          String::fromUTF8("Alt y rueda amplían la altura de las teclas alrededor del puntero"));
    p.baseNote=0;p.rows=128;p.updatePitches();
    p.mouseWheelMove(event(0,at),wheel);
    check(p.baseNote==0&&p.pitches.getLast()==127,String::fromUTF8("El desplazamiento no pierde la última nota MIDI"));
    check(pianoGrid::label(3.,3,1.)=="2.1"&&pianoGrid::label(1.5,4,.25)=="1.2.3",
          String::fromUTF8("La regla identifica el siguiente compás ternario y las semicorcheas"));
    p.fitClipWidth(*clip);
    auto& overview=p.overview;
    const auto full=p.clipViewRange(*clip);
    const int width=overview.getWidth();
    check(overview.getY()==p.velocityBottom()&&overview.getBottom()==p.getHeight()&&width==p.getWidth()-56,
          "La vista general ocupa su propia franja y conserva el carril de velocidad");
    auto dragOverview=[&](int from,int to){
        const Point<float> origin{float(from),7.f};
        auto mouse=[&](int x,bool held){
            return MouseEvent(Desktop::getInstance().getMainMouseSource(),{float(x),7.f},ModifierKeys(held?ModifierKeys::leftButtonModifier:0),
                              1,0,0,0,0,&overview,&overview,Time::getCurrentTime(),origin,Time::getCurrentTime(),1,x!=from);
        };
        overview.mouseDown(mouse(from,true));overview.mouseDrag(mouse(to,true));overview.mouseUp(mouse(to,false));
    };
    dragOverview(width-1,width/2);
    const auto halfWidth=p.viewBeats;
    check(near(p.viewStart,full.getStart())&&halfWidth<full.getLength()*.6&&halfWidth>full.getLength()*.4,
          "El borde derecho de la vista general cambia el zoom sin mover su borde izquierdo");
    dragOverview(width/4,width/2);
    check(p.viewStart>full.getStart()+1&&near(p.viewBeats,halfWidth),
          "Arrastrar el interior del selector desplaza el encuadre sin alterar su ancho");
    const auto fixedEnd=p.viewStart+p.viewBeats;
    const auto leftEdge=roundToInt((p.viewStart-full.getStart())/full.getLength()*width);
    dragOverview(leftEdge,leftEdge+width/8);
    check(near(p.viewStart+p.viewBeats,fixedEnd)&&p.viewBeats<halfWidth,
          "El borde izquierdo permite ampliar manteniendo fijo el final de la vista");
    p.setBounds(viewSize);app.newProject(false);
}
