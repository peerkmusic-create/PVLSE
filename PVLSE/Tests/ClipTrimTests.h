#pragma once

void Main::runClipTrimTests(const File& dir,std::function<void(bool,String)> check) {
    newProject(false);stopTimer();automation=false;showDetail=false;resized();
    edit->tempoSequence.getTempo(0)->setBpm(120);
    scrollVertical(0);leftBeat=0;pxBeat=48;arrangementGrid=GridSettings();arrangementGrid.step=.25;
    const auto file=dir.getChildFile("Recorte_Fuente.wav");
    AudioBuffer<float> source(2,96000);
    for(int c=0;c<2;++c)for(int n=0;n<source.getNumSamples();++n)
        source.setSample(c,n,float((.12+.08*n/96000.)*std::sin(.018*n+3.e-8*n*n)));
    editing::write(file,source,48000);
    MemoryBlock originalBytes;file.loadFileAsData(originalBytes);
    auto* first=tracksList()[0];
    auto wave=first->insertWaveClip("Recorte audio",file,{{TP(0),TP(4)},TD(.125)},false);
    wave->setAutoTempo(false);wave->setLoopRange({TP(0),TP(2)});wave->setOffset(TD(.125));
    const auto waveID=wave->itemID;
    auto renderPrefix=[&](const String& name){
        WavAudioFormat wav;te::Renderer::Parameters p(*edit);
        p.tracksToDo.setBit(te::getAllTracks(*edit).indexOf(first));p.audioFormat=&wav;
        p.sampleRateForAudio=48000;p.bitDepth=24;p.canRenderInMono=false;
        p.destFile=dir.getChildFile(name+".wav");p.time={TP(0),TP(.5)};p.endAllowance=TD(0);
        std::unique_ptr<AudioFormatReader> reader(format.createReaderFor(renderDetached("Recorte",p)));
        AudioBuffer<float> result(2,12000);result.clear();
        if(reader)reader->read(&result,0,12000,4096,true,true);
        return result;
    };
    auto drag=[&](float from,float to,float y,bool alt=false){
        Point<float> start(from,y),end(to,y);
        auto event=[&](Point<float> p,bool held){return MouseEvent(Desktop::getInstance().getMainMouseSource(),p,
            ModifierKeys((held?ModifierKeys::leftButtonModifier:0)|(alt?ModifierKeys::altModifier:0)),
            1,0,0,0,0,&timeline,&timeline,Time::getCurrentTime(),start,Time::getCurrentTime(),1,p!=start);};
        timeline.mouseDown(event(start,true));timeline.mouseDrag(event(end,true));timeline.mouseUp(event(end,false));
    };
    auto prefix=renderPrefix("Recorte_Antes");
    const float audioY=clipRect(*wave,0).getY()+29;
    drag(xAt(8)-2,xAt(4)-2,audioY);
    check(wave->getPosition().getEnd()==TP(2)&&wave->getPosition().getStart()==TP(0)&&wave->getPosition().getOffset()==TD(.125)
          &&wave->getFadeOut()==TD(0)&&wave->getLoopLength()==TD(2),"Borde derecho de audio recorta sin cambiar inicio, offset, periodo ni fundido");
    auto after=renderPrefix("Recorte_Despues");float error=0;
    for(int ch=0;ch<2;++ch)for(int n=0;n<after.getNumSamples();++n)error=jmax(error,std::abs(prefix.getSample(ch,n)-after.getSample(ch,n)));
    check(prefix.getMagnitude(0,prefix.getNumSamples())>.01&&error<.00001,"El audio conservado antes y despues del recorte coincide muestra a muestra dentro de 0,00001");
    drag(xAt(4),xAt(8),audioY);
    MemoryBlock bytes;file.loadFileAsData(bytes);
    check(wave->getPosition().getEnd()==TP(4)&&wave->getPosition().getOffset()==TD(.125)&&bytes==originalBytes,"Alargar el audio recupera su final con la fuente intacta");
    drag(xAt(8)-12,xAt(7)-12,audioY);
    check(wave->getFadeOut()==TD(.5)&&wave->getPosition().getEnd()==TP(4),"El punto de fundido sigue funcionando por separado del borde derecho");
    wave->setFadeOut(TD(0));

    selectTrack(1);createMidi(0,8);auto* midi=midiClip();const auto midiID=midi->itemID;
    midi->getSequence().addNote(60,BP(.5),BD(.45),101,0,nullptr);
    midi->getSequence().addNote(67,BP(2.5),BD(.7),89,0,nullptr);
    midi->getSequence().addNote(72,BP(3.5),BD(.5),80,0,nullptr);
    midi->setLoopRangeBeats({BP(0),BP(4)});midi->setOffset(TD(.125));
    auto noteState=midi->getSequence().state.createCopy();auto firstNoteTime=midi->getTimeOfContentBeat(BP(.5));
    auto neighbour=tracksList()[1]->insertMIDIClip("Siguiente",{TP(4),TP(5)},nullptr);
    showDetail=false;resized();edit->getUndoManager().clearUndoHistory();
    auto notePixels=[&]{
        Image mask(Image::ARGB,500,100,true);Graphics g(mask);g.setColour(Colours::white);
        clipedges::paintNotes(*this,g,*midi,{0,0,500,96});return mask;
    };
    auto drawing=notePixels();
    auto compare=[&](const Image& a,const Image& b,int lo,int hi){
        for(int x=lo;x<hi;++x)for(int y=0;y<100;++y)if(a.getPixelAt(x,y)!=b.getPixelAt(x,y))return false;
        return true;
    };
    auto hasNotes=[&](const Image& image,int lo,int hi){
        for(int x=lo;x<hi;++x)for(int y=0;y<100;++y)if(image.getPixelAt(x,y).getAlpha())return true;
        return false;
    };
    const float midiY=clipRect(*midi,1).getY()+12;
    drag(xAt(8),xAt(4),midiY);
    auto trimmed=notePixels();
    check(midi->getPosition().getEnd()==TP(2)&&midi->getPosition().getOffset()==TD(.125)&&midi->getTimeOfContentBeat(BP(.5))==firstNoteTime
        &&noteState.isEquivalentTo(midi->getSequence().state)&&neighbour->getPosition().getStart()==TP(4),"Recortar dos clips MIDI contiguos conserva las notas, la fase y el clip siguiente");
    check(compare(drawing,trimmed,0,192)&&hasNotes(drawing,192,384)&&!hasNotes(trimmed,192,384),"El dibujo MIDI conserva el inicio y oculta solo las repeticiones recortadas");
    drag(xAt(4)-1,xAt(8)-1,midiY);
    check(midi->getPosition().getEnd()==TP(4)&&compare(drawing,notePixels(),0,384),"Alargar de nuevo recupera las mismas notas dibujadas de las dos vueltas");
    history(false);
    check(te::findClipForID(*edit,midiID)->getPosition().getEnd()==TP(2),"Deshacer el estiramiento recupera el recorte");
    history(true);
    check(te::findClipForID(*edit,midiID)->getPosition().getEnd()==TP(4),"Rehacer recupera la duracion completa");
    drag(xAt(8)-2,xAt(5.125)-2,midiY,true);
    check(std::abs(beats(midi->getPosition().getEnd())-5.125)<1.e-7,"Alt permite recortar entre divisiones sin perder el punto de agarre");
    auto saved=dir.getChildFile("Recorte.pvlse");
    check(te::EditFileOperations(*edit).saveAs(saved,true),"Guardar proyecto con recorte");
    wave=nullptr;neighbour=nullptr;load(saved);
    auto* reopened=dynamic_cast<te::MidiClip*>(te::findClipForID(*edit,midiID));
    auto* reopenedAudio=te::findClipForID(*edit,waveID);
    check(reopened&&reopenedAudio&&noteState.isEquivalentTo(reopened->getSequence().state)&&reopened->getPosition().getOffset()==TD(.125)
        &&reopenedAudio->getPosition().getOffset()==TD(.125)&&std::abs(beats(reopened->getPosition().getEnd())-5.125)<1.e-7,"Reabrir conserva el recorte MIDI, la secuencia y los offsets de ambos clips");
    newProject(true);showDetail=true;resized();
}
