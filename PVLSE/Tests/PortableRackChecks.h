auto fixture=File(SystemStats::getEnvironmentVariable("PVLSE_QA_PORTABLE_RACK",""));
auto source=fixture.getChildFile("AM_ELASTIC.pvlserack"),session=fixture.getChildFile("AM_ELASTIC_SEQ_1.pvlse");
String error;auto xml=RackEngine::readADG(source,error);auto doc=parseXML(xml);
check(doc&&bool(pvlseRack::expand(*doc)),"Native rack parses without any Ableton installation");
if(!doc)return 1;
auto* chain=doc->getChildByName("Chain");check(chain&&chain->getNumChildElements()==12,"11 serial devices plus chain mixer");
auto* variations=doc->getChildByName("Variations");check(variations&&variations->getNumChildElements()==19,"19 named macro variations");
int mappings=0;for(auto* d:chain->getChildIterator())for(auto* p:d->getChildIterator())if(p->hasAttribute("macro"))++mappings;
check(mappings==17&&doc->getChildByName("Macros")->getNumChildElements()==16,"16 macro slots and 17 parameter bindings");
auto original=File(SystemStats::getEnvironmentVariable("PVLSE_QA_ORIGINAL_ADG",""));
newProject(false);stopTimer();dropFilesNew({original.getFullPathName()},0);
NativeRack* loaded=nullptr;for(auto* t:tracksList())if(auto* p=t->pluginList.findFirstPluginOfType<NativeRack>())loaded=p;
check(loaded&&loaded->document()&&loaded->rack().blocked==0,"Original ADG imported on an instrument track");
newProject(false);dropFilesNew({source.getFullPathName()},0);loaded=nullptr;
for(auto* t:tracksList())if(auto* p=t->pluginList.findFirstPluginOfType<NativeRack>())loaded=p;
check(loaded&&loaded->isSynth()&&loaded->rack().blocked==0,"Drop .pvlserack uses the native rack");
load(session);stopTimer();auto rows=tracksList();if(rows.isEmpty())return 1;
auto* p=rows[0]->pluginList.findFirstPluginOfType<NativeRack>();
check(p&&p->getNumAutomatableParameters()>=17,"Embedded rack reopens in the supplied project");if(!p)return 1;
auto* clip=dynamic_cast<te::MidiClip*>(rows[0]->getClips().getFirst());
check(clip&&clip->getSequence().getNumNotes()==64,"All 64 editable MIDI notes in the project");
auto render=[&](String label,AudioBuffer<float>& result){
    edit->dispatchPendingUpdatesSynchronously();WavAudioFormat wav;te::Renderer::Parameters settings(*edit);
    settings.tracksToDo.setRange(0,te::getAllTracks(*edit).size(),true);
    settings.destFile=dir.getChildFile(label+".wav");settings.audioFormat=&wav;settings.sampleRateForAudio=44100;
    settings.bitDepth=24;settings.blockSizeForAudio=256;settings.usePlugins=settings.useMasterPlugins=true;
    settings.canRenderInMono=false;settings.checkNodesForAudio=false;settings.time={TP(0),TP(8)};settings.endAllowance=TD(0);
    auto output=renderDetached("PVLSE Rack QA",settings);String err;double sr=0;
    return editing::read(output,result,sr,err)&&sr==44100&&result.getNumSamples()>=352798;
};
AudioBuffer<float> dry,changed;
auto energy=[](auto& b){return b.getRMSLevel(0,0,b.getNumSamples());};
bool ok=render("AM_ELASTIC_PVLSE",dry);check(ok,"Project renders eight seconds at 44100 Hz");
if(ok)check(std::isfinite(energy(dry))&&energy(dry)>.001f&&dry.getMagnitude(0,dry.getNumSamples())<=1.f,"Stereo render contains finite signal");
auto compare=[&](const AudioBuffer<float>& a,const AudioBuffer<float>& b){double sum=0;int n=jmin(a.getNumSamples(),b.getNumSamples());for(int i=0;i<n;++i){double v=a.getSample(0,i)-b.getSample(0,i);sum+=v*v;}return n?std::sqrt(sum/n):0.;};
p->getAutomatableParameter(12)->setParameter(127,sendNotification);p->getAutomatableParameter(14)->setParameter(70,sendNotification);
bool arp=render("Arp-enabled",changed);check(ok&&arp&&compare(dry,changed)>.001,"Arpeggiator and gate change the rendered notes");
auto editor=makeDeviceEditor(p,true);bool variationOK=false,editOK=false;int countSliders=0;
if(editor){
 editor->setSize(980,275);
 for(auto* c:editor->getChildren()){
    if(auto* box=dynamic_cast<ComboBox*>(c);box&&box->getNumItems()==19){
        box->setSelectedId(1,sendNotificationSync);
        auto* preset=variations->getFirstChildElement();variationOK=std::abs(p->val(0)-preset->getDoubleAttribute("m1"))<.001;
    }
    if(dynamic_cast<Slider*>(c))++countSliders;
    if(auto* t=dynamic_cast<TextButton*>(c);t&&t->getButtonText()=="+ CADENA"){t->onClick();auto result=p->document();int chains=0;for(auto* ch:result->getChildWithTagNameIterator("Chain"))++chains;editOK=chains==2;}
 }
 auto image=editor->createComponentSnapshot(editor->getLocalBounds());FileOutputStream stream(dir.getChildFile("Rack.png"));PNGImageFormat().writeImageToStream(image,stream);
}
check(countSliders==19&&variationOK&&editOK,"Rack editor recalls original snapshot and adds a parallel chain");
auto current=p->document();if(current){
  auto* d=current->getChildByName("Chain")->getChildByName("Device");d->getChildByName("Param")->setAttribute("value",0);
  check(p->commit(*current)&&p->rack().blocked==0,"Editable node graph commits on the same plugin instance");
}
newPortableRack(true);auto* empty=track()->pluginList.findFirstPluginOfType<NativeRack>();
check(empty&&empty->isSynth(),"New instrument rack is available without an imported preset");
if(empty){
    auto graph=empty->document();auto* firstChain=graph->getChildByName("Chain");auto* kick=firstChain->createNewChildElement("Device");kick->setAttribute("type","PeerkKick");
    auto* second=graph->createNewChildElement("Chain");second->setAttribute("keyMin",90);auto* acid=second->createNewChildElement("Device");acid->setAttribute("type","PeerkAcid");
    RackEngine native;bool ready=native.load(graph->toString(),dir)&&native.blocked==0;native.prepare(44100,256);
    AudioBuffer<float> block(2,256);MidiBuffer notes;notes.addEvent(MidiMessage::noteOn(1,36,(uint8)110),0);
    float peak=0;for(int j=0;j<20;++j){block.clear();native.process(block,notes);peak=jmax(peak,block.getMagnitude(0,256));notes.clear();}
    check(ready&&peak>.0001f,"Native Kick and Acid load on separate chains and generate audio");
}
report.add("FAILURES "+String(fails));dir.getChildFile("validation.txt").replaceWithText(report.joinIntoString("\n"));return fails?1:0;
