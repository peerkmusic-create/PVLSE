// Tracktion's outer callback includes graph workers and waits. Driver XRuns are
// read separately because the backend may not implement the counter.
class AudioPerformancePanel final : public Component, private Timer {
    Main& app;
    tracktion::CallbackTrace& trace;
    TextEditor report;
    TextButton start, saveLog;
    uint64_t generation=0, firstLost=0, blocks=0, late=0, muted=0;
    int firstDriver=-1, finalDriver=-1;
    String captureDevice, finalDevice;
    double maxUs=0, rate=0;
    int frames=0;
    bool mixed=false;
    File logFile;
    std::unique_ptr<FileOutputStream> csv;
    // One-microsecond buckets through 100 ms; maximum is retained without clipping.
    std::vector<uint64_t> histogram = std::vector<uint64_t>(100002);
    String language(const char* es,const char* en) const {return app.voiceEnglish()?en:String::fromUTF8(es);}
    int driverCount() const {
        if(auto* d=app.engine.getDeviceManager().deviceManager.getCurrentAudioDevice()) return d->getXRunCount();
        return -1;
    }
    String deviceName() const {
        if(auto* d=app.engine.getDeviceManager().deviceManager.getCurrentAudioDevice())return d->getTypeName()+" / "+d->getName();
        return {};
    }
    void drain() {
        tracktion::CallbackTrace::Block b;
        const double ticks=double(Time::getHighResolutionTicksPerSecond());
        while(trace.pop(b)) {
            if(b.generation!=generation || b.rate<=0 || b.frames<=0)continue;
            double us=b.elapsed*1.e6/ticks, deadline=b.frames*1.e6/b.rate;
            if(blocks && (rate!=b.rate || frames!=b.frames))mixed=true;
            frames=b.frames;rate=b.rate;++blocks;late+=us>deadline;muted+=b.mutedChunks;
            maxUs=std::max(maxUs,us);
            ++histogram[std::min(histogram.size()-1,size_t(std::ceil(us)))];
            if(csv) *csv << String(int64(b.start)) << "," << String(int64(b.elapsed)) << ","
                         << String(int64(Time::getHighResolutionTicksPerSecond())) << "," << String(b.rate,3)
                         << "," << String(b.frames) << "," << String(b.mutedChunks) << "\n";
        }
    }
    void begin() {
        if(trace.capture.load())return;
        tracktion::CallbackTrace::Block old;
        while(trace.pop(old)){}
        std::fill(histogram.begin(),histogram.end(),0);
        firstLost=trace.lost.load();firstDriver=driverCount();finalDriver=-1;captureDevice=deviceName();blocks=late=muted=0;maxUs=0;mixed=false;
        rate=0;frames=0;
        static uint64_t serial=0;
        generation=++serial;
        trace.capture.store(generation,std::memory_order_release);
        start.setButtonText(language("Detener","Stop"));
    }
    void finish() {
        trace.capture.store(0,std::memory_order_release);
        // Fence the final in-flight callback only on explicit stop, outside the audio thread.
        {const ScopedLock guard(app.engine.getDeviceManager().deviceManager.getAudioCallbackLock());}
        drain();
        finalDriver=driverCount();finalDevice=deviceName();
        if(csv){csv->flush();if(csv->getStatus().failed())app.setStatus(language("Error al escribir CSV","CSV write failed"));csv.reset();}
        start.setButtonText(language("Nueva medición","New capture"));
        saveLog.setEnabled(true);
    }
    String percentile(double fraction) const {
        if(!blocks)return "-";
        uint64_t sum=0;
        auto target=uint64_t(std::ceil(fraction*blocks));
        for(size_t i=0;i<histogram.size();++i) if((sum+=histogram[i])>=target)
            return i+1==histogram.size()?String(">100000"):String(int(i));
        return "-";
    }
    void timerCallback() override {
        if(!isShowing()){if(trace.capture.load())finish();return;}
        drain();
        const bool active=trace.capture.load()!=0;
        const String device=active||generation==0?deviceName():finalDevice;
        String s=device;
        if(s.isEmpty())s=language("Sin dispositivo","No device");
        s+="\n"+String(rate,0)+" Hz   /   "+String(frames)+" frames";
        if(rate>0)s+="   /   "+String(1000.*frames/rate,3)+" ms";
        s+="   /   "+String(app.engine.getEngineBehaviour().getNumberOfCPUsToUseForAudio())+language(" hilos de audio máx."," max. audio threads");
        if(mixed)s+="   "+language("Configuración variable","Variable configuration");
        s+="\n"+language("Bloques","Blocks")+"  "+String(int64(blocks))+"    > "+language("plazo","deadline")+"  "+String(int64(late));
        s+="\n"+language("Tramos silenciados por carga","Chunks muted by overload")+"  "+String(int64(muted));
        const int d=active?driverCount():finalDriver;
        s+="\nXRuns (driver)  "+(d>=firstDriver&&firstDriver>=0&&!mixed&&device==captureDevice?String(d-firstDriver):String("N/D"));
        s+="    "+language("Registros perdidos","Lost records")+"  "+String(int64(trace.lost.load()-firstLost));
        s+="\n\n"+language("Tiempo de motor","Engine time")+" (µs)\np50  "+percentile(.5)+"    p95  "+percentile(.95)+"    p99  "+percentile(.99)+"    p99.9  "+percentile(.999)+"    max  "+String(maxUs,1);
        if(app.edit) {
            std::vector<std::pair<double,String>> costs;
            for(auto* p:te::getAllPlugins(*app.edit,true)) if(p->shouldMeasureCpuUsage() && p->isEnabled()){
                auto* t=p->getOwnerTrack();
                costs.emplace_back(p->getCpuUsage(),(t?t->getName():String("Master"))+" / "+p->getName());
            }
            std::stable_sort(costs.begin(),costs.end(),[](auto& a,auto& b){return a.first>b.first;});
            s+="\n\n"+language("Carga por dispositivo (% del bloque, suavizado)","Device load (% of block, smoothed)");
            for(size_t i=0;i<std::min<size_t>(6,costs.size());++i)s+="\n"+String(costs[i].first*100.,1)+" %    "+costs[i].second;
        }
        report.setText(s,false);
    }
public:
    explicit AudioPerformancePanel(Main& m):app(m),trace(m.engine.getDeviceManager().callbackTrace){
        addAndMakeVisible(report);report.setMultiLine(true);report.setReadOnly(true);
        addAndMakeVisible(start);addAndMakeVisible(saveLog);start.setButtonText(language("Medir","Measure"));
        saveLog.setButtonText(language("Medir y guardar CSV…","Capture to CSV…"));
        start.onClick=[this]{if(trace.capture.load())finish();else{begin();saveLog.setEnabled(false);}timerCallback();};
        saveLog.onClick=[this]{
            FileChooser chooser(language("Guardar medición","Save capture"),File{},"*.csv");
            if(!chooser.browseForFileToSave(true))return;
            logFile=chooser.getResult();auto output=std::make_unique<FileOutputStream>(logFile);
            if(!output->openedOk()||!output->setPosition(0)||output->truncate().failed()){app.setStatus(language("No se pudo abrir el CSV","Cannot open CSV"));return;}
            csv=std::move(output);*csv<<"start_ticks,elapsed_ticks,ticks_per_second,sample_rate,frames,muted_chunks\n";
            begin();saveLog.setEnabled(false);
        };
        firstLost=trace.lost.load();firstDriver=driverCount();setSize(660,370);startTimerHz(3);
    }
    ~AudioPerformancePanel() override {if(trace.capture.load())finish();}
    void resized() override {auto bounds=getLocalBounds().reduced(8);auto buttons=bounds.removeFromBottom(32);start.setBounds(buttons.removeFromLeft(150));saveLog.setBounds(buttons.removeFromLeft(235));report.setBounds(bounds);}
};

void Main::showAudioPerformance() {
    if(performanceWindow){performanceWindow->setVisible(true);performanceWindow->toFront(true);return;}
    auto* window=windows.add(new FloatWindow(voiceEnglish()?"Audio performance":String::fromUTF8("Rendimiento de audio"),new AudioPerformancePanel(*this)));
    performanceWindow=window;
}
