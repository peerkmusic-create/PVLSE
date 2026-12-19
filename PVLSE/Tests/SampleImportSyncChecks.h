newProject(false,false);
project=dir.getChildFile("SampleSync.pvlse");
edit->tempoSequence.getTempo(0)->setBpm(140);
arrangementGrid.step=.25;arrangementGrid.snap=false;arrangementGrid.adaptive=false;
quantizeImport=true;warpLoops=true;
auto makeLoop=[&](String name,double tempo,int beats,bool jitter,bool single=false,double lead=0){
    constexpr int sr=48000;
    auto f=dir.getChildFile(name);
    AudioBuffer<float> data(2,int(std::round((single?.32:beats*60/tempo)*sr)));
    data.clear();
    int n=single?1:beats;
    for(int beat=0;beat<n;++beat){
        double start=lead+beat*60/tempo+(jitter && beat%2?.030:0.);
        for(int i=0;i<sr*.15 && i+int(std::round(start*sr))<data.getNumSamples();++i){
            float envelope=float(std::min(1.,i/48.)*std::exp(-i/(sr*.038)));
            float value=envelope*.7f*float(std::sin(i*440*juce::MathConstants<double>::twoPi/sr));
            data.setSample(0,int(std::round(start*sr))+i,value);
            data.setSample(1,int(std::round(start*sr))+i,-value);
        }
    }
    WavAudioFormat wav; f.deleteFile(); auto out=f.createOutputStream();
    std::unique_ptr<AudioFormatWriter> writer(wav.createWriterFor(out.release(),sr,2,24,{},0));
    if(writer)writer->writeFromAudioSampleBuffer(data,0,data.getNumSamples());
    return f;
};
auto printWav=[&](File f,te::TimeRange pos){
    String report;audioExport::Settings s;s.rate=48000;s.pcm=true;s.mp3=false;
    return writeAudioExport(s,pos,{nullptr},f,report).wasOk();
};
auto tagged=makeLoop("SPL_Tech_Kick_128.5_Fm.wav",128.5,8,true);
auto raw=makeLoop("Track_A.wav",100,8,false);
auto hit=makeLoop("SPL_One_Shot_Kick_140.wav",140,1,false,true);
auto u=sampletempo::analyse(engine,format,raw,155);
check(std::abs(u.bpm-100)<.03&&u.method=="audio","Detecta 100 BPM en audio sin etiqueta, con canales en contrafase: "+String(u.bpm));
auto info=sampletempo::analyse(engine,format,tagged,140);
check(std::abs(info.bpm-128.5)<.05&&info.method=="filename","Lee BPM decimal sin la palabra BPM y acepta loops con Kick en el nombre");
check(sampletempo::anchors(info,.25).size()>3,"Encuentra golpes desplazados en un loop");
check(sampletempo::analyse(engine,format,hit,140).bpm==0,"One-shot conserva duracion con BPM en el nombre");
check(sampletempo::fromFilename("bass-BPM_127,5_F")==127.5&&sampletempo::fromFilename("bass_129bpm_G")==129,"BPM explicito antes y despues del numero");
auto late=makeLoop("120bpm_late_loop.wav",120.,4,false,false,.025);
auto lateInfo=sampletempo::analyse(engine,format,late,140);
check(sampletempo::headShift(lateInfo,.25)>lateInfo.rate*.020,"Detecta el silencio inicial de 25 ms");
auto aligned=dir.getChildFile("HeadAligned.wav");
check(sampletempo::render(late,aligned,lateInfo,.25,120.,[]{return false;}),"Cuantiza tambien el primer ataque");
dropFilesNew({tagged.getFullPathName()},4.11);
auto* wave=audioClip();
check(wave&&wave->getAutoTempo() && std::abs(beats(wave->getPosition().getStart())-4)<.001
      &&std::abs(wave->getLoopInfo().getNumBeats()-8)<.001,"Arrastre coloca ocho pulsos en la rejilla, incluso con snap de edicion apagado");
if(wave){
    check(std::abs(wave->getPosition().getOffset().inSeconds())<.00001,"Mantiene el primer fotograma de audio al acelerar el loop");
    check(wave->state.hasProperty("pvlseUnquantizedMedia"),"Guarda el original y cuantiza los transitorios en una copia");
    auto original=dir.getChildFile("Original.wav");
    tagged.copyFileTo(original);
    wave->getAudioFile().getFile().copyFileTo(dir.getChildFile("Quantized.wav"));
    for(double target:{140.,155.,95.}){
        edit->tempoSequence.getTempo(0)->setBpm(target);
        auto pos=wave->getPosition().time;
        check(std::abs(pos.getLength().inSeconds()-8*60/target)<.001,"Mantiene ocho pulsos a "+String(target)+" BPM");
        check(printWav(dir.getChildFile("Arrangement_"+String(int(target))+".wav"),pos),"Exporta el loop a "+String(target)+" BPM");
    }
}
previewSync=true;
previewFile(raw);
auto until=Time::getMillisecondCounterHiRes()+40000;
while(preview->pending&&Time::getMillisecondCounterHiRes()<until)MessageManager::getInstance()->runDispatchLoopUntil(10);
check(preview->sourceTempo>99.9&&preview->sourceTempo<100.1&&std::abs(preview->transport.getLengthInSeconds()-480./95)<.003,"La preescucha sin etiquetas conserva los ocho pulsos");
preview->stop();
te::EditFileOperations(*edit).saveAs(project,true);load(project);
bool restored=false;
for(auto* t:tracksList())for(auto* c:t->getClips())if(auto* w=dynamic_cast<te::WaveAudioClip*>(c))
    restored|=w->getAutoTempo()&&std::abs(w->getLoopInfo().getNumBeats()-8)<.001;
check(restored,"El loop reabre a tempo");
newProject(false,false);project=dir.getChildFile("SamplerInstrument.pvlse");
edit->tempoSequence.getTempo(0)->setBpm(150);
loadSampleInstrument(tagged);
te::SamplerPlugin* sampler=nullptr;
for(auto p:track()->pluginList)if(auto* q=dynamic_cast<te::SamplerPlugin*>(p))sampler=q;
check(sampler && std::abs(double(sampler->state.getChildWithName(te::IDs::SOUND)["pvlseLoopTempo"])-128.5)<.05,
      "El instrumento Sampler guarda el BPM de su capa");
if(sampler){
    auto midi=track()->insertMIDIClip("Test MIDI",{TP(0),TP(seconds(12))},nullptr);
    midi->getSequence().addNote(60,BP(0.),BD(11.),110,0,&edit->getUndoManager());
    MessageManager::getInstance()->runDispatchLoopUntil(300);
    for(double tempo:{150.,100.}){
        edit->tempoSequence.getTempo(0)->setBpm(tempo);
        check(printWav(dir.getChildFile("Sampler_"+String(int(tempo))+".wav"),{TP(0),TP(seconds(10))}),"Renderiza el Sampler MIDI a "+String(tempo));
    }
}
