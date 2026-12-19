#include "ExportResample.h"
namespace audioExport {
struct ConvertTask final:te::ThreadPoolJobWithProgress {
    explicit ConvertTask(std::function<Result(ConvertTask&)> fn):ThreadPoolJobWithProgress("Codificar y comprobar audio"),work(std::move(fn)){}
    std::function<Result(ConvertTask&)> work;
    Result result=Result::fail(String::fromUTF8("Exportación cancelada."));
    std::atomic<float> progress{0};
    float getCurrentTaskProgress()override{return progress.load();}
    JobStatus runJob()override{if(!shouldExit())result=work(*this);return jobHasFinished;}
};
static String baseName(const File& base,te::AudioTrack* track,int index,bool batch) {
    auto name=base.getFileNameWithoutExtension();
    if(!batch)return name;
    auto suffix=track?File::createLegalFileName(track->getName()):String("Master");
    return name+" - "+String(index+1).paddedLeft('0',2)+" "+suffix;
}
static Array<File> destinations(const File& base,const Array<te::AudioTrack*>& targets,const Settings& o) {
    Array<File> out;
    for(int i=0;i<targets.size();++i){
        auto name=baseName(base,targets[i],i,targets.size()>1);
        if(o.pcm)out.add(base.getSiblingFile(name+extension(o.format)));
        if(o.mp3)out.add(base.getSiblingFile(name+".mp3"));
    }
    return out;
}
}
Result Main::writeAudioExport(const audioExport::Settings& o,te::TimeRange time,const Array<te::AudioTrack*>& targets,const File& base,String& report) {
    using namespace audioExport;
    const auto frames=te::toSamples(time.getLength(),o.rate);
    if(edit->getTransport().isRecording())return Result::fail(String::fromUTF8("Detén la grabación antes de exportar."));
    if(targets.isEmpty()||(!o.pcm&&!o.mp3)||frames<1||time.getStart()<TP(0)||time.getEnd().inSeconds()>te::Edit::getMaximumLength().inSeconds())
        return Result::fail(String::fromUTF8("Selecciona una pista y un intervalo de audio válido."));
    if(o.mp3&&!encoder().existsAsFile())return Result::fail("Falta el codificador MP3 del instalador.");
    auto outputs=destinations(base,targets,o);
    Logger::writeToLog("EXPORT AUDIO / "+String(o.rate)+" Hz / "+String(o.bits)+" bit / "+String(time.getStart().inSeconds(),5)+" - "+String(time.getEnd().inSeconds(),5)+" s / "+String(targets.size())+" salidas");
    for(auto* t:tracksList())for(auto* c:t->getClips())
        if(auto* wave=dynamic_cast<te::WaveAudioClip*>(c))
            if(outputs.contains(wave->getSourceFileReference().getFile()))return Result::fail("El destino se usa como fuente de un clip. Elige otro nombre.");
    if(preview)preview->stop();
    edit->getTransport().stop(false,false);
    te::Edit::ScopedRenderStatus suspend(*edit,true);
    edit->flushState();
    const auto snapshot=edit->state.createCopy();
    std::map<String,bool> unreadable;
    for(auto* t:tracksList())for(auto* c:t->getClips())if(auto* w=dynamic_cast<te::WaveAudioClip*>(c)){
        auto f=w->getSourceFileReference().getFile();auto key=f.getFullPathName();
        if(!unreadable.count(key))unreadable[key]=!f.existsAsFile()||!te::AudioFile(engine,f).isValid();
    }
    const bool missingMedia=std::any_of(unreadable.begin(),unreadable.end(),[](auto& e){return e.second;});
    const auto stage=base.getSiblingFile(".pvlse-export-"+Uuid().toString());
    if(stage.createDirectory().failed())return Result::fail(String::fromUTF8("No se puede crear la carpeta temporal de exportación."));
    struct Cleanup{File stage;bool keep=false;~Cleanup(){if(!keep)stage.deleteRecursively();}} cleanup{stage};
    std::vector<Output> files;StringArray silent;
    double mixPeak=0;int outputIndex=0;
    for(int i=0;i<targets.size();++i){
        te::AudioTrack* source=targets[i];
        const String name=source?source->getName():String::fromUTF8("Máster");
        // The master uses the loaded instrument and effect instances. A stem needs
        // its own routing graph so muting a dry output cannot change the session.
        std::unique_ptr<te::Edit> isolated;
        auto* renderEdit=edit.get();
        const auto required=source&&missingMedia?requiredSources(*edit,*source,o.wet):std::set<te::AudioTrack*>{};
        if(source||missingMedia){
            te::Edit::Options options{engine,snapshot.createCopy(),edit->getProjectItemID(),te::Edit::forRendering};
            options.editFileRetriever=[f=project]{return f;};
            isolated=te::Edit::createEdit(options);
            if(!isolated)return Result::fail("No se ha podido preparar la mezcla.");
            renderEdit=isolated.get();
            auto* target=source?te::findAudioTrackForID(*renderEdit,source->itemID):nullptr;
            if(source&&!target)return Result::fail(String::fromUTF8("La pista ya no está en el proyecto."));
            if(target&&!configureStem(*renderEdit,*target,o.wet))return Result::fail("No se ha podido aislar la salida de la pista.");
            renderEdit->updateMuteSoloStatuses();
            for(auto* t:te::getAudioTracks(*renderEdit)){
                auto clips=t->getClips();
                for(auto* c:clips)if(auto* wave=dynamic_cast<te::WaveAudioClip*>(c)){
                    auto* original=dynamic_cast<te::WaveAudioClip*>(te::findClipForID(*edit,c->itemID));
                    if(!original)continue;
                    auto file=original->getSourceFileReference().getFile();
                    if(unreadable[file.getFullPathName()]){
                        if(c->getPosition().time.overlaps(time)&&t->shouldBePlayed()&&!c->isMuted()&&(!source||required.count(dynamic_cast<te::AudioTrack*>(original->getTrack()))))
                            return Result::fail(String::fromUTF8("No se puede leer el audio de «")+c->getName()+String::fromUTF8("» en «")+t->getName()+String::fromUTF8("». Reenlaza o sustituye el archivo antes de exportar."));
                        c->removeFromParent();
                    }else wave->getSourceFileReference().setToDirectFileReference(file,false);
                }
            }
        }
        renderEdit->dispatchPendingUpdatesSynchronously();
        WavAudioFormat wave;te::Renderer::Parameters p(*renderEdit);
        p.tracksToDo.setRange(0,te::getAllTracks(*renderEdit).size(),true);p.destFile=stage.getChildFile("mezcla-"+String(i)+".wav");
        const double mixRate=std::max(double(o.rate),engine.getDeviceManager().getSampleRate());
        p.audioFormat=&wave;p.sampleRateForAudio=mixRate;p.bitDepth=32;p.blockSizeForAudio=o.loop?int(std::min<int64>(512,frames)):512;
        p.canRenderInMono=false;p.usePlugins=true;p.useMasterPlugins=!source||o.wet;p.checkNodesForAudio=false;
        p.realTimeRender=o.realtime;p.renderAsLoop=o.loop;p.time=time;p.endAllowance=TD(0);
        const auto rawFile=te::Renderer::renderToFile("Renderizar "+name,p);
        if(!rawFile.existsAsFile())return Result::fail(String::fromUTF8("Render cancelado o fallido en «")+name+String::fromUTF8("»."));
        Levels measured,delivered;
        std::vector<Output> pending;
        if(o.pcm)pending.push_back({stage.getChildFile("pcm-"+String(i)+extension(o.format)),outputs[outputIndex++],{}});
        if(o.mp3)pending.push_back({stage.getChildFile("mp3-"+String(i)+".mp3"),outputs[outputIndex++],{}});
        ConvertTask task([&](ConvertTask& job)->Result{
            auto stop=[&]{return job.shouldExit();};
            std::unique_ptr<AudioFormatReader> reader(format.createReaderFor(rawFile));
            if(!reader||reader->lengthInSamples!=te::toSamples(time.getLength(),mixRate)||reader->sampleRate!=mixRate)return Result::fail(String::fromUTF8("El motor devolvió una duración o una frecuencia incorrectas en «")+name+String::fromUTF8("»."));
            if(mixRate>o.rate){
                const auto converted=stage.getChildFile("resample-"+String(i)+".wav");
                auto res=downsample(*reader,converted,o.rate,frames,stop);if(res.failed())return res;
                reader.reset(format.createReaderFor(converted));
                if(!reader||reader->lengthInSamples!=frames)return Result::fail("No se pudo abrir el audio remuestreado.");
            }
            auto result=inspect(*reader,o.mono,measured,stop);if(result.failed())return result;
            if(measured.peak==0&&targets.size()==1)return Result::fail(String::fromUTF8("«")+name+String::fromUTF8("» está en silencio en el intervalo elegido. Revisa el rango, Mute/Solo, los instrumentos y la salida al máster."));
            job.progress=.26f;
            auto metadata=reader->metadataValues;
            te::AudioFileUtils::addBWAVStartToMetadata(metadata,te::toSamples(time.getStart(),o.rate));
            if(o.pcm){
                result=encodePCM(*reader,pending.front().staged,o,measured,metadata,stop);if(result.failed())return result;
                std::unique_ptr<AudioFormatReader> verify(format.createReaderFor(pending.front().staged));
                if(!verify||verify->lengthInSamples!=frames||verify->numChannels!=unsigned(measured.channels)||verify->sampleRate!=o.rate||int(verify->bitsPerSample)!=o.bits)
                    return Result::fail(String::fromUTF8("El archivo PCM no coincide con los ajustes de exportación."));
                result=inspect(*verify,false,delivered,stop);if(result.failed())return result;
                if(measured.peak>0&&delivered.peak==0)return Result::fail("El nivel es demasiado bajo para la profundidad elegida. Usa 32 bits flotantes o normaliza.");
            }else{delivered=measured;if(o.normalise&&delivered.peak>0)delivered.peak=1.;}
            job.progress=.7f;
            if(o.mp3){
                auto mp3in=stage.getChildFile("entrada-mp3-"+String(i)+".wav");auto intermediate=o;
                intermediate.format=PCM::wav;intermediate.bits=24;intermediate.dither=Dither::none;
                result=encodePCM(*reader,mp3in,intermediate,measured,{},stop);if(result.failed())return result;
                ChildProcess child;
                StringArray args{encoder().getFullPathName(),"--silent","--noreplaygain","--cbr","-b","320","-q","2",mp3in.getFullPathName(),pending.back().staged.getFullPathName()};
                if(!child.start(args,0))return Result::fail("No se pudo iniciar el codificador MP3.");
                while(child.isRunning()){if(stop()){child.kill();return Result::fail(String::fromUTF8("Exportación cancelada."));}Thread::sleep(25);}
                if(child.getExitCode()!=0||pending.back().staged.getSize()<128)return Result::fail("El codificador MP3 no pudo terminar.");
                mp3in.deleteFile();
            }
            job.progress=1;return stop()?Result::fail(String::fromUTF8("Exportación cancelada.")):Result::ok();
        });
        engine.getUIBehaviour().runTaskWithProgressBar(task);
        if(task.result.failed()){Logger::writeToLog("EXPORT AUDIO / "+task.result.getErrorMessage());return task.result;}
        Logger::writeToLog("EXPORT AUDIO / "+name+" / "+String(measured.frames)+" muestras / pico "+String(measured.peak,9));
        if(measured.peak==0)silent.add(name);
        mixPeak=std::max(mixPeak,delivered.peak);
        files.insert(files.end(),pending.begin(),pending.end());
        rawFile.deleteFile();
    }
    if(silent.size()==targets.size())return Result::fail(String::fromUTF8("Todas las pistas seleccionadas están en silencio."));
    auto result=publish(files,stage);
    if(result.failed()){for(auto& f:files)if(f.backup.existsAsFile())cleanup.keep=true;return result;}
    report=String(int(files.size()))+(files.size()==1?String::fromUTF8(" archivo · "):String::fromUTF8(" archivos · "))+String(double(frames)/o.rate,3)+String::fromUTF8(" s · pico ")+String(20*std::log10(std::max(mixPeak,1e-15)),2)+" dBFS";
    if(!o.pcm)report+=String::fromUTF8(" (antes de codificar MP3)");
    if(!silent.isEmpty())report+=String::fromUTF8(" · pistas en silencio: ")+silent.joinIntoString(", ");
    return Result::ok();
}
void Main::exportAudio() {
    using namespace audioExport;
    if(edit->getTransport().isRecording()){setStatus(String::fromUTF8("Detén la grabación antes de exportar."));return;}
    auto all=tracksList();auto marked=selectedTrackObjects();
    if(masterSelected)marked.clear();
    std::vector<Panel::Region> regions{{"Proyecto completo",0,beats(TP(edit->getLength().inSeconds()))}};
    int initial=1;double a=0,b=0;
    if((selectionIsRange||!selected.isEmpty())&&arrangementSelection(a,b)&&b>a){regions.push_back({String::fromUTF8("Selección del Arrangement"),a,b-a});initial=2;}
    auto loopRange=edit->getTransport().getLoopRange();
    if(!loopRange.isEmpty()){
        a=beats(loopRange.getStart());b=beats(loopRange.getEnd());regions.push_back({"Loop del proyecto",a,b-a});
        if(loopFocused)initial=int(regions.size());
    }
    auto prefs=interfaceSettingsFile().getSiblingFile("AudioExport.xml");
    Panel panel(all,!marked.isEmpty()||masterSelected,regions,initial,prefs,edit->tempoSequence);
    DialogWindow::LaunchOptions dialog;dialog.dialogTitle="Exportar audio";dialog.content.setNonOwned(&panel);
    dialog.dialogBackgroundColour=palette::bg;dialog.componentToCentreAround=this;dialog.useNativeTitleBar=true;dialog.resizable=false;
    if(dialog.runModal()!=1)return;
    Array<te::AudioTrack*> targets;
    const int id=panel.source.getSelectedId();
    if(id==1)targets.add(nullptr);
    else if(id==2){for(auto* t:all)if(eligible(*t))targets.add(t);targets.add(nullptr);}
    else if(id==3){for(auto* t:marked)if(eligible(*t))targets.add(t);if(masterSelected)targets.add(nullptr);}
    else if(isPositiveAndBelow(id-10,all.size()))targets.add(all[id-10]);
    if(targets.isEmpty()){setStatus("Selecciona al menos una pista que produzca audio.");return;}
    const auto& o=panel.options;const auto ext=o.pcm?extension(o.format):String(".mp3");
    FileChooser chooser(targets.size()>1?"Nombre base para los archivos de las pistas":"Guardar audio",project.withFileExtension(ext),"*"+ext);
    if(!chooser.browseForFileToSave(false))return;
    const auto base=chooser.getResult().withFileExtension(ext);
    auto paths=destinations(base,targets,o);StringArray existing;for(auto& f:paths)if(f.exists())existing.add(f.getFileName());
    if(!existing.isEmpty()&&!AlertWindow::showOkCancelBox(MessageBoxIconType::QuestionIcon,"Sustituir archivos",existing.joinIntoString("\n"),"Sustituir","Cancelar",this))return;
    panel.savePrefs(prefs);
    String report;auto result=writeAudioExport(o,{TP(seconds(panel.from)),TP(seconds(panel.from+panel.count))},targets,base,report);
    if(result.failed()){
        setStatus(result.getErrorMessage());
        AlertWindow::showMessageBoxAsync(MessageBoxIconType::WarningIcon,String::fromUTF8("Exportación de audio"),result.getErrorMessage(),"Cerrar",this);
    }else setStatus(String::fromUTF8("Exportado · ")+report);
}
