namespace mixTest {
struct Reading {double peak=0, energy=0;uint64_t count=0;};
static bool analyse(AudioFormatManager& format,File f,int64 first,int64 length, Reading& r, File clip){
    std::unique_ptr<AudioFormatReader> reader(format.createReaderFor(f));
    if(!reader||reader->numChannels!=2||length<=0||first<0||first+length>reader->lengthInSamples)return false;
    auto stream=clip.createOutputStream();if(!stream)return false;
    WavAudioFormat wav;
    std::unique_ptr<AudioFormatWriter> writer(wav.createWriterFor(stream.get(),reader->sampleRate,2,32,{},0));
    if(!writer)return false;
    stream.release();AudioBuffer<float> data(2,8192);
    for(int64 at=0;at<length;){
        int n=int(std::min<int64>(8192,length-at));
        if(!reader->read(&data,0,n,first+at,true,true)||!writer->writeFromAudioSampleBuffer(data,0,n))return false;
        for(int ch=0;ch<2;++ch)for(int i=0;i<n;++i){double sample=data.getSample(ch,i);if(!std::isfinite(sample))return false;
            r.peak=std::max(r.peak,std::abs(sample));r.energy+=sample*sample;}
        r.count+=n*2;at+=n;
    }
    return writer->flush();
}
static double rms(const Reading& r){return std::sqrt(r.energy/r.count);}
}
void Main::controlledMixTest(){
    auto tx=[&](const char* es,const char* en){return String::fromUTF8(voiceEnglish()?en:es);};
    if(!edit||!track()||edit->getTransport().isPlaying()||edit->getTransport().isRecording()){setStatus(tx("Selecciona una pista y detén el transporte","Select a track and stop transport"));return;}
    auto* row=track();auto* volume=row->getVolumePlugin();
    PopupMenu choices;std::vector<te::AutomatableParameter::Ptr> params;
    auto add=[&](te::AutomatableParameter::Ptr p,String text){if(p&&!p->isAutomationActive()){params.push_back(p);choices.addItem(int(params.size()),text);}};
    if(volume)add(volume->volParam,tx("Fader de pista","Track fader"));
    for(auto* plugin:row->pluginList)if(auto* send=dynamic_cast<te::AuxSendPlugin*>(plugin))add(send->gain,send->getName()+" / "+send->getBusName());
    if(autoParam&&autoParam->getPlugin())add(autoParam,autoParam->getPlugin()->getName()+" / "+autoParam->getParameterName());
    int choice=pvlseui::showMenu(choices);if(!isPositiveAndBelow(choice-1,int(params.size())))return;
    auto param=params[size_t(choice-1)];float old=param->getCurrentExplicitValue();
    AlertWindow d(tx("Prueba de mezcla","Mix test"),param->getParameterName()+" / "+param->valueToString(old),AlertWindow::NoIcon);
    d.addTextEditor("value",String(old,5),tx("Valor de destino (unidades del parámetro)","Target value (parameter units)"));
    d.addButton(tx("Preparar A/A/B","Prepare A/A/B"),1,KeyPress(KeyPress::returnKey));d.addButton(tx("Cancelar","Cancel"),0,KeyPress(KeyPress::escapeKey));
    if(d.runModalLoop()!=1)return;
    double rawValue;
    if(!impactEdit::number(d.getTextEditorContents("value"),rawValue)||rawValue<param->valueRange.start||rawValue>param->valueRange.end){setStatus(tx("Valor fuera del rango","Value out of range"));return;}
    float target=param->valueRange.snapToLegalValue(float(rawValue));if(old==target)return;
    te::TimeRange region=edit->getTransport().getLoopRange();
    if(selB>selA)region={TP(seconds(selA)),TP(seconds(selB))};
    if(region.getLength().inSeconds()<=0){setStatus(tx("Selecciona un tramo o define un loop","Select a range or define a loop"));return;}
    if(preview)preview->stop();
    auto deviceId=param->getOwnerID();auto paramId=param->paramID;edit->flushState();
    auto snapshot=edit->state.createCopy();auto work=File::getSpecialLocation(File::tempDirectory).getChildFile("PVLSE-Mix-"+Uuid().toString());
    if(work.createDirectory().failed())return;
    struct Cleanup{File folder;~Cleanup(){folder.deleteRecursively();}} cleanup{work};
    auto rate=engine.getDeviceManager().getSampleRate();if(rate<=0)rate=48000;
    auto end=std::llround(region.getEnd().inSeconds()*rate), begin=std::llround(region.getStart().inSeconds()*rate);
    File audition[3];mixTest::Reading measured[3];
    for(int pass=0;pass<3;++pass){
        te::Edit::Options options{engine,snapshot.createCopy(),edit->getProjectItemID(),te::Edit::forRendering};
        options.editFileRetriever=[f=project]{return f;};auto isolated=te::Edit::createEdit(options);
        if(!isolated)return;
        auto plugin=te::findPluginForID(*isolated,deviceId);
        auto p=plugin?plugin->getAutomatableParameterByID(paramId):te::AutomatableParameter::Ptr{};
        if(!p||p->isAutomationActive()){setStatus(tx("El parámetro no admite una intervención aislada","Cannot isolate this parameter"));return;}
        p->setParameter(pass==2?target:old,sendNotification);isolated->dispatchPendingUpdatesSynchronously();
        WavAudioFormat wav;te::Renderer::Parameters render(*isolated);
        render.tracksToDo.setRange(0,te::getAllTracks(*isolated).size(),true);
        render.destFile=work.getChildFile("preroll-"+String(pass)+".wav");render.audioFormat=&wav;render.bitDepth=32;
        render.sampleRateForAudio=rate;render.blockSizeForAudio=engine.getDeviceManager().getBlockSize();if(render.blockSizeForAudio<=0)render.blockSizeForAudio=512;render.usePlugins=true;render.useMasterPlugins=true;
        render.canRenderInMono=false;render.checkNodesForAudio=false;render.time={TP(0),TP(double(end+2)/rate)};render.endAllowance=TD(0);
        auto f=renderDetached("A/A/B "+String(pass+1),render);audition[pass]=work.getChildFile("region-"+String(pass)+".wav");
        if(!f.existsAsFile()||!mixTest::analyse(format,f,begin,end-begin,measured[pass],audition[pass])){setStatus(tx("Render o lectura incompletos","Render or read incomplete"));return;}
        f.deleteFile();
    }
    auto db=[](double x){return Decibels::gainToDecibels(x,-160.);};
    auto rmsDb=[&](int i){return db(mixTest::rms(measured[i]));};
    String text;
    for(int i=0;i<3;++i)text+=String(i==0?"A":i==1?"A2":"B")+"    Peak "+String(db(measured[i].peak),2)+" dBFS   RMS "+String(rmsDb(i),2)+" dBFS\n";
    if(std::abs(rmsDb(2)-rmsDb(0))<=std::abs(rmsDb(1)-rmsDb(0)))text+=tx("Cambio de RMS dentro de la variación A/A2","RMS change within A/A2 variation");
    AlertWindow result(tx("Comparación de máster","Master comparison"),text,AlertWindow::NoIcon);
    result.addButton("A",1);result.addButton("B",2);result.addButton(tx("Aplicar B","Apply B"),3);result.addButton(tx("Descartar","Discard"),0,KeyPress(KeyPress::escapeKey));
    PreviewAudio listen(engine.getDeviceManager().deviceManager);
    int action=0;
    while((action=result.runModalLoop())==1||action==2){
        int index=action==1?0:2;auto reference=std::min(mixTest::rms(measured[0]),mixTest::rms(measured[2]));
        double factor=(reference>0 && mixTest::rms(measured[index])>0)?reference/mixTest::rms(measured[index]):1.;
        listen.stop();listen.transport.setGain(float(.8*factor));listen.load(audition[index],format);
    }
    if(action==3 && !param->isAutomationActive() && param->getCurrentExplicitValue()==old){
        std::vector<DeviceParameterAction::Change> change{{deviceId,paramId,old,target}};
        transaction(tx("Aplicar prueba de mezcla","Apply mix test"));edit->getUndoManager().perform(new DeviceParameterAction(*edit,std::move(change)));
    }
}
