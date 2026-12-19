#pragma once
// DSP fixtures adapted from SoundCraft v0.20.1 tests/it/transients.rs and offline_normalize.rs (MIT).
void Main::runEditingTests(const File& dir,std::function<void(bool,String)> check){
    using soundcraft::Note;
    check(std::abs(soundcraft::nearestSwing(.25,.25,1.)-1./3.)<1.e-9,"Swing busca la linea desplazada mas cercana");
    check(std::abs(soundcraft::nearestSwing(.49,.25,1.)-.5)<1.e-9,"Swing no desplaza los tiempos pares");
    std::vector<Note> notes{{0,.2,60,60,1},{.5,.3,60,100,1},{.5,.3,64,100,1},{1,.2,67,120,1}};
    auto first=notes,second=notes,third=notes;soundcraft::humanize(first,.02,10,1234);soundcraft::humanize(second,.02,10,1234);soundcraft::humanize(third,.02,10,9876);
    bool same=true,different=false,bounded=true;for(size_t i=0;i<notes.size();++i){same&=first[i].start==second[i].start&&first[i].velocity==second[i].velocity;different|=first[i].start!=third[i].start||first[i].velocity!=third[i].velocity;bounded&=std::abs(first[i].start-notes[i].start)<=.020001&&std::abs(first[i].velocity-notes[i].velocity)<=10&&first[i].start>=0;}
    check(same&&different&&bounded,"Humanizacion reproducible por semilla con limites de tiempo y velocidad");
    soundcraft::velocityRamp(notes,20,120);check(notes[0].velocity==20&&notes[1].velocity==70&&notes[2].velocity==70&&notes[3].velocity==120,"Rampa de velocidad mantiene acordes y extremos");
    soundcraft::legato(notes,.01);check(std::abs(notes[0].length-.49)<1.e-9&&std::abs(notes[1].length-.49)<1.e-9&&std::abs(notes[3].length-.2)<1.e-9,"Legato busca el siguiente inicio distinto y conserva la ultima nota");
    std::vector<Note> overlaps{{0,2,60,100,1},{1,2,60,100,1},{.4,2,60,100,2},{.3,2,64,100,1}};soundcraft::removeOverlaps(overlaps);
    check(std::abs(overlaps[0].length-1.)<1.e-9&&overlaps[2].length==2&&overlaps[3].length==2,"Quitar solapamientos respeta tono y canal MIDI");
    AudioBuffer<float> audio(2,4);audio.clear();audio.setSample(0,0,.25f);audio.setSample(0,1,-.5f);audio.setSample(1,0,.125f);soundcraft::normalize(audio,0);
    check(std::abs(audio.getSample(0,1)+1)<1.e-6&&std::abs(audio.getSample(1,0)-.25f)<1.e-6,"Normalizacion enlaza canales y conserva la relacion estereo");
    audio.clear();soundcraft::normalize(audio,-1);check(soundcraft::peak(audio)==0,"Normalizacion conserva el silencio");
    audio.setSample(0,0,1.e-44f);audio.setSample(0,1,-1.e-44f);soundcraft::normalize(audio,0);check(std::isfinite(audio.getSample(0,0))&&std::abs(soundcraft::peak(audio)-1)<1.e-3,"Normalizacion de valores subnormales no genera infinito");
    audio.clear();audio.setSample(0,0,.2f);audio.setSample(0,1,.4f);audio.setSample(0,2,std::numeric_limits<float>::quiet_NaN());audio.setSample(0,3,.6f);soundcraft::removeDC(audio);
    check(std::abs(audio.getSample(0,0)+.2)<1.e-6&&std::abs(audio.getSample(0,3)-.2)<1.e-6&&audio.getSample(0,2)==0,"Eliminar DC usa media finita y sanea muestras invalidas");
    AudioBuffer<float> silence(2,100);silence.clear();for(int i=10;i<20;++i)silence.setSample(0,i,.5f);for(int i=60;i<70;++i)silence.setSample(1,i,.5f);
    soundcraft::SilenceScan scan(-40,10);scan.push(silence);auto ranges=scan.finish(2,3);check(ranges.size()==2&&ranges[0]==std::pair<int64_t,int64_t>{8,23}&&ranges[1]==std::pair<int64_t,int64_t>{58,73},"Separacion por silencio detecta ambos canales y aplica margenes");
    soundcraft::SilenceScan streaming(-40,10);AudioBuffer<float> block(2,37);for(int c=0;c<2;++c)block.copyFrom(c,0,silence,c,0,37);streaming.push(block);block.setSize(2,63);for(int c=0;c<2;++c)block.copyFrom(c,0,silence,c,37,63);streaming.push(block);
    check(streaming.finish(2,3)==ranges,"Detector de silencio conserva regiones a traves de bloques");
    soundcraft::PeakMeter meter;meter.feedDb(-3,0);meter.feedDb(-100,.1f);check(std::abs(meter.level+5)<1.e-6&&meter.held==-3,"Medidor cae 20 dB por segundo y retiene el pico");meter.feedDb(0,.1f);check(meter.clipped,"Medidor enclava sobrecarga a escala completa");meter.reset();check(!meter.clipped&&meter.held==soundcraft::minDb,"Reinicio del medidor borra pico y sobrecarga");

    const double sr=48000;AudioBuffer<float> drums(2,192000);drums.clear();std::vector<int> onsets;uint32_t randomState=7;
    auto noise=[&]{randomState^=randomState<<13;randomState^=randomState>>17;randomState^=randomState<<5;return float(double(randomState)/double(UINT32_MAX)*2.-1.);};
    for(double start=.3;start<3.5;start+=.56)for(int hit=0;hit<4;++hit){int at=int((start+.14*hit)*sr);if(at>=drums.getNumSamples())continue;onsets.push_back(at);float level=hit?.09f:.9f,decay=hit?.03f:.04f,prev=0;
        for(int i=0;i<int(decay*6*sr)&&at+i<drums.getNumSamples();++i){float white=noise(),v=level*(white-prev)*std::exp(-float(i)/float(sr)/decay);prev=white;int left=int(decay*6*sr)-i;if(left<1440)v*=float(.5-.5*std::cos(MathConstants<double>::pi*left/1440));drums.addSample(0,at+i,v);drums.addSample(1,at+i,-v);}}
    auto transients=soundcraft::detectTransients(drums,sr,.5);bool aligned=transients.size()==onsets.size();for(size_t i=0;i<jmin(transients.size(),onsets.size());++i)aligned&=std::abs(transients[i]-onsets[i])<=48;
    check(aligned,"Detector SuperFlux identifica golpes fuertes y suaves con canales en contrafase");
    AudioBuffer<float> sustained(1,144000);for(int i=0;i<sustained.getNumSamples();++i){double t=i/sr;sustained.setSample(0,i,float(.2*std::sin(2*MathConstants<double>::pi*220*t)*jmin(1.,t/.4)));}
    auto stable=soundcraft::detectTransients(sustained,sr,.5);check(std::none_of(stable.begin(),stable.end(),[](int at){return at>24000;}),"Tono sostenido no genera cortes falsos tras el ataque");
    check(soundcraft::detectTransients(drums,std::numeric_limits<double>::quiet_NaN(),.5).empty(),"Detector rechaza frecuencia de muestreo invalida");
    check(soundcraft::detectTransients(drums,sr,.5,[](double){return false;}).empty(),"Analisis de transitorios admite cancelacion");

    AudioBuffer<float> tone(2,240000);for(int c=0;c<2;++c)for(int i=0;i<tone.getNumSamples();++i)tone.setSample(c,i,float(.1*std::sin(2*MathConstants<double>::pi*997*i/sr)));
    soundcraft::LoudnessMeter loudness;loudness.prepare(sr,2);for(int i=0;i<tone.getNumSamples();i+=257)loudness.process(tone,i,jmin(257,tone.getNumSamples()-i));
    check(std::abs(loudness.integrated()+20)<.1&&std::abs(loudness.momentary()+20)<.1&&std::abs(loudness.shortTerm()+20)<.1,"Loudness mide tono estereo 997 Hz a -20 LUFS en bloques irregulares");
    check(std::abs(loudness.truePeakDb()+20)<.2,"Pico real del tono de referencia coincide con -20 dBTP");
    AudioBuffer<float> quiet(2,48000);quiet.clear();for(int i=0;i<20;++i)loudness.process(quiet,0,quiet.getNumSamples());
    check(std::abs(loudness.integrated()+20)<.2&&loudness.momentary()<-100,"Puertas de loudness excluyen veinte segundos de silencio");
    loudness.reset();check(loudness.integrated()==soundcraft::minDb&&loudness.truePeakDb()==soundcraft::minDb,"Reinicio de loudness borra el historial y el pico real");
    AudioBuffer<float> intersample(1,48000);for(int i=0;i<48000;++i)intersample.setSample(0,i,float(std::sin(2*MathConstants<double>::pi*(.25*(i%4)+.125))));
    loudness.prepare(sr,1);loudness.process(intersample,0,48000);check(soundcraft::peak(intersample)<.71&&loudness.truePeakDb()>-.5,"Sobremuestreo 4x detecta picos entre muestras que el peak normal no ve");

    newProject(false);auto location=addLocator("Entrada",4);auto selection=addLocator("Break",8,16);recallLocator(selection);check(marker==8&&selA==8&&selB==16&&std::abs(beats(edit->getTransport().getLoopRange().getEnd())-16)<1.e-7,"Localizador de seleccion recupera rango y loop");
    stepLocator(-1);check(std::abs(beats(edit->getTransport().getPosition())-4)<1.e-7,"Localizador anterior mueve el transporte");stepLocator(1);check(std::abs(beats(edit->getTransport().getPosition())-8)<1.e-7,"Localizador siguiente mueve el transporte");
    edit->getUndoManager().clearUndoHistory();addLocator("Undo",24);keyPressed(KeyPress('z',ModifierKeys::ctrlModifier,0));check(locatorRoot(false).getNumChildren()==2,"Deshacer elimina solo el localizador creado");
    auto projectFile=dir.getChildFile("Editing_Locators.pvlse");te::EditFileOperations(*edit).saveAs(projectFile,true);load(projectFile);check(locatorRoot(false).getNumChildren()==2&&locatorRoot(false).getChild(1)["name"].toString()=="Break","Localizadores y nombres persisten al reabrir");
    selectTrack(1);createMidi(0,4);auto* midi=midiClip();auto* n1=midi->getSequence().addNote(60,BP(0),BD(.2),80,0,&edit->getUndoManager());auto* n2=midi->getSequence().addNote(64,BP(1),BD(.2),90,0,&edit->getUndoManager());piano.selection.clear();piano.selection.add(n1->state);edit->getUndoManager().clearUndoHistory();
    applyMidiTool(2,0,22,100,1);check(n1->getVelocity()==22&&n2->getVelocity()==90,"Transformacion MIDI modifica solo la seleccion");keyPressed(KeyPress('z',ModifierKeys::ctrlModifier,0));check(n1->getVelocity()==80,"Deshacer recupera la velocidad MIDI anterior");

    auto source=dir.getChildFile("Editing_Source.wav");AudioBuffer<float> sourceAudio(2,96000);sourceAudio.clear();for(int c=0;c<2;++c)for(int i=4800;i<14400;++i)sourceAudio.setSample(c,i,.2f);for(int c=0;c<2;++c)for(int i=48000;i<57600;++i)sourceAudio.setSample(c,i,.2f);
    check(editing::write(source,sourceAudio,sr),"Fixture de audio float para procesados y relocalizacion");MemoryBlock originalData;source.loadFileAsData(originalData);selectTrack(0);auto firstClip=track()->insertWaveClip("Audio",source,{{TP(0),TP(2)},TD(0)},false);firstClip->setAutoTempo(false);selectClip(firstClip.get());detailMidi=true;refreshEditing();check(clipEditor.isVisible()&&!piano.isVisible(),"Clip de audio abre su editor propio en el panel inferior");
    {
        const auto duration = firstClip->getPosition().getLength();
        clipEditor.sourceKey.setSelectedId(10,sendNotificationSync);
        check(firstClip->getPitchChange()==0 && clipEditor.destinationKey.getSelectedId()==10,
              "Indicar A como origen conserva el audio y muestra A como destino");
        clipEditor.pitch.setValue(.25,sendNotificationSync);
        clipEditor.destinationKey.setSelectedId(1,sendNotificationSync);
        check(firstClip->getPitchChange()==3.25f && firstClip->getPosition().getLength()==duration,
              "A a C mantiene el cuarto de semitono de afinacion fina y la duracion");
        keyPressed(KeyPress('z',ModifierKeys::ctrlModifier,0));
        check(firstClip->getPitchChange()==.25f && clipEditor.destinationKey.getSelectedId()==10,
              "Deshacer recupera A y la afinacion del clip de audio");
        clipEditor.pitch.setValue(0,sendNotificationSync);
    }
    {
        const auto full = clipEditor.view;
        clipEditor.selection = {.25, .75};
        clipEditor.navigationKey(KeyPress('Z'));
        check(clipEditor.view == Range<double>(.25,.75), "Z encuadra la seleccion de audio en el editor");
        clipEditor.selection = {.4,.5};
        clipEditor.navigationKey(KeyPress('Z'));
        clipEditor.navigationKey(KeyPress('X'));
        check(clipEditor.view == Range<double>(.25,.75), "X vuelve un paso en el historial de zoom de audio");
        clipEditor.navigationKey(KeyPress('X'));
        check(clipEditor.view == full, "Segundo X restaura el encuadre original del clip de audio");
        clipEditor.selection = {};
        if(auto* thumb = thumbnail(*firstClip))
        {
            for(int i=0; i<150 && !thumb->isFullyLoaded(); ++i)
                MessageManager::getInstance()->runDispatchLoopUntil(5);
            Image image(Image::ARGB,512,96,true);
            Graphics painter(image);
            painter.setColour(Colours::orange);
            auto atTime=[](int x){return x/256.;};
            auto atX=[](double t){return t*256.;};
            clipwave::draw(painter,*firstClip,thumb,image.getBounds(),atTime,atX);
            const auto meanAlpha = [&](int x)
            {
                int sum=0;
                for(int y=0;y<image.getHeight();++y)sum+=image.getPixelAt(x,y).getAlpha();
                return sum;
            };
            // Two positive DC pulses at .1-.3 s and 1.0-1.2 s. An impulse's
            // baseline can be as thin as a silent sample, so test row location.
            bool different=false;
            for(int y=0;y<image.getHeight();++y)
                different |= image.getPixelAt(50,y) != image.getPixelAt(170,y);
            check(meanAlpha(50)>0 && different, "La envolvente rasterizada distingue golpe y silencio en sus posiciones reales");
            Image dirty(Image::ARGB,512,96,true);
            Graphics partial(dirty);
            partial.reduceClipRegion({49,0,3,96});
            partial.setColour(Colours::orange);
            clipwave::draw(partial,*firstClip,thumb,dirty.getBounds(),atTime,atX);
            bool samePixels=true;
            for(int y=0;y<dirty.getHeight();++y)
                samePixels &= dirty.getPixelAt(50,y)==image.getPixelAt(50,y);
            check(samePixels && dirty.getPixelAt(170,48).getAlpha()==0,
                  "Repintar solo la franja del cursor conserva los picos y el resto queda intacto");
        }
        else check(false,"Miniatura del clip de prueba disponible");
        auto sampleClip = track()->insertWaveClip("Waveform test",source,{{TP(4),TP(5)},TD(.25)},false);
        sampleClip->setAutoTempo(false);
        sampleClip->setSpeedRatio(1.5);
        double firstSource = -1., lastSource = -1.;
        auto collect = [&](double,double,double a,double b){ firstSource=a;lastSource=b; };
        clipwave::visibleSpans(*sampleClip,4.1,4.3,collect);
        const double offset = sampleClip->getPosition().getOffset().inSeconds();
        check(std::abs(firstSource-(offset+.1)*1.5)<1.e-6 && std::abs(lastSource-(offset+.3)*1.5)<1.e-6,
              "La onda recortada respeta el offset y la velocidad de lectura del archivo");
        sampleClip->setSpeedRatio(1.);
        sampleClip->setOffset(TD(0));
        sampleClip->setLoopRange({TP(.25),TP(.75)});
        int spans = 0;
        double before = -1, after = -1;
        clipwave::visibleSpans(*sampleClip,4.45,4.55,[&](double,double,double a,double b)
        {
            if (++spans==1) before = b;
            if (spans==2) after = a;
        });
        check(spans==2 && std::abs(before-.75)<1.e-4 && std::abs(after-.25)<1.e-4,
              "La onda vuelve al punto de loop exactamente en el salto de reproduccion");
        sampleClip->setLoopRange({});
        sampleClip->setOffset(TD(0));
        stretchClip(*sampleClip,120);
        const auto from = sampleClip->getPosition().getStart();
        const double beat = beats(from);
        clipwave::visibleSpans(*sampleClip,from.inSeconds(),seconds(beat+1),collect);
        check(std::abs(lastSource-.5)<.002, "Auto Tempo dibuja un pulso a 120 BPM desde medio segundo de la fuente");
        sampleClip->removeFromParent();
    }
    clipEditor.gain.setValue(-6,sendNotificationSync);check(std::abs(firstClip->getGainDB()+6)<.01,"Control de ganancia del editor modifica el clip real");firstClip->setGainDB(0);clipEditor.fadeIn.setValue(20,sendNotificationSync);check(std::abs(firstClip->getFadeIn().inSeconds()-.02)<1.e-6,"Control de fade modifica el motor de audio");firstClip->setFadeIn(TD(0));
    check(inspectMedia().empty(),"Revision no marca como ausente un archivo de audio valido");auto missing=dir.getChildFile("Editing_Missing.wav");firstClip->getSourceFileReference().setToDirectFileReference(missing,false);auto issues=inspectMedia();check(issues.size()==1&&issues[0].code=="audio_missing","Revision identifica archivo ausente con contexto");
    check(relinkMedia(missing,source)==1&&inspectMedia().empty(),"Relocalizacion recupera el clip sin cambiar posicion ni duracion");
    edit->getMasterVolumePlugin()->setVolumeDb(-20);track()->getVolumePlugin()->setVolumeDb(-18);AudioToolOptions options;options.action=AudioToolOptions::normalize;options.targetDb=-1;
    check(processAudio(options),"Normalizacion crea audio y clips procesados dentro del proyecto");auto* normalized=audioClip();AudioBuffer<float> processed;double rate=0;String error;
    bool readOk=normalized&&editing::read(normalized->getSourceFileReference().getFile(),processed,rate,error);
    check(readOk&&std::abs(soundcraft::peak(processed)-soundcraft::dbToGain(-1))<1.e-4,"Audio normalizado alcanza -1 dBFS sin aplicar fader ni Master");MemoryBlock afterData;source.loadFileAsData(afterData);check(afterData==originalData,"Procesado conserva intacto el archivo original");
    keyPressed(KeyPress('z',ModifierKeys::ctrlModifier,0));check(tracksList()[0]->getClips().size()==1&&dynamic_cast<te::WaveAudioClip*>(tracksList()[0]->getClips()[0])->getSourceFileReference().getFile()==source,"Deshacer procesado restaura la fuente original");
    selectTrack(0);selectClip(track()->getClips()[0]);options.action=AudioToolOptions::stripSilence;options.thresholdDb=-30;options.gapMs=50;options.padMs=0;check(processAudio(options)&&selected.size()==2,"Separacion por silencios crea dos clips audibles");
    check(selected.size()==2&&std::abs(selected[0]->getPosition().getStart().inSeconds()-.1)<1.e-4&&std::abs(selected[1]->getPosition().getStart().inSeconds()-1.)<1.e-4,"Cortes conservan su posicion temporal y offset");
    keyPressed(KeyPress('z',ModifierKeys::ctrlModifier,0));selectTrack(0);auto* original=dynamic_cast<te::WaveAudioClip*>(track()->getClips()[0]);auto secondClip=track()->insertWaveClip("Crossfade",source,{{TP(1.5),TP(3.5)},TD(0)},false);secondClip->setAutoTempo(false);selected.clear();selected.add(original);selected.add(secondClip);
    check(crossfadeSelection()&&std::abs(original->getFadeOut().inSeconds()-.5)<1.e-6&&std::abs(secondClip->getFadeIn().inSeconds()-.5)<1.e-6,"Crossfade ajusta fades complementarios al solapamiento real");
    for(auto* item:track()->getClips())if(auto* c=dynamic_cast<te::WaveAudioClip*>(item))c->setGainDB(0);track()->getVolumePlugin()->setVolumeDb(0);edit->getMasterVolumePlugin()->setVolumeDb(0);
    selectClip(original);detailMidi=true;showDetail=true;refreshEditing();auto image=createComponentSnapshot(getLocalBounds());FileOutputStream out(dir.getChildFile("PVLSE_0.3.0_Audio.png"));PNGImageFormat png;check(png.writeImageToStream(image,out),"Captura del editor de audio con fades y localizadores");
    if(preview){check(preview->load(source,format)&&preview->transport.isPlaying(),"Preescucha carga audio sin crear pistas");preview->stop();}

    firstClip=nullptr;secondClip=nullptr;newProject(false);selectTrack(0);auto drumsFile=dir.getChildFile("Editing_Drums.wav");editing::write(drumsFile,drums,sr);auto drumClip=track()->insertWaveClip("Drums",drumsFile,{{TP(0),TP(4)},TD(0)},false);drumClip->setAutoTempo(false);selectClip(drumClip.get());
    {
        detailMidi=true;showDetail=true;refreshEditing();
        if(auto* peaks=thumbnail(*drumClip))
            for(int i=0;i<100 && !peaks->isFullyLoaded();++i)
                MessageManager::getInstance()->runDispatchLoopUntil(10);
        clipEditor.selection={.25,1.60};
        clipEditor.navigationKey(KeyPress('Z'));
        FileOutputStream capture(dir.getChildFile("PVLSE_0.5.6_Editor_Audio.png"));
        PNGImageFormat imageFormat;
        check(imageFormat.writeImageToStream(createComponentSnapshot(getLocalBounds()),capture),
              "Captura del editor de audio con transitorios, zoom y vista general");
        clipEditor.navigationKey(KeyPress('X'));
        clipEditor.selection={};
    }
    options.action=AudioToolOptions::splitTransients;options.sensitivity=.5;check(processAudio(options)&&selected.size()>=int(onsets.size()),"Dividir transitorios crea cortes reales en Arrangement");
    keyPressed(KeyPress('z',ModifierKeys::ctrlModifier,0));selectTrack(0);check(track()->getClips().size()==1&&track()->getClips()[0]->getName()=="Drums","Deshacer cortes restaura el clip unico");selectClip(track()->getClips()[0]);
    arrangementGrid.adaptive=false;arrangementGrid.step=.25;arrangementGrid.snap=true;arrangementGrid.triplet=false;options.action=AudioToolOptions::quantizeTransients;options.strength=1;bool quantized=processAudio(options);bool gridAligned=quantized&&selected.size()>1;
    for(auto item:selected){double b=beats(item->getPosition().getStart());gridAligned&=std::abs(b-std::round(b/.25)*.25)<1.e-5;}
    check(gridAligned,"Cuantizacion de transitorios coloca los cortes en la rejilla real");
    keyPressed(KeyPress('z',ModifierKeys::ctrlModifier,0));selectTrack(0);check(track()->getClips().size()==1,"Deshacer cuantizacion de audio restaura el material anterior");

    selectMaster();addDevice({"Utility",Utility::xmlTypeName});auto* utility=dynamic_cast<Utility*>(currentPlugins()[0]);utility->params[0]->parameter->setParameter(-7,sendNotification);chain.setSelectedItemIndex(0);focus=device;
    check(copyDevice()&&pasteDevice()&&currentPlugins().size()==2,"Copiar y pegar efecto crea otra instancia en el Master");auto* utilityCopy=dynamic_cast<Utility*>(currentPlugins()[1]);check(utilityCopy&&std::abs(utilityCopy->val(0)+7)<1.e-6,"Copia de dispositivo conserva parametros");if(utilityCopy)utilityCopy->params[0]->parameter->setParameter(-13,sendNotification);check(std::abs(utility->val(0)+7)<1.e-6,"Copia de dispositivo conserva independencia de estado");
    addDevice({"Loudness / LUFS",Loudness::xmlTypeName});auto* meterPlugin=dynamic_cast<Loudness*>(currentPlugins()[2]);check(meterPlugin!=nullptr,"Loudness se inserta como efecto nativo del Master");{auto& transport=edit->getTransport();te::TransportControl::ScopedContextAllocator restore(transport);transport.stop(false,true);transport.freePlaybackContext();if(meterPlugin){meterPlugin->prepareMeter(sr);meterPlugin->analyse(tone,0,tone.getNumSamples());}if(getPeer())openDevice();else refreshDevicePanel();check((windows.size()&&dynamic_cast<LoudnessPanel*>(windows.getLast()->getContentComponent()))||(devicePanel&&dynamic_cast<LoudnessPanel*>(devicePanel->editor())),"Loudness abre interfaz de medicion propia");
    if(windows.size()){auto shot=windows.getLast()->getContentComponent()->createComponentSnapshot(windows.getLast()->getContentComponent()->getLocalBounds());FileOutputStream imageFile(dir.getChildFile("PVLSE_0.3.0_Loudness.png"));png.writeImageToStream(shot,imageFile);}windows.clear();}
    auto masterProject=dir.getChildFile("Editing_Master.pvlse");te::EditFileOperations(*edit).saveAs(masterProject,true);drumClip=nullptr;load(masterProject);selectMaster();check(currentPlugins().size()==3&&dynamic_cast<Loudness*>(currentPlugins()[2]),"Proyecto conserva cadena Master con Loudness al reabrir");clipboardDevices=false;deviceClipboard={};
    selected.clear();clipEditor.refresh(nullptr);newProject(true);
}
