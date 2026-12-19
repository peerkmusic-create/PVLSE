{
 newProject(false,false);stopTimer();selectTrack(1);showDetail=detailMidi=true;showConsole=false;setSize(1895,1100);
 createMidi(0.,16.);midiPanelHeight=703;resized();noteGrid={};
 auto* mc=midiClip();auto& ui=*livePiano;
 auto shot=[&](String label){
    FileOutputStream stream(dir.getChildFile(label+".png"));
    return PNGImageFormat().writeImageToStream(createComponentSnapshot({0,piano.getY(),getWidth(),piano.getHeight()}),stream);
 };
 auto tap=[&](int x,int y){Point<float> pt(x,y);gesture(piano,pt,pt);};
 if(mc){
    focus=notes;auto& seq=mc->getSequence();if(!mc->isLooping())ui.setLoop();
    piano.baseNote=0;piano.rows=84;piano.fitClipWidth(*mc);piano.updatePitches();
    if(!piano.setting("pvlseHideScaleHighlight"))tap(124,10);
    check(ui.isVisible()&&ui.getWidth()==176&&piano.getX()==176&&piano.pitches.size()==84&&shot("PianoRoll"),"Panel Clip y 84 teclas visibles en 1895 px");
    check(mc->isLooping()&&std::abs(mc->getLoopLengthBeats().inBeats()-16)<.00001,"Loop de cuatro compases");
    piano.down={209,145};ui.menu();
    auto& context=static_cast<PianoPopup&>(*ui.popup);bool visible=context.isVisible()&&context.list.size()>30;
    check(visible&&photo(context,"MenuMIDI",1.0f),"Menu MIDI muestra rejilla fija y adaptable");
    for(size_t i=0;i<context.list.size();++i)if(context.list[i].id==1006){context.use(int(i));break;}
    check(noteGrid.step==.5&&!context.isVisible(),"Clic en 1/8 modifica la rejilla");noteGrid={};
    gesture(piano,{float(piano.getWidth()-2),43},{float(piano.getWidth()-2-4*piano.pixels()),43});
    check(std::abs(mc->getLoopLengthBeats().inBeats()-12.)<.001,"Arrastrar el corchete derecho del loop actualiza su longitud");
    ui.marker(LivePiano::length,16.);piano.fitClipWidth(*mc);
    auto* note=seq.addNote(60,BP(0.),BD(1.),111,0,&edit->getUndoManager());
    piano.selection.clear();piano.selection.add(note->state);
    tap(41,10);check(piano.setting("pvlseFold")&&piano.pitches.size()==1,"Fold muestra solo el tono utilizado");tap(41,10);
    tap(89,10);check(piano.setting("pvlseScaleOnly")&&piano.pitches.size()<84,"Scale filtra el teclado");tap(89,10);
    tap(122,10);check(!piano.setting("pvlseHideScaleHighlight"),"Highlight Scale activado");
    tap(ui.centre()+86,10);gesture(piano,{56,300},{470,100});
    check(ui.tab==1&&seq.getNumControllerEvents()>=12&&seq.getControllerEvents().getFirst()->getType()==1&&shot("Envelopes"),"Envelopes escribe CC1 por arrastre");
    tap(ui.centre()+145,10);gesture(piano,{57,475},{132,104});
    check(ui.tab==2&&mc->getMPEMode()&&note->state.hasProperty(te::IDs::pres)&&note->state.getNumChildren()>0&&shot("MPE"),"Presion MPE inicial y puntos por nota");
    tap(ui.centre()+25,10);
    auto point=note->state.getChild(0);double rel=point[te::IDs::b];
    ui.invoke(LivePiano::twice);check(std::abs(note->getLengthBeats().inBeats()-2.)<.0001&&std::abs(double(point[te::IDs::b])-rel*2)<.0001,"Estirar nota conserva la expresion relativa");
    ui.invoke(LivePiano::half);ui.steps=7;ui.invoke(LivePiano::addInterval);
    check(seq.getNotes().size()==2&&seq.getNotes().getLast()->getNoteNumber()==67,"Intervalo de quinta");
    for(int i=1;i<32;++i){int pitchList[]{48,55,51,60,55,63,58,51};if(i%8!=4)seq.addNote(pitchList[i%8],BP(i*.5),BD(i%4?.32:.47),72+i*13%52,0,&edit->getUndoManager());}
    piano.selection.clear();piano.rows=36;piano.baseNote=38;piano.updatePitches();shot("PianoNotas");
    int count=seq.getNotes().size();ui.invoke(LivePiano::duplicate);
    check(seq.getNotes().size()==count*2&&std::abs(mc->getLoopLengthBeats().inBeats()-32.)<.0001,"Duplicate duplica notas y longitud del loop");
    check(piano.keySelector.isVisible()&&piano.scaleSelector.isVisible()&&piano.guideMode.isVisible(),"Tonica, escala y modo visibles");
    auto* testNote=seq.addNote(93,BP(31.5),BD(.5),99,0,&edit->getUndoManager());
    piano.selection.clear(); piano.selection.add(testNote->state);piano.rangeAnchor.reset();piano.timeRangeFocused=false;
    focus=notes;duplicate();duplicate();
    auto* repeated=piano.selection.size()==1?seq.getNoteFor(piano.selection[0]):nullptr;
    check(repeated&&repeated->getStartBeat()==BP(32.5)&&repeated->getVelocity()==99&&mc->getLoopLengthBeats().inBeats()>=33.0,"Ctrl+D x2 extiende el loop y conserva la selección");
    ui.command(18);check(noteGrid.step==.125,"Rejilla estrecha a 1/32");ui.command(19);
    auto dest=dir.getChildFile("Piano.pvlse");edit->dispatchPendingUpdatesSynchronously();
    check(te::EditFileOperations(*edit).saveAs(dest,true),"Guardar edicion de piano roll");
    load(dest);stopTimer();bool present=false;
    for(auto* t:tracksList())for(auto* cl:t->getClips())if(auto* savedClip=dynamic_cast<te::MidiClip*>(cl)){
       auto& savedSeq=savedClip->getSequence();if(savedClip->getMPEMode()&&savedSeq.getNotes().size()==2*count&&savedSeq.getNumControllerEvents()>=24)
          for(auto* n:savedSeq.getNotes())if(n->state.hasProperty(te::IDs::pres)&&n->state.getNumChildren())present=true;
    }
    check(present,"Reapertura conserva notas, CC y expresion MPE");
 }else check(false,"Creacion del clip MIDI");
}
