void Main::runPaintTests(const File& dir, std::function<void(bool,String)> check)
{
    newProject(true);
    bool geometryMatches = true;
    setTrackBaseHeight(0, 176);
    scrollVertical(60);
    auto layout = buildTrackLayout();
    for (int i : layout.visible)
        geometryMatches &= layout.top[i] == trackY(i) && layout.totalHeight[i] == trackHeight(i);
    check(geometryMatches, "Geometria de pintado preserva alturas variables y desplazamiento");

    auto* midi=dynamic_cast<te::MidiClip*>(tracksList()[0]->getClips()[0]);
    midi->setStart(TP(seconds(8)),false,true);
    auto file=dir.getChildFile("Clip_Export.mid");
    bool written=clipmidi::write(*midi,file);
    MidiFile smf;
    FileInputStream input(file);
    const bool decoded=written && smf.readFrom(input) && smf.getNumTracks()==1 && smf.getTimeFormat()==960;
    int notes=0; double first=-1,lastOff=-1;
    if(decoded) {
        const auto* track=smf.getTrack(0);
        for(int i=0;i<track->getNumEvents();++i) {
            const auto& message=track->getEventPointer(i)->message;
            if(message.isNoteOn()) { if(!notes)first=message.getTimeStamp(); ++notes; }
            if(message.isNoteOff()) lastOff=message.getTimeStamp();
        }
    }
    check(decoded && notes==16 && first==0 && lastOff==14592 && smf.getLastTimestamp()==15360,
          "Exportar SMF desde otro compas conserva 16 notas, silencios y longitud hasta el final");
    midi->setStart(TP(0),false,true);

    const float scale = 32;
    pxBeat=scale; leftBeat=0; follow=false;
    updateTransportDisplay(3.,true,false);
    check(lastTransportX == int(xAt(3.)), "Cursor de Arrangement situado en el mismo pixel que el transporte");
    updateTransportDisplay(3.,false,false);
    check(lastTransportX == -1, "Detener transporte retira el cursor de lectura");

    // Same scene and same software renderer, including one prepared audio thumbnail.
    // Timing is descriptive, not a pass threshold for different CI machines and drivers.
    auto* destination=tracksList()[2];
    const auto source=dir.getChildFile("Perc_Loop_160bpm.wav");
    auto clip=destination->insertWaveClip("Loop 160",source,{{TP(0),TP(2)},TD(0)},false);
    if(clip) clip->setAutoTempo(false);
    if(!clip) { check(false,"Fixture de onda para repintado parcial"); return; }
    scrollVertical(0);
    setTrackBaseHeight(0,70);setTrackBaseHeight(1,70);
    auto* peakData=thumbnail(*clip);
    for(int n=0;peakData && !peakData->isFullyLoaded() && n<100;++n)
        MessageManager::getInstance()->runDispatchLoopUntil(10);
    Image canvas(Image::ARGB,timeline.getWidth(),timeline.getHeight(),true);
    auto render = [&](bool partial) {
        const auto start=Time::getMillisecondCounterHiRes();
        for(int i=0;i<24;++i) {
            Graphics g(canvas);
            if(partial) g.reduceClipRegion(8+i*2,0,3,masterTop());
            timeline.paint(g);
        }
        return Time::getMillisecondCounterHiRes()-start;
    };
    const auto full=render(false);
    Image reference=canvas.createCopy();
    Graphics(canvas).fillAll(Colours::magenta);
    const auto strip=render(true);
    int maxDifference=0, worstX=0, worstY=0;
    for(int x=8;x<57;++x) for(int y=0;y<masterTop();++y) {
        auto a=canvas.getPixelAt(x,y), b=reference.getPixelAt(x,y);
        int delta=std::max({std::abs(a.getRed()-b.getRed()),std::abs(a.getGreen()-b.getGreen()),
                            std::abs(a.getBlue()-b.getBlue()),std::abs(a.getAlpha()-b.getAlpha())});
        if(delta>maxDifference){maxDifference=delta;worstX=x;worstY=y;}
    }
    Logger::writeToLog("Paint max channel difference="+String(maxDifference)+" x="+String(worstX)+" y="+String(worstY));
    // JUCE blends antialiased masks in 8-bit channels. A narrow clip can
    // round one code value differently from the full-width software render.
    const bool same = maxDifference<=1;
    if(!peakData || !peakData->isFullyLoaded())Logger::writeToLog("Missing thumbnail for paint test: "+clip->getAudioFile().getFile().getFullPathName());
    check(peakData && peakData->isFullyLoaded() && same, "Redibujar franjas con audio y MIDI conserva el cuadro completo dentro de un nivel por canal");
    dir.getChildFile("pintado.txt").replaceWithText("24 cuadros / software / mismo proyecto\nCompleto ms: "+String(full,2)+"\nFranja cursor ms: "+String(strip,2)+"\nDiferencia maxima por canal de 8 bits: "+String(maxDifference)+"\n");
}
