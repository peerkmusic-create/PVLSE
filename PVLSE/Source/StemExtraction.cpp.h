// Native controls and local job transport. The model runtime lives outside the audio process.
namespace stems {
struct Source {
    File file; String label,clip,signature,sampler; int layer=-1;
    int64 fileSize=0,fileStamp=0;
    double fileStart=0,duration=0,position=0;
};
static String fingerprint(te::WaveAudioClip& clip){
    auto snapshot=clip.state.createCopy();snapshot.removeProperty(te::IDs::mute,nullptr);auto xml=snapshot.createXml();
    return xml?String::toHexString(xml->toString().hashCode64()):String();
}
static File runtimeFolder(){
    auto test=SystemStats::getEnvironmentVariable("PVLSE_STEMS_RUNTIME","");
    return test.isEmpty()?File::getSpecialLocation(File::currentExecutableFile).getSiblingFile("Stems"):File(test);
}
static File modelFolder(bool specialist){
    auto local=runtimeFolder().getChildFile("models");
    if(!specialist||local.getChildFile("mel-roformer.fp16.onnx").existsAsFile())return local;
    return File::getSpecialLocation(File::userApplicationDataDirectory).getChildFile("PVLSE/StemModels/1");
}
static File executable(){
    #if JUCE_WINDOWS
    return runtimeFolder().getChildFile("python/python.exe");
    #else
    return File(SystemStats::getEnvironmentVariable("PVLSE_STEMS_PYTHON","/usr/bin/python3"));
    #endif
}
static String readString(const File& file,const char* key){return JSON::parse(file)[key].toString();}
static var object(){return var(new DynamicObject);}
static void prop(var& v,const char* key,var val){v.getDynamicObject()->setProperty(key,val);}
static bool monoStereo(const AudioFormatReader& rd){return rd.numChannels==1||rd.numChannels==2;}
struct Result {
    File job,cache;StringArray names;double start=0,length=0;bool preview=false;
    File wave(const String& name)const{return cache.getChildFile(name+".wav");}
};
class Panel final:public Component,private Timer,private ChangeListener {
public:
    Main& app;Source src;bool en,vocal;
    ComboBox mode,range,sourceChoice,version,listenTo;
    TextEditor begin,end;Label title,origin,status;
    TextButton audition,process,cancel,play,listenOriginal,insert,toSampler,toMidi,exportAudio,folder,refine;
    ToggleButton mute;
    AudioThumbnailCache thumbnails{2};AudioThumbnail thumbnail{768,app.format,thumbnails};
    Rectangle<int> waveBounds; double rangeOffset=0,rangeLength=0;bool dragWave=false;double waveDown=0;
    File master,job;std::jthread worker;bool busy=false,previewJob=false;double runningStart=0,runningLength=0;
    double started=0;std::optional<Result> slots[2];int active=0;
    String tr(const char* es,const char* english)const{return String::fromUTF8(en?english:es);}
    Panel(Main& owner,Source s,bool voice):app(owner),src(std::move(s)),en(app.voiceEnglish()),vocal(voice){
        setOpaque(true);setSize(800,445);
        for(Component* c:std::initializer_list<Component*>{&title,&origin,&mode,&range,&sourceChoice,&version,&listenTo,&begin,&end,&audition,&process,&cancel,&play,&listenOriginal,&insert,&toSampler,&toMidi,&exportAudio,&folder,&refine,&status,&mute})addAndMakeVisible(c);
        title.setText(voice?tr("EXTRAER VOCAL","EXTRACT VOCALS"):tr("SEPARAR STEMS","SEPARATE STEMS"),dontSendNotification);
        title.setFont(Font(20,Font::bold));origin.setText(src.label+(src.clip.isEmpty()?tr("  /  audio de origen","  /  source audio"):tr("  /  render del clip sin FX de canal","  /  rendered clip before track FX")),dontSendNotification);
        mode.addItem(tr("Rápido / SCNet","Fast / SCNet"),1);mode.addItem(tr("Equilibrado / SCNet","Balanced / SCNet"),2);
        if(voice&&modelFolder(true).getChildFile("mel-roformer.fp16.onnx").existsAsFile())mode.addItem(tr("Voz / Mel-Band RoFormer","Vocals / Mel-Band RoFormer"),3);
        mode.setSelectedId(voice&&mode.getNumItems()==3?3:2,dontSendNotification);
        range.addItem(src.sampler.isNotEmpty()?tr("Capa del sampler","Sampler layer"):(src.clip.isNotEmpty()?tr("Clip completo","Full clip"):tr("Archivo completo","Full file")),1);
        range.addItem(tr("Intervalo (segundos)","Range (seconds)"),2);
        auto loop=app.edit->getTransport().getLoopRange();
        if(loop.getEnd().inSeconds()>src.position && loop.getStart().inSeconds()<src.position+src.duration && loop.getLength().inSeconds()>0)range.addItem(tr("Loop del transporte","Transport loop"),3);
        range.setSelectedId(1,dontSendNotification);range.onChange=[this]{setRange();};
        for(auto* e:{&begin,&end}){e->setInputRestrictions(20,"0123456789.,");e->setSelectAllWhenFocused(true);e->onTextChange=[this]{repaint();};}
        begin.setTitle(tr("Inicio en segundos","Start in seconds"));end.setTitle(tr("Fin en segundos","End in seconds"));setRange();
        if(voice)sourceChoice.addItem(tr("Voz e instrumental","Vocals and instrumental"),1);
        else {sourceChoice.addItem(tr("Todas las fuentes","All sources"),1);sourceChoice.addItem(tr("Voz","Vocals"),2);sourceChoice.addItem(tr("Batería","Drums"),3);sourceChoice.addItem(tr("Bajo","Bass"),4);sourceChoice.addItem(tr("Otros","Other"),5);}
        sourceChoice.setSelectedId(1,dontSendNotification);
        version.addItem("A",1);version.addItem("B",2);version.setSelectedId(1,dontSendNotification);
        version.onChange=[this]{active=version.getSelectedId()-1;refresh();};
        audition.setButtonText(tr("Preescucha 8 s","Preview 8 s"));process.setButtonText(tr("Procesar","Process"));cancel.setButtonText(tr("Cancelar","Cancel"));
        play.setButtonText(tr("Escuchar stem","Play stem"));listenOriginal.setButtonText(tr("Escuchar original","Play original"));
        insert.setButtonText(tr("Insertar grupo","Insert group"));toSampler.setButtonText("Sampler");toMidi.setButtonText("MIDI Extract");
        exportAudio.setButtonText(tr("Exportar WAV","Export WAV"));folder.setButtonText(tr("Carpeta","Folder"));mute.setButtonText(tr("Silenciar clip original","Mute original clip"));mute.setToggleState(src.clip.isNotEmpty(),dontSendNotification);
        audition.onClick=[this]{launch(true);};process.onClick=[this]{launch(false);};cancel.onClick=[this]{stop();};
        play.onClick=[this]{if(auto* r=result())listen(r->wave(listenTo.getText()));};
        listenOriginal.onClick=[this]{if(auto* r=result())listen(r->job.getChildFile("input.wav"));};
        insert.onClick=[this]{insertTracks();};toSampler.onClick=[this]{sendSampler(false);};toMidi.onClick=[this]{sendSampler(true);};
        refine.setButtonText(tr("Editar región","Edit region"));refine.onClick=[this]{region();};
        folder.onClick=[this]{if(auto*r=result())r->cache.revealToUser();};exportAudio.onClick=[this]{exportWav();};
        mode.setTitle(tr("Motor y configuración","Model and settings"));version.setTitle(tr("Destino de comparación A o B","Comparison slot A or B"));
        thumbnail.addChangeListener(this);
        if(src.file.existsAsFile()&&src.clip.isEmpty())thumbnail.setSource(new FileInputSource(src.file));
        hint(voice&&mode.getNumItems()==2?tr("Mel-Band RoFormer disponible con el paquete vocal. SCNet está instalado.","Install the vocal pack for Mel-Band RoFormer. SCNet is installed."):tr("Elige intervalo y destino A o B.","Choose a range and slot A or B."));
        restoreResults();refresh();
    }
    ~Panel()override{stopTimer();thumbnail.removeChangeListener(this);if(worker.joinable()){worker.request_stop();worker.join();}}
    void hint(String s){status.setText(s,dontSendNotification);status.setTooltip(s);}
    Result* result(){return slots[active]?&*slots[active]:nullptr;}
    void changeListenerCallback(ChangeBroadcaster*)override{repaint();}
    double value(TextEditor& e)const{return e.getText().replaceCharacter(',','.').getDoubleValue();}
    void setRange(){
        double a=0,b=src.duration;if(range.getSelectedId()==3){auto loop=app.edit->getTransport().getLoopRange();a=jlimit(0.,b,loop.getStart().inSeconds()-src.position);b=jlimit(a,b,loop.getEnd().inSeconds()-src.position);}
        begin.setText(String(a,8),false);end.setText(String(b,8),false);begin.setReadOnly(range.getSelectedId()!=2);end.setReadOnly(range.getSelectedId()!=2);repaint();
    }
    void resized()override{
        title.setBounds(14,8,255,32);origin.setBounds(271,8,getWidth()-285,32);
        auto r=getLocalBounds().reduced(14);r.removeFromTop(34);waveBounds=r.removeFromTop(100);r.removeFromTop(10);
        auto row=[&](){auto x=r.removeFromTop(33);r.removeFromTop(5);return x;};
        auto put=[](Component& c,Rectangle<int>& q,int width){c.setBounds(q.removeFromLeft(width).reduced(2,1));};
        auto q=row();put(mode,q,250);put(sourceChoice,q,215);put(range,q,200);
        q=row();put(begin,q,120);put(end,q,120);put(version,q,65);put(audition,q,143);put(process,q,136);put(cancel,q,110);
        q=row();put(listenTo,q,175);put(play,q,141);put(listenOriginal,q,155);put(folder,q,99);put(refine,q,140);
        q=row();put(insert,q,142);put(mute,q,215);put(toSampler,q,92);put(toMidi,q,122);put(exportAudio,q,130);
        status.setBounds(r.removeFromTop(61));status.setJustificationType(Justification::centredLeft);
    }
    void paint(Graphics& g)override{
        g.fillAll(palette::bg);g.setColour(palette::panel);g.fillRect(waveBounds);g.setColour(palette::line);g.drawRect(waveBounds);
        double offset=src.clip.isEmpty()?src.fileStart:0.;
        if(thumbnail.getTotalLength()>0){g.setColour(palette::dim);thumbnail.drawChannels(g,waveBounds.reduced(3),offset,offset+src.duration,1.f);}
        if(src.duration>0){auto x=[&](double v){return waveBounds.getX()+roundToInt(jlimit(0.,1.,v/src.duration)*waveBounds.getWidth());};
          int a=x(value(begin)),b=x(value(end));g.setColour(palette::accent.withAlpha(.17f));g.fillRect(Rectangle<int>(a,waveBounds.getY(),jmax(0,b-a),waveBounds.getHeight()));g.setColour(palette::accent);g.drawVerticalLine(a,waveBounds.getY(),waveBounds.getBottom());g.drawVerticalLine(jmax(a,b-1),waveBounds.getY(),waveBounds.getBottom());}
    }
    double at(int x)const{return jlimit(0.,src.duration,(x-waveBounds.getX())*src.duration/jmax(1,waveBounds.getWidth()));}
    void mouseDown(const MouseEvent& e)override{dragWave=!busy&&waveBounds.contains(e.getPosition());if(dragWave)waveDown=at(e.x);}
    void mouseDrag(const MouseEvent& e)override{if(!dragWave)return;range.setSelectedId(2,sendNotificationSync);begin.setText(String(jmin(waveDown,at(e.x)),8),false);end.setText(String(jmax(waveDown,at(e.x)),8),false);repaint();}
    void mouseUp(const MouseEvent&)override{dragWave=false;}
    void refresh(){
        auto*r=result();auto old=listenTo.getText();listenTo.clear(dontSendNotification);if(r){int id=1;for(auto k:r->names)listenTo.addItem(k,id++);listenTo.setSelectedId(jmax(1,r->names.indexOf(old)+1),dontSendNotification);}
        for(Component*c:std::initializer_list<Component*>{&mode,&sourceChoice,&range,&begin,&end,&version,&process,&audition})c->setEnabled(!busy);
        for(auto*c:{&play,&listenOriginal,&toSampler,&toMidi,&exportAudio,&folder})c->setEnabled(r!=nullptr);
        insert.setEnabled(r&&!r->preview);mute.setEnabled(r&&!r->preview&&src.clip.isNotEmpty()&&r->start<1.e-6&&std::abs(r->length-src.duration)<.0001);
        cancel.setEnabled(busy);refine.setEnabled(r&&!busy);
    }
    void listen(File f){if(app.preview&&f.existsAsFile()){if(app.preview->original==f&&app.preview->transport.isPlaying()){app.preview->stop();return;}app.preview->stop();app.preview->original=f;app.preview->sourceTempo=0;app.preview->load(f,app.format);}}
    StringArray sources()const{
        if(vocal)return {"vocals"};StringArray keys{"vocals","drums","bass","other"};int n=sourceChoice.getSelectedId();return n==1?keys:StringArray{keys[n-2]};
    }
    te::WaveAudioClip* clip()const{
        if(src.clip.isEmpty())return nullptr;return dynamic_cast<te::WaveAudioClip*>(te::findClipForID(*app.edit,te::EditItemID::fromString(src.clip)));
    }
    bool sourceValid()const{
        if(src.file.getSize()!=src.fileSize||src.file.getLastModificationTime().toMilliseconds()!=src.fileStamp)return false;
        if(src.clip.isNotEmpty()){auto*c=clip();return c&&fingerprint(*c)==src.signature;}
        if(src.sampler.isNotEmpty()){
            auto plugin=te::findPluginForID(*app.edit,te::EditItemID::fromString(src.sampler));auto*s=dynamic_cast<te::SamplerPlugin*>(plugin.get());
            if(!s||!isPositiveAndBelow(src.layer,s->getNumSounds()))return false;
            return s->getSoundFile(src.layer).getFile()==src.file&&std::abs(s->getSoundStartTime(src.layer)-src.fileStart)<.00001&&std::abs(s->getSoundLength(src.layer)-src.duration)<.0001;
        }
        return src.file.existsAsFile();
    }
    File prepareClip(){
        auto*c=clip();if(!c)return {};if(master.existsAsFile())return master;
        auto isolated=te::createEmptyEdit(app.engine,app.project);for(auto*t:te::getAudioTracks(*isolated))isolated->deleteTrack(t);
        isolated->tempoSequence.copyFrom(app.edit->tempoSequence);isolated->getMasterVolumePlugin()->setVolumeDb(0);
        auto target=isolated->insertNewAudioTrack(te::TrackInsertPoint::getEndOfTracks(*isolated),nullptr);if(!target)return {};target->getVolumePlugin()->setVolumeDb(0);
        auto state=c->state.createCopy();te::EditItemID::remapIDs(state,nullptr,*isolated);auto* cloned=dynamic_cast<te::WaveAudioClip*>(target->insertClipWithState(state));if(!cloned)return {};
        cloned->getSourceFileReference().setToDirectFileReference(c->getSourceFileReference().getFile(),false);cloned->setMuted(false);
        File file=job.getChildFile("clip.wav");WavAudioFormat wav;te::Renderer::Parameters p(*isolated);p.allowedClips.add(cloned);p.tracksToDo.setRange(0,te::getAllTracks(*isolated).size(),true);
        p.audioFormat=&wav;p.destFile=file;p.bitDepth=32;p.sampleRateForAudio=std::max(8000.,te::AudioFile(app.engine,src.file).getSampleRate());p.canRenderInMono=false;
        p.time=cloned->getPosition().time;p.endAllowance=TD(0);p.usePlugins=false;p.useMasterPlugins=false;
        master=renderDetached(tr("Preparando clip","Preparing clip"),p);
        if(master.existsAsFile())thumbnail.setSource(new FileInputSource(master));return master;
    }
    void launch(bool pre){
        if(busy||!app.edit)return;if(!sourceValid()){hint(tr("La fuente ha cambiado.","The source has changed."));return;}
        double a=value(begin),b=value(end);if(a<0||b<=a||b>src.duration+.0001){hint(tr("Revisa el inicio y el fin del intervalo.","Check the start and end of the range."));return;}
        if(pre)b=jmin(b,a+8.);auto model=mode.getSelectedId()==3?String("mel-roformer"):String("scnet");
        auto weights=modelFolder(model=="mel-roformer"),script=runtimeFolder().getChildFile("worker.py"),exe=executable();
        if(!exe.existsAsFile()||!script.existsAsFile()){hint(tr("Falta el motor local de stems.","The local stems runtime is missing."));return;}
        auto media=app.project.getSiblingFile(app.project.getFileNameWithoutExtension()+"_Media");job=media.getChildFile("Stems").getChildFile(Uuid().toString());
        if(job.createDirectory().failed()){hint(tr("No se pudo crear el directorio de trabajo.","Could not create the job directory."));return;}
        File source=src.clip.isEmpty()?src.file:prepareClip();if(!source.existsAsFile()){hint(tr("No se pudo preparar el audio.","Could not prepare the audio."));return;}
        auto j=object(),r=object();prop(j,"schema",1);prop(j,"model",model);prop(j,"sources",var(sources()));prop(j,"quality",mode.getSelectedId()==1?"fast":"reference");
        prop(r,"start",a);prop(r,"length",b-a);prop(r,"origin",src.clip.isEmpty()?"source":"clip-render");prop(j,"range",r);
        if(!job.getChildFile("request.json").replaceWithText(JSON::toString(j))){hint(tr("Error al escribir la solicitud.","Could not write request."));return;}
        runningStart=a;runningLength=b-a;previewJob=pre;busy=true;started=Time::getMillisecondCounterHiRes();refresh();startTimerHz(5);
        auto offset=(src.clip.isEmpty()?src.fileStart:0.)+a;
        worker=std::jthread([job=job,source,offset,len=b-a,script,exe,weights](std::stop_token token){
            auto fail=[&](String s){auto o=object();prop(o,"message",s);job.getChildFile("host-error.json").replaceWithText(JSON::toString(o));};
            AudioFormatManager fm;fm.registerBasicFormats();std::unique_ptr<AudioFormatReader> rd(fm.createReaderFor(source));
            if(!rd||!monoStereo(*rd)){fail("Audio mono / stereo required");return;}
            int64 first=std::llround(offset*rd->sampleRate),last=std::min<int64>(rd->lengthInSamples,std::llround((offset+len)*rd->sampleRate));
            if(first<0||last<=first){fail("Empty interval");return;}
            { WavAudioFormat wav;auto stream=job.getChildFile("input.wav").createOutputStream();if(!stream){fail("Cannot write input.wav");return;}
              std::unique_ptr<AudioFormatWriter> wr(wav.createWriterFor(stream.release(),rd->sampleRate,rd->numChannels,32,{},0));if(!wr){fail("WAV writer");return;}
              for(int64 cursor=first;cursor<last;cursor+=32768){if(token.stop_requested())return;if(!wr->writeFromAudioReader(*rd,cursor,std::min<int64>(32768,last-cursor))){fail("Audio read/write error");return;}}}
            ChildProcess proc;StringArray argv{exe.getFullPathName(),script.getFullPathName(),job.getFullPathName(),weights.getFullPathName()};
            if(token.stop_requested())return;if(!proc.start(argv,0)){fail("Cannot start stems runtime");return;}
            while(proc.isRunning()){if(token.stop_requested()){proc.kill();proc.waitForProcessToFinish(3000);return;}Thread::sleep(50);}
            if(!job.getChildFile("done.json").existsAsFile()&&!job.getChildFile("error.json").existsAsFile())fail("Local worker stopped ("+String(proc.getExitCode())+")");
        });
    }
    void stop(){if(!busy)return;stopTimer();if(worker.joinable()){worker.request_stop();worker.join();}busy=false;job.getChildFile("working").deleteRecursively();hint(tr("Cancelado.","Cancelled."));refresh();}
    void timerCallback()override{
        if(!busy)return;for(auto e:{"host-error.json","error.json"})if(job.getChildFile(e).existsAsFile()){busy=false;stopTimer();hint(readString(job.getChildFile(e),"message"));refresh();return;}
        auto elapsed=String((Time::getMillisecondCounterHiRes()-started)/1000.,1)+" s";auto done=job.getChildFile("done.json");
        if(!done.existsAsFile()){auto p=JSON::parse(job.getChildFile("progress.json"));String count=p.isObject()?"  "+p["done"].toString()+"/"+p["total"].toString():String();hint(tr("Calculando","Processing")+count+"  /  "+elapsed);return;}
        auto d=JSON::parse(done);if(!d.isObject())return;String key=d["key"].toString();if(key.length()!=64||key.containsOnly("0123456789abcdef")==false)return;
        Result r{job,job.getParentDirectory().getChildFile("cache").getChildFile(key),{},runningStart,runningLength,previewJob};
        if(auto* names=d["files"].getArray())for(auto item:*names){auto name=item.toString();if(name.containsOnly("abcdefghijklmnopqrstuvwxyz")&&r.wave(name).existsAsFile())r.names.add(name);}
        busy=false;stopTimer();if(!r.names.isEmpty()){slots[active]=r;remember(r);}
        refresh();hint((bool(d["cached"])?tr("Caché","Cache"):tr("Terminado","Finished"))+"  /  "+elapsed);
    }
    String identity()const{
        if(src.clip.isNotEmpty())return "clip:"+src.clip;
        if(src.sampler.isNotEmpty())return "sampler:"+src.sampler+":"+String(src.layer);
        return "file:"+src.file.getFullPathName();
    }
    void remember(const Result& r){
        auto parent=app.project.getParentDirectory();auto history=app.edit->state.getOrCreateChildWithName("STEMJOBS",nullptr);
        String id=identity()+":"+String(active);auto entry=history.getChildWithProperty("slot",id);
        if(!entry.isValid()){entry=ValueTree("STEMJOB");history.addChild(entry,-1,nullptr);}
        entry.setProperty("slot",id,nullptr);entry.setProperty("job",r.job.getRelativePathFrom(parent),nullptr);
        entry.setProperty("cache",r.cache.getRelativePathFrom(parent),nullptr);entry.setProperty("start",r.start,nullptr);
        entry.setProperty("length",r.length,nullptr);entry.setProperty("preview",r.preview,nullptr);
        entry.setProperty("stamp",src.fileStamp,nullptr);entry.setProperty("size",src.fileSize,nullptr);
        entry.setProperty("sourceStart",src.fileStart,nullptr);entry.setProperty("sourceLength",src.duration,nullptr);
        entry.setProperty("sourceSignature",src.signature,nullptr);
        app.edit->markAsChanged();
    }
    void restoreResults(){
        auto history=app.edit->state.getChildWithName("STEMJOBS");auto parent=app.project.getParentDirectory();
        for(int i=0;i<2;++i){auto e=history.getChildWithProperty("slot",identity()+":"+String(i));
            if(!e.isValid()||int64(e["stamp"])!=src.fileStamp||int64(e["size"])!=src.fileSize||double(e["sourceStart"])!=src.fileStart||double(e["sourceLength"])!=src.duration||e["sourceSignature"].toString()!=src.signature)continue;
            Result r{parent.getChildFile(e["job"].toString()),parent.getChildFile(e["cache"].toString()),{},double(e["start"]),double(e["length"]),bool(e["preview"])};
            auto manifest=JSON::parse(r.cache.getChildFile("result.json"));if(auto* names=manifest["files"].getArray())for(auto item:*names){auto name=item.toString();if(name.isNotEmpty()&&name.containsOnly("abcdefghijklmnopqrstuvwxyz")&&r.wave(name).existsAsFile())r.names.add(name);}
            if(r.names.size()>0)slots[i]=r;
        }
    }
    void sendSampler(bool midi){
        auto*r=result();if(!r)return;auto file=r->wave(listenTo.getText());if(!file.existsAsFile())return;
        if(!midi){app.loadSampleInstrument(file);return;}
        auto p=app.edit->getPluginCache().createNewPlugin("pvlse_midi_extract",{});auto* bridge=dynamic_cast<CatalogPlugin*>(p.get());auto* ex=bridge?dynamic_cast<ExtractProcessor*>(bridge->processor.get()):nullptr;
        if(!ex||!app.track())return;app.transaction("MIDI Extract");auto& list=app.track()->pluginList;list.insertPlugin(p,-1,nullptr);ex->hostTempo.store(app.bpm());ex->analyse(file,extract::Mode::melody,.5f);app.reopenDetail();app.detailMidi=false;app.refreshChain(list.indexOf(p.get()));
    }
    void exportWav(){
        auto*r=result();if(!r)return;PopupMenu menu;menu.addItem(1,"WAV float32");menu.addItem(2,"WAV PCM 24-bit / TPDF");int format=pvlseui::showMenu(menu);if(!format)return;
        auto srcFile=r->wave(listenTo.getText());FileChooser f(tr("Exportar stem","Export stem"),File::getSpecialLocation(File::userDocumentsDirectory).getChildFile(srcFile.getFileName()),"*.wav");
        if(!f.browseForFileToSave(true))return;auto dest=f.getResult().withFileExtension("wav");TemporaryFile tmp(dest);bool ok=false;
        if(format==1)ok=srcFile.copyFileTo(tmp.getFile());
        else {std::unique_ptr<AudioFormatReader> rd(app.format.createReaderFor(srcFile));WavAudioFormat wav;auto stream=tmp.getFile().createOutputStream();
            if(rd&&stream){std::unique_ptr<AudioFormatWriter> wr(wav.createWriterFor(stream.release(),rd->sampleRate,rd->numChannels,24,{},0));ok=bool(wr);Random rnd(71);AudioBuffer<float> b(int(rd->numChannels),8192);
                for(int64 n=0;ok&&n<rd->lengthInSamples;n+=8192){int size=int(std::min<int64>(8192,rd->lengthInSamples-n));ok=rd->read(&b,0,size,n,true,true);
                    for(int ch=0;ch<b.getNumChannels();++ch)for(int i=0;i<size;++i){auto& v=b.getWritePointer(ch)[i];if(std::abs(v)>=1.f){ok=false;break;}v+=(rnd.nextFloat()-rnd.nextFloat())/8388608.f;}
                    if(ok)ok=wr->writeFromAudioSampleBuffer(b,0,size);}}}
        ok=ok&&tmp.overwriteTargetFileWithTemporary();hint(ok?dest.getFullPathName():tr("Exportación fallida. Para picos a 0 dBFS o superiores usa float32.","Export failed. For peaks at or above 0 dBFS use float32."));
    }
    void region(){
        auto*r=result();if(!r||busy)return;auto target=listenTo.getText(),sink=r->names[r->names.size()-1];
        if(target==sink){hint(tr("Selecciona una fuente distinta del complemento.","Select a source other than the complement."));return;}
        auto donor=slots[1-active];bool canPatch=donor&&donor->names.contains(target)
           &&readString(donor->cache.getChildFile("result.json"),"effective_wav_sha256")==readString(r->cache.getChildFile("result.json"),"effective_wav_sha256");
        PopupMenu options;options.addItem(1,tr("Transferir banda al complemento","Transfer band to complement"));options.addItem(2,tr("Sustituir región con el otro candidato","Replace region from the other slot"),canPatch);
        auto parent=JSON::parse(r->cache.getChildFile("result.json"))["edit"]["parent"].toString();
        options.addItem(3,tr("Volver a la versión anterior","Restore previous version"),parent.length()==64);
        int action=pvlseui::showMenu(options);if(!action)return;
        if(action==3){auto prior=r->cache.getSiblingFile(parent);if(prior.getChildFile("result.json").existsAsFile()){r->cache=prior;remember(*r);hint(tr("Versión anterior restaurada.","Previous version restored."));}return;}
        AlertWindow dialog(tr("Editar región","Edit region"),target+"  /  "+sink,AlertWindow::NoIcon);
        dialog.addTextEditor("a",String(jlimit(0.,r->length,value(begin)-r->start),5),tr("Inicio en el resultado (s)","Start within result (s)"));
        auto last=jlimit(0.,r->length,value(end)-r->start);dialog.addTextEditor("b",String(last,5),tr("Fin (s)","End (s)"));
        if(action==1){dialog.addTextEditor("lo","0","Hz min");dialog.addTextEditor("hi","8000","Hz max");}
        dialog.addButton(tr("Aplicar","Apply"),1,KeyPress(KeyPress::returnKey));dialog.addButton(tr("Cancelar","Cancel"),0,KeyPress(KeyPress::escapeKey));
        if(dialog.runModalLoop()!=1)return;
        auto number=[&](const char* name){return dialog.getTextEditorContents(name).replaceCharacter(',','.').getDoubleValue();};
        var j=object();prop(j,"schema",1);prop(j,"op",action==1?"transfer":"patch");prop(j,"parent",r->cache.getFileName());
        prop(j,"target",target);prop(j,"sink",sink);prop(j,"a",number("a"));prop(j,"b",number("b"));
        if(action==1){prop(j,"low",number("lo"));prop(j,"high",number("hi"));}else prop(j,"donor",donor->cache.getFileName());
        auto ref=r->job.getChildFile("input.wav");auto next=r->job.getSiblingFile(Uuid().toString());
        if(next.createDirectory().failed()||!next.getChildFile("request.json").replaceWithText(JSON::toString(j)))return;
        job=next;runningStart=r->start;runningLength=r->length;previewJob=r->preview;busy=true;started=Time::getMillisecondCounterHiRes();refresh();startTimerHz(5);
        auto exe=executable(),script=runtimeFolder().getChildFile("worker.py");worker=std::jthread([dir=job,exe,script,ref](std::stop_token stop){
            auto fail=[&]{auto e=object();prop(e,"message","Stem edit failed");dir.getChildFile("host-error.json").replaceWithText(JSON::toString(e));};
            if(!ref.copyFileTo(dir.getChildFile("input.wav"))){fail();return;}if(stop.stop_requested())return;
            ChildProcess sub;if(!sub.start(StringArray{exe.getFullPathName(),script.getFullPathName(),dir.getFullPathName(),dir.getFullPathName()},0)){fail();return;}
            while(sub.isRunning()){if(stop.stop_requested()){sub.kill();sub.waitForProcessToFinish(3000);return;}Thread::sleep(50);}
            if(!dir.getChildFile("done.json").existsAsFile()&&!dir.getChildFile("error.json").existsAsFile())fail();
        });
    }
    void insertTracks(){
        auto*r=result();if(!r||r->preview)return;if(!sourceValid()){hint(tr("La fuente cambió. Los WAV siguen en la carpeta.","Source changed. WAVs remain in the folder."));return;}
        for(auto k:r->names)if(!r->wave(k).existsAsFile())return;
        auto& e=*app.edit;app.transaction("PVLSE Stems");auto& undo=e.getUndoManager();auto group=e.insertNewAudioTrack(te::TrackInsertPoint::getEndOfTracks(e),nullptr);if(!group)return;
        group->setName("STEMS / "+src.label);group->getVolumePlugin()->setVolumeDb(0);group->state.setProperty("pvlseBus",true,&undo);group->state.setProperty("pvlseGroupBus",true,&undo);
        group->state.setProperty("stemManifest",r->cache.getChildFile("result.json").getRelativePathFrom(app.project.getParentDirectory()),&undo);
        group->state.setProperty("stemSource",src.clip,&undo);
        auto* orig=clip();if(orig)if(auto* t=dynamic_cast<te::AudioTrack*>(orig->getTrack()))group->getOutput().setOutputToTrack(t);
        double pos=src.position+r->start;
        bool ok=true;
        for(auto k:r->names){auto track=e.insertNewAudioTrack(te::TrackInsertPoint::getEndOfTracks(e),nullptr);if(!track){ok=false;break;}
            track->setName(src.label+" / "+k);track->getVolumePlugin()->setVolumeDb(0);track->state.setProperty("pvlseGroup",group->itemID.toString(),&undo);track->getOutput().setOutputToTrack(group.get());
            auto file=r->wave(k);te::AudioFile af(app.engine,file);auto c=track->insertWaveClip(k,file,{{TP(pos),TP(pos+af.getLength())},TD(0)},false);
            if(!c){ok=false;break;}c->setAutoTempo(false);c->setAutoCrossfade(false);c->setGainDB(0);}
        if(!ok){undo.undoCurrentTransactionOnly();hint(tr("No se pudo insertar el grupo.","Could not insert group."));return;}
        if(orig&&mute.isEnabled()&&mute.getToggleState())orig->setMuted(true);
        undo.beginNewTransaction();app.selectTrack(app.tracksList().indexOf(group.get()));app.refreshEditing();hint(tr("Grupo insertado.","Group inserted."));
    }
};
class Window final:public DocumentWindow{
public:
    Window(std::unique_ptr<Panel> p):DocumentWindow("PVLSE STEMS",palette::bg,DocumentWindow::closeButton){setUsingNativeTitleBar(true);setContentOwned(p.release(),true);centreWithSize(800,420);setVisible(true);}
    void closeButtonPressed()override{setVisible(false);}
};
}
void Main::openStems(File file,te::WaveAudioClip* clip,te::SamplerPlugin* sampler,int layer,bool vocal){
    if(!edit)return;if(stemWindow){auto*p=dynamic_cast<stems::Panel*>(stemWindow->getContentComponent());if(p&&p->busy){stemWindow->setVisible(true);stemWindow->toFront(true);return;}}
    stems::Source source;source.position=seconds(marker);
    if(clip){source.clip=clip->itemID.toString();source.signature=stems::fingerprint(*clip);file=clip->getSourceFileReference().getFile();source.position=clip->getPosition().getStart().inSeconds();source.duration=clip->getPosition().getLength().inSeconds();source.label=clip->getName();}
    if(sampler){if(!isPositiveAndBelow(layer,sampler->getNumSounds())){setStatus("Sampler: selecciona una capa con audio");return;}
        file=sampler->getSoundFile(layer).getFile();source.fileStart=sampler->getSoundStartTime(layer);source.duration=sampler->getSoundLength(layer);source.sampler=sampler->itemID.toString();source.layer=layer;}
    if(!file.existsAsFile()){setStatus("Audio no disponible");return;}source.file=file;source.fileSize=file.getSize();source.fileStamp=file.getLastModificationTime().toMilliseconds();
    if(source.label.isEmpty())source.label=file.getFileNameWithoutExtension();if(source.duration<=0)source.duration=te::AudioFile(engine,file).getLength()-source.fileStart;
    if(source.duration<=0){setStatus("Audio sin muestras");return;}stemWindow=std::make_unique<stems::Window>(std::make_unique<stems::Panel>(*this,source,vocal));
}
