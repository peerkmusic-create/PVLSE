    Colour mapColour()const{return mode==1?Colour(0xffffb05b):Colour(0xff84acff);}
    int rows=8,cols=4,retCols=2;
    static String position(double beat,bool duration=false){
        int n=jmax(0,roundToInt(beat*4));int b=duration?0:1;
        return String(n/16+b)+" . "+String(n/4%4+b)+" . "+String(n%4+b);
    }
    void fill(Graphics& g,Rect r,Colour c){g.setColour(c);g.fillRect(r);}
    void txt(Graphics& g,Rect r,String s,Colour c,float size=11.f,bool left=false){
        g.setColour(c);g.setFont(Font(size,Font::bold));g.drawText(s,r.reduced(3,0),left?Justification::centredLeft:Justification::centred,true);
    }
    void zone(Rect r,String id,String name,bool bind=true){zones.push_back({r,id,name,bind});}
    void box(Graphics& g,Rect r,String s,String id,String name,bool on=false,bool bind=true,Colour lit=palette::accent){
        using namespace palette;
        fill(g,r,on?lit:r.contains(hover)?line:panelColour());
        if(s=="play"||s=="stop"||s=="rec"){
            float x=r.getCentreX(),y=r.getCentreY();g.setColour(on?ink:text);
            if(s=="play"){Path p;p.addTriangle(x-5,y-7,x+7,y,x-5,y+7);g.fillPath(p);}
            if(s=="stop")g.fillRect(x-5,y-5,11.f,11.f);
            if(s=="rec")g.fillEllipse(x-6,y-6,12.f,12.f);
        }else txt(g,r,s,on?ink:text);
        if(id.isNotEmpty())zone(r,id,name,bind);
    }
    Colour panelColour()const{return Colour(0xff48336b);}
    void header(Graphics& g){
        using namespace palette;
        int w=getWidth();fill(g,{0,0,w,61},bg);
        int x=5;
        auto menu=[&](String s,String id,int width){Rect r{x,1,width,20};if(r.contains(hover))fill(g,r,line);txt(g,r,s,text,12,true);zone(r,id,s,false);x+=width;};
        menu("Archivo","file",56);menu(String::fromUTF8("Edición"),"edit",55);menu("Crear","create",46);
        if(w>=1010)menu(String::fromUTF8("Reproducción"),"transport",94);
        menu("Ver","see",35);if(w>=1130)menu("Navegar","nav",63);menu("Opciones","options",67);if(w>=1050)menu("Ayuda","help",53);
        
        box(g,{w-141,1,66,20},"F Loops","flo","F Loops",false,false);
        box(g,{w-70,1,65,20},tools?"Cerrar":"Panel +","tools","Panel de herramientas",tools,false);
        x=6;int y=28;
        auto button=[&](int width,String s,String id,String name,bool on=false,bool bind=true,Colour hi=accent){
            box(g,{x,y,width,23},s,id,name,on,bind,hi);x+=width+3;
        };
        auto& tr=transport();auto loop=tr.getLoopRange();
        bool overridden=false;for(auto* t:a.tracksList())overridden|=bool(t->playSlotClips.get());
        button(25,"II","browser","Biblioteca",a.showBrowser,false);
        if(w>980)button(31,"Tap","tap","Tap tempo");
        button(56,String(a.bpm(),2),"tempo","Tempo");
        if(w>960)button(35,"4 / 4","grid","Rejilla",false,false);
        button(34,"Click","click",String::fromUTF8("Metrónomo"),ed().clickTrackEnabled);
        auto q=ed().getLaunchQuantisation().type.get();
        button(53,q==Q::bar?"1 Bar":te::getName(q),"quant",String::fromUTF8("Cuantización de lanzamiento"),false,false);
        if(w>=1250){
            button(24,"#","scaleOnly","Resaltar escala",a.piano.setting("pvlseScaleOnly"),false);
            button(33,MidiMessage::getMidiNoteName(60+a.piano.scaleKey(),true,false,3),"keyroot",String::fromUTF8("Tónica"),false,false);
            button(84,String::fromUTF8(music_tables::scales[a.piano.scaleType()].name),"scale","Escala del clip",false,false);
        }
        x=jmax(x+6,w/2-(w<1050?145:218));if(w>1070)button(25,">","follow",String::fromUTF8("Seguir reproducción"),a.follow);
        button(81,position(a.beats(tr.getPosition())),"position",String::fromUTF8("Posición"));
        button(25,"play","play","Reproducir",tr.isPlaying());
        button(24,"stop","stop","Detener");
        button(24,"rec","record","Grabar",tr.isRecording(),true,Colour(0xffff5b63));
        if(w>995)button(23,"+","overdub","Sobregrabar MIDI",bool(ed().state.getProperty("pvlseOverdub",true)));
        button(31,"<|","back","Volver a Arrangement",overridden,true,orange);
        button(42,"REC L","capture","Grabar Live en Arrangement",capture,true,Colour(0xffff616a));
        if(w>=1300)button(74,position(a.beats(loop.getStart())),"start","Inicio del bucle");
        button(36,"Loop","loop","Bucle",tr.looping);
        if(w>=1300)button(73,position(a.beats(loop.getEnd())-a.beats(loop.getStart()),true),"length","Longitud del bucle");
        x=w-(w>=1210?344:w>950?243:176);
        if(w>950){button(29,"B","draw","Dibujar",a.draw);button(29,"M","keys","Teclado de ordenador",a.computerMidi);}
        button(37,"KEY","keymap","Asignar teclas   Ctrl+K",mode==1,false,Colour(0xffffb05b));
        button(40,"MIDI","midimap","Asignar MIDI   Ctrl+M",mode==2,false,Colour(0xff84acff));
        if(w>=1210){button(59,String(a.engine.getDeviceManager().getSampleRate()/1000.,1)+" kHz","audio","Audio",false,false);
            button(41,String(roundToInt(a.engine.getDeviceManager().getCpuUsage()*100))+" %","cpu","CPU",false,false);}
        button(41,"LIVE","live","Vista Live   Tab",live,false);
        button(41,"ARR","arr","Arrangement   Tab",!live,false);
    }
    void meters(Graphics& g,Track* t,Rect r){
        using namespace palette;
        int x=r.getX(),y=r.getY(),w=r.getWidth(),h=r.getHeight();if(h<35)return;
        auto id=tid(t);auto* vol=t?t->getVolumePlugin():ed().getMasterVolumePlugin().get();if(!vol)return;
        auto found=a.meters.find(id);auto* m=t?(found!=a.meters.end()?found->second.get():nullptr):&a.masterMeter;
        auto name=t?t->getName():String("Main");
        int sw=w/2-3,mx=x+sw+7;Rect rail{mx,y+5,12,h-10};
        auto at=[&](float db){return rail.getBottom()-roundToInt(mixfader::position(db)*rail.getHeight());};
        fill(g,rail,ink);
        if(m)for(int k=0;k<2;k++){
            int px=mx+k*6;fill(g,{px,at(m->peak[k].level),5,rail.getBottom()-at(m->peak[k].level)},main.darker(.48f));
            fill(g,{px,at(m->rmsDb[k]),5,rail.getBottom()-at(m->rmsDb[k])},main);
            if(m->peak[k].held>-65)fill(g,{px,at(m->peak[k].held),5,1},m->peak[k].held>=0?orange:text);
        }
        int last=-200;for(int db:{6,0,-6,-12,-18,-24,-36,-48,-60}){
            int d=at(db);if(d-last<10)continue;last=d;
            fill(g,{mx+13,d,3,1},dim);txt(g,{mx+16,d-6,jmax(18,w-sw-21),12},String(std::abs(db)),dim,9,true);
        }
        int v=at(vol->getVolumeDb());Path arrow;arrow.addTriangle(mx-10,v-5,mx,v,mx-10,v+5);g.setColour(text);g.fillPath(arrow);
        zone({mx-11,rail.getY(),w-sw+2,rail.getHeight()},"gain|"+id,name+" / Volumen");
        auto small=[&](int dy,String s,Colour color){fill(g,{x+4,dy,sw-9,15},ink);txt(g,{x+3,dy,sw-7,15},s,color,10);};
        float pk=m?jmax(m->peak[0].held,m->peak[1].held):-100;
        if(h>=125)small(y+4,pk<-90?String::fromUTF8("−∞"):String(pk,1),pk>0?orange:text);
        int dbY=y+(h>=125?22:4);
        small(dbY,vol->getVolumeDb()<=-99?"-inf":String(vol->getVolumeDb(),1),text);zone({x+3,dbY,sw-8,16},"gain|"+id,name+" / Volumen");
        int by=r.getBottom()-5,px=x+sw/2;
        if(t){
            if(!ret(t)){by-=16;box(g,{px-12,by,24,15},String::fromUTF8("●"),"arm|"+id,name+" / Armar",bool(t->state["pvlseArmed"]),true,Colour(0xffff5969));}
            by-=17;box(g,{px-12,by,24,15},"S","solo|"+id,name+" / Solo",t->isSolo(false),true,blue);
            by-=22;box(g,{px-12,by,24,20},ret(t)?channelui::letter(int(t->state["pvlseReturn"])):String(a.tracksList().indexOf(t)+1),"active|"+id,name+" / Activar",!t->isMuted(false));
        }
        if(by>=dbY+43){channelui::knob(g,{float(px),float(by-15)},11,.5f+vol->getPan()*.5f,text);
            zone({x+2,by-29,sw-4,28},"pan|"+id,name+" / Pan");}
    }
    void matrix(Graphics& g){
        using namespace palette;
        Graphics::ScopedSaveState save(g);g.reduceClipRegion(grid);fill(g,grid,palette::panel);
        Array<Track*> tracks,returns;for(auto* t:a.tracksList())(ret(t)?returns:tracks).add(t);
        int width=grid.getWidth(),top=grid.getY(),h=grid.getHeight(),bottom=grid.getBottom();
        int cw=jlimit(88,116,width/jmax(4,jmin(13,tracks.size()+returns.size()+1)));
        int cap=jmax(2,width/cw);retCols=jmin(returns.size(),jmin(3,jmax(0,cap-3)));cols=jmax(1,cap-retCols-1);
        col=jlimit(0,jmax(0,tracks.size()-cols),col);retPage=jlimit(0,jmax(0,returns.size()-retCols),retPage);
        const int right=grid.getRight()-cw*(retCols+1);
        int io=h>=480&&a.showIO?96:0,sends=h>=359&&a.showSends?52:0;
        minFader=104;
        maxFader=jmax(minFader,h-io-sends-98);
        shownFader=jlimit(minFader,maxFader,mixerPixels<0?int((h-io-sends)*.52):mixerPixels);
        int mh=shownFader,stopY=bottom-mh-io-sends-25;
        splitAt=stopY-5;
        int rh=h>=565?20:18,sy=top+21;
        rows=jmax(1,(stopY-sy-26)/rh);row=jlimit(0,jmax(0,total()-rows),row);scene=jlimit(0,jmax(0,total()-1),scene);
        int air=grid.getX()+jmin(cols,tracks.size())*cw;
        if(right-air>120){
            txt(g,{air+3,sy+43,right-air-6,21},String::fromUTF8("Suelta archivos y dispositivos aquí"),dim,11);
            zone({air,sy,right-air,bottom-sy},"empty","Crear pista",false);
        }
        auto scenes=list().getScenes();
        auto strip=[&](Track* t,int x){
            String id=tid(t),name=t?t->getName():String("Main");
            bool isReturn=ret(t),master=!t,chosen=t?t==a.track():a.masterSelected;
            Colour colour=t?t->getColour():orange;if(colour.isTransparent())colour=blue;
            Rect full{x,top,cw-2,h};fill(g,full,chosen?selectedLane:palette::panel);
            Rect head{x,top,cw-2,19};fill(g,head,colour);txt(g,head,(isReturn?channelui::letter(int(t->state["pvlseReturn"]))+" ":"")+name,ink,11,true);
            zone(head,"select|"+id,"Seleccionar "+name);
            auto slots=t?t->getClipSlotList().getClipSlots():Array<Slot*>();
            int y=sy;
            for(int i=row;i<jmin(total(),row+rows);i++,y+=rh){
                Rect r{x,y,cw-2,rh-1};auto* s=slots[i];auto* c=s?s->getClip():nullptr;
                auto key=scenes[i]->state["liveUID"].toString();
                fill(g,r,i==scene?Colour(0xff5d4b8a):r.contains(hover)?line:chosen?selectedLane:palette::panel);
                fill(g,{x,y+rh-1,cw-2,1},Colour(0xff211336));
                if(master){
                    auto sc=scenes[i]->colour.get();if(!sc.isTransparent())fill(g,r,sc);
                    auto sn=scenes[i]->name.get();if(sn.isEmpty())sn=String(i+1);
                    txt(g,r.withTrimmedLeft(16),sn,text,11);zone(r,"scene||"+key,"Escena "+sn);
                }else if(!regular(t)||!s)continue;
                bool running=false,queued=false;
                if(c){
                    auto cc=c->getColour();if(cc.isTransparent()||cc.getBrightness()<.6f)cc=colour;
                    fill(g,r,cc);txt(g,r.withTrimmedLeft(17),c->getName(),ink,11,true);
                    if(auto lh=c->getLaunchHandle()){running=lh->getPlayingStatus()==LH::PlayState::playing;queued=lh->getQueuedStatus().has_value();}
                    fill(g,r.withWidth(17),ink);
                }
                if(c||master){
                    Path p;float py=r.getCentreY();p.addTriangle(x+5,py-5,x+5,py+5,x+13,py);
                    g.setColour(queued?orange:running?accent:master?ink:text);g.fillPath(p);
                    if(running&&c){
                        double len=c->getPosition().getLength().inSeconds()*a.bpm()/60.;
                        double b=a.beats(transport().getPosition())-phases[c->itemID.toString()];
                        float phase=float(std::fmod(jmax(0.,b),jmax(.001,len))/jmax(.001,len));
                        fill(g,{x+17,r.getBottom()-2,roundToInt((r.getWidth()-17)*phase),2},ink);
                    }
                }else if(s&&bool(t->state["pvlseArmed"])){
                    bool rec=recording(s);
                    if(rec){fill(g,r,Colour(0xffcd345b));txt(g,r,"REC",text);}
                    g.setColour(rec?text:Colour(0xffff567b));g.fillEllipse(float(x+5),float(r.getCentreY()-4),9.f,9.f);
                }else if(!bool(s->state["noStop"]))fill(g,{x+5,r.getCentreY()-4,8,8},ink);
                if(!master){
                    zone(r,"slot|"+id+"|"+key,name+" / "+String(i+1));
                    if(trackID==id&&scene==i){g.setColour(text);g.drawRect(r,1);}
                }
            }
            if(master&&y+19<splitAt)box(g,{x,y+2,cw-2,17},"+ Escena","addscene",String::fromUTF8("Añadir escena"),false,false);
            if(master)box(g,{x,stopY,cw-2,20},String::fromUTF8("■  Stop clips"),"all","Detener clips");
            if(regular(t)){
                box(g,{x,stopY,23,20},"stop","halt|"+id,name+" / Detener clip");
                box(g,{x+25,stopY,cw-27,20},t->playSlotClips.get()?"<  ARR":"ARR","return|"+id,name+" / Volver a Arrangement",t->playSlotClips.get(),true,orange);
            }
            y=stopY+22;
            if(io){
                auto field=[&](String s,String act,int off){Rect r{x+4,y+off,cw-10,16};fill(g,r,ink);txt(g,r,s+"   v",text,10,true);zone(r,act+"|"+id,s,false);};
                if(regular(t)){
                    auto* d=input(t);txt(g,{x+2,y,cw-5,15},bool(t->state["pvlseMidi"])?"MIDI From":"Audio From",text,10,true);
                    field(d?d->getName():"Entrada", "input",16);
                    txt(g,{x+2,y+32,cw-5,14},"Monitor",dim,10,true);
                    int n=(cw-9)/3;
                    for(int j=0;j<3;j++)box(g,{x+3+j*(n+1),y+46,n,15},StringArray{"In","Auto","Off"}[j],"monitor|"+id+"|"+String(j),name+" / Monitor",d&&int(d->getMonitorMode())==2-j,false,blue);
                }
                txt(g,{x+2,y+62,cw-5,15},master?"Main Out":"Audio To",text,10,true);
                auto* out=t?t->getOutput().getDestinationTrack():nullptr;
                field(master?"Audio":out?out->getName():String("Main"),master?"audio":"output",77);y+=io;
            }
            if(sends){
                fill(g,{x,y+1,cw-2,1},bg);
                if(t&&!isReturn){
                    int j=0;for(int k=retPage;k<jmin(returns.size(),retPage+2);++k,++j){
                        int bus=returns[k]->state["pvlseReturn"];String act="send|"+id+"|"+String(bus);
                        int px=x+cw/2-19+j*34,py=y+20+j*10;channelui::knob(g,{float(px),float(py)},11,normal(act),accent);
                        txt(g,{px-10,py+10,20,11},channelui::letter(bus),text,9);zone({px-14,py-14,28,34},act,name+String::fromUTF8(" / Envío ")+channelui::letter(bus));
                    }
                }
                if(master){box(g,{x+3,y+6,cw-8,17},"+ Retorno","newreturn","Crear retorno",false,false);
                    if(returns.size()>2)box(g,{x+3,y+26,cw-8,17},"A ... M","retpage","Cambiar retornos",false,false);}
                y+=sends;
            }
            fill(g,{x,y,cw-2,1},bg);meters(g,t,{x,y+1,cw-2,bottom-y-8});fill(g,{x,bottom-5,cw-2,5},colour);
            fill(g,{x+cw-2,top,2,h},Colour(0xff201231));
            fill(g,{x,top+19,1,h-25},Colour(0x485e4b85));
            fill(g,{x,stopY+20,cw-2,1},Colour(0xff201231));
        };
        for(int i=0;i<cols&&col+i<tracks.size();i++)strip(tracks[col+i],grid.getX()+i*cw);
        for(int i=0;i<retCols;i++)strip(returns[retPage+i],right+i*cw);
        strip(nullptr,grid.getRight()-cw);
        // The rim above the faders is a second handle for the same split.
        const int rim=stopY+22+io+sends;
        if(io||sends)for(auto span:{Rect(grid.getX(),rim-3,jmin(cols,tracks.size())*cw,7),Rect(right,rim-3,(retCols+1)*cw,7)}){
            fill(g,{span.getX(),rim,span.getWidth(),1},span.contains(hover)?accent:Colour(0xff211336));
            zone(span,"mixsplit","Altura de los faders",false);
        }
        Rect split{grid.getX(),splitAt-4,width,9};
        bool hot=split.contains(hover)||drag.id=="mixsplit";
        fill(g,{grid.getX(),splitAt,width,2},hot?accent:Colour(0xff251539));
        for(int x:{grid.getX()+cw/2,grid.getRight()-cw/2,grid.getCentreX()})
            fill(g,{x-17,splitAt-1,34,3},hot?accent:Colour(0xff9486b2));
        zone(split,"mixsplit","Altura del mezclador   /   Doble clic para restablecer",false);
    }
    void mapPanel(Graphics& g){
        using namespace palette;
        auto hi=mapColour();
        for(auto& z:zones)if(z.bind){
            auto b=binding(z.id);auto r=z.r;
            fill(g,r,hi.withAlpha(z.id==target?.66f:.23f));g.setColour(z.id==target?text:hi);g.drawRect(r);
            if(b.isValid()&&r.getHeight()<=26){fill(g,r,hi);txt(g,r,b["key"].toString(),ink,10);}
        }
        Graphics::ScopedSaveState save(g);g.reduceClipRegion(panel);fill(g,panel,bg);
        int y=panel.getY(),w=panel.getWidth()-6;
        fill(g,{2,y,w,24},hi);txt(g,{5,y,w-6,24},mode==1?"KEY   /   Asignaciones de teclado":"MIDI   /   Asignaciones de controlador",ink,12,true);
        y+=28;txt(g,{6,y,w-8,20},target.isEmpty()?"Selecciona un control iluminado":targetName,hi,12,true);y+=21;
        txt(g,{6,y,w-8,21},target.isEmpty()?String::fromUTF8("Esc para salir    ·    Supr para borrar"):mode==1?String::fromUTF8("Pulsa la tecla o combinación"):"Mueve un CC o pulsa un pad",text,11,true);y+=26;
        box(g,{6,y,w-6,23},String::fromUTF8("+ Parámetro de dispositivo"),"parameter",String::fromUTF8("Elegir parámetro"),false,false);y+=29;
        txt(g,{6,y,70,19},mode==1?"Tecla":"MIDI / Ch",dim,10,true);txt(g,{79,y,w-176,19},"Destino",dim,10,true);
        txt(g,{w-99,y,82,19},String::fromUTF8("Mín.        Máx."),dim,10);y+=20;
        int n=0;
        for(auto b:maps)if(int(b["mode"])==mode){
            if(n++<scroll)continue;
            String id=b["dest"].toString();Rect r{5,y,w-5,24};
            fill(g,r,target==id?selectedLane:palette::panel);txt(g,r.withWidth(76),b["key"].toString(),hi,10,true);
            txt(g,{78,y,w-180,24},b["name"].toString(),text,10,true);zone(r,"pick|"+id,b["name"],false);
            if(continuous(id))for(int j=0;j<2;j++){
                String key=j?"max":"min";Rect range{w-98+j*38,y+2,37,20};fill(g,range,ink);txt(g,range,String(roundToInt(double(b[key])*100))+"%",text,10);
                zone(range,key+"|"+id,"Arrastra para ajustar el rango",false);
            }
            box(g,{w-21,y+2,20,20},"x","remove|"+id,String::fromUTF8("Borrar asignación"),false,false);y+=26;
        }
    }
    void paint(Graphics& g)override{
        zones.clear();if(!a.edit)return;
        header(g);if(live)matrix(g);if(mode)mapPanel(g);
    }
    Zone find(Point<int> pos)const{
        for(auto i=zones.rbegin();i!=zones.rend();++i)if(i->r.contains(pos))return *i;return {};
    }
