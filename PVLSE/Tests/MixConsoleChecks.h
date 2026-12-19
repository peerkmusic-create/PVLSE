newProject(false,true);stopTimer();setSize(1600,1000);showConsole=false;toggleConsole();
auto all=tracksList();
std::vector<Slider*> faders;
std::function<void(Component&)> findFaders=[&](Component& parent){
    for(auto* c:parent.getChildren()){
        if(auto* slider=dynamic_cast<Slider*>(c);slider&&slider->getName()=="Volumen dB")faders.push_back(slider);
        findFaders(*c);
    }
};
findFaders(*mixConsole);
check(faders.size()==size_t(all.size()+1),"Mixer contains track, return and master faders");
if(!all.isEmpty()&&faders.size()==size_t(all.size()+1)){
    auto* v=all[0]->getVolumePlugin();
    // Read the ID indirectly through the model, independent of child Z order.
    Slider* strip=nullptr;
    v->setVolumeDb(-8.125f);mixConsole->refresh();
    for(auto* slider:faders)if(std::abs(slider->getValue()+8.125)<.001)strip=slider;
    check(strip!=nullptr,"Arrangement gain propagates to the matching strip");
    if(strip){
        strip->setValue(-6.,sendNotificationSync);
        check(std::abs(v->getVolumeDb()+6)<.0001,"Mixer changes the actual track parameter");
        history(false);check(std::abs(v->getVolumeDb()+8.125)<.001,"Undo restores the track gain");
        history(true);check(std::abs(v->getVolumeDb()+6)<.001,"Redo restores the mixer gesture");
        strip->setValue(-100.,sendNotificationSync);check(v->getSliderPos()==0,"Bottom fader position mutes the signal");
        strip->setValue(0.,sendNotificationSync);
    }
    const auto x=all[0]->itemID;moveSelectedTracks(1);mixConsole->refresh();
    check(te::findAudioTrackForID(*edit,x)!=nullptr,"Reorder keeps the mix parameter associated with its track");
}
auto previousHeight=visibleDetailHeight();toggleConsole();toggleConsole();
check(visibleDetailHeight()==previousHeight&&mixConsole->isVisible(),"Mixer toggles from its normal entry point and retains height");
for(auto rate:{44100,48000})for(auto block:{64,256,1024}){
    te::LevelMeasurer measurer;MeterTap tap;tap.attach(&measurer);measurer.mixerFeed.sampleRate=rate;
    AudioBuffer<float> data(2,block);data.clear();auto* v=all[0]->getVolumePlugin();
    v->setVolumeDb(-6);const float gain=te::volumeFaderPositionToGain(v->getSliderPos());
    float expectedPeak=std::pow(10.f,-18.f/20)*gain;
    int sample=0;double clock=100.;
    for(int b=0;b*block<rate*2;++b){
        for(int i=0;i<block;++i,++sample)data.setSample(0,i,expectedPeak*std::sin(2*MathConstants<double>::pi*997.*sample/rate));
        measurer.processBuffer(data,0,block);clock+=1000.*block/rate;
    }
    tap.update(clock);
    bool steady=std::abs(tap.displayPeak+24)<.005&&std::abs(tap.rmsDb[0]+27.0103)<.03&&tap.highest[1]<-99;
    data.clear();data.setSample(1,block-1,.8f);measurer.processBuffer(data,0,block);data.clear();
    for(int i=0;i<16;++i)measurer.processBuffer(data,0,block);
    tap.update(clock+50);
    check(steady&&std::abs(tap.highest[1]+1.9382)<.002,"Peak RMS and one-sample impulse "+String(rate)+"/"+String(block));
}
all[0]->getVolumePlugin()->setVolumeDb(0);
{
    auto* testTrack=all[0];auto* level=testTrack->getVolumePlugin();
    level->setPan(0);edit->getMasterVolumePlugin()->setVolumeDb(0);
    edit->getMasterVolumePlugin()->setPan(0);
    AudioBuffer<float> tone(2,48000);tone.clear();
    for(int i=0;i<tone.getNumSamples();++i)tone.setSample(0,i,float(.125892541179*std::sin(2*MathConstants<double>::pi*1000*i/48000)));
    auto file=dir.getChildFile("Tone.wav");editing::write(file,tone,48000);
    auto clip=testTrack->insertWaveClip("Calibration",file,{{TP(0),TP(1)},TD(0)},false);
    if(clip){clip->setAutoTempo(false);clip->setAutoCrossfade(false);}
    auto render=[&](String suffix,float db,AudioBuffer<float>& audio){
        level->setVolumeDb(db);edit->dispatchPendingUpdatesSynchronously();
        WavAudioFormat wav;te::Renderer::Parameters settings(*edit);
        settings.tracksToDo.setRange(0,te::getAllTracks(*edit).size(),true);
        settings.destFile=dir.getChildFile("Render-"+suffix+".wav");settings.audioFormat=&wav;
        settings.sampleRateForAudio=48000;settings.blockSizeForAudio=256;settings.bitDepth=32;settings.canRenderInMono=false;
        settings.usePlugins=true;settings.useMasterPlugins=true;settings.checkNodesForAudio=false;
        settings.time={TP(0),TP(.75)};settings.endAllowance=TD(0);
        auto output=renderDetached("Mixer QA",settings);double rate=0;String err;
        return editing::read(output,audio,rate,err)&&rate==48000&&audio.getNumSamples()>30000;
    };
    AudioBuffer<float> unity,open,closed;
    bool valid=render("unity",0,unity)&&render("open",-6,open);toggleConsole();
    valid=render("closed",-6,closed)&&valid;toggleConsole();
    if(valid){
        auto measure=[](AudioBuffer<float>& data){return Decibels::gainToDecibels(data.getMagnitude(0,12000,12000));};
        auto before=measure(unity),after=measure(open);
        check(std::abs(before+18.f)<.02f&&std::abs(after+24.f)<.02f,"Full signal path at unity and -6 dB: "+String(before,5)+" / "+String(after,5)+" dBFS");
        bool matches=open.getNumSamples()==closed.getNumSamples()&&open.getNumChannels()==closed.getNumChannels();
        if(matches)for(int c=0;c<open.getNumChannels();++c)matches&=std::equal(open.getReadPointer(c),open.getReadPointer(c)+open.getNumSamples(),closed.getReadPointer(c));
        check(matches&&open.getMagnitude(1,12000,12000)<.00001,"Open and closed mixer render identical samples and preserve empty right channel");
    }else check(false,"Could not read the calibration renders");
    level->setVolumeDb(0);
}
const File fixture(SystemStats::getEnvironmentVariable("PVLSE_QA_VST3",""));
if(fixture.exists()){
    AudioPluginFormatManager finder;finder.addDefaultFormats();OwnedArray<PluginDescription> found;
    for(auto* f:finder.getFormats())f->findAllTypesForFile(found,fixture.getFullPathName());
    check(found.size()==1,"Editor fixture is a real VST3");
    if(found.size()==1){
        engine.getPluginManager().knownPluginList.addType(*found[0]);te::Plugin::Ptr plugins[2];
        for(int i=0;i<2;++i){
            selectTrack(i);addDevice({found[0]->name,te::ExternalPlugin::xmlTypeName,*found[0],false});
            auto* p=track()->pluginList.findFirstPluginOfType<te::ExternalPlugin>();plugins[i]=p;
            for(int j=0;p&&p->isInitialisingAsync()&&j<400;++j)MessageManager::getInstance()->runDispatchLoopUntil(10);
            if(p)requestExternalWindow(p);
        }
        auto windowFor=[&](te::Plugin::Ptr p)->FloatWindow*{for(auto* w:windows)if(w->keep==p)return w;return nullptr;};
        auto* a=windowFor(plugins[0]);auto* b=windowFor(plugins[1]);
        check(a&&b&&a!=b,"Two separate VST editors opened");
        if(a&&b){
            auto nativeEditor=[](te::Plugin::Ptr p,FloatWindow* w){
                auto* ext=dynamic_cast<te::ExternalPlugin*>(p.get());
                auto* proc=ext?ext->getAudioPluginInstance():nullptr;
                return proc&&proc->getActiveEditor()&&w->getContentComponent()==proc->getActiveEditor();
            };
            check(nativeEditor(plugins[0],a)&&nativeEditor(plugins[1],b),"Both windows contain their VST3-provided editor");
            check(a->getPosition()!=b->getPosition(),"Two editors open at staggered positions");
            selectMaster(false);toggleConsole();toggleConsole();selectTrack(0);timeline.grabKeyboardFocus();
            check(a->isVisible()&&b->isVisible(),"Both editors remain visible when focusing the arrangement and mixer");
            const KeyPress groupKey('p',ModifierKeys(ModifierKeys::ctrlModifier|ModifierKeys::altModifier),'p');
            keyPressed(groupKey,this);check(!a->isVisible()&&!b->isVisible(),"Manual group command hides both editors");
            keyPressed(groupKey,this);check(a->isVisible()&&b->isVisible(),"Manual group command restores both editors");
            a->closeButtonPressed();check(!a->isVisible()&&b->isVisible(),"Manual hide affects only the requested editor");
            requestExternalWindow(plugins[0]);check(a->isVisible()&&windowFor(plugins[0])==a,"Reopen reuses the same editor");
            selectTrack(1);removeDevice(currentPlugins().indexOf(plugins[1].get()));
            check(windowFor(plugins[0])==a&&a->isVisible()&&!windowFor(plugins[1]),"Removing one instance retains the other window");
        }
    }
}
timerCallback();mixConsole->refresh();
auto capture=createComponentSnapshot(getLocalBounds());FileOutputStream stream(dir.getChildFile("Mixer.png"));PNGImageFormat().writeImageToStream(capture,stream);

#include "Mixer/BufferBenchmark.h"
