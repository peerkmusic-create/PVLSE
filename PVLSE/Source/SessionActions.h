    te::InputDevice* input(Track* t)const{
        for(auto* d:ed().getAllInputDevices())if(d->getTargets().contains(t->itemID))return &d->getInputDevice();
        return nullptr;
    }
    void duplicate(Track* t,int i){
        auto* s=slot(t,i);if(!s||!s->getClip())return;
        a.transaction("Duplicar clip en Live");auto state=s->getClip()->state.createCopy();
        int dest=i+1;while(dest<total()&&slot(t,dest)&&slot(t,dest)->getClip())dest++;
        ensure(dest+1);put(slot(t,dest),state,false);scene=dest;
    }
    void sceneMenu(int i){
        auto* sc=list().getScenes()[i];if(!sc)return;
        PopupMenu m;m.addItem(1,"Renombrar escena");m.addItem(2,"Insertar debajo");m.addItem(3,"Duplicar escena");
        m.addItem(4,"Copiar la escena a Arrangement");m.addItem(5,String::fromUTF8("Capturar clips en reproducción"));
        m.addSeparator();m.addItem(6,"Eliminar escena",total()>1);
        int n=pvlseui::showMenu(m);if(!n)return;
        a.transaction("Editar escena");
        if(n==1){
            AlertWindow win("Escena "+String(i+1),"",AlertWindow::NoIcon);win.addTextEditor("title",sc->name.get());
            win.addButton("Aceptar",1,KeyPress(KeyPress::returnKey));win.addButton("Cancelar",0,KeyPress(KeyPress::escapeKey));
            if(win.runModalLoop()==1)sc->name=win.getTextEditorContents("title");return;
        }
        if(n==4){for(auto* t:a.tracksList())if(auto* s=slot(t,i))if(auto* c=s->getClip())print(t,c->state,a.marker);a.timeline.repaint();return;}
        if(n==6){
            stopTakes();a.selectClip(nullptr);String key=sceneKey(i);
            for(int j=maps.getNumChildren();--j>=0;)if(suffix(maps.getChild(j)["dest"].toString())==key)maps.removeChild(j,&undo());
            list().deleteScene(*sc);scene=jmin(i,total()-1);syncMaps();return;
        }
        auto* dest=list().insertScene(i+1);ensure();scene=i+1;
        if(n==3&&dest)dest->name=sc->name.get();
        if(n!=2)for(auto* t:a.tracksList())if(auto* s=slot(t,i)){
            auto* c=s->getClip();
            if(n==5){c=nullptr;for(auto* sl:t->getClipSlotList().getClipSlots())if(auto* p=sl->getClip())
                if(auto h=p->getLaunchHandle();h&&h->getPlayingStatus()==LH::PlayState::playing)c=p;}
            if(c)put(slot(t,i+1),c->state,false);
        }
    }
    void context(Track* t,int i){
        auto* s=slot(t,i);if(!s||a.isFrozen(t))return;
        auto* c=s->getClip();PopupMenu m;
        m.addItem(1,c?"Editar clip":"Crear clip MIDI");m.addItem(2,"Importar audio o MIDI...");
        m.addItem(3,"Copiar clip",c!=nullptr);m.addItem(4,"Pegar clip",clipBoard.isValid()||!a.clipboard.isEmpty());
        m.addItem(5,"Duplicar",c!=nullptr);m.addItem(6,"Renombrar",c!=nullptr);
        m.addItem(7,"Bucle",c!=nullptr,c&&c->isLooping());m.addSeparator();
        m.addItem(8,"Copiar a Arrangement en el cursor",c!=nullptr);
        PopupMenu source;auto all=t->getClips();for(int k=0;k<all.size();++k)source.addItem(100+k,all[k]->getName()+"   "+position(a.beats(all[k]->getPosition().getStart())));
        if(source.getNumItems())m.addSubMenu("Traer de Arrangement",source);
        if(c)m.addItem(9,"Eliminar clip");else m.addItem(10,String::fromUTF8("Botón de parada"),true,!bool(s->state["noStop"]));
        int n=pvlseui::showMenu(m);if(!n)return;
        a.transaction("Editar slot");
        if(n>=100){if(auto* src=all[n-100])put(s,src->state);return;}
        if(n==1)editClip(t,i);
        if(n==2){FileChooser fc("Importar en Live",File(),"*.wav;*.aiff;*.aif;*.flac;*.mp3;*.ogg;*.mid;*.midi");if(fc.browseForFileToOpen()&&!importFile(t,i,fc.getResult()))a.setStatus("No se pudo importar el archivo");}
        if(n==3&&c)clipBoard=c->state.createCopy();
        if(n==4)put(s,clipBoard.isValid()?clipBoard:a.clipboard.getFirst());
        if(n==5)duplicate(t,i);
        if(n==6&&c){a.selectClip(c);a.rename();}
        if(n==7&&c){if(c->isLooping())c->setLoopRange({});else loopClip(c);}
        if(n==8&&c){print(t,c->state,a.marker);a.timeline.repaint();}
        if(n==9)clear(s);
        if(n==10)s->state.setProperty("noStop",!bool(s->state["noStop"]),&undo());
    }
    void menu(String k){
        PopupMenu m;StringArray options,ids;
        if(k=="edit"){options={"Deshacer","Rehacer","Copiar","Pegar","Duplicar","Historial"};ids={"undo","redo","copy","paste","duplicate","history"};}
        if(k=="create"){options={"Pista de audio","Pista MIDI","Retorno","Bus","Escena","Importar archivo"};ids={"newaudio","newmidi","newreturn","bus","addscene","import"};}
        if(k=="see"){options={"Live    Tab","Arrangement    Tab","Biblioteca","Samples","Clip / Dispositivo","Mostrar u ocultar detalle","Mezclador","Entradas y salidas",String::fromUTF8("Envíos"),"Panel de herramientas"};ids={"live","arr","browser","samples","detail","dock","mixer","io","sends","tools"};}
        if(k=="transport"){options={"Reproducir","Detener","Grabar","Grabar lanzamientos de Live","Detener clips","Volver a Arrangement",String::fromUTF8("Cuantización de lanzamiento")};ids={"play","stop","record","capture","all","back","quant"};}
        if(k=="nav"){options={"Buscar","Localizadores","Ajustar ancho","Ajustar altura","Primera escena",String::fromUTF8("Última escena")};ids={"search","locator","width","height","first","last"};}
        if(k=="options"){options={"Audio y MIDI","Mapa KEY    Ctrl+K","Mapa MIDI    Ctrl+M","Rejilla",String::fromUTF8("Opciones de grabación"),"Escanear instrumentos","Panel de voz"};ids={"audio","keymap","midimap","grid","recsetup","scan","tools"};}
        for(int i=0;i<options.size();++i)m.addItem(i+1,options[i]);
        if(int n=pvlseui::showMenu(m))action(ids[n-1],false,false);
    }
    void action(String id,bool popup,bool twice){
        auto k=kind(id),o=owner(id);auto* t=track(o);auto& tr=transport();
        if(k=="slot"||k=="scene"){
            int i=sceneFor(suffix(id));if(i<0)return;
            if(k=="scene"){if(popup)sceneMenu(i);else launch(nullptr,i);return;}
            if(!t)return;
            if(popup)context(t,i);else if(twice)editClip(t,i);else launch(t,i);return;
        }
        if(k=="select"){if(!t&&o!="main")return;select(t);
            if(popup)a.trackMenu(t?a.tracksList().indexOf(t):-1);
            else if(twice)a.openChannelDevice();else if(mode==0&&a.showDetail){a.detailMidi=false;a.resized();}return;}
        if(t){
            if(k=="halt")launch(t,-1);
            if(k=="return")back(t);
            if(k=="active"){a.transaction();t->setMute(!t->isMuted(false));}
            if(k=="solo"){a.transaction();t->setSolo(!t->isSolo(false));}
            if(k=="arm"){stopTake(tid(t));select(t);a.arm();}
            if(k=="input"){select(t);a.chooseInput();}
            if(k=="monitor"){
                if(!input(t)){select(t);a.chooseInput();}
                if(auto* d=input(t))d->setMonitorMode(te::InputDevice::MonitorMode(2-suffix(id).getIntValue()));
            }
            if(k=="output"){select(t);a.channelOutputMenu();}
            return;
        }
        if(k=="flo")a.showFLoops();
        else if(k=="live"||k=="arr")view(k=="live");
        else if(k=="keymap"||k=="midimap"){int m=k=="keymap"?1:2;mapping(mode==m?0:m);}
        else if(k=="pick"){auto d=id.fromFirstOccurrenceOf("|",false,false);pick(d,binding(d)["name"].toString());}
        else if(k=="remove")unbind(id.fromFirstOccurrenceOf("|",false,false));
        else if(k=="parameter")parameterMenu();
        else if(k=="back")back();
        else if(k=="all")launch(nullptr,-1);
        else if(k=="play"){if(!tr.isPlaying())a.togglePlay();else tr.setPosition(TP(a.seconds(a.marker)));}
        else if(k=="stop"){stopTakes();if(capture)finishCapture();tr.stop(false,false);}
        else if(k=="record"){stopTakes();a.toggleRecord();}
        else if(k=="capture"){if(capture)finishCapture();else startCapture();}
        else if(k=="click")a.click.onClick();
        else if(k=="loop")a.loop.onClick();
        else if(k=="overdub"){bool v=!bool(ed().state.getProperty("pvlseOverdub",true));ed().state.setProperty("pvlseOverdub",v,&undo());for(auto& in:a.engine.getDeviceManager().getMidiInDevices())in->mergeRecordings=v;}
        else if(k=="tap"){double now=Time::getMillisecondCounterHiRes();double dt=now-tapTime;if(dt>=200&&dt<=3000)a.tempo.setValue(60000/dt,sendNotificationSync);tapTime=now;}
        else if(k=="draw"){a.draw=!a.draw;a.piano.repaint();}
        else if(k=="keys"){a.computerMidi=!a.computerMidi;a.releaseHeldNotes();}
        else if(k=="follow"){a.follow=!a.follow;a.followPaused=false;}
        else if(k=="quant"){
            PopupMenu m;auto names=te::getLaunchQTypeChoices();int i=0;
            for(auto name:names){m.addItem(i+1,name,true,int(ed().getLaunchQuantisation().type.get())==i);++i;}
            if(int n=pvlseui::showMenu(m))ed().getLaunchQuantisation().type=Q(n-1);
        }
        else if(k=="keyroot"||k=="scale"||k=="scaleOnly"){
            if(!a.midiClip()){a.setStatus("Selecciona un clip MIDI para editar su escala");return;}
            if(k=="scaleOnly"){a.piano.setSetting("pvlseScaleOnly",!a.piano.setting("pvlseScaleOnly"));return;}
            bool root=k=="keyroot";PopupMenu m;
            for(int i=0;i<(root?12:music_tables::scaleCount);++i)m.addItem(i+1,root?MidiMessage::getMidiNoteName(60+i,true,false,3):String::fromUTF8(music_tables::scales[i].name),true,(root?a.piano.scaleKey():a.piano.scaleType())==i);
            if(int n=pvlseui::showMenu(m))a.piano.setSetting(root?"pvlseScaleKey":"pvlseScaleType",n-1);
        }
        else if(k=="tools"){tools=!tools;a.resized();}
        else if(k=="browser"){a.showBrowser=!a.showBrowser;a.resized();}
        else if(k=="search"){a.showBrowser=true;a.resized();a.browser.search.grabKeyboardFocus();}
        else if(k=="file")a.fileMenu();
        else if(k=="undo"||k=="redo")a.history(k=="redo");
        else if(k=="copy")a.copy();
        else if(k=="paste")a.paste();
        else if(k=="duplicate")a.duplicate();
        else if(k=="history")a.toggleUndoHistory();
        else if(k=="newaudio"||k=="newmidi")a.addTrack(k=="newmidi");
        else if(k=="newreturn")a.createReturn();
        else if(k=="bus")a.busButton.triggerClick();
        else if(k=="import")a.chooseImport();
        else if(k=="samples")a.rightButton.triggerClick();
        else if(k=="detail")a.viewButton.onClick();
        else if(k=="dock"){a.showConsole=false;a.showDetail=!a.showDetail;a.resized();}
        else if(k=="mixer")a.toggleConsole();
        else if(k=="io")a.showIO=!a.showIO;
        else if(k=="sends")a.showSends=!a.showSends;
        else if(k=="grid")a.gridMenu(false);
        else if(k=="locator")a.locatorMenu();
        else if(k=="height")a.fitHeight();
        else if(k=="width")a.fitWidth();
        else if(k=="audio"||k=="cpu")a.audioSettings();
        else if(k=="scan")a.scan();
        else if(k=="recsetup")a.recordSettings();
        else if(k=="addscene"){view(true);a.transaction("Insertar escena");ensure(total()+1);scene=total()-1;row=jmax(0,total()-rows);}
        else if(k=="first"||k=="last"){view(true);scene=k=="first"?0:total()-1;row=jmax(0,scene-rows+1);}
        else if(k=="retpage"){int n=a.returnRows().size();retPage=retPage+retCols<n?retPage+1:0;}
        else if(k=="help")AlertWindow::showMessageBoxAsync(AlertWindow::InfoIcon,"PVLSE   /   Live",String::fromUTF8("Tab   Live y Arrangement\nTriángulo   Lanzar clip\nDoble clic   Crear o editar MIDI\nClic derecho   Opciones del clip o escena\nMayús + rueda   Desplazar pistas\nCtrl + K   Mapa de teclas\nCtrl + M   Mapa MIDI\nREC L   Grabar lanzamientos\n<|   Recuperar Arrangement"));
        else if(k=="edit"||k=="see"||k=="create"||k=="transport"||k=="nav"||k=="options")menu(k);
    }
    void mouseMove(const MouseEvent& e)override{
        auto previous=find(hover);hover=e.getPosition();auto z=find(hover);setTooltip(z.name);
        if(previous.id!=z.id){repaint(previous.r);repaint(z.r);}
        setMouseCursor(z.id=="mixsplit"||continuous(z.id)?MouseCursor::UpDownResizeCursor:z.id.isEmpty()?MouseCursor::NormalCursor:MouseCursor::PointingHandCursor);
    }
    void mouseExit(const MouseEvent&)override{hover={-1,-1};}
    void mouseDown(const MouseEvent& e)override{
        grabKeyboardFocus();drag=find(e.getPosition());dragging=false;auto id=drag.id,k=kind(id);
        bool popup=e.mods.isPopupMenu(),twice=e.getNumberOfClicks()>1;gridFocus=false;
        if(id.isEmpty())return;
        if(k=="mixsplit"){
            if(twice){sizeMixer(-1);ed().state.removeProperty("pvSessionFaders",nullptr);drag={};return;}
            splitInitial=shownFader;dividerInitial=e.y;return;
        }
        if(pvfx::mapping::learn.edit==&ed()&&(k=="gain"||k=="pan")){
            auto* t=track(owner(id));auto* v=t?t->getVolumePlugin():ed().getMasterVolumePlugin().get();
            if(v)pvfx::mapping::learn.take(k=="gain"?v->volParam:v->panParam);
            drag={};return;
        }
        if(mode&&drag.bind){
            if(popup)unbind(id);else pick(id,drag.name);drag={};return;
        }
        if(k=="min"||k=="max"){auto b=binding(id.fromFirstOccurrenceOf("|",false,false));startValue=b[k];a.transaction("Rango del mapa");return;}
        if(k=="slot"){
            trackID=owner(id);scene=sceneFor(suffix(id));auto* t=track(trackID);auto* s=slot(t,scene);if(!s)return;
            select(t);gridFocus=true;a.focus=Main::arrangement;
            if(!popup&&!twice&&e.x>=drag.r.getX()+18){a.selectClip(s->getClip());repaint();return;}
            if(e.x<drag.r.getX()+18)twice=false;
            action(id,popup,twice);drag={};return;
        }
        if(continuous(id)){
            startValue=normal(id);a.transaction("Ajustar "+drag.name);
            if(twice){
                if(k=="tempo"){
                    AlertWindow win("Tempo","BPM",AlertWindow::NoIcon);win.addTextEditor("bpm",String(a.bpm(),2));win.addButton("Aceptar",1,KeyPress(KeyPress::returnKey));win.addButton("Cancelar",0,KeyPress(KeyPress::escapeKey));
                    if(win.runModalLoop()==1)a.tempo.setValue(win.getTextEditorContents("bpm").replaceCharacter(',','.').getDoubleValue(),sendNotificationSync);
                }else changeValue(id,k=="gain"?float(mixfader::position(0)):k=="pan"?.5f:k=="length"?4.f/256:0.f);
                drag={};return;
            }
            if(k=="gain"&&drag.r.getHeight()>50)mouseDrag(e);
            return;
        }
        drag={};action(id,popup,twice);repaint();
    }
    void mouseDrag(const MouseEvent& e)override{
        auto id=drag.id,k=kind(id);if(id.isEmpty())return;
        if(k=="mixsplit"){sizeMixer(splitInitial+dividerInitial-e.y);return;}
        if(k=="slot"){dragging=e.getDistanceFromDragStart()>5;hover=e.getPosition();return;}
        float delta=float(-e.getDistanceFromDragStartY())*(e.mods.isShiftDown()?.1f:1.f);
        if(k=="min"||k=="max"){
            auto b=binding(id.fromFirstOccurrenceOf("|",false,false));if(b.isValid())b.setProperty(k,jlimit(0.f,1.f,startValue+delta/100.f),&undo());return;
        }
        if(!continuous(id))return;
        float rate=k=="tempo"?1/560.f:k=="start"||k=="position"?1/4096.f:k=="length"?1/1024.f:1/140.f;
        float v=startValue+delta*rate;
        if(k=="gain"&&drag.r.getHeight()>50)v=float(drag.r.getBottom()-e.y)/drag.r.getHeight();
        changeValue(id,v);
    }
    void mouseUp(const MouseEvent& e)override{
        auto from=drag;drag={};if(from.id=="mixsplit"){ed().state.setProperty("pvSessionFaders",mixerPixels,nullptr);repaint(grid);return;}if(!dragging||kind(from.id)!="slot")return;
        dragging=false;auto dest=find(e.getPosition()).id;
        if(kind(dest)!="slot"||dest==from.id)return;
        auto* src=slot(track(owner(from.id)),sceneFor(suffix(from.id)));auto* dst=slot(track(owner(dest)),sceneFor(suffix(dest)));
        if(!src||!dst||!src->getClip()||a.isFrozen(track(owner(from.id))))return;
        a.transaction("Mover clip Live");
        if(put(dst,src->getClip()->state,false)&&!e.mods.isCtrlDown())clear(src);
    }
    void mouseWheelMove(const MouseEvent& e,const MouseWheelDetails& wheel)override{
        int d=(std::abs(wheel.deltaX)>std::abs(wheel.deltaY)?wheel.deltaX:wheel.deltaY)<0?1:-1;
        if(mode&&panel.contains(e.getPosition())){
            int n=0;for(auto b:maps)n+=int(b["mode"])==mode;scroll=jlimit(0,jmax(0,n-1),scroll+d);
        }else if(e.y<61){auto id=find(e.getPosition()).id;if(id=="tempo")a.tempo.setValue(a.bpm()-d*(e.mods.isShiftDown()?.1:1.),sendNotificationSync);}
        else if(e.mods.isShiftDown()||std::abs(wheel.deltaX)>std::abs(wheel.deltaY))col=jmax(0,col+d);
        else row=jlimit(0,jmax(0,total()-rows),row+d);repaint();
    }
    Zone dropZone(Point<int> pos)const{
        auto hit=find(pos);
        if(hit.id.isNotEmpty())return hit;
        // A drop in the space between controls still belongs to that column.
        for(const auto& z:zones)
            if(kind(z.id)=="select"&&pos.x>=z.r.getX()&&pos.x<z.r.getRight())return z;
        return {};
    }
    bool isInterestedInFileDrag(const StringArray&)override{return live&&!mode;}
    void filesDropped(const StringArray& files,int x,int y)override{
        if(!grid.contains(x,y)||mode)return;
        auto z=dropZone({x,y});auto* t=track(owner(z.id));if(t&&!regular(t))return;
        int i=kind(z.id)=="slot"?sceneFor(suffix(z.id)):scene;
        for(auto path:files){
            File f(path);
            if(f.hasFileExtension("pvlserack;adg;adv;vst3")){
                if(t)select(t);
                bool main=owner(z.id)=="main"||kind(z.id)=="scene";
                a.dropSurfaceFiles({path},!t&&!main,0,main);
                continue;
            }
            if(!f.hasFileExtension("mid;midi;wav;aif;aiff;flac;mp3;ogg;m4a"))continue;
            if(!t){a.addTrack(f.hasFileExtension("mid;midi"));t=a.track();}
            if(importFile(t,i,f))++i;else a.setStatus("No se pudo importar "+f.getFileName());
        }
        repaint();
    }
    bool isInterestedInDragSource(const SourceDetails&)override{return live&&!mode;}
    void itemDropped(const SourceDetails& d)override{
        auto pos=d.localPosition;if(!grid.contains(pos)||mode)return;auto z=dropZone(pos);
        if(d.description.toString()=="library:RIGHT"&&a.rightLibrary){filesDropped(a.rightLibrary->selectedFiles(),pos.x,pos.y);return;}
        if(auto* obj=d.description.getDynamicObject())if(obj->getProperty("type").toString().startsWith("file:")){
            filesDropped({obj->getProperty("file").toString()},pos.x,pos.y);return;
        }
        auto* t=track(owner(z.id));if(t)select(t);
        bool main=owner(z.id)=="main"||kind(z.id)=="scene";
        a.handleDrop(d.description,!main&&!t,0,main);
    }
