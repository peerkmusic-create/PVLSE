#pragma once
#include "MixFaderScale.h"
#include <tracktion_engine/playback/devices/PVLSE_Remote.h>

// The view references project objects by persistent ID. None of the UI selection,
// pending events or remote controls owns a track or plugin across Edit changes.
struct SessionDeck final : Component, FileDragAndDropTarget, DragAndDropTarget, SettableTooltipClient {
    using Track=te::AudioTrack;
    using Slot=te::ClipSlot;
    using Q=te::LaunchQType;
    using LH=te::LaunchHandle;
    using Rect=Rectangle<int>;
    Main& a;
    bool live=false,tools=false,gridFocus=false;
    int col=0,row=0,retPage=0,scene=0,mode=0,scroll=0;
    String trackID, target, targetName;
    double tapTime=0;
    ValueTree clipBoard, maps;
    struct Zone { Rect r; String id,name; bool bind; };
    std::vector<Zone> zones;
    Zone drag{};
    bool dragging=false;
    float startValue=0;
    Point<int> hover{-1,-1};
    Rect grid,panel;
    int mixerPixels=-1,splitAt=0,splitInitial=0,minFader=100,maxFader=250,shownFader=0;
    int dividerInitial=0;
    void sizeMixer(int pixels){
        mixerPixels=pixels<0?-1:jlimit(minFader,maxFader,pixels);
        repaint(grid);
    }
    SessionDeck(Main& app):a(app){setWantsKeyboardFocus(true);}
    ~SessionDeck()override{pvlseRemote::learn=false;for(auto& x:pvlseRemote::assigned)x=false;}
    te::Edit& ed()const{return *a.edit;}
    auto& transport()const{return ed().getTransport();}
    auto& list()const{return ed().getSceneList();}
    auto& undo()const{return ed().getUndoManager();}
    int total()const{return list().getNumScenes();}
    bool ret(Track* t)const{return t&&t->state.hasProperty("pvlseReturn");}
    bool regular(Track* t)const{return t&&!ret(t)&&!bool(t->state["pvlseGroupBus"]);}
    Track* track(const String& id)const{return id.isEmpty()||id=="main"?nullptr:te::findAudioTrackForID(ed(),te::EditItemID::fromString(id));}
    String tid(Track* t)const{return t?t->itemID.toString():String("main");}
    void select(Track* t){if(t)a.selectTrack(a.tracksList().indexOf(t));else a.selectMaster(false);}
    String sceneKey(int i)const{auto* s=list().getScenes()[i];return s?s->state["liveUID"].toString():String();}
    int sceneFor(const String& key)const{int i=0;for(auto* s:list().getScenes()){if(s->state["liveUID"].toString()==key)return i;++i;}return -1;}
    void ensure(int n=1){
        if(total()<n)list().ensureNumberOfScenes(n);
        for(auto* s:list().getScenes())if(!s->state.hasProperty("liveUID"))s->state.setProperty("liveUID",Uuid().toString(),nullptr);
    }
    Slot* slot(Track* t,int i)const{return regular(t)&&i>=0&&i<total()?t->getClipSlotList().getClipSlots()[i]:nullptr;}
    static Array<te::Clip*> media(Track* t){
        auto all=t->getClips();
        for(auto* s:t->getClipSlotList().getClipSlots())if(auto* c=s->getClip())all.add(c);
        return all;
    }
    void attach(){
        takes.clear();stopAt.clear();phases.clear();mode=0;target.clear();drag={};gridFocus=false;col=row=retPage=scene=0;trackID.clear();clipBoard={};capture=false;events.clear();
        pvlseRemote::learn=false;pvlseRemote::tail=pvlseRemote::head.load();
        maps=ed().state.getChildWithName("PVLSE_REMOTE");syncMaps();
        mixerPixels=ed().state.getProperty("pvSessionFaders",-1);live=bool(ed().state["liveView"]);
        for(auto* t:a.tracksList())if(t->playSlotClips.get())t->playSlotClips=false;
        if(live)ensure();
        layout();
    }
    void layout(){
        auto r=a.timeline.getBounds();int top=tools?113:61;
        grid=Rect(r.getX(),top,r.getWidth(),jmax(0,r.getBottom()-top));
        panel=Rect(0,top,jlimit(230,455,jmax(320,r.getX())),grid.getHeight());
        setBounds(a.getLocalBounds());toFront(false);a.leftGrip.toFront(false);a.detailGrip.toFront(false);a.rightGrip.toFront(false);
        a.brandLink.setBounds((a.getWidth()-72)/2,0,72,23);a.ambient104.setBounds(a.brandLink.getBounds());a.brandLink.toFront(false);
        if(tools){a.voiceMicButton.setBounds(a.getWidth()-356,1,190,20);a.voiceMicButton.toFront(false);}
        if(live){a.timeline.setVisible(false);a.navigator.setVisible(false);a.horizontalScroll.setVisible(false);a.verticalScroll.setVisible(false);}
        else {a.timeline.setVisible(true);a.navigator.setVisible(a.showOverview);a.horizontalScroll.setVisible(true);a.verticalScroll.setVisible(true);}
        repaint();
    }
    bool hitTest(int x,int y)override{return y<61||(live&&grid.contains(x,y))||(mode&&panel.contains(x,y));}
    void view(bool on){
        if(live==on)return;
        if(on){a.transaction("Abrir Live");ensure(jmax(1,total()==0?8:total()));}
        else if(!a.selected.isEmpty()&&a.selected[0]->getClipSlot())a.selectClip(nullptr);
        live=on;gridFocus=false;ed().state.setProperty("liveView",live,nullptr);a.focus=Main::arrangement;
        a.resized();grabKeyboardFocus();
    }
    struct When {std::optional<te::MonotonicBeat> time;double beat;};
    When next()const{
        auto& tr=transport();
        if(!tr.isPlaying())return {{},a.marker};
        if(auto* ctx=tr.getCurrentPlaybackContext())if(auto p=ctx->getSyncPoint()){
            auto& q=ed().getLaunchQuantisation();
            if(q.type.get()!=Q::none){
                auto b=q.getNext(p->beat+BD(.001));
                return {te::MonotonicBeat{p->monotonicBeat.v+(b-p->beat)},b.inBeats()};
            }
        }
        return {{},a.beats(tr.getPosition())};
    }
    struct Event {String channel;double beat;ValueTree state;};
    std::vector<Event> events;
    bool capture=false;
    double lastBeat=0;
    #include "SessionRecording.h"
    void change(Track* t,int i,When when){
        if(!regular(t)||a.isFrozen(t))return;
        auto* s=slot(t,i);auto* c=s?s->getClip():nullptr;
        if(!c&&s&&bool(s->state["noStop"]))return;
        for(auto* sl:t->getClipSlotList().getClipSlots())if(auto* other=sl->getClip())if(auto h=other->getLaunchHandle()){
            if(other==c)h->play(when.time);
            else if(h->getPlayingStatus()==LH::PlayState::playing)h->stop(when.time);
            else if(h->getQueuedStatus())h->stop({});
        }
        stopAt.erase(tid(t));
        if(!when.time)t->playSlotClips=true;
        else if(!c)stopAt[tid(t)]=*when.time;
        if(c)phases[c->itemID.toString()]=when.beat;
        if(capture){
            auto id=tid(t);
            std::erase_if(events,[&](auto& ev){return ev.channel==id&&ev.beat>=when.beat;});
            events.push_back({id,when.beat,c?c->state.createCopy():ValueTree()});
        }
    }
    void launch(Track* t,int i){
        if(t){
            if(takes.count(tid(t))){
                auto* s=slot(t,i);bool same=recording(s);stopTake(tid(t));if(same&&(!s||!s->getClip()))return;
            }
            if(auto* s=slot(t,i);s&&!s->getClip()&&bool(t->state["pvlseArmed"])){take(t,i);return;}
        }else stopTakes();
        auto w=next(); bool play=false;
        auto trigger=[&](Track* p){auto* s=slot(p,i);if(s&&s->getClip())play=true;change(p,i,w);};
        if(t)trigger(t);else for(auto* p:a.tracksList())trigger(p);
        if(play&&!transport().isPlaying())a.togglePlay();
        if(i>=0)scene=i;
        repaint();
    }
    void back(Track* only=nullptr){
        if(only)stopTake(tid(only));else stopTakes();
        if(capture)finishCapture();
        for(auto* t:a.tracksList())if(!only||t==only){
            for(auto* s:t->getClipSlotList().getClipSlots())if(auto* c=s->getClip())if(auto h=c->getLaunchHandle())h->stop({});
            stopAt.erase(tid(t));t->playSlotClips=false;
        }
        repaint();
    }
    void startCapture(){
        if(transport().isRecording())return;
        events.clear();capture=true;transport().looping=false;
        lastBeat=transport().isPlaying()?a.beats(transport().getPosition()):a.marker;
        for(auto* t:a.tracksList())for(auto* s:t->getClipSlotList().getClipSlots())if(auto* c=s->getClip())
            if(auto h=c->getLaunchHandle();h&&h->getPlayingStatus()==LH::PlayState::playing)events.push_back({tid(t),lastBeat,c->state.createCopy()});
        a.setStatus("Grabando lanzamientos en Arrangement");
    }
    te::Clip* print(Track* t,ValueTree state,double beat,double end=-1){
        if(!regular(t)||!state.isValid()||a.isFrozen(t))return nullptr;
        auto* c=t->insertClipWithState(a.cloned(state));if(!c)return nullptr;
        c->setStart(TP(a.seconds(beat)),false,true);
        if(end>beat&&(c->isLooping()||c->getPosition().getEnd()>TP(a.seconds(end))))c->setEnd(TP(a.seconds(end)),true);
        arrangementClips::overwrite({c});return c;
    }
    void finishCapture(){
        capture=false;int count=0;a.transaction("Grabar Live en Arrangement");
        double end=jmax(lastBeat,a.beats(transport().getPosition()));
        for(size_t i=0;i<events.size();++i){
            auto& e=events[i];if(!e.state.isValid())continue;
            double stop=end;
            for(size_t j=i+1;j<events.size();++j)if(events[j].channel==e.channel){stop=jmin(stop,events[j].beat);break;}
            if(stop>e.beat+.001&&print(track(e.channel),e.state,e.beat,stop))++count;
        }
        events.clear();a.setStatus(String(count)+" clips grabados en Arrangement");a.timeline.repaint();
    }
    // Beat-configured launcher nodes need a source tempo even for untagged audio.
    void prepareWave(te::Clip* c){
        if(auto* w=dynamic_cast<te::WaveAudioClip*>(c);w&&!w->getAutoTempo()){
            auto pos=w->getPosition();auto loop=w->getLoopRange();
            if(a.stretchClip(*w,a.bpm())){
                w->setPosition(pos);
                if(!loop.isEmpty())w->setLoopRange(loop);
            }
        }
    }
    void loopClip(te::Clip* c){
        if(!c||c->isLooping())return;
        auto pos=c->getPosition();auto begin=pos.getOffset().inSeconds();
        if(dynamic_cast<te::MidiClip*>(c))c->setLoopRangeBeats({BP(a.beats(TP(begin))),BD(a.beats(pos.getEnd())-a.beats(pos.getStart()))});
        else c->setLoopRange({TP(begin),pos.getLength()});
    }
    void clear(Slot* s){
        if(!s||recording(s)||a.isFrozen(dynamic_cast<Track*>(&s->track)))return;
        if(auto* old=s->getClip()){
            if(auto h=old->getLaunchHandle())h->stop({});
            if(a.selected.contains(old))a.selectClip(nullptr);
            old->removeFromParent();
        }
    }
    te::Clip* put(Slot* s,ValueTree state,bool copyLoop=true){
        if(!s||recording(s)||!state.isValid()||a.isFrozen(dynamic_cast<Track*>(&s->track)))return nullptr;
        if(!state.hasType(te::IDs::MIDICLIP)&&!state.hasType(te::IDs::AUDIOCLIP))return nullptr;
        auto tree=a.cloned(state);clear(s);
        auto* c=te::insertClipWithState(*s,tree);
        if(c){c->setStart(TP(0),false,true);prepareWave(c);if(copyLoop)loopClip(c);}
        return c;
    }
    te::MidiClip* blank(Track* t,int i){
        auto* s=slot(t,i);if(!s||recording(s)||s->getClip()||a.isFrozen(t))return nullptr;
        a.transaction("Nuevo clip MIDI");t->state.setProperty("pvlseMidi",true,&undo());
        auto m=te::insertMIDIClip(*s,"MIDI "+String(i+1),{TP(0),TP(a.seconds(4))});
        loopClip(m.get());return m.get();
    }
    void editClip(Track* t,int i){
        auto* s=slot(t,i);if(!s)return;
        auto* c=s->getClip();if(!c)c=blank(t,i);if(!c)return;
        select(t);a.selectClip(c);a.detailMidi=true;a.showConsole=false;a.reopenDetail();
        gridFocus=false;a.focus=Main::notes;a.piano.viewStart=0;a.piano.viewBeats=jmax(1.,a.beats(c->getPosition().getEnd()));if(auto* mc=dynamic_cast<te::MidiClip*>(c)){a.frameMidi(*mc);}a.resized();
    }
    bool importFile(Track* t,int i,const File& f){
        if(!regular(t)||a.isFrozen(t)||!f.existsAsFile())return false;
        a.transaction("Importar en Live");ensure(i+1);auto* s=slot(t,i);if(!s||recording(s))return false;
        auto name=f.getFileNameWithoutExtension();te::Clip* c=nullptr;
        if(f.hasFileExtension("mid;midi")){
            MidiFile mf;FileInputStream in(f);if(!mf.readFrom(in))return false;
            int ppq=mf.getTimeFormat();if(ppq<=0)mf.convertTimestampTicksToSeconds();
            MidiMessageSequence seq;bool notes=false;double end=0;
            for(int j=0;j<mf.getNumTracks();++j)for(auto* ev:*mf.getTrack(j)){
                auto msg=ev->message;double b=ppq>0?msg.getTimeStamp()/ppq:a.beats(TP(msg.getTimeStamp()));
                end=jmax(end,b);if(msg.isMetaEvent())continue;
                notes|=msg.isNoteOn();msg.setTimeStamp(a.seconds(b));seq.addEvent(msg);
            }
            if(!notes)return false;
            seq.updateMatchedPairs();clear(s);auto m=te::insertMIDIClip(*s,name,{TP(0),TP(a.seconds(jmax(4.,4*std::ceil(end/4))))});
            if(!m)return false;
            t->state.setProperty("pvlseMidi",true,&undo());m->getSequence().importMidiSequence(seq,&ed(),TP(0),&undo());c=m.get();
        }else{
            te::AudioFile af(a.engine,f);if(!af.isValid())return false;
            auto dir=a.project.getParentDirectory().getChildFile(a.project.getFileNameWithoutExtension()+"_Media");dir.createDirectory();
            auto dest=dir.getNonexistentChildFile(name,f.getFileExtension(),false);if(!f.copyFileTo(dest))return false;
            sampletempo::Analysis info;auto mediaFile=a.prepareSample(f,dest,a.bpm(),info);clear(s);
            auto w=te::insertWaveClip(*s,name,mediaFile,{{TP(0),TP(af.getLength())},TD(0)},te::DeleteExistingClips::no);
            if(!w)return false;
            w->setAutoTempo(false);a.stretchClip(*w,info.bpm>0?info.bpm:a.bpm());c=w.get();
        }
        loopClip(c);return c!=nullptr;
    }
    #include "SessionRemote.h"
    #include "SessionPanel.h"
    #include "SessionActions.h"
};
