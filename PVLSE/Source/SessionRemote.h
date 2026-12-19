    // Routing table is saved with the Edit. Slot/scene links survive insertions,
    // reordering and name changes. Never send queued events across a project load.
    static String kind(String id){return id.upToFirstOccurrenceOf("|",false,false);}
    static String owner(String id){return id.fromFirstOccurrenceOf("|",false,false).upToFirstOccurrenceOf("|",false,false);}
    static String suffix(String id){return id.fromFirstOccurrenceOf("|",false,false).fromFirstOccurrenceOf("|",false,false);}
    static String labelFor(int n){
        return String(n>=2048?"CC ":"N ")+String(n%128)+" / "+String(1+(n%2048)/128);
    }
    void syncMaps(){
        std::set<int> used;
        for(auto b:maps)if(int(b["mode"])==2)used.insert(int(b["midi"]));
        for(auto n:registered)if(!used.count(n)&&isPositiveAndBelow(n,4096))pvlseRemote::assigned[n]=false;
        for(auto n:used)if(isPositiveAndBelow(n,4096))pvlseRemote::assigned[n]=true;
        registered=std::move(used);
    }
    std::set<int> registered;
    std::array<bool,2048> previousCC{};
    void mapping(int m){
        mode=m;target.clear();targetName.clear();scroll=0;drag={};gridFocus=false;
        pvlseRemote::learn=m==2;a.releaseHeldNotes();grabKeyboardFocus();repaint();
    }
    void pick(String id,String name){
        target=id;targetName=name;grabKeyboardFocus();repaint();
    }
    void pickParameter(te::AutomatableParameter::Ptr par){
        if(!mode||!par||!par->getPlugin())return;
        auto* p=par->getPlugin();pick("param|"+p->itemID.toString()+"|"+par->paramID,p->getName()+" / "+par->getParameterName());
    }
    void parameterMenu(){
        PopupMenu m;Array<te::AutomatableParameter::Ptr> params;
        for(auto p:a.currentPlugins()){
            PopupMenu device,part;
            for(int i=0,n=p->getNumAutomatableParameters();i<n;++i){
                auto par=p->getAutomatableParameter(i);if(!par)continue;
                params.add(par);part.addItem(params.size(),par->getParameterName());
                if(i%24==23||i+1==n){
                    if(n<=24)device=part;
                    else device.addSubMenu(String(1+24*(i/24))+" - "+String(i+1),part);
                    part.clear();
                }
            }
            if(device.getNumItems())m.addSubMenu(p->getName(),device);
        }
        if(!params.size()){a.setStatus("Selecciona una pista con dispositivos");return;}
        int n=pvlseui::showMenu(m);if(n>0)pickParameter(params[n-1]);
    }
    ValueTree binding(String id)const{
        for(auto b:maps)if(int(b["mode"])==mode&&b["dest"].toString()==id)return b;return {};
    }
    void unbind(String id){
        if(auto b=binding(id);b.isValid()){
            a.transaction("Borrar mapa");maps.removeChild(b,&undo());syncMaps();
        }
        target.clear();targetName.clear();repaint();
    }
    void bind(String key,int midi=-1){
        if(!mode||target.isEmpty())return;
        a.transaction("Asignar control");
        if(!maps.isValid())maps=ed().state.getOrCreateChildWithName("PVLSE_REMOTE",nullptr);
        auto b=binding(target);if(!b.isValid()){
            b=ValueTree("LINK");b.setProperty("mode",mode,nullptr);b.setProperty("dest",target,nullptr);
            b.setProperty("name",targetName,nullptr);b.setProperty("min",0.,nullptr);b.setProperty("max",1.,nullptr);
            maps.addChild(b,-1,&undo());
        }
        b.setProperty("key",key,&undo());b.setProperty("midi",midi,&undo());
        syncMaps();target.clear();targetName.clear();scroll=0;repaint();
    }
    bool continuous(String id)const{
        auto k=kind(id);return k=="gain"||k=="pan"||k=="send"||k=="param"||k=="tempo"||k=="position"||k=="start"||k=="length";
    }
    te::AutomatableParameter::Ptr resolve(String id)const{
        if(auto p=te::findPluginForID(ed(),te::EditItemID::fromString(owner(id))))return p->getAutomatableParameterByID(suffix(id));
        return {};
    }
    float normal(String id)const{
        auto k=kind(id);auto* t=track(owner(id));auto* v=t?t->getVolumePlugin():ed().getMasterVolumePlugin().get();
        if(k=="gain"&&v)return float(mixfader::position(v->getVolumeDb()));
        if(k=="pan"&&v)return .5f+.5f*v->getPan();
        if(k=="tempo")return float((a.bpm()-20.)/280.);
        if(k=="position")return float(a.beats(transport().getPosition())/1024);
        if(k=="start")return float(a.beats(transport().getLoopRange().getStart())/1024);
        if(k=="length")return float((a.beats(transport().getLoopRange().getEnd())-a.beats(transport().getLoopRange().getStart()))/256);
        if(k=="param")if(auto p=resolve(id))return p->valueRange.convertTo0to1(p->getCurrentValue());
        if(k=="send"&&t)if(auto p=t->getAuxSendPlugin(suffix(id).getIntValue()))return channelui::percent(p->getGainDb())*.01f;
        return 0;
    }
    void changeValue(String id,float f){
        auto k=kind(id);auto* t=track(owner(id));f=jlimit(0.f,1.f,f);
        if(k=="param"){if(auto p=resolve(id))p->setParameter(p->valueRange.convertFrom0to1(f),sendNotification);return;}
        if(k=="tempo"){a.tempo.setValue(20+280*f,sendNotificationSync);return;}
        if(k=="position"){a.marker=std::round(f*4096)/4;transport().setPosition(TP(a.seconds(a.marker)));return;}
        if(k=="start"||k=="length"){
            auto old=transport().getLoopRange();double start=a.beats(old.getStart()),len=a.beats(old.getEnd())-start;
            if(k=="start")start=std::round(f*4096)/4;else len=jmax(.25,std::round(double(f)*1024)/4);
            transport().setLoopRange({TP(a.seconds(start)),TP(a.seconds(start+len))});return;
        }
        if(!t&&owner(id)!="main")return;
        auto* v=t?t->getVolumePlugin():ed().getMasterVolumePlugin().get();
        if(v&&k=="gain")v->setVolumeDb(float(mixfader::db(f)));
        if(v&&k=="pan")v->setPan(2*f-1);
        if(k=="send"&&t){
            int bus=suffix(id).getIntValue();auto db=channelui::decibels(100*f);
            if(auto p=t->getAuxSendPlugin(bus))p->setGainDb(db);
            else for(auto* r:a.tracksList())if(ret(r)&&int(r->state["pvlseReturn"])==bus){if(f>0)a.setSend(t,r,db,false);break;}
        }
        a.timeline.repaint();
    }
    void remote(ValueTree b,int value=-1){
        String id=b["dest"].toString();
        if(continuous(id)){
            float low=b["min"],high=b["max"];
            float f=value<0?(std::abs(normal(id)-high)<std::abs(normal(id)-low)?low:high):low+(high-low)*value/127.f;
            changeValue(id,f);
        }else if(value!=0)action(id,false,false);
    }
    void tick(){
        checkTransport();
        if(capture){if(transport().isPlaying())lastBeat=a.beats(transport().getPosition());else if(!events.empty())finishCapture();}
        if(a.tick%10==0)syncMaps();
        pvlseRemote::Event ev;int limit=1024;
        while(limit-->0&&pvlseRemote::pop(ev)){
            if(mode==2){if(target.isNotEmpty())bind(labelFor(ev.id),ev.id);continue;}
            if(mode)continue;
            bool rising=true;
            if(ev.id>=2048){auto& down=previousCC[ev.id-2048];rising=!down&&ev.value>=64;down=ev.value>=64;}
            for(auto b:maps)if(int(b["mode"])==2&&int(b["midi"])==ev.id&&(rising||continuous(b["dest"].toString())))remote(b,ev.id>=2048?ev.value:-1);
        }
        if(live||mode)repaint();else repaint(0,0,getWidth(),61);
    }
    bool key(const KeyPress& k,Component* source){
        int code=k.getKeyCode();auto mods=k.getModifiers().withoutMouseButtons();bool ctrl=mods.isCtrlDown();
        if(ctrl&&!mods.isShiftDown()&&!mods.isAltDown()&&(code=='K'||code=='M')){
            int n=code=='K'?1:2;mapping(mode==n?0:n);return true;}
        if(code==KeyPress::spaceKey&&!mode&&transport().isPlaying())stopTakes();
        if(code==KeyPress::tabKey&&!ctrl&&!mods.isAltDown()&&!mods.isShiftDown()){view(!live);return true;}
        if(mode){
            if(code==KeyPress::escapeKey){mapping(0);return true;}
            if(code==KeyPress::deleteKey||code==KeyPress::backspaceKey){unbind(target);return true;}
            if(mode==1&&target.isNotEmpty()){bind(k.getTextDescription());return true;}
            return !ctrl;
        }
        bool used=false;
        for(auto b:maps)if(int(b["mode"])==1&&b["key"].toString()==k.getTextDescription()){remote(b);used=true;}
        if(used)return true;
        if(!live||!gridFocus||(source&&source!=this&&source!=&a))return false;
        auto* t=track(trackID);auto* s=slot(t,scene);if(!s)return false;
        if(code==KeyPress::returnKey){launch(t,scene);return true;}
        if(code==KeyPress::deleteKey||code==KeyPress::backspaceKey){a.transaction("Eliminar clip Live");clear(s);return true;}
        if(ctrl&&code=='C'){if(auto* c=s->getClip())clipBoard=c->state.createCopy();return true;}
        if(ctrl&&code=='V'){a.transaction("Pegar clip Live");put(s,clipBoard.isValid()?clipBoard:a.clipboard.getFirst());return true;}
        if(ctrl&&code=='D'){duplicate(t,scene);return true;}
        if(code==KeyPress::upKey||code==KeyPress::downKey){
            scene=jlimit(0,total()-1,scene+(code==KeyPress::upKey?-1:1));row=jlimit(jmax(0,scene-rows+1),scene,row);repaint();return true;
        }
        if(code==KeyPress::leftKey||code==KeyPress::rightKey){
            auto tracks=a.tracksList();auto* other=tracks[tracks.indexOf(t)+(code==KeyPress::leftKey?-1:1)];
            if(regular(other)){select(other);trackID=tid(other);}return true;
        }
        return false;
    }
