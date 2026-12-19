{
    SessionRecovery journal(dir.getChildFile("recovery-test"));
    journal.start();journal.newSeries();
    ValueTree snap("PVLSE_BACKUP");snap.setProperty("project",dir.getChildFile("view-test.pvlse").getFullPathName(),nullptr);
    snap.setProperty("position",1.0,nullptr);snap.addChild(ValueTree(te::IDs::EDIT),-1,nullptr);
    check(journal.commit(snap,true),"Full recovery commit");
    auto view=ValueTree("PVLSE_BACKUP");view.setProperty("project",snap["project"],nullptr);view.setProperty("position",7.0,nullptr);
    check(journal.commitView(view),"View-only commit");while(journal.busy())Thread::sleep(5);
    check(double(journal.latest()["position"])==7.0&&journal.latest().getChildWithName(te::IDs::EDIT).isValid(),"View and exact audible checkpoint restored");
    snap.setProperty("position",3.0,nullptr);check(journal.commit(snap,true)&&double(journal.latest()["position"])==3.0,"Stale cursor cannot replace a newer checkpoint");
    journal.clean();
}
{
    auto impulses=[&](int samples,const char* name){AudioBuffer<float> data(2,4800);data.clear();data.setSample(1,samples,.4f);File f=dir.getChildFile(name);editing::write(f,data,48000);return f;};
    auto a=impactEdit::read(format,impulses(336,"impact7.wav")),b=impactEdit::read(format,impulses(864,"impact18.wav"));
    check(a.found&&b.found&&std::abs(a.anchor-b.anchor+.011)<1.e-9,"Stereo anchor on right channel: 7 ms to 18 ms gives -11 ms");
    auto seq=ValueTree("SEQUENCE");seq.addChild(ValueTree(te::IDs::NOTE),-1,nullptr);localVersions::ensureNoteIDs(seq);
    auto id=seq.getChild(0)["pvlseEventID"].toString();seq.addChild(seq.getChild(0).createCopy(),-1,nullptr);localVersions::ensureNoteIDs(seq);
    check(id.isNotEmpty()&&seq.getChild(0)["pvlseEventID"].toString()==id&&localVersions::notes(seq).size()==2,"Duplicated notes acquire distinct stable identities");
}
newProject(false);stopTimer();project=dir.getChildFile("sidechain.pvlse");
edit->tempoSequence.getTempo(0)->setBpm(140);selectTrack(0);auto* targetTrack=track();
auto donor=edit->insertNewAudioTrack(te::TrackInsertPoint::getEndOfTracks(*edit),nullptr);
auto mk=[&](te::AudioTrack& row, const char* name,bool key){
    AudioBuffer<float> a(2,48000);
    for(int i=0;i<48000;++i)for(int ch=0;ch<2;++ch)
        a.setSample(ch,i,key?(i<24000?.9f:0.f):float(.04*std::sin(2*MathConstants<double>::pi*600*i/48000)));
    auto f=dir.getChildFile(name);editing::write(f,a,48000);auto w=row.insertWaveClip(name,f,{{TP(0),TP(1)},TD(0)},false);
    w->setAutoTempo(false);
};
mk(*targetTrack,"program.wav",false);mk(*donor,"key.wav",true);
auto comp=edit->getPluginCache().createNewPlugin(te::CompressorPlugin::xmlTypeName,{});
targetTrack->pluginList.insertPlugin(comp,0,nullptr);
auto* compressor=dynamic_cast<te::CompressorPlugin*>(comp.get());
if(compressor){
    compressor->setThreshold(.05f);compressor->setRatio(0);compressor->attackMs.setParameter(1,sendNotification);
    compressor->releaseMs.setParameter(18,sendNotification);compressor->useSidechainTrigger=true;
    compressor->setSidechainSourceID(donor->itemID);compressor->guessSidechainRouting();edit->dispatchPendingUpdatesSynchronously();
    auto rendered=renderTrackAudio(*targetTrack,true,"_qa");
    AudioBuffer<float> wav;double rate=0;String err;bool valid=editing::read(rendered,wav,rate,err);
    check(valid&&wav.getNumSamples()>=rate,"Sidechain render generated");
    if(valid&&rate>0&&wav.getNumSamples()>=rate){
        auto early=wav.getRMSLevel(0,int(rate*.25),int(rate*.15)),late=wav.getRMSLevel(0,int(rate*.75),int(rate*.15));
        check(late>.01f&&early<late*.4f&&wav.getMagnitude(0,wav.getNumSamples())<.08f,
              "Sidechain attenuates program without summing dry key: "+String(early,6)+" / "+String(late,6));
    }
}else check(false,"Could not instantiate compressor");
selectTrack(tracksList().indexOf(targetTrack));linkedPrintAction();
auto* printTrack=track();
check(printTrack&&printTrack!=targetTrack&&printTrack->isMuted(false),"Linked print created muted alongside original");
if(printTrack&&printTrack!=targetTrack){
    const auto printID=printTrack->itemID;auto oldFile=dynamic_cast<te::WaveAudioClip*>(printTrack->getClips()[0])->getOriginalFile();
    auto* c=printTrack->getClips()[0];auto right=printTrack->splitClip(*c,TP(.25));
    if(auto* w=dynamic_cast<te::WaveAudioClip*>(right)){w->setIsReversed(true);w->setLength(TD(.15),false);}
    edit->tempoSequence.getTempo(0)->setBpm(146);edit->dispatchPendingUpdatesSynchronously();linkedPrintAction();
    auto* updated=te::findAudioTrackForID(*edit,printID);auto* w=updated?dynamic_cast<te::WaveAudioClip*>(updated->getClips().getLast()):nullptr;
    check(w&&updated->getClips().size()==2&&w->getIsReversed()&&w->getOriginalFile()!=oldFile&&oldFile.existsAsFile(),"140 to 146 BPM: split/reverse regenerate and old audio survives");
}
comp=nullptr;donor=nullptr;
newProject(false);stopTimer();

#include "AcidPrintChecks.h"
#include "MultiVstChecks.h"
