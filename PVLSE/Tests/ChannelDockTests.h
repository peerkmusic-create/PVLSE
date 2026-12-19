#pragma once
void Main::runChannelDockTests(const File& dir,std::function<void(bool,String)> check)
{
    newProject(false);
    showDetail=false;showReturns=true;showSends=true;resized();
    auto all=tracksList();const auto regular=visibleTracks();auto rows=returnRows();
    if(regular.size()!=2||rows.size()!=2){check(false,"Plantilla con dos pistas y dos retornos");return;}
    const auto aId=all[rows[0]]->itemID,bId=all[rows[1]]->itemID;
    auto* reverb=all[rows[0]]->pluginList.findFirstPluginOfType<pvfx::Effect>();
    auto* delay=all[rows[1]]->pluginList.findFirstPluginOfType<pvfx::Effect>();
    check(reverb&&delay&&reverb->getPluginType()=="pv37_verb"&&delay->getPluginType()=="pv37_echo"&&reverb->val(8)==100&&delay->val(9)==100&&delay->val(2)==6,
          "Retornos de plantilla A Reverb y B Delay con efectos nativos en paralelo");
    auto event=[&](Point<float> pt,Point<float> down,int mods) {
        const auto now=Time::getCurrentTime();
        return MouseEvent(Desktop::getInstance().getMainMouseSource(),pt,ModifierKeys(mods),1,0,0,0,0,&timeline,&timeline,now,down,now,1,false);
    };
    auto click=[&](Point<float> pt,int mods=0) {
        timeline.mouseDown(event(pt,pt,mods|ModifierKeys::leftButtonModifier));timeline.mouseUp(event(pt,pt,mods));
    };
    auto drag=[&](Point<float> start,Point<float> end) {
        timeline.mouseDown(event(start,start,ModifierKeys::leftButtonModifier));
        timeline.mouseDrag(event(end,start,ModifierKeys::leftButtonModifier));
        timeline.mouseUp(event(end,start,0));
    };
    auto& testTr=edit->getTransport();
    const auto previousRange=testTr.getLoopRange();
    const double previousMarker=marker;
    testTr.setLoopRange({TP(seconds(2)),TP(seconds(6))});
    marker=9;
    click({float(xAt(4)),27.f});
    check(std::abs(marker-2.)<.0001,"Pulsar la franja fija el siguiente inicio en el primer beat del loop");
    testTr.setLoopRange(previousRange);marker=previousMarker;loopFocused=false;
    int cw=contentWidth();
    setTrackBaseHeight(0,148);setTrackBaseHeight(1,111);
    click({float(cw+14),float(trackY(0)+11)});
    check(trackBaseHeight(0)==foldedHeight&&trackBaseHeight(1)==111,"Un clic pliega solamente el canal elegido");
    click({float(cw+14),float(trackY(0)+11)});
    check(trackBaseHeight(0)==148,"Desplegar recupera la altura personalizada");
    click({float(cw+14),float(trackY(0)+11)},ModifierKeys::altModifier);
    check(trackBaseHeight(0)==foldedHeight&&trackBaseHeight(1)==foldedHeight,"Alt y clic pliega todas las pistas");
    click({float(cw+14),float(trackY(1)+11)},ModifierKeys::altModifier);
    check(trackBaseHeight(0)==148&&trackBaseHeight(1)==111,"Alt y clic recupera las alturas independientes");
    const int dock=returnDockTop();selectTrack(0);
    for(int i=0;i<10;++i){selectHeader(0,ModifierKeys());duplicateTracks();}
    scrollVertical(999999);updateScrollRanges();
    rows=returnRows();all=tracksList();
    check(returnDockTop()==dock&&all[rows[0]]->itemID==aId&&all[rows[1]]->itemID==bId&&trackAtY(dock+8)==rows[0],
          "Diez duplicaciones y scroll al final conservan A y B anclados al master");
    const int gap=trackAreaBottom()+dropHeight/2;
    check(onDropArea(gap)&&trackAtY(gap)<0&&trackAtY(trackAreaBottom()-1)==visibleTracks().getLast(),
          "La ultima pista y la zona de arrastre siguen accesibles con scroll al final");
    const int n=visibleTracks().size();
    timeline.itemDropped({itemDescription({"Utility",Utility::xmlTypeName}),&timeline,{80,gap}});
    check(visibleTracks().size()==n+1&&track()->pluginList.findFirstPluginOfType<Utility>()&&returnRows().size()==2,
          "Soltar un dispositivo en el margen crea una pista nueva");
    auto wav=dir.getChildFile("DropMargin.wav");wav.deleteFile();
    {AudioBuffer<float> data(2,2400);data.clear();data.setSample(0,100,.5f);data.setSample(1,100,.5f);
     WavAudioFormat format;auto out=wav.createOutputStream();std::unique_ptr<AudioFormatWriter> w(format.createWriterFor(out.release(),48000,2,24,{},0));
     if(w)w->writeFromAudioSampleBuffer(data,0,data.getNumSamples());}
    timeline.filesDropped({wav.getFullPathName()},0,trackAreaBottom()+10);
    check(visibleTracks().size()==n+2&&track()->getClips().size()==1,"Soltar un WAV en el margen crea una pista con su clip");
    click({float(contentWidth()+45),float(trackAreaBottom()+12)});
    rows=returnRows();all=tracksList();
    check(rows.size()==3&&int(all[rows[2]]->state["pvlseReturn"])==2,"El boton de nuevo retorno crea C en el bloque fijo");
    scrollVertical(0);setTrackBaseHeight(0,104);selectHeader(0,ModifierKeys());all=tracksList();
    const float y=float(trackY(0)+89);
    check(timeline.sendHit(0,35,89)==0&&timeline.sendHit(0,94,89)==1&&timeline.sendHit(0,154,89)==2,
          "A B y C se pueden ajustar en la cabecera de altura normal");
    drag({float(channelControlsLeft()+98),y},{float(channelControlsLeft()+98),y-70});
    auto* send=all[0]->getAuxSendPlugin(1);
    check(send&&send->getGainDb()>-99&&!all[0]->getAuxSendPlugin(0)&&!all[1]->getAuxSendPlugin(1),
          "Arrastrar el valor de B cambia solo el envio B de esa pista");
    timeline.mouseDoubleClick(event({float(channelControlsLeft()+98),y},{float(channelControlsLeft()+98),y},0));
    check(send&&send->getGainDb()<=-99,"Doble clic devuelve el envio a silencio");
    for(int k=0;k<8;++k)addTrack(false);
    for(int k=0;k<3;++k){selectTrack(k);setTrackBaseHeight(k,104);}
    scrollVertical(0);auto* target=tracksList()[returnRows()[0]];
    setSend(tracksList()[0],target,-12.f,false);setSend(tracksList()[1],tracksList()[returnRows()[1]],-18.f,false);
    foldRows(2,false);
    auto saved=dir.getChildFile("ChannelDockRoundTrip.pvlse");saved.deleteFile();
    bool persisted=te::EditFileOperations(*edit).saveAs(saved,true);if(persisted)load(saved);
    check(persisted&&returnRows().size()==3&&rowFolded(*tracksList()[2])&&tracksList()[0]->getAuxSendPlugin(0)&&
          std::abs(tracksList()[0]->getAuxSendPlugin(0)->getGainDb()+12)<.02,"Guardar y reabrir conserva plegado, retornos y niveles de envio");
    // Give the captured arrangement audible instruments and two recognisable patterns.
    for(int lane=0;lane<2;++lane){
        selectTrack(visibleTracks()[lane]);auto* t=track();t->setName(lane==0?"Kick":"Acid");
        t->state.setProperty("pvlseMidi",true,nullptr);
        t->setColour(lane==0?palette::accent:Colour(0xff7ebcdd));
        auto type=lane==0?KickInstrument::xmlTypeName:AcidInstrument::xmlTypeName;
        t->pluginList.insertPlugin(edit->getPluginCache().createNewPlugin(type,{}),0,nullptr);
        createMidi(lane==0?0:8,lane==0?32:24);
        for(int step=0;step<(lane==0?32:16);++step)
            midiClip()->getSequence().addNote(lane==0?36:36+(step*7)%12,BP(step),BD(lane==0?.23:.53),106,0,&edit->getUndoManager());
    }
    selected.clear();showDetail=false;resized();scrollVertical(0);selectTrack(0);
    auto png=dir.getChildFile("PVLSE_0.5.17_Canales.png");png.deleteFile();
    if(auto out=png.createOutputStream())PNGImageFormat().writeImageToStream(timeline.createComponentSnapshot(timeline.getLocalBounds()),*out);
    // Measure the tail of the same isolated impulse via each new auxiliary bus.
    newProject(false);importFiles({wav.getFullPathName()},0,0);
    auto tail=[&](String label){
        WavAudioFormat fmt;te::Renderer::Parameters rp(*edit);
        rp.tracksToDo.setRange(0,te::getAllTracks(*edit).size(),true);rp.audioFormat=&fmt;
        rp.destFile=dir.getChildFile("Impulse-"+label+".wav");rp.destFile.deleteFile();
        rp.sampleRateForAudio=48000;rp.bitDepth=24;rp.canRenderInMono=false;rp.time={TP(0),TP(1)};rp.endAllowance=TD(0);
        auto file=renderDetached("Verificar retorno",rp);
        std::unique_ptr<AudioFormatReader> reader(format.createReaderFor(file));
        if(!reader)return -1.f;
        AudioBuffer<float> signal(2,45000);signal.clear();reader->read(&signal,0,45000,2400,true,true);
        return signal.getMagnitude(0,45000);
    };
    all=tracksList();rows=returnRows();
    const float dry=tail("seco");
    setSend(all[0],all[rows[0]],0,false);const float verb=tail("reverb");
    setSend(all[0],all[rows[0]],-100,false);setSend(all[0],all[rows[1]],0,false);const float echo=tail("delay");
    Logger::writeToLog("Cola medida seco="+String(dry,7)+" reverb="+String(verb,7)+" delay="+String(echo,7));
    check(dry>=0&&dry<.00002f&&verb>.00002f&&echo>.001f,
          "Render de impulso: silencio tras la senal seca, cola de reverb por A y repeticion por B");
    newProject(false,false);
    auto old=dir.getChildFile("SinRetornos.pvlse");old.deleteFile();te::EditFileOperations(*edit).saveAs(old,true);load(old);
    check(returnRows().isEmpty(),"Abrir una sesion anterior sin retornos conserva su mezcla original");
    newProject(true);
}
