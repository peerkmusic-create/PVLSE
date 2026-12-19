#pragma once
#include <juce_audio_utils/juce_audio_utils.h>

// Probe only the selected VST3 class. Shell bundles can expose several different processors.
class MasteringLoadCheck final : private juce::Timer {
public:
    using Completion = std::function<void(bool, juce::String)>;
    static bool applies(const juce::PluginDescription& d) {
        if (!d.pluginFormatName.equalsIgnoreCase("VST3")) return false;
        auto matches = [&](juce::String text) {
            auto key = text.toLowerCase().retainCharacters("abcdefghijklmnopqrstuvwxyz0123456789");
            return text.startsWithIgnoreCase("T-RackS") || text.startsWithIgnoreCase("T RackS") || (d.manufacturerName.containsIgnoreCase("IK Multimedia")
                && (key.startsWith("tracks") || key.startsWith("tr5") || key.startsWith("tr6")));
        };
        return matches(d.name) || matches(d.descriptiveName) || (juce::File::isAbsolutePath(d.fileOrIdentifier) && matches(juce::File(d.fileOrIdentifier).getFileNameWithoutExtension()));
    }
    bool running() const { return child != nullptr; }
    ~MasteringLoadCheck() override { cancel(); }
    void cancel() {
        stopTimer();
        if (child && child->isRunning()) child->kill();
        child.reset(); finished = {};
        if (folder != juce::File()) { folder.deleteRecursively(); folder = juce::File(); }
    }
    void start(const juce::PluginDescription& d, double rate, int block, Completion done, int timeoutMs=90000) {
        using namespace juce;
        if (running()) { done(false,juce::String::fromUTF8("Hay otra comprobación de VST3 en curso")); return; }
        folder=File::getSpecialLocation(File::tempDirectory).getChildFile("PVLSE-vst-"+Uuid().toString());
        finished=std::move(done);
        if (folder.createDirectory().failed()) { finish(false,"No se pudo crear la carpeta temporal"); return; }
        XmlElement request("PVLSE_MASTER_CHECK");
        request.addChildElement(d.createXml().release());
        request.setAttribute("rate",rate); request.setAttribute("block",block);
        auto file=folder.getChildFile("request.xml");
        if (!file.replaceWithText(request.toString())) { finish(false,juce::String::fromUTF8("No se pudo preparar la comprobación")); return; }
        child=std::make_unique<ChildProcess>();
        if (!child->start(StringArray{File::getSpecialLocation(File::currentExecutableFile).getFullPathName(),
                                      "--check-master-vst",file.getFullPathName()},0)) {
            finish(false,juce::String::fromUTF8("No se pudo iniciar la comprobación")); return;
        }
        deadline=Time::getMillisecondCounterHiRes()+timeoutMs;
        startTimer(50);
    }
    static int run(const juce::File& requestFile) {
        using namespace juce;
        auto request=parseXML(requestFile);
        PluginDescription d;
        if (!request || !request->hasTagName("PVLSE_MASTER_CHECK") || !request->getFirstChildElement()
            || !d.loadFromXml(*request->getFirstChildElement()) || d.pluginFormatName!="VST3") return 2;
        auto folder=requestFile.getParentDirectory();
        auto stage=[&](const String& message){ folder.getChildFile("stage.txt").replaceWithText(message); };
        auto fail=[&](const String& message){folder.getChildFile("error.txt").replaceWithText(message);return 3;};
        double rate=request->getDoubleAttribute("rate"); int block=request->getIntAttribute("block");
        if (!(rate>=8000 && rate<=768000 && block>0 && block<=65536)) return fail(juce::String::fromUTF8("Configuración de audio no válida"));
        stage(juce::String::fromUTF8("creación del procesador"));
        AudioPluginFormatManager formats; formats.addDefaultFormats(); String error;
        auto instance=formats.createPluginInstance(d,rate,block,error);
        if (!instance) return fail(error.isNotEmpty()?error:String("El VST3 no pudo crear el procesador"));
        stage(juce::String::fromUTF8("preparación del audio"));
        instance->enableAllBuses();
        instance->setRateAndBufferSizeDetails(rate,block);
        instance->prepareToPlay(rate,block);
        const int channels=jmax(2,instance->getTotalNumInputChannels(),instance->getTotalNumOutputChannels());
        if (channels>256) return fail(juce::String::fromUTF8("Configuración de canales no admitida en la comprobación"));
        AudioBuffer<float> audio(channels,block); MidiBuffer midi;
        stage("procesamiento de audio");
        for(int i=0;i<8;++i){
            audio.clear(); midi.clear();
            if(i==0) for(int ch=0;ch<jmin(2,instance->getTotalNumInputChannels());++ch) audio.setSample(ch,0,.125f);
            instance->processBlock(audio,midi);
            for(int ch=0;ch<instance->getTotalNumOutputChannels();++ch)
                for(int n=0;n<block;++n) if(!std::isfinite(audio.getSample(ch,n))) return fail("El VST3 ha generado audio no finito");
        }
        stage("notificaciones del VST3");
        MessageManager::getInstance()->runDispatchLoopUntil(80);
        stage(juce::String::fromUTF8("liberación del procesador"));
        instance->releaseResources(); instance.reset();
        return folder.getChildFile("ok").replaceWithText(d.createIdentifierString())?0:3;
    }
private:
    std::unique_ptr<juce::ChildProcess> child;
    juce::File folder;
    double deadline=0;
    Completion finished;
    void finish(bool ok, juce::String reason) {
        auto notify=std::move(finished); cancel(); if(notify) notify(ok,std::move(reason));
    }
    void timerCallback() override {
        if (child->isRunning()) {
            if(juce::Time::getMillisecondCounterHiRes()<deadline) return;
            finish(false,"Tiempo agotado durante "+folder.getChildFile("stage.txt").loadFileAsString()); return;
        }
        auto error=folder.getChildFile("error.txt").loadFileAsString();
        auto ok=child->getExitCode()==0 && folder.getChildFile("ok").existsAsFile();
        if(!ok && error.isEmpty()) error=juce::String::fromUTF8("El proceso se cerró durante ")+folder.getChildFile("stage.txt").loadFileAsString();
        finish(ok,error);
    }
};
