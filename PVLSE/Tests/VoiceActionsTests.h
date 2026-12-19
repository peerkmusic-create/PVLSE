#pragma once
void Main::runVoiceActionTests(const File& dir,std::function<void(bool,String)> check) {
    using namespace pvlseVoice;
    auto run=[&](Action action,double value=0.){return performVoiceCommand({action,value});};
    newProject(false);
    edit->tempoSequence.getTempo(0)->setBpm(126.);
    const int initial=tracksList().size();
    check(run(Action::tempo,140.) && std::abs(bpm()-140.)<.001,"Voz ajusta el tempo real del proyecto");
    check(!run(Action::tempo,350.) && bpm()==140. && !run(Action::bass,128.) && tracksList().size()==initial,
          "Tempo y tono no admitidos dejan intacto el proyecto");
    marker=3.5;
    const bool created=run(Action::bass,36.);
    auto* clip=midiClip();
    check(created && tracksList().size()==initial+1 && track() && track()->pluginList[0] && track()->pluginList[0]->getPluginType()=="pvlse_bass",
          "Voz crea una pista MIDI con el instrumento PEERK BASS 01");
    if(!created || !clip){newProject(true);return;}
    auto& seq=clip->getSequence();
    auto* first=seq.getNumNotes()?seq.getNote(0):nullptr;
    check(first && first->getNoteNumber()==36 && first->getLengthBeats()==BD(1.) && first->getStartBeat()==BP(0.)
          && std::abs(beats(clip->getPosition().getStart())-3.5)<.00001,"El bajo contiene Do1 en el cursor, con una negra de duracion");
    auto* bassTrack=track();
    check(run(Action::lowPass,3200.),"El corte de agudos de una orden compuesta se aplica al nuevo canal");
    auto eqOn=[](te::PluginList& list)->EQ8*{for(auto plugin:list)if(auto* e=dynamic_cast<EQ8*>(plugin))return e;return nullptr;};
    auto* eq=eqOn(bassTrack->pluginList);
    check(eq && eq->band(0,7).shape==pvlseEq::lowPass12 && std::abs(eq->band(0,7).hz-3200.)<.001 && eq->band(0,7).enabled
          && !eqOn(edit->getMasterPluginList()),"Filtro paso bajo a 3200 Hz despues del instrumento y fuera del master");
    if(eq){
        const int deviceCount=bassTrack->pluginList.size();
        check(run(Action::highPass,45.)&&eqOn(bassTrack->pluginList)==eq&&bassTrack->pluginList.size()==deviceCount
              &&eq->band(0,0).shape==pvlseEq::highPass12&&std::abs(eq->band(0,0).hz-45.)<.001&&eq->band(0,7).shape==pvlseEq::lowPass12,
              "Segundo recorte reutiliza EQ 8 sin perder el filtro anterior");
        check(run(Action::undo)&&eq->band(0,0).shape==pvlseEq::bell&&eq->band(0,7).shape==pvlseEq::lowPass12,
              "Deshacer el segundo recorte conserva la nota y el primer recorte");
    }
    {
        TemporaryFile tmp(".wav");
        WavAudioFormat wav;
        te::Renderer::Parameters settings(*edit);
        settings.tracksToDo.setRange(0,te::getAllTracks(*edit).size(),true);
        settings.destFile=tmp.getFile();settings.audioFormat=&wav;
        settings.sampleRateForAudio=48000;settings.bitDepth=24;
        settings.time=clip->getPosition().time;settings.endAllowance=TD(0);
        const auto output=renderDetached("Bajo por voz",settings);
        AudioBuffer<float> samples;double rate=0;String error;
        check(editing::read(output,samples,rate,error)&&samples.getNumSamples()>100
              && samples.getMagnitude(0,samples.getNumSamples())>.0005f,
              "Render WAV del bajo creado por voz con su nota y filtro insertado produce audio");
    }
    auto& master=edit->getMasterPluginList();
    selectMaster();
    check(run(Action::lowPass,8250.)&&eqOn(master)&&std::abs(eqOn(master)->band(0,7).hz-8250.)<.001
          &&eq&&std::abs(eq->band(0,7).hz-3200.)<.001,"El master recibe su propio filtro al seleccionarlo");
    check(!run(Action::highPass,40000.)&&master.indexOf(eqOn(master))>=0,"Una frecuencia fuera de rango no modifica el master");

    newProject(false);
    ScopedValueSetter<bool> left(showBrowser,true), right(showRightLibrary,true);
    browser.refresh();
    std::function<Browser::Node*(Browser::Node*)> findLeaf=[&](Browser::Node* n)->Browser::Node*{
        if(!n)return nullptr;
        if(n->item && n->item->type==EQ8::xmlTypeName)return n;
        for(int i=0;i<n->getNumSubItems();++i)
            if(auto* leaf=findLeaf(dynamic_cast<Browser::Node*>(n->getSubItem(i))))return leaf;
        return nullptr;
    };
    auto* leaf=findLeaf(browser.root.get());
    if(leaf){ leaf->setSelected(false,true); leaf->setSelected(true,true); }
    check(leaf&&run(Action::insertSelected)&&eqOn(currentPlugins()),"Voz inserta el efecto seleccionado en la biblioteca izquierda");
    if(rightLibrary) {
        const auto folder=dir.getChildFile("VoiceSamples");folder.createDirectory();
        const auto sample=folder.getChildFile("Voz.wav");
        AudioBuffer<float> tone(1,24000);
        for(int i=0;i<tone.getNumSamples();++i)tone.setSample(0,i,float(.2*std::sin(i*.1)));
        editing::write(sample,tone,48000.);
        auto& library=*rightLibrary;
        const auto previous=library.contents.getDirectory();
        library.contents.setDirectory(folder,true,true);
        for(int i=0;i<30&&!library.selectedFiles().contains(sample.getFullPathName());++i){
            MessageManager::getInstance()->runDispatchLoopUntil(25);
            library.tree.setSelectedFile(sample);
        }
        const int before=tracksList().size();
        marker=4.;
        const bool rightLoaded=library.selectedFiles().contains(sample.getFullPathName())&&run(Action::insertSelected);
        const auto clips=track()->getClips();
        check(rightLoaded && tracksList().size()==before+1 && clips.size()==1 && dynamic_cast<te::WaveAudioClip*>(clips[0])
              && std::abs(beats(clips[0]->getPosition().getStart())-4.)<.0001,
              "El archivo elegido mas recientemente en el lateral derecho entra en una pista nueva en el cursor");
        if(previous.isDirectory())library.contents.setDirectory(previous,true,true);else library.contents.clear();
    }
    newProject(true);
}
