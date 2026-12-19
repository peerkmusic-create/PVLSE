auto manifest=File(SystemStats::getEnvironmentVariable("PVLSE_QA_RACK_BANK",""));
auto bank=parseXML(manifest);if(!bank){check(false,"Bank manifest");return 1;}
auto render=[&](File file,double length,AudioBuffer<float>& result){
    edit->dispatchPendingUpdatesSynchronously();WavAudioFormat format;te::Renderer::Parameters settings(*edit);
    settings.tracksToDo.setRange(0,te::getAllTracks(*edit).size(),true);settings.destFile=file;settings.audioFormat=&format;
    settings.sampleRateForAudio=44100;settings.bitDepth=32;settings.blockSizeForAudio=256;settings.usePlugins=settings.useMasterPlugins=true;
    settings.canRenderInMono=false;settings.checkNodesForAudio=false;settings.time={TP(0),TP(length)};settings.endAllowance=TD(0);
    auto rendered=renderDetached("PVLSE QA",settings);String err;double rate=0;return editing::read(rendered,result,rate,err)&&rate==44100&&result.getNumSamples()>=int(length*44100)-2;
};
auto testPlacement=[&]{
    newProject(false);stopTimer();addTrack(false);auto* t=track();auto& um=edit->getUndoManager();
    AudioBuffer<float> data(2,44100*4);for(int i=0;i<data.getNumSamples();++i)for(int ch=0;ch<2;++ch)data.setSample(ch,i,float(.25*std::sin(2*MathConstants<double>::pi*233*i/44100.)));
    auto file=dir.getChildFile("Tone.wav");editing::write(file,data,44100);
    auto wave=t->insertWaveClip("Audio original",file,{{TP(0),TP(4)},TD(0)},false);wave->setAutoTempo(false);wave->setAutoCrossfade(false);
    auto m=t->insertMIDIClip("MIDI superior",{TP(5),TP(6)},nullptr);selectClip(m.get());focus=arrangement;selectionIsRange=false;copy();marker=beats(TP(1));paste();
    auto interval=[&](te::Clip* c,double a,double b){return std::abs(c->getPosition().getStart().inSeconds()-a)<.00001&&std::abs(c->getPosition().getEnd().inSeconds()-b)<.00001;};
    bool left=false,right=false,top=false;for(auto* c:t->getClips()){
        if(dynamic_cast<te::MidiClip*>(c))top|=interval(c,1,2);
        else{left|=interval(c,0,1);right|=interval(c,2,4)&&std::abs(c->getPosition().getOffset().inSeconds()-2)<.00001;}}
    check(left&&right&&top&&t->getClips().size()==4,"Paste MIDI inside audio preserves both exposed ends and source offset");
    AudioBuffer<float> audio;bool ok=render(dir.getChildFile("Overlap.wav"),3,audio);
    check(ok&&audio.getMagnitude(16000,6000)>.02f&&audio.getMagnitude(55000,6000)<.00005f&&audio.getMagnitude(105000,6000)>.02f,"Rendered audio is silent underneath the pasted empty MIDI clip");
    transaction();um.undo();check(t->getClips().size()==2&&interval(wave.get(),0,4),"One undo restores the entire overwritten audio clip");um.redo();
    te::Clip::Ptr placed;for(auto* c:t->getClips())if(interval(c,1,2))placed=c;
    if(placed){selected.clear();selectClip(placed.get());focus=arrangement;selectionIsRange=false;duplicate();}
    bool occupied=false;for(auto* c:t->getClips())if(dynamic_cast<te::WaveAudioClip*>(c)&&c->getPosition().time.overlaps({TP(2),TP(3)}))occupied=true;
    check(placed&&!occupied,"Duplicate overwrites only the destination interval");
    auto* other=edit->insertNewAudioTrack(lastRegularTrack(),nullptr).get();other->insertMIDIClip("Otra pista",{TP(0),TP(4)},nullptr);
    auto under=t->insertMIDIClip("MIDI debajo",{TP(7),TP(9)},nullptr);
    auto upper=t->insertWaveClip("Audio encima",file,{{TP(7),TP(9)},TD(0)},false);arrangementClips::overwrite({upper.get()});
    check(!t->getClips().contains(under.get())&&other->getClips().size()==1,"Audio overwrites MIDI on its own track");
};
testPlacement();
auto rackDir=pvlseRack::bankDirectory(),renders=dir.getChildFile("Audio");renders.createDirectory();
for(auto* entry:bank->getChildWithTagNameIterator("Rack")){
    auto name=entry->getStringAttribute("name");auto file=File(entry->getStringAttribute("source"));auto native=rackDir.getChildFile(entry->getStringAttribute("bank")).getChildFile(name+".pvlserack");
    newProject(false);stopTimer();dropFilesNew({file.getFullPathName()},0);NativeRack* loaded=nullptr;te::AudioTrack* active=nullptr;
    for(auto* row:tracksList())if(auto* p=row->pluginList.findFirstPluginOfType<NativeRack>()){loaded=p;active=row;}
    auto doc=loaded?loaded->document():nullptr;auto reference=parseXML(native);
    bool valid=doc&&reference&&loaded->isSynth()&&loaded->rack().blocked==0&&doc->hasAttribute("bankTrim")&&std::abs(doc->getDoubleAttribute("bankTrim")-reference->getDoubleAttribute("bankTrim"))<.0001;
    check(valid,"ADG + calibrated preset: "+name);if(!valid)continue;
    auto clip=active->insertMIDIClip("QA MIDI",{TP(0),TP(2.4)},nullptr);auto& seq=clip->getSequence();
    seq.addNote(48,BP(0),BD(.9),100,0,nullptr);seq.addNote(60,BP(1),BD(.65),110,0,nullptr);seq.addNote(67,BP(2),BD(1.3),120,0,nullptr);
    auto renderFile=renders.getChildFile(name+".wav");AudioBuffer<float> output;bool success=render(renderFile,2.4,output);
    double energy=0,mean=0,peak=0;int count=output.getNumSamples()*output.getNumChannels();
    if(success)for(int ch=0;ch<output.getNumChannels();++ch)for(int i=0;i<output.getNumSamples();++i){double x=output.getSample(ch,i);energy+=x*x;mean+=x;peak=jmax(peak,std::abs(x));}
    double rms=count?std::sqrt(jmax(0.,energy/count-std::pow(mean/count,2))):0.;
    check(success&&std::isfinite(energy)&&peak<1.005&&rms>.001,"Stereo MIDI render: "+name+" / RMS "+String(Decibels::gainToDecibels(rms),2)+" dBFS / peak "+String(Decibels::gainToDecibels(peak),2));
    if(name=="AM_BLACK_CARBON"){
        auto editor=makeDeviceEditor(loaded,true);editor->setSize(1040,380);int rotary=0;bool moved=false;
        for(auto* c:editor->getChildren())if(auto* dial=dynamic_cast<rackSurface::Dial*>(c)){
            if(dial->getSliderStyle()==Slider::RotaryHorizontalVerticalDrag&&dial->isVisible())++rotary;
            if(rotary==1){auto old=loaded->val(0);auto test=old<100?old+5:old-5;dial->setValue(test,sendNotificationSync);moved=std::abs(loaded->val(0)-test)<.01;dial->setValue(old,sendNotificationSync);}}
        check(rotary==16&&moved,"16 rotary controls visible; turning the first changes the live macro");
        auto image=editor->createComponentSnapshot(editor->getLocalBounds());FileOutputStream stream(dir.getChildFile("PVLSE_Rack.png"));PNGImageFormat().writeImageToStream(image,stream);
    }
}
report.add("FAILURES "+String(fails));dir.getChildFile("validation.txt").replaceWithText(report.joinIntoString("\n"));return fails?1:0;
