void Main::runFactoryTempoChecks(const File& dir,std::function<void(bool,String)> check){
newProject(false);
project=dir.getChildFile("Groove.pvlse");
edit->tempoSequence.getTempo(0)->setBpm(120);
selectTrack(0);
auto tone=dir.getChildFile("Tone.wav");
const int sourceRate=48000;
AudioBuffer<float> signal(2,2*sourceRate);
for(int i=0;i<signal.getNumSamples();++i) {
    auto x=float(.22*std::sin(2*MathConstants<double>::pi*440*i/sourceRate));
    for(int ch=0;ch<2;++ch) signal.setSample(ch,i,x);
}
editing::write(tone,signal,sourceRate);
auto clip=track()->insertWaveClip("Tone",tone,{{TP(2),TP(4)},TD(0)},false);
clip->setAutoTempo(false);
selectClip(clip.get());focus=arrangement;
keyPressed(KeyPress('j',ModifierKeys::ctrlModifier,0));
auto wave=dynamic_cast<te::WaveAudioClip*>(track()->getClips().getFirst());
bool consolidated=wave && wave->getName()=="Consolidado" && wave->getAutoTempo()
                    && std::abs(wave->getLoopInfo().getNumBeats()-4.)<1e-6;
check(consolidated,"Ctrl+J consolida cuatro pulsos con Warp activado");
if(consolidated){
    for(double target : {100.,150.}) {
        edit->tempoSequence.getTempo(0)->setBpm(target);
        auto pos=wave->getPosition().time;
        check(std::abs(pos.getStart().inSeconds()-4*60/target)<1e-5
            && std::abs(pos.getLength().inSeconds()-4*60/target)<1e-5,
            "Inicio y duracion de cuatro pulsos a "+String(target)+" BPM");
        audioExport::Settings settings;
        settings.rate=48000;settings.pcm=true;settings.mp3=false;
        auto rendered=dir.getChildFile("Tempo_"+String(int(target))+".wav");
        String report;
        auto exported=writeAudioExport(settings,pos,{nullptr},rendered,report);
        check(exported.wasOk(),"Exportacion WAV del master: "+exported.getErrorMessage());
        AudioBuffer<float> audio;double rate=0;String err;bool valid=editing::read(rendered,audio,rate,err);
        int crossings=0;
        if(valid)for(int i=int(rate*.45);i<int(rate*1.25)&&i<audio.getNumSamples();++i)
            if(audio.getSample(0,i-1)<0&&audio.getSample(0,i)>=0)++crossings;
        const double hz=crossings/.8;
        check(valid && std::abs(audio.getNumSamples()/rate-240/target)<.002 && std::abs(hz-440)<4,
              "Exportacion a "+String(target)+" BPM, frecuencia "+String(hz,2)+" Hz");
    }
    te::EditFileOperations(*edit).saveAs(project,true);clip=nullptr;load(project);selectTrack(0);
    wave=dynamic_cast<te::WaveAudioClip*>(track()->getClips().getFirst());
    check(wave&&wave->getAutoTempo()&&std::abs(wave->getLoopInfo().getNumBeats()-4)<1e-6,
          "Conserva Warp y longitud musical al reabrir el proyecto");
}
newProject(false);selectTrack(0);project=dir.getChildFile("Meter.pvlse");
edit->tempoSequence.getTempo(0)->setBpm(120);
edit->tempoSequence.getTimeSig(0)->setStringTimeSig("6/8");
auto meterClip=track()->insertWaveClip("Meter",tone,{{TP(0),TP(2)},TD(0)},false);
meterClip->setAutoTempo(false);selectClip(meterClip.get());focus=arrangement;
keyPressed(KeyPress('j',ModifierKeys::ctrlModifier,0));
auto meterWave=dynamic_cast<te::WaveAudioClip*>(track()->getClips().getFirst());
if(meterWave) {
    edit->tempoSequence.getTempo(0)->setBpm(150);
    auto pos=meterWave->getPosition().time;audioExport::Settings settings;String report;
    auto file=dir.getChildFile("Meter_6_8_150.wav");
    auto exported=writeAudioExport(settings,pos,{nullptr},file,report);
    AudioBuffer<float> audio;double rate=0;String err;
    bool ok=exported.wasOk()&&editing::read(file,audio,rate,err);
    check(ok&&std::abs(pos.getLength().inSeconds()-1.6)<.002
        &&audio.getMagnitude(int(1.3*rate),int(.15*rate))>.05f,
        "6/8 conserva la ultima parte del audio a 150 BPM");
}
meterClip=nullptr;
if(SystemStats::getEnvironmentVariable("PVLSE_QA_TEMPO_ONLY","")=="1")return;
for(const auto& spec:factoryDevices::devices) {
    newProject(false);selectTrack(0);browser.refresh();
    auto found=std::find_if(browser.items.begin(),browser.items.end(),[&](const auto& item){return item.type==spec.type;});
    if(found==browser.items.end()){check(false,String(spec.name)+" ausente");continue;}
    auto item=*found;addDevice(item);
    auto findDevice=[&]()->te::ExternalPlugin*{
        for(auto p:currentPlugins())if(p->getPluginType()==spec.type)return dynamic_cast<te::ExternalPlugin*>(p);
        return nullptr;
    };
    auto loaded=[&](te::ExternalPlugin* p){
        auto deadline=Time::getMillisecondCounterHiRes()+10000;
        while(p&&p->isInitialisingAsync()&&Time::getMillisecondCounterHiRes()<deadline)
            MessageManager::getInstance()->runDispatchLoopUntil(10);
        return p?p->getAudioPluginInstance():nullptr;
    };
    auto* effect=findDevice();auto* processor=loaded(effect);
    check(processor!=nullptr,String(spec.name)+" carga la instancia desde Nativos "+(effect?effect->getLoadError():String("sin instancia")));
    if(processor){
        auto* editor=processor->getActiveEditor();
        std::unique_ptr<AudioProcessorEditor> own;
        if(!editor&&processor->hasEditor()){own.reset(processor->createEditorIfNeeded());editor=own.get();}
        check(editor&&editor->getWidth()>0&&editor->getHeight()>0,String(spec.name)+" abre el editor");
        own.reset();
        auto file=dir.getChildFile(String(spec.name)+".pvlse");
        te::EditFileOperations(*edit).saveAs(file,true);
        load(file);selectTrack(0);
        check(loaded(findDevice())!=nullptr,String(spec.name)+" recupera la instancia guardada");
    }
}
auto racks=makeRacks();
bool gain=false;
for(auto* p:racks->getParameters())if(auto* rp=dynamic_cast<juce::RangedAudioParameter*>(p))
 if(rp->paramID=="masterGain")gain=rp->getNormalisableRange().end==30.f;
check(gain,"Peerk Racks 0.3.0 ofrece Master Gain hasta +30 dB");
auto acid=makeAcid();
check(acid->getNumPrograms()>70,"Peerk Acid Engine 0.4.9 incluye el banco de presets MIDI");
}
