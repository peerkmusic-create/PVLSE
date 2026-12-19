    int menu(const StringArray& entries){
        PopupMenu m;int n=0;for(auto& s:entries)m.addItem(++n,s);
        return pvlseui::showMenu(m);
    }
    String ask(String title,String value,String label={}){
        AlertWindow w(title,label,AlertWindow::NoIcon);w.addTextEditor("value",value);
        w.addButton("Aceptar",1,KeyPress(KeyPress::returnKey));w.addButton("Cancelar",0,KeyPress(KeyPress::escapeKey));
        if(auto* e=w.getTextEditor("value"))e->selectAll();
        return w.runModalLoop()==1?w.getTextEditorContents("value").trim():value;
    }
    void renamePattern(){
        if(!ensurePattern())return;
        auto name=ask("Nombre del patrón",patternName());if(name.isEmpty())return;
        a.transaction("Renombrar patrón");scenes()[scene()]->name=name;
        for(auto* t:rows()){
            if(auto* c=clip(t))c->setName(name);
            for(auto* c:t->getClips())if(c->state["flSource"].toString()==session().sceneKey(scene()))c->setName(name);
        }
    }
    void patterned(int delta){
        if(!ensurePattern())return;
        auto p=patterns();int j=p.indexOf(scene());
        selectPattern(p[(j+delta+p.size())%p.size()]);
    }
    void patternMenu(){
        auto list=patterns();StringArray m;
        for(auto i:list)m.add(patternName(i));
        m.add("Nuevo patrón    F4");m.add("Clonar patrón");m.add("Renombrar    F2");m.add("Añadir a Playlist");
        int n=menu(m);if(!n)return;
        if(n<=list.size()){selectPattern(list[n-1]);return;}
        switch(n-list.size()){
            case 1:makePattern();break;case 2:makePattern(true);break;
            case 3:renamePattern();break;case 4:stamp(a.marker);break;
        }
    }
    void setSteps(int n){
        if(n<1||n>364){hint="Elige de 1 a 364 pasos";return;}
        a.transaction("Longitud del patrón");resizePattern(n,division(),swing());
    }
    void changeLength(){
        int values[]={4,8,12,16,24,32,48,64,96,128,256,364};StringArray choices;
        for(auto n:values)choices.add(String(n)+" pasos");
        choices.add("Número exacto…");
        int n=menu(choices);
        if(n>0)setSteps(n==choices.size()?ask("Pasos",String(count()),"1 a 364").getIntValue():values[n-1]);
    }
    void changeDiv(){
        int values[]={4,8,12,16,24,32,48,64};StringArray choices;
        for(auto n:values)choices.add("1/"+String(n));
        if(int n=menu(choices)){a.transaction("Resolución");resizePattern(count(),values[n-1],swing());}
    }
    void search(){
        query=ask("Buscar en el navegador",query,"Deja el campo vacío para ver todo");
        toggle(BrowserPane,true);rebuild();
    }
    void chooseDevice(bool instrument,Track* t,bool master=false){
        PopupMenu m;std::vector<Browser::Item> opts;
        for(auto& d:a.browser.items){
            if(d.type.startsWith("file:")||d.synth!=instrument||d.patch>=0||(!instrument&&midiKind(d.type)))continue;
            opts.push_back(d);m.addItem(int(opts.size()),d.name);
        }
        int n=pvlseui::showMenu(m);
        if(n>0&&n<=int(opts.size()))addDevice(opts[size_t(n-1)],t,master);
    }
    void pasteChannel(Track* t){
        if(!channelCopy.isValid()||!available(t)||!ensurePattern())return;
        a.transaction("Pegar secuencia");
        if(auto* c=dynamic_cast<te::MidiClip*>(session().put(session().slot(t,scene()),channelCopy))){
            fit(*c);refreshNotes(t,c);if(patRunning)launchPending=true;
        }
    }
    void channelMenu(Track* t){
        if(!t)return;
        int n=menu({"Abrir instrumento","Piano roll    F7","Renombrar","Reemplazar instrumento","Rellenar cada 2","Rellenar cada 4","Rellenar cada 8","Rellenar cada…","Copiar pasos","Pegar pasos","Vaciar canal","Añadir este canal a Playlist","Ruta de salida","Envíos","Solo","Color","Sidechain hacia…","ML Rhythm"});
        if(n==17)mlSidechain(t);if(n==18)mlRhythm(t);
        if(n==1)editDevice(t);
        if(n==2){selected=id(t);pitchTop=jmin(127,root(t)+10);toggle(PianoPane,true);}
        if(n==3){auto s=ask("Canal",t->getName());if(s.isNotEmpty()){a.transaction("Nombre del canal");t->setName(s);}}
        if(n==4)chooseDevice(true,t);
        if(n>=5&&n<=7)fillEvery(t,1<<(n-4));
        if(n==8){int every=ask("Intervalo","4","Un golpe cada N pasos").getIntValue();if(every>0)fillEvery(t,every);}
        if(n==9){if(auto* m=clip(t))channelCopy=m->state.createCopy();}
        if(n==10)pasteChannel(t);
        if(n==11)fillEvery(t,0);
        if(n==12)stamp(a.marker,t);
        if(n==13){choose(t);a.channelOutputMenu();}
        if(n==14){choose(t);a.sendMenu();}
        if(n==15){a.transaction();t->setSolo(!t->isSolo(false));}
        if(n==16){
            PopupMenu m;for(int i=0;i<10;i++)m.addColouredItem(1+i,"Canal "+String(i+1),lane(i));
            if(int v=pvlseui::showMenu(m)){a.transaction("Color");t->setColour(lane(v-1));}
        }
    }
    void displayMenu(){
        auto n=menu({"Browser    F8","Channel rack    F6","Playlist    F5","Mixer    F9","Graph editor    Ctrl+K","Piano roll    F7","Restablecer distribución","Arrangement","Live"});
        if(n>=1&&n<=6)toggle(BrowserPane+n-1);
        if(n==7){custom=false;resetPanels();savePanels();placeEditor();}
        if(n>=8)leave(n==9);
    }
    void mlImport(File file={}){
        if(!a.edit||tr().isRecording()){hint="Detén la grabación antes de importar";return;}
        releasePattern(true);
        String msg;auto f=mltools::importFile(file,msg);
        if(f.existsAsFile()&&a.confirmDiscard()){a.load(f);if(!isVisible())open();focusSong();toggle(Playlist,true);}
        if(msg.isNotEmpty()){hint=msg;a.setStatus(msg);}repaint();
    }
    void mlExample(const String& name){
        auto f=File::getSpecialLocation(File::currentExecutableFile).getSiblingFile("Examples").getChildFile("F Loops ML").getChildFile(name);
        if(!f.existsAsFile()){hint="Falta el ejemplo "+name;return;}
        if(!tr().isRecording()&&a.confirmDiscard()){releasePattern(true);a.load(f);if(!isVisible())open();if(name.contains("Demo")){focusSong();toggle(Playlist,true);}else toggle(Mixer,true);}
    }
    void mlRhythm(Track* t){
        if(t&&a.isFrozen(t)){hint="Descongela la pista";return;}
        choose(t);
        auto& list=t?t->pluginList:edit().getMasterPluginList();
        for(int j=0;j<list.size();j++)if(list[j]->getPluginType()==mltools::type){editDevice(t,j);return;}
        a.addDevice({mltools::title,mltools::type});
        for(int j=0;j<list.size();j++)if(list[j]->getPluginType()==mltools::type){editDevice(t,j);return;}
    }
    void mlSidechain(Track* src){
        if(!src){hint="Selecciona la pista que controla el compresor";return;}
        Array<Track*> dst;PopupMenu m;m.addSectionHeader("Sidechain desde "+src->getName());
        for(auto* u:a.tracksList())if(u!=src&&!a.isFrozen(u)){dst.add(u);m.addItem(dst.size(),String(a.tracksList().indexOf(u)+1)+"   "+u->getName());}
        if(dst.isEmpty()){hint="Añade otra pista para recibir el sidechain";return;}
        int n=pvlseui::showMenu(m);if(!isPositiveAndBelow(n-1,dst.size()))return;
        auto* target=dst[n-1];int k=mltools::link(src,target,a.tracksList(),hint);
        if(k>=0){choose(target);a.refreshChain(k);editDevice(target,k);}
        a.setStatus(hint);repaint();
    }
    void fileMenu(){
        int n=menu({"Nuevo    Ctrl+N","Abrir    Ctrl+O","Recopilar todo y guardar    Ctrl+S","Recopilar todo y guardar como    Ctrl+Mayús+S","Importar","Exportar audio","Proyecto PVLSE","Importar FLP o MLS…","Demo ML   /   124 BPM","Plantilla ML Mix   /   120 BPM"});
        if(n==8)mlImport();if(n==9)mlExample("ML_Demo_124.pvlse");if(n==10)mlExample("ML_Mix_120.pvlse");
        if(n==1&&a.confirmDiscard()){a.newProject(false,true);open();}
        if(n==2)a.open();
        if(n==3||n==4)a.save(n==4);
        if(n==5)a.chooseImport();
        if(n==6){releasePattern(true);a.exportAudio();}
        if(n==7)a.fileMenu();
    }
    void mainMenu(int i){
        if(i==0)fileMenu();
        if(i==1){
            auto n=menu({"Deshacer    Ctrl+Z","Rehacer    Ctrl+Y","Copiar canal","Pegar canal","Borrar clip de Playlist"});
            if(n==1||n==2)history(n==2);
            if(n==3)if(auto* c=clip(channel(selected)))channelCopy=c->state.createCopy();
            if(n==4)pasteChannel(channel(selected));
            if(n==5&&!a.selected.isEmpty()){a.focus=Main::arrangement;a.erase();}
        }
        if(i==2){int n=menu({"Canal de instrumento","Carpeta de samples","Importar audio o MIDI","Pista de audio","Pista MIDI","Retorno","Efecto"});
            if(n==1)chooseDevice(true,nullptr);if(n==2)addFolder();if(n==3)a.chooseImport();if(n==4||n==5)a.addTrack(n==5);
            if(n==6)a.createReturn();if(n==7)chooseDevice(false,channel(fxID),fxID=="main");
        }
        if(i==3)patternMenu();if(i==4)displayMenu();
        if(i==5){int n=menu({"Audio y MIDI","Buscar VST3","Resolución de pasos","Preescucha automática","Restablecer distribución"});
            if(n==1)a.audioSettings();if(n==2)a.scan();if(n==3)changeDiv();if(n==4)listen=!listen;
            if(n==5){custom=false;resetPanels();savePanels();placeEditor();}
        }
        if(i==6){if(auto* t=channel(selected))channelMenu(t);else chooseDevice(true,nullptr);}
        if(i==7){
            auto* t=channel(fxID);if(!t&&fxID!="main")t=channel(selected);
            auto n=menu({"Importar FLP o MLS…","ML Rhythm en el canal","Referencia A/B en el máster","Sidechain hacia…","Demo ML   /   124 BPM","Plantilla ML Mix   /   120 BPM"});
            if(n==1)mlImport();
            if(n==2){if(t)mlRhythm(t);else hint="Selecciona un canal";}
            if(n==3)mlRhythm(nullptr);
            if(n==4)mlSidechain(t);
            if(n==5)mlExample("ML_Demo_124.pvlse");
            if(n==6)mlExample("ML_Mix_120.pvlse");
        }
    }
    void history(bool redo){
        a.history(redo);if(scene()>=0)patternKey=session().sceneKey(scene());
        if(patRunning)launchPending=true;
        if(filter==1)rebuild();repaint();
    }
    auto* volume(Track* t)const{return t?t->getVolumePlugin():edit().getMasterVolumePlugin().get();}
    void level(const Hit& h,Point<int> pt,int delta,bool reset=false){
        auto* t=channel(h.obj);if(!t&&h.obj!="main")return;
        if(auto* v=volume(t)){
            if(h.key=="fader"){
                double f=jlimit(0.,1.,double(h.r.getBottom()-pt.y)/jmax(1,h.r.getHeight()));
                v->setVolumeDb(reset?0.f:float(mixfader::db(f)));
            }
            if(h.key=="gain")v->setVolumeDb(reset?0.f:float(jlimit(-100.,6.,initial+delta*.22)));
            if(h.key=="pan")v->setPan(reset?0.f:float(jlimit(-1.,1.,initial+delta*.0125)));
            hint=(t?t->getName():String("Master"))+"   /   "+String(v->getVolumeDb(),2)+" dB   /   "+String(roundToInt(v->getPan()*100))+" %";
        }
    }
    bool key(const KeyPress& k,bool native,Component* source){
        auto mod=k.getModifiers();int code=k.getKeyCode();bool ctrl=mod.isCtrlDown()||mod.isCommandDown();
        const bool plain=!mod.withoutMouseButtons().isAnyModifierKeyDown();
        if(session().mode||(ctrl&&!mod.isShiftDown()&&!mod.isAltDown()&&(code=='M'||(code=='K'&&native)))){
            if(code==KeyPress::tabKey)return true;
            bool used=session().key(k,source);
            if(!session().mode&&a.timeline.isVisible())a.timeline.grabKeyboardFocus();
            placeEditor();repaint();return used;
        }
        if(code==KeyPress::tabKey&&plain){leave(session().live);return true;}
        if(ctrl&&!mod.isShiftDown()&&!mod.isAltDown()&&code=='F'){search();return true;}
        if((ctrl&&mod.isAltDown()&&(code=='B'||code=='5'))||(!ctrl&&mod.isAltDown()&&code=='5')){
            toggle(BrowserPane,!ctrl);return true;
        }
        if(ctrl&&!mod.isAltDown()&&code=='L'){focusSong();return false;}
        if(code==KeyPress::spaceKey&&plain&&patMode){play();return true;}
        if(code==KeyPress::spaceKey&&!patMode&&!tr().isPlaying())session().back();
        if(code==KeyPress::escapeKey){
            if(panels[PianoPane].visible){toggle(PianoPane);return true;}
            if(panels[Graph].visible){toggle(Graph);return true;}
            if(!dock.isEmpty()&&!native){closeDock();return true;}
            return false;
        }
        if(native){
            if(ctrl&&mod.isShiftDown()&&!mod.isAltDown()&&code=='Z'){history(true);return true;}
            if(session().key(k,source))return true;
            return false;
        }
        if(mod.isAltDown()||(ctrl&&mod.isShiftDown()&&code!='Z'&&code!='S'))return false;
        if(!ctrl){
        if(code==KeyPress::F2Key){renamePattern();return true;}
        if(code==KeyPress::F4Key&&!mod.isAltDown()){makePattern();return true;}
        if(code==KeyPress::F5Key){toggle(Playlist);return true;}
        if(code==KeyPress::F6Key){toggle(Rack);return true;}
        if(code==KeyPress::F7Key){toggle(PianoPane);return true;}
        if(code==KeyPress::F8Key){toggle(BrowserPane);return true;}
        if(code==KeyPress::F9Key){toggle(Mixer);return true;}
        }
        if(ctrl){
            if(code=='Z'||code=='Y')history(code=='Y'||mod.isShiftDown());
            else if(code=='B'||code=='D')makePattern(true);
            else if(code=='K')toggle(Graph);
            else if(code=='S')a.save(mod.isShiftDown());
            else if(code=='O')a.open();
            else if(code=='N'){if(a.confirmDiscard()){a.newProject(false,true);open();}}
            else if(code=='F')search();
            else if(code=='J'&&!patMode&&a.focus!=Main::notes){a.focus=Main::arrangement;a.consolidate();}
            else if(code=='C'){if(auto* m=clip(channel(selected)))channelCopy=m->state.createCopy();}
            else if(code=='V')pasteChannel(channel(selected));
            else return false;
            return true;
        }
        if(code=='P'||code=='B'||code=='T'||code=='C'||code=='E'){
            tool=code=='P'?0:code=='B'?1:code=='T'?2:code=='C'?3:4;repaint();return true;
        }
        if(code==KeyPress::leftKey||code==KeyPress::rightKey){
            firstStep=jlimit(0,jmax(0,count()-visibleSteps),firstStep+(code==KeyPress::rightKey?1:-1)*visibleSteps);
            followStep=false;repaint();return true;
        }
        return false;
    }
    void mouseMove(const MouseEvent& e)override{
        hover=e.getPosition();auto h=find(hover);
        if(h.key=="laneResize")setMouseCursor(MouseCursor::UpDownResizeCursor);
        else if(h.key=="move")setMouseCursor(MouseCursor::DraggingHandCursor);
        else if(h.key=="resize")setMouseCursor(MouseCursor::BottomRightCornerResizeCursor);
        else if(h.key=="gate")setMouseCursor(MouseCursor::LeftRightResizeCursor);
        else if(h.key=="gain"||h.key=="pan"||h.key=="swing"||h.key=="tempo")setMouseCursor(MouseCursor::UpDownResizeCursor);
        else setMouseCursor(MouseCursor::NormalCursor);
    }
    void mouseDown(const MouseEvent& e)override{
        grabKeyboardFocus();hover=startPt=e.getPosition();drag=find(hover);
        auto h=drag;auto k=h.key;auto* t=channel(h.obj);bool right=e.mods.isPopupMenu(),twice=e.getNumberOfClicks()>1;
        dragging=false;moving=-1;painted=false;lastCell=-1;lastStamp=-1;
        if(k=="closeDock"){closeDock();return;}
        if(h.part<0){if(right)displayMenu();return;}
        if(h.part==Playlist){editFocus=true;a.focus=Main::arrangement;}
        else if(h.part>=BrowserPane||h.part==Pattern||h.part==Length)editFocus=false;
        front(h.part);
        if(h.part==Playlist&&trackColumn.contains(hover)&&k.startsWith("lane")){
            headerDown(e,h,t);repaint();return;
        }
        if(k=="move"||k=="resize"||e.mods.isAltDown()){
            if(right){displayMenu();return;}
            if(twice&&h.part>=BrowserPane){maximise(h.part);return;}
            moving=h.part;origin=panels[moving].r;
            if(k!="resize")drag.key="move";
            return;
        }
        if(k=="close"){toggle(h.part);return;}
        if(k=="max"){maximise(h.part);return;}
        if(k=="menu"){mainMenu(h.i);return;}
        if(k=="viewMenu")displayMenu();
        else if(k=="arr"||k=="live")leave(k=="live");
        else if(k=="module"){if(h.i==Mixer&&!dock.isEmpty()){closeDock();toggle(Mixer,true);return;}
            editFocus=h.i==Playlist;
            if(h.i==PianoPane)pitchTop=jmin(127,root(channel(selected))+11);toggle(h.i);}
        else if(k=="play")play();
        else if(k=="stop")stop();
        else if(k=="pat"||k=="song")song(k=="song");
        else if(k=="record"){if(patRunning)releasePattern(true);patMode=false;a.toggleRecord();}
        else if(k=="click")a.click.onClick();
        else if(k=="loop"){focusSong();a.setLoop();}
        else if(k=="clock"){a.marker=0;tr().setPosition(TP(0));}
        else if(k=="master"){choose(nullptr);toggle(Mixer,true);}
        else if(k=="audio")a.audioSettings();
        else if(k=="tempo"){
            initial=a.bpm();
            if(twice||right){auto s=ask("BPM",String(initial,3));if(s.getDoubleValue()>0)a.tempo.setValue(s.getDoubleValue(),sendNotificationSync);}
        }
        else if(k=="undo"||k=="redo")history(k=="redo");
        else if(k=="swing"){initial=swing();a.transaction("Swing");if(twice)resizePattern(count(),division(),0);}
        else if(k=="pattern"){if(twice||right)renamePattern();else patternMenu();}
        else if(k=="prev"||k=="next")patterned(k=="prev"?-1:1);
        else if(k=="newPat"||k=="clonePat")makePattern(k=="clonePat");
        else if(k=="length")changeLength();
        else if(k=="shorter"||k=="longer")setSteps(jlimit(1,364,count()+(k=="shorter"?-1:1)*(e.mods.isShiftDown()?4:1)));
        else if(k=="division")changeDiv();
        else if(k=="tab"){filter=h.i;query.clear();rebuild();}
        else if(k=="folder")addFolder();
        else if(k=="listen"){listen=!listen;if(!listen&&a.preview)a.preview->stop();}
        else if(k=="search")search();
        else if(k=="file"){if(right&&isPositiveAndBelow(h.i,int(files.size()))&&audio(files[h.i].file))sample(files[h.i].file,channel(selected));else browserClick(h.i,twice);}
        else if(k=="preview"&&heard!=File())a.previewFile(heard);
        else if(k=="addChannel"||k=="rackspace"||k=="trackMenu"){
            int n=menu({"Cargar sample","Añadir instrumento","Canal MIDI","Canal de audio"});
            if(n==1){FileChooser fc("Sample",folder,"*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3");if(fc.browseForFileToOpen())sample(fc.getResult(),nullptr);}
            if(n==2)chooseDevice(true,nullptr);if(n==3||n==4){a.addTrack(n==3);choose(a.track());}
        }
        else if(k=="pad"||k=="note"||k=="gate"){
            selected=fxID=h.obj;lastCell=h.i;
            a.transaction("Editar pasos");
            if(k!="gate"||right){
                int s=k=="pad"?h.i:h.i%400;int pitch=k=="pad"?-1:h.i/400;
                eraseSteps=right||(k=="pad"&&noteAt(t,s));
                if(writeStep(t,s,!eraseSteps,pitch)&&!eraseSteps&&!tr().isPlaying())audition(t,pitch);
                painted=true;
            }
        }
        else if(k=="channel"||k=="rackrow"||k=="songTrack"||k=="mixSelect"){
            choose(t);
            if(right&&session().regular(t))channelMenu(t);
            else if(!right&&t&&!twice&&(k=="channel"||(k=="mixSelect"&&h.part==Mixer)))a.openChannelDevice(true);
            else if(twice&&t&&k=="rackrow")editDevice(t);
            else if(k=="mixSelect"&&h.part==Rack){toggle(Mixer,true);firstMix=jmax(0,a.tracksList().indexOf(t)-1);}

        }
        else if(k=="pianoKey")audition(t,h.i);
        else if(k=="fill"){
            int n=right?menu({"Cada 2","Cada 4","Cada 8","Vaciar"}):2;
            if(n)fillEvery(t,n==4?0:1<<n);
        }
        else if(k=="rackNext"||k=="rackPrev"||k=="rackScroll"){
            followStep=false;
            firstStep=jlimit(0,jmax(0,count()-visibleSteps),k=="rackScroll"?(hover.x-h.r.getX())*count()/jmax(1,h.r.getWidth()):firstStep+(k=="rackNext"?1:-1)*visibleSteps);
        }
        else if(k=="graphType")graphType=h.i;
        else if(k=="bar"){a.transaction("Editar expresión");graphEdit(t,h.i,jlimit(0.,1.,double(h.r.getBottom()-hover.y)/jmax(1,h.r.getHeight())));}
        else if(k=="mute"&&t){a.transaction();if(right)t->setSolo(!t->isSolo(false));else t->setMute(!t->isMuted(false));}
        else if(k=="solo"&&t){a.transaction();t->setSolo(!t->isSolo(false));}
        else if(k=="arm"&&t){choose(t);a.arm();}
        else if(k=="gain"||k=="pan"||k=="fader"){
            if((t||h.obj=="main")&&volume(t)){
                a.transaction("Mezclador");initial=k=="pan"?volume(t)->getPan():volume(t)->getVolumeDb();
                level(h,hover,0,twice);fxID=h.obj;
            }
        }
        else if(k=="bypass"||k=="plugin"){
            auto& list=t?t->pluginList:edit().getMasterPluginList();
            if(isPositiveAndBelow(h.i,list.size())){
                if(k=="bypass"){a.transaction("Activar dispositivo");list[h.i]->setEnabled(!list[h.i]->isEnabled());}
                else if(right){choose(t);a.pluginMenu(h.i);}
                else editDevice(t,h.i);
            }
        }
        else if(k=="send"||k=="route"){choose(t);if(k=="send")a.sendMenu();else a.channelOutputMenu();}
        else if(k=="slot"){if(right&&t)mlSidechain(t);else chooseDevice(false,t,h.obj=="main");}
        else if(k=="stamp")stamp(a.marker);
        else if(k=="pickPattern"){if(h.i<0)ensurePattern();else selectPattern(h.i);if(twice)renamePattern();}
        else if(k=="snap")a.gridMenu(false);
        else if(k=="tool"){tool=h.i;focusSong();a.timeline.grabKeyboardFocus();}
        else if(k=="automation"){focusSong();a.setAutomationVisible(!a.automation);a.timeline.grabKeyboardFocus();}
        else if(k=="clipDock"||k=="fxDock"){
            bool midi=k=="clipDock";
            if(a.showDetail&&a.detailMidi==midi)closeDock();
            else{a.showConsole=false;a.detailMidi=midi;a.reopenDetail();a.resized();}
        }
        else if(k=="zoomIn"||k=="zoomOut")a.zoomBy(k=="zoomIn"?1.25:.8);
        placeEditor();
        repaint();
    }
    void mouseDrag(const MouseEvent& e)override{
        hover=e.getPosition();int dx=hover.x-startPt.x,dy=hover.y-startPt.y;
        dragging|=std::abs(dx)+std::abs(dy)>3;
        auto k=drag.key;
        if(k=="laneResize"){
            for(auto& row:laneHeights){
                auto* owner=channel(row.first);
                if(owner)a.setTrackBaseHeight(a.tracksList().indexOf(owner),row.second+dy);
            }
            repaint();return;
        }
        if(moving>=0){
            auto& m=panels[moving];m.restore={};
            if(k=="resize")m.r=origin.withSize(origin.getWidth()+dx,origin.getHeight()+dy);
            else{
                m.r=origin.translated(dx,dy);
                if(!e.mods.isShiftDown())for(int p:order)if(p!=moving&&panels[p].visible){
                    auto other=panels[p].r;
                    if(std::abs(m.r.getX()-other.getRight())<5)m.r.setX(other.getRight());
                    if(std::abs(m.r.getY()-other.getBottom())<5)m.r.setY(other.getBottom());
                }
            }
            constrain(moving);placeEditor();repaint();return;
        }
        auto h=find(hover);auto* t=channel(h.obj);
        if(painted&&h.key==k&&drag.obj==h.obj&&lastCell!=h.i){
            lastCell=h.i;writeStep(t,k=="pad"?h.i:h.i%400,!eraseSteps,k=="pad"?-1:h.i/400);
        }
        if(k=="gate"&&!eraseSteps){
            auto* owner=channel(drag.obj);if(available(owner))if(auto* n=noteAt(owner,drag.i%400,drag.i/400)){
                double b=(double(hover.x-pianoRect.getX())/pianoW+firstStep)*step();
                n->setStartAndLength(n->getStartBeat(),BD(jmax(step()*.1,b-n->getStartBeat().inBeats())),undo());
                linkCopies(owner);
            }
        }
        if(k=="bar"){
            auto cell=find({hover.x,drag.r.getCentreY()});if(cell.key=="bar")
                graphEdit(channel(cell.obj),cell.i,jlimit(0.,1.,double(cell.r.getBottom()-hover.y)/jmax(1,cell.r.getHeight())));
        }
        if(k=="gain"||k=="pan"||k=="fader")level(drag,hover,-dy);
        if(k=="tempo")a.tempo.setValue(initial-dy*(e.mods.isShiftDown()?.01:.25),sendNotificationSync);
        if(k=="swing")resizePattern(count(),division(),jlimit(0.,1.,initial-dy*.006));
        if(k=="rackScroll"){followStep=false;firstStep=jlimit(0,jmax(0,count()-visibleSteps),(hover.x-drag.r.getX())*count()/jmax(1,drag.r.getWidth()));}
        repaint();
    }
    void mouseUp(const MouseEvent& e)override{
        auto p=e.getPosition();auto end=find(p);
        if(drag.key=="laneName"&&!e.mods.isPopupMenu()){
            if(dragging){
                int dest=a.trackAtY(p.y-viewport.getY());
                if(dest>=0&&trackColumn.getUnion(viewport).contains(p)&&!covered(p))a.moveSelectedTracks(dest);
            }else if(end.key=="laneName"&&end.obj==drag.obj&&e.getNumberOfClicks()==1
                &&!e.mods.withoutMouseButtons().isAnyModifierKeyDown()&&channel(drag.obj)==a.track())
                a.openChannelDevice(true);
        }
        laneHeights.clear();
        if(moving>=0&&dragging)savePanels();
        if(dragging&&drag.key=="file"&&end.part!=BrowserPane&&isPositiveAndBelow(drag.i,int(files.size()))){
            auto file=files[drag.i];if(!file.group)accept(file,p);
        }
        if(dragging&&drag.key=="pickPattern"&&songRect.contains(p)&&!covered(p)){focusSong();stamp(beatAt(p.x));}
        moving=-1;dragging=painted=eraseSteps=false;drag={};repaint();
    }
    void mouseWheelMove(const MouseEvent& e,const MouseWheelDetails& wheel)override{
        auto h=find(e.getPosition());int delta=wheel.deltaY>0?-1:1;
        if(h.key=="tempo")a.tempo.setValue(a.bpm()-delta*(e.mods.isShiftDown()?.01:1.),sendNotificationSync);
        else if(h.part==BrowserPane)firstFile=jmax(0,firstFile+delta*3);
        else if(h.part==Mixer)firstMix=jmax(0,firstMix+delta);
        else if(h.part==Playlist)a.timeline.mouseWheelMove(e.getEventRelativeTo(&a.timeline),wheel);
        else if(h.part==PianoPane&&!e.mods.isShiftDown())pitchTop=jlimit(9,127,pitchTop+delta*2);
        else if(h.part==Rack&&!e.mods.isShiftDown()&&h.key!="pad")firstTrack=jmax(0,firstTrack+delta);
        else if(h.part==Pattern)patterned(delta);
        else if(h.part==Length)setSteps(jlimit(1,364,count()+delta));
        else{followStep=false;firstStep=jlimit(0,jmax(0,count()-visibleSteps),firstStep+delta*4);}
        repaint();
    }
