#pragma once
namespace audioExport {
enum class PCM { wav=1, aiff, flac };
enum class Dither { none=1, rectangular, triangular };
struct Settings {
    PCM format=PCM::wav;
    Dither dither=Dither::triangular;
    int rate=48000, bits=24;
    bool pcm=true, mp3=false, mono=false, normalise=false, loop=false, wet=false, realtime=false;
};
inline String extension(PCM pcm) { return pcm==PCM::aiff?".aif":pcm==PCM::flac?".flac":".wav"; }
inline File encoder() {
   #if JUCE_WINDOWS
    const auto name="lame.exe";
   #else
    const auto name="lame";
   #endif
    return File::getSpecialLocation(File::currentExecutableFile).getSiblingFile(name);
}
struct Levels { double peak=0; int64 frames=0; int channels=0; };
using Cancel=std::function<bool()>;
inline Result inspect(AudioFormatReader& reader,bool mono,Levels& out,Cancel stop={}) {
    if (reader.lengthInSamples<=0 || reader.numChannels<1 || reader.numChannels>2)
        return Result::fail(String::fromUTF8("El archivo de audio está vacío o tiene canales no válidos."));
    out={0,reader.lengthInSamples,mono?1:int(reader.numChannels)};
    AudioBuffer<float> buffer(2,8192);
    for(int64 pos=0;pos<reader.lengthInSamples;pos+=buffer.getNumSamples()){
        if(stop&&stop())return Result::fail(String::fromUTF8("Exportación cancelada."));
        const int n=int(std::min<int64>(buffer.getNumSamples(),reader.lengthInSamples-pos));
        if(!reader.read(&buffer,0,n,pos,true,true))return Result::fail("Error de lectura en el audio renderizado.");
        for(int i=0;i<n;++i){
            const double l=buffer.getSample(0,i),r=reader.numChannels==2?buffer.getSample(1,i):l;
            if(!std::isfinite(l)||!std::isfinite(r))return Result::fail("Un dispositivo ha generado muestras de audio no finitas.");
            out.peak=std::max(out.peak,mono?std::abs((l+r)*0.5):std::max(std::abs(l),std::abs(r)));
        }
    }
    return Result::ok();
}
inline Result encodePCM(AudioFormatReader& reader,const File& output,const Settings& o,const Levels& levels,
                        const StringPairArray& metadata,Cancel stop={}) {
    WavAudioFormat wave;AiffAudioFormat aiff;FlacAudioFormat flac;
    AudioFormat* codec=&wave;
    if(o.format==PCM::aiff)codec=&aiff;
    if(o.format==PCM::flac)codec=&flac;
    auto stream=output.createOutputStream();
    if(!stream)return Result::fail("No se puede escribir en la carpeta elegida.");
    std::unique_ptr<AudioFormatWriter> writer(codec->createWriterFor(stream.get(),reader.sampleRate,
        unsigned(levels.channels),o.bits,metadata,0));
    if(!writer)return Result::fail("El formato no admite estos ajustes.");
    stream.release();
    const double gain=o.normalise&&levels.peak>0?1.0/levels.peak:1.0;
    const double lsb=std::ldexp(1.,1-o.bits);
    Random random;
    AudioBuffer<float> buffer(2,8192);
    for(int64 pos=0;pos<levels.frames;pos+=buffer.getNumSamples()){
        if(stop&&stop())return Result::fail(String::fromUTF8("Exportación cancelada."));
        const int n=int(std::min<int64>(buffer.getNumSamples(),levels.frames-pos));
        if(!reader.read(&buffer,0,n,pos,true,true))return Result::fail("Error al leer la mezcla intermedia.");
        for(int i=0;i<n;++i){
            if(o.mono&&reader.numChannels==2)buffer.setSample(0,i,0.5f*(buffer.getSample(0,i)+buffer.getSample(1,i)));
            for(int ch=0;ch<levels.channels;++ch){
                double x=buffer.getSample(ch,i)*gain;
                if(levels.peak>0&&o.bits<32&&o.dither!=Dither::none)
                    x+=lsb*(o.dither==Dither::triangular?random.nextDouble()-random.nextDouble():random.nextDouble()-.5);
                buffer.setSample(ch,i,float(x));
            }
        }
        if(!writer->writeFromAudioSampleBuffer(buffer,0,n))return Result::fail("Error al escribir el archivo de audio.");
    }
    if(o.format==PCM::wav&&!writer->flush())return Result::fail("No se ha podido cerrar el archivo de audio.");
    return Result::ok();
}
struct Output { File staged,dest,backup; bool installed=false; };
inline Result publish(std::vector<Output>& files,const File& stage) {
    for(size_t i=0;i<files.size();++i){
        auto& f=files[i];
        if(f.dest.isDirectory())break;
        if(f.dest.existsAsFile()){
            f.backup=stage.getChildFile("anterior-"+String(int(i)));
            if(!f.dest.moveFileTo(f.backup))break;
        }
        if(!f.staged.moveFileTo(f.dest))break;
        f.installed=true;
        if(i+1==files.size())return Result::ok();
    }
    for(auto it=files.rbegin();it!=files.rend();++it){
        if(it->installed)it->dest.deleteFile();
        if(it->backup.existsAsFile()&&!it->backup.moveFileTo(it->dest))
            return Result::fail("No se pudo restaurar el archivo anterior. Copia de seguridad en "+stage.getFullPathName());
    }
    return Result::fail(String::fromUTF8("No se pudo guardar la exportación en la carpeta elegida."));
}
inline bool eligible(te::AudioTrack& t) {
    if(!bool(t.state["pvlseMidi"])||!t.getInputTracks().isEmpty()||t.state.hasProperty("pvlseReturn"))return true;
    for(auto* c:t.getClips())if(dynamic_cast<te::WaveAudioClip*>(c))return true;
    for(auto* p:t.pluginList)
        if(p->isSynth() || (!dynamic_cast<te::VolumeAndPanPlugin*>(p)&&!dynamic_cast<te::LevelMeterPlugin*>(p)
           &&!dynamic_cast<te::AuxSendPlugin*>(p)))return true;
    return false;
}
// Track the sources which can actually affect this stem, including sidechains and aux donors.
inline std::set<te::AudioTrack*> requiredSources(te::Edit& edit,te::AudioTrack& target,bool wet) {
    auto tracks=te::getAudioTracks(edit);std::set<te::AudioTrack*> needed;
    std::function<void(te::AudioTrack*)> add=[&](te::AudioTrack* t){
        if(!t||!needed.insert(t).second)return;
        for(auto* input:t->getInputTracks())add(dynamic_cast<te::AudioTrack*>(input));
        for(auto* p:t->pluginList){
            add(te::findAudioTrackForID(edit,p->getSidechainSourceID()));
            if(auto* ret=dynamic_cast<te::AuxReturnPlugin*>(p))
                for(auto* sender:tracks)if(sender->getAuxSendPlugin(ret->busNumber))add(sender);
        }
    };
    add(&target);
    if(wet){
        auto controls=[&](te::PluginList& list){for(auto* p:list)add(te::findAudioTrackForID(edit,p->getSidechainSourceID()));};
        controls(edit.getMasterPluginList());
        for(auto* t=target.getOutput().getDestinationTrack();t;t=t->getOutput().getDestinationTrack())controls(t->pluginList);
        const auto sources=needed;
        for(auto* src:sources)for(auto* p:src->pluginList)if(auto* send=dynamic_cast<te::AuxSendPlugin*>(p))
            for(auto* t:tracks)if(t->state.hasProperty("pvlseReturn")&&int(t->state["pvlseReturn"])==send->getBusNumber())controls(t->pluginList);
    }
    return needed;
}
// Route unwanted dry outputs to a silent destination after the track's sidechain
// tap. A gain plugin on the source itself would also silence that tap.
inline bool configureStem(te::Edit& edit,te::AudioTrack& target,bool wet) {
    auto all=te::getAudioTracks(edit);
    te::AudioTrack::Ptr sink;bool routingOK=true;
    auto closeDryPath=[&](te::AudioTrack& t){
        if(!sink){
            sink=edit.insertNewAudioTrack(te::TrackInsertPoint::getEndOfTracks(edit),nullptr);
            if(!sink||!sink->getVolumePlugin()){routingOK=false;return;}
            sink->getVolumePlugin()->setSliderPos(0);
        }
        if(routingOK)t.getOutput().setOutputToTrack(sink.get());
    };
    if(!wet){
        target.getOutput().setOutputToDefaultDevice(false);
        for(auto* t:all)if(t!=&target&&!t->getOutput().getDestinationTrack())closeDryPath(*t);
        return routingOK;
    }
    std::set<te::AudioTrack*> inputs,outputs;
    std::function<void(te::AudioTrack*)> upstream=[&](te::AudioTrack* t){
        if(!inputs.insert(t).second)return;
        for(auto* input:t->getInputTracks())if(auto* a=dynamic_cast<te::AudioTrack*>(input))upstream(a);
    };
    upstream(&target);
    std::function<void(te::AudioTrack*)> downstream=[&](te::AudioTrack* t){
        if(!t||!outputs.insert(t).second)return;
        downstream(t->getOutput().getDestinationTrack());
        for(auto* p:t->pluginList)if(auto* send=dynamic_cast<te::AuxSendPlugin*>(p))
            for(auto* ret:all)if(ret->state.hasProperty("pvlseReturn")&&int(ret->state["pvlseReturn"])==send->getBusNumber())downstream(ret);
    };
    for(auto* t:inputs)downstream(t);
    std::set<int> inputReturnBuses;
    for(auto* t:inputs)if(t->state.hasProperty("pvlseReturn"))inputReturnBuses.insert(int(t->state["pvlseReturn"]));
    for(auto* t:all){
        if(inputs.count(t))continue;
        if(outputs.count(t)){
            auto clips=t->getClips();for(auto* c:clips)c->removeFromParent();
            continue;
        }
        auto plugins=t->pluginList.getPlugins();
        for(auto p:plugins)if(auto* send=dynamic_cast<te::AuxSendPlugin*>(raw(p)))
            if(!inputReturnBuses.count(send->getBusNumber()))send->deleteFromParent();
        auto* destination=t->getOutput().getDestinationTrack();
        if(!destination||outputs.count(destination))closeDryPath(*t);
    }
    return routingOK;
}
}
