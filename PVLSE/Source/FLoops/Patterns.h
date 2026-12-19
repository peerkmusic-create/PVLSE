    // Each pattern owns a dedicated scene. The clips are ordinary PVLSE MIDI clips.
    // The rack, the piano roll and Live all address the same notes.
    SessionDeck& session()const{return *a.deck;}
    te::Edit& edit()const{return *a.edit;}
    auto& tr()const{return edit().getTransport();}
    auto* undo()const{return &edit().getUndoManager();}
    String id(Track* t)const{return session().tid(t);}
    Track* channel(String key)const{return session().track(key);}
    bool available(Track* t)const{return session().regular(t)&&!a.isFrozen(t);}
    te::Plugin* synth(Track* t)const{
        if(t)for(auto* p:t->pluginList)if(p->isSynth())return p;
        return nullptr;
    }
    Array<Track*> rows()const{
        Array<Track*> list;
        for(auto* t:a.tracksList())if(session().regular(t)&&(bool(t->state["pvlseMidi"])||synth(t)))list.add(t);
        return list;
    }
    auto scenes()const{return session().list().getScenes();}
    Array<int> patterns()const{
        Array<int> list;int i=0;
        for(auto* sc:scenes()){if(sc->state.hasProperty("flSteps"))list.add(i);++i;}
        return list;
    }
    int scene()const{
        auto i=session().sceneFor(patternKey);
        if(i>=0&&scenes()[i]->state.hasProperty("flSteps"))return i;
        auto list=patterns();return list.isEmpty()?-1:list.getFirst();
    }
    ValueTree config()const{int i=scene();return i<0?ValueTree():scenes()[i]->state;}
    String patternName(int i=-1)const{
        if(i<0)i=scene();
        return i<0?String("Pattern 1"):scenes()[i]->name.get();
    }
    int count()const{return jlimit(1,364,int(config().getProperty("flSteps",4)));}
    int division()const{return jlimit(1,64,int(config().getProperty("flDiv",16)));}
    double step()const{return 4./division();}
    double length()const{return step()*count();}
    double swing()const{return jlimit(0.,1.,double(config().getProperty("flSwing",0.)));}
    double beat()const{return a.beats(tr().getPosition());}
    double position()const{return std::fmod(jmax(0.,beat()-(patMode?startBeat:0.)),length());}
    int root(Track* t)const{return t?int(t->state.getProperty("flRoot",60)):60;}
    te::MidiClip* clip(Track* t,int i=-1)const{
        if(i<0)i=scene();
        if(auto* s=session().slot(t,i))return dynamic_cast<te::MidiClip*>(s->getClip());
        return nullptr;
    }
    void selectPattern(int i){
        if(!isPositiveAndBelow(i,session().total())||!scenes()[i]->state.hasProperty("flSteps"))return;
        patternKey=session().sceneKey(i);prefs().setProperty("active",patternKey,nullptr);
        firstStep=0;followStep=true;session().scene=i;
        if(patRunning)startPattern();repaint();
    }
    int makePattern(bool duplicate=false){
        auto old=scene();int n=patterns().size()+1;
        a.transaction(duplicate?"Duplicar patrón":"Crear patrón");
        auto* sc=session().list().insertScene(session().total());
        if(!sc)return -1;
        int idx=session().total()-1;
        sc->state.setProperty("liveUID",Uuid().toString(),nullptr);
        sc->state.setProperty("flSteps",duplicate?count():4,undo());
        sc->state.setProperty("flDiv",duplicate?division():16,undo());
        sc->state.setProperty("flSwing",duplicate?swing():0.,undo());
        sc->name="Pattern "+String(n);
        sc->colour=lane(n);
        if(duplicate&&old>=0)for(auto* t:rows())if(auto* src=clip(t,old))
            if(auto* c=session().put(session().slot(t,idx),src->state))c->setName(sc->name.get());
        selectPattern(idx);return idx;
    }
    bool ensurePattern(){return scene()>=0||makePattern()>=0;}
    void fit(te::MidiClip& c){
        c.setLoopRangeBeats({BP(0),BD(length())});
        c.setEnd(TP(a.seconds(a.beats(c.getPosition().getStart())+length())),true);
    }
    te::MidiClip* writable(Track* t){
        if(!available(t)||!ensurePattern())return nullptr;
        if(auto* c=clip(t))return c;
        auto* slot=session().slot(t,scene());
        if(!slot||slot->getClip()||session().recording(slot))return nullptr;
        auto c=te::insertMIDIClip(*slot,patternName(),{TP(0),TP(a.seconds(length()))});
        if(!c)return nullptr;
        c->setColour(colour(t));fit(*c);
        if(patRunning)launchPending=true;
        return c.get();
    }
    void linkCopies(Track* t){
        auto* src=clip(t);if(!src)return;
        String key=session().sceneKey(scene());
        for(auto* base:t->getClips())if(base->state["flSource"].toString()==key)
            if(auto* dst=dynamic_cast<te::MidiClip*>(base)){
                dst->getSequence().copyFrom(src->getSequence(),undo());
                auto old=double(dst->state.getProperty("flLength",length()));
                auto size=a.beats(dst->getPosition().getEnd())-a.beats(dst->getPosition().getStart());
                dst->setLoopRangeBeats({BP(0),BD(length())});
                if(std::abs(size-old)<.0001){
                    double x=a.beats(dst->getPosition().getStart()),end=x+length();
                    for(auto* other:t->getClips())if(other!=dst){
                        double y=a.beats(other->getPosition().getStart());if(y>x)end=jmin(end,y);
                    }
                    dst->setEnd(TP(a.seconds(end)),true);
                }
                dst->state.setProperty("flLength",length(),undo());
            }
    }
    int indexOf(te::MidiNote* note,double spacing)const{
        return int(std::floor(note->getStartBeat().inBeats()/spacing+1.e-6));
    }
    te::MidiNote* noteAt(Track* t,int i,int pitch=-1)const{
        auto* m=clip(t);if(!m)return nullptr;double spacing=step();
        for(auto* n:m->getSequence().getNotes()){
            auto k=indexOf(n,spacing);
            if(k>i)break;
            if(k==i&&(pitch<0||pitch==n->getNoteNumber()))return n;
        }
        return nullptr;
    }
    double timing(int i,double shift)const{
        return step()*(i+jlimit(0.,.97,shift+(i%2?.5*swing():0.)));
    }
    void panEvents(te::MidiClip& m){
        auto& seq=m.getSequence();
        auto events=seq.getControllerEvents();
        for(auto* e:events)if(e->getType()==10&&e->getMetadata()==42010)seq.removeControllerEvent(*e,undo());
        bool any=false;for(auto* n:seq.getNotes())if(int(n->state["flPan"])!=0){any=true;break;}
        if(!any&&!bool(m.state["flHasPan"]))return;
        m.state.setProperty("flHasPan",true,undo());
        for(auto* n:seq.getNotes())if(n->getStartBeat().inBeats()<length()){
            int value=jlimit(0,127,64+int(n->state["flPan"]));
            seq.addControllerEvent(BP(jmax(0.,n->getStartBeat().inBeats()-.0005)),10,value<<7,42010,undo());
        }
    }
    void refreshNotes(Track* t,te::MidiClip* m){
        if(!m)return;
        panEvents(*m);linkCopies(t);a.timeline.repaint();a.piano.repaint();repaint();
    }
    void resizePattern(int steps,int div,double amount){
        if(!ensurePattern())return;
        auto old=step();int oldCount=count();
        auto c=config();
        c.setProperty("flSteps",jlimit(1,364,steps),undo());c.setProperty("flDiv",jlimit(1,64,div),undo());
        c.setProperty("flSwing",jlimit(0.,1.,amount),undo());
        for(auto* t:rows())if(available(t))if(auto* m=clip(t)){
            auto notes=m->getSequence().getNotes();
            for(auto* n:notes){
                int i=indexOf(n,old);

                double shift=n->state.getProperty("flOffset",0.);
                auto dur=n->getLengthBeats().inBeats()/old;
                n->setStartAndLength(BP(timing(i,shift)),BD(jmax(.01,dur*step())),undo());
            }
            fit(*m);refreshNotes(t,m);
        }
        firstStep=jlimit(0,count()-1,firstStep);followStep=true;
        if(patRunning&&(oldCount!=count()||old!=step()))launchPending=true;
    }
    bool writeStep(Track* t,int i,bool on,int pitch=-1,bool update=true){
        if(!available(t)||i<0||i>=count())return false;
        auto* m=on?writable(t):clip(t);if(!m)return false;
        auto& seq=m->getSequence();bool change=false;
        if(on){
            if(!noteAt(t,i,pitch)){
                auto* n=seq.addNote(pitch<0?root(t):pitch,BP(timing(i,0)),BD(step()*.85),100,0,undo());
                change=n!=nullptr;
            }
        }else{
            auto notes=seq.getNotes();double width=step();
            for(auto* n:notes)if(indexOf(n,width)==i&&(pitch<0||n->getNoteNumber()==pitch)){
                seq.removeNote(*n,undo());change=true;
            }
        }
        if(change&&update)refreshNotes(t,m);
        return change;
    }
    void fillEvery(Track* t,int interval){
        if(!available(t))return;
        a.transaction(interval?"Rellenar pasos":"Vaciar canal");
        if(auto* m=writable(t)){
            m->getSequence().clear(undo());
            if(interval>0)for(int i=0;i<count();i+=interval)writeStep(t,i,true,-1,false);
            refreshNotes(t,m);
        }
    }
    void graphEdit(Track* t,int i,double amount){
        if(!available(t)||!isPositiveAndBelow(i,count()))return;
        if(!noteAt(t,i))writeStep(t,i,true,-1,false);
        if(auto* n=noteAt(t,i)){
            if(graphType==0)n->setVelocity(jlimit(1,127,roundToInt(127*amount)),undo());
            if(graphType==1)n->state.setProperty("flPan",jlimit(-64,63,roundToInt(128*amount)-64),undo());
            if(graphType==2)n->setNoteNumber(jlimit(0,127,root(t)+roundToInt(48*amount)-24),undo());
            if(graphType==3){
                double shift=amount*.95;n->state.setProperty("flOffset",shift,undo());
                n->setStartAndLength(BP(timing(i,shift)),n->getLengthBeats(),undo());
            }
            if(graphType==4)n->setStartAndLength(n->getStartBeat(),BD(step()*jmax(.05,amount*4)),undo());
            refreshNotes(t,clip(t));
        }
    }
    void startPattern(){
        if(tr().isRecording()||!ensurePattern())return;
        if(!patRunning){savedLoop=tr().looping;priorPosition=tr().getPosition().inSeconds();}
        if(a.preview)a.preview->stop();
        session().back();tr().looping=false;
        patRunning=true;launchPending=false;patMode=true;
        tr().ensureContextAllocated();startBeat=beat();
        for(auto* t:a.tracksList())if(session().regular(t)&&!a.isFrozen(t))
            session().change(t,scene(),{{},startBeat});
        if(!tr().isPlaying())tr().play(false);
    }
    void releasePattern(bool stop){
        launchPending=false;
        if(!patRunning)return;
        patRunning=false;
        if(stop&&tr().isPlaying())tr().stop(false,false);
        session().back();tr().looping=savedLoop;
        if(stop)tr().setPosition(TP(priorPosition));
    }
    void stop(){
        if(patRunning)releasePattern(true);
        else{session().stopTakes();tr().stop(false,false);tr().setPosition(TP(a.seconds(a.marker)));}
        if(a.preview)a.preview->stop();
    }
    void play(){
        if(tr().isPlaying()){stop();return;}
        if(patMode)startPattern();
        else {session().back();a.togglePlay();}
    }
    void song(bool on){
        bool running=tr().isPlaying();if(patRunning)releasePattern(true);
        patMode=!on;
        if(running){if(on){session().back();if(!tr().isPlaying())a.togglePlay();}else startPattern();}
    }
    void stamp(double b,Track* only=nullptr){
        if(scene()<0)return;
        a.transaction("Poner patrón en Playlist");int made=0;
        for(auto* t:rows())if((!only||only==t)&&available(t))if(auto* m=clip(t)){
            if(!m->getSequence().getNumNotes())continue;
            if(auto* added=session().print(t,m->state,jmax(0.,b))){
                added->state.setProperty("flSource",session().sceneKey(scene()),undo());
                added->state.setProperty("flLength",length(),undo());
                added->setName(patternName());++made;
            }
        }
        if(!made)hint="Marca pasos en el patrón antes de colocarlo";
        else hint=patternName()+"   /   "+String(made)+" canales";
        a.timeline.repaint();repaint();
    }
