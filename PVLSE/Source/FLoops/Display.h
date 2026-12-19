    // All geometry and input hit areas come from the same clipped panel rectangles.
    void area(Rect r,String action,String who={},int index=0){
        if(painting>=0)r=r.getIntersection(frame(painting));
        if(!r.isEmpty())hits.push_back({r,action,who,index,painting});
    }
    Hit find(Point<int> p)const{
        for(auto it=hits.rbegin();it!=hits.rend();++it)if(it->r.contains(p))return *it;
        return {};
    }
    void flat(Graphics& g,Rect r,Colour c){g.setColour(c);g.fillRect(r);}
    void txt(Graphics& g,Rect r,const String& v,Colour c,float size=12,bool bold=false,int align=Justification::centred){
        if(r.getWidth()<=2||r.getHeight()<2)return;
        g.setColour(c);g.setFont(Font(size,bold?Font::bold:Font::plain));
        g.drawFittedText(v,r,Justification(align),1,.8f);
    }
    void led(Graphics& g,Rect r,Colour c){
        auto f=r.toFloat();g.setColour(shadow.darker());g.fillEllipse(f);
        g.setColour(c);g.fillEllipse(f.reduced(1.6f));g.setColour(c.brighter(.65f));g.fillEllipse(f.reduced(f.getWidth()*.33f).translated(0,-1));
    }
    void bevel(Graphics& g,Rect r,Colour c,float radius=2.2f){
        if(r.isEmpty())return;
        auto f=r.toFloat();g.setColour(ink.withAlpha(.82f));g.fillRoundedRectangle(f,radius);
        g.setGradientFill(ColourGradient(c.brighter(.115f),0,f.getY(),c.darker(.14f),0,f.getBottom(),false));
        g.fillRoundedRectangle(f.reduced(1),radius);
        g.setColour(Colours::white.withAlpha(.135f));g.drawHorizontalLine(r.getY()+1,float(r.getX()+2),float(r.getRight()-2));
    }
    void btn(Graphics& g,Rect r,String v,String action,bool on=false,String who={},int n=0,Colour accent=Colour(0xffb3ee59)){
        if(r.isEmpty())return;
        bool over=r.contains(hover);
        bevel(g,r,on?accent:(over?line:base),3);
        txt(g,r.reduced(2,0),v,on?ink:text,11.8f,true);
        area(r,action,who,n);
    }
    void knob(Graphics& g,Rect r,float phase){
        auto f=r.toFloat();auto centre=f.getCentre();float radius=f.getWidth()*.5f;
        g.setColour(ink);g.fillEllipse(f);
        g.setGradientFill(ColourGradient(face,centre.x,f.getY(),shadow,centre.x,f.getBottom(),false));
        g.fillEllipse(f.reduced(1.1f));
        float angle=(phase-.5f)*4.65f;
        g.setColour(text);g.drawLine(centre.x,centre.y,centre.x+std::sin(angle)*(radius-2),centre.y-std::cos(angle)*(radius-2),1.2f);
    }
    void meter(Graphics& g,Rect r,Track* t){
        auto it=a.meters.find(id(t));auto* m=t?(it!=a.meters.end()?it->second.get():nullptr):&a.masterMeter;
        flat(g,r,ink);
        for(int ch=0;ch<2;ch++){
            auto db=m?(ch?m->right:m->left):-144.f;
            int w=(r.getWidth()-2)/2,ht=roundToInt(jlimit(0.f,1.f,(db+60.f)/66.f)*(r.getHeight()-2));
            Rect bar{r.getX()+1+ch*w,r.getBottom()-1-ht,jmax(1,w-1),ht};
            flat(g,bar,lime);flat(g,bar.getIntersection(r.withHeight(r.getHeight()/5)),gold);flat(g,bar.getIntersection(r.withHeight(r.getHeight()/12)),salmon);
        }
    }
    static String clock(double time){
        int n=jmax(0,int(time*100));return String(n/6000)+":"+String((n/100)%60).paddedLeft('0',2)+":"+String(n%100).paddedLeft('0',2);
    }
    void toolbar(Graphics& g,Rect r,int i){
        int w=r.getWidth(),y=r.getY(),ht=r.getHeight();
        const int cy=r.getCentreY();
        auto pad=[&](int n,int size){int l=n*w/size,h=(n+1)*w/size;return Rect{r.getX()+l,y+2,h-l-1,ht-4};};
        if(i==Menu){
            StringArray names=w>310?StringArray{"FILE","EDIT","ADD","PATTERNS","VIEW","OPTIONS","TOOLS","ML"}:StringArray{"FILE","EDIT","ADD","PAT","VIEW","OPT","TOOLS","ML"};
            float units=0;for(auto& s:names)units+=s.length()+1.3f;float x=r.getX();
            for(int n=0;n<names.size();n++){
                float len=w*(names[n].length()+1.3f)/units;
                Rect b{int(x),y,int(len),ht};if(b.contains(hover))flat(g,b,base);
                if(n==7)flat(g,b.reduced(0,6),Colour(0xffffb95b));txt(g,b,names[n],n==7?Colour(0xff171c20):text,w<285?10.3f:12,true);area(b,"menu",{},n);x+=len;
            }
        }else if(i==Transport){
            Rect m=pad(0,4);btn(g,m.withHeight(m.getHeight()/2),"PAT","pat",patMode);
            btn(g,m.withTrimmedTop(m.getHeight()/2),"SONG","song",!patMode);
            bool playing=tr().isPlaying();auto b=pad(1,4);bevel(g,b,base);
            if(playing){flat(g,b.withSizeKeepingCentre(3,10).translated(-3,0),lime);flat(g,b.withSizeKeepingCentre(3,10).translated(3,0),lime);}
            else{Path p;float x=b.getCentreX();p.addTriangle(x-3,cy-6,x-3,cy+6,x+6,cy);g.setColour(lime);g.fillPath(p);}
            area(b,"play");bevel(g,pad(2,4),base);flat(g,pad(2,4).withSizeKeepingCentre(8,8),text);area(pad(2,4),"stop");
            led(g,pad(3,4).withSizeKeepingCentre(21,21),tr().isRecording()?Colour(0xffff3028):Colour(0xffb45050));area(pad(3,4),"record");
        }else if(i==Tempo){
            bevel(g,r.reduced(0,2),Colour(0xffc1cdd4),4);
            txt(g,r,String(a.bpm(),w>=75?3:1),ink,17,true);area(r,"tempo");
        }else if(i==Time){
            txt(g,r,clock(tr().getPosition().inSeconds()),text,jmin(27.f,w*.23f));area(r,"clock");
        }else if(i==Meters){
            flat(g,r.reduced(0,2),shadow);meter(g,r.removeFromRight(jmax(12,w/7)).reduced(1,3),nullptr);
            r.reduce(4,4);
            for(int k=0;k<r.getWidth();++k){
                int ht1=roundToInt(signal[size_t(k*107/jmax(1,r.getWidth()-1))]*(r.getHeight()*.45f));
                flat(g,{r.getX()+k,cy-ht1,1,1+ht1*2},text.withAlpha(.87f));
            }
            area(r,"master");
        }else if(i==Stats){
            auto dm=a.engine.getDeviceManager().getCpuUsage();
            flat(g,r.reduced(0,2),shadow);auto top=r.removeFromTop(ht/2);
            txt(g,top,"CPU  "+String(roundToInt(dm*100))+" %",text,11,true);
            txt(g,r,String(a.engine.getDeviceManager().getSampleRate()/1000.,1)+" kHz   "+String(a.engine.getDeviceManager().getBlockSize()),dull,10.5f);
            area(top,"audio");area(r,"audio");
        }else if(i==Views){
            auto label=r.removeFromLeft(w/4);txt(g,label,"PVLSE",text,17,true);
            int k=r.getWidth()/3;
            btn(g,r.removeFromLeft(k).reduced(1,2),"F Loops","viewMenu",true);
            btn(g,r.removeFromLeft(k).reduced(1,2),"Arrangement","arr");
            btn(g,r.reduced(1,2),"Live","live");
        }else if(i==Info){
            flat(g,r,shadow);txt(g,r.removeFromTop(ht/2).reduced(6,0),a.project.getFileNameWithoutExtension(),text,12,true,Justification::centredLeft);
            txt(g,r.reduced(6,0),hint.isNotEmpty()?hint:a.status,dull,11,false,Justification::centredLeft);
        }else if(i==Tools){
            int parts[]={BrowserPane,Rack,Playlist,PianoPane,Mixer,Graph};StringArray labels{"Browser","Rack","Playlist","Piano","Mixer","Graph"};
            for(int j=0;j<6;j++)btn(g,pad(j,8),labels[j],"module",panels[parts[j]].visible,{},parts[j],Colour(0xffa4bdc4));
            btn(g,pad(6,8),"Undo","undo");btn(g,pad(7,8),"Redo","redo");
        }else if(i==Pattern){
            for(auto s:{"prev","next"}){bool prev=String(s)=="prev";btn(g,r.removeFromLeft(jmin(25,w/7)).reduced(1,2),prev?"<":">",s);}
            btn(g,r.removeFromRight(jmin(34,w/6)).reduced(1,2),"+","newPat");
            btn(g,r.removeFromRight(jmin(44,w/5)).reduced(1,2),"Copy","clonePat");
            bevel(g,r.reduced(2),Colour(0xffbdcbd3));
            txt(g,r.reduced(6,0),patternName(),ink,14,true);area(r,"pattern");
        }else if(i==Snap){
            btn(g,pad(0,3),"Click","click",edit().clickTrackEnabled);
            btn(g,pad(1,3),"Loop","loop",tr().looping);btn(g,pad(2,3),"1/"+String(division()),"division");
        }else if(i==Length){
            btn(g,r.removeFromLeft(21).reduced(1,2),"-","shorter");
            btn(g,r.removeFromRight(21).reduced(1,2),"+","longer");
            btn(g,r.reduced(1,2),String(count())+" steps","length",true,{},0,Colour(0xffc9d6d5));
        }
    }
    void browser(Graphics& g,Rect r){
        flat(g,r,Colour(0xff1a2327));auto tabs=r.removeFromTop(26);
        StringArray labels{"ALL","PROJECT","INST","FX","SOUNDS"};
        for(int i=0;i<5;i++){
            int w=tabs.getWidth()/(5-i);Rect b=tabs.removeFromLeft(w).reduced(1);
            if(i==filter||b.contains(hover)){g.setColour(gold.darker(.4f));g.drawRoundedRectangle(b.toFloat(),4,1);}
            txt(g,b,labels[i],i==filter?gold:dull,10,true);area(b,"tab",{},i);
        }
        auto search=r.removeFromTop(25).reduced(4,2);
        btn(g,search.removeFromRight(22),"+","folder");
        btn(g,search.removeFromRight(32),"A/B","listen",listen);
        flat(g,search,Colour(0xff11191d));txt(g,search.reduced(7,0),query.isEmpty()?"Buscar   Ctrl+F":query,dull,11,false,Justification::centredLeft);area(search,"search");
        auto wave=r.removeFromBottom(jmin(82,r.getHeight()/4));
        int maxRows=r.getHeight()/22;
        firstFile=jlimit(0,jmax(0,int(files.size())-maxRows),firstFile);
        int k=firstFile;
        for(;k<int(files.size())&&r.getHeight()>=22;k++){
            auto e=files[k];Rect b=r.removeFromTop(22);auto name=b.reduced(7,0);
            Colour c=e.group?Colour(0xffb1d1b6):audio(e.file)?Colour(0xffb0c9d6):e.item.synth?Colour(0xffc2b9de):dull;
            if(heard!=File()&&e.file==heard)flat(g,b,Colour(0xff425b68));else if(b.contains(hover))flat(g,b,base);
            auto sym=name.removeFromLeft(22);auto x=sym.getX()+3,y=b.getCentreY();
            g.setColour(c);
            if(e.group){g.drawRect(x,y-4,13,9,1);g.fillRect(x,y-6,6,2);}
            else if(audio(e.file)){for(int a1=0;a1<11;++a1){int h1=1+(a1*3)%5;g.fillRect(x+a1,y-h1,1,2*h1);}}
            else{g.drawRect(x,y-4,14,9,1);for(int j=1;j<4;j++)g.fillRect(x+j*3,y-3,1,4);}
            txt(g,name,e.label,c,13,e.group,Justification::centredLeft);area(b,"file",{},k);
        }
        if(files.empty())txt(g,r,"Sin resultados",dull);
        flat(g,wave,shadow);auto title=wave.removeFromTop(20);
        txt(g,title.reduced(7,0),heard==File()?"Preview":heard.getFileName(),dull,11,false,Justification::centredLeft);
        if(heard!=File()){
            auto& data=waveform(heard);wave.reduce(6,3);
            if(!data.empty())for(int x=0;x<wave.getWidth();x++){
                int ht=roundToInt(data[size_t(x*data.size()/wave.getWidth())]*wave.getHeight()*.48f);
                flat(g,{wave.getX()+x,wave.getCentreY()-ht,1,ht*2+1},blue);
            }
            area(wave,"preview");
        }
    }
    void drawStep(Graphics& g,Rect r,int i,bool on,bool running){
        auto c=i/4%2?Colour(0xff71585a):Colour(0xff42494f);
        if(on)c=i/4%2?salmon:Colour(0xfff0d7b8);
        if(running)c=c.interpolatedWith(lime,on?.50f:.30f);
        bevel(g,r,c,2.4f);
        if(on)flat(g,r.reduced(3,0).withTrimmedTop(3).withHeight(2),Colours::white.withAlpha(.55f));
    }
    void rack(Graphics& g,Rect r){
        flat(g,r,Colour(0xff616a6f));auto controls=r.removeFromTop(24).reduced(4,1);
        btn(g,controls.removeFromLeft(24),"+","addChannel");
        btn(g,controls.removeFromRight(51),"Graph","module",panels[Graph].visible,{},Graph);
        btn(g,controls.removeFromRight(49),"Piano","module",panels[PianoPane].visible,{},PianoPane);
        auto swingBox=controls.removeFromRight(jmin(112,controls.getWidth()));
        knob(g,swingBox.removeFromRight(20).withSizeKeepingCentre(19,19),float(swing()));
        txt(g,swingBox,"Swing "+String(roundToInt(100*swing()))+" %",text,11);
        area(swingBox.withWidth(swingBox.getWidth()+20),"swing");
        btn(g,controls,"Fill 4","fill",false,selected,4);
        int laneW=jlimit(117,204,int(r.getWidth()*.386f)),h=30;
        auto strip=r.removeFromBottom(24);
        auto labels=r.removeFromTop(16).withTrimmedLeft(laneW);
        int cur=tr().isPlaying()?int(position()/step()):-1;
        int target=jmin(16,count());
        stepPixels=jlimit(13,36,(labels.getWidth()-4)/target);
        visibleSteps=jmin(count(),jmax(1,(labels.getWidth()-3)/stepPixels));
        firstStep=jlimit(0,jmax(0,count()-visibleSteps),firstStep);
        for(int i=0;i<visibleSteps;i++){
            auto b=labels.removeFromLeft(stepPixels);
            txt(g,b,String(firstStep+i+1),cur==i+firstStep?lime:dull,10,true);
        }
        auto tracks=rows();firstTrack=jlimit(0,jmax(0,tracks.size()-r.getHeight()/h),firstTrack);
        int k=firstTrack;
        for(;k<tracks.size()&&r.getHeight()>=h;k++){
            auto* t=tracks[k];auto key=id(t);auto row=r.removeFromTop(h);
            area(row,"rackrow",key);if(selected==key)flat(g,row,Colour(0xff536168));
            auto left=row.removeFromLeft(laneW);auto b=left.removeFromLeft(16);
            led(g,b.withSizeKeepingCentre(11,11),t->isMuted(false)?dark:lime);area(b,"mute",key);
            auto* vol=t->getVolumePlugin();
            if(vol){
                for(int j=0;j<2;j++){
                    auto q=left.removeFromLeft(18);knob(g,q.withSizeKeepingCentre(16,16),j==0?.5f+.5f*vol->getPan():float(mixfader::position(vol->getVolumeDb())));
                    area(q,j?"gain":"pan",key);
                }
            }
            if(laneW>145){auto q=left.removeFromLeft(30);btn(g,q.reduced(2,4),String(a.tracksList().indexOf(t)+1),"mixSelect",false,key);}
            auto highlight=left.removeFromRight(9);flat(g,highlight.reduced(2,4),selected==key?lime:ink);
            auto panel=left.reduced(1,2);bevel(g,panel,colour(t));
            txt(g,panel.reduced(4,0),t->getName(),text,11.8f,true);
            area(left,"channel",key);
            std::array<bool,364> on{};auto* c=clip(t);double dt=step();
            if(c)for(auto* n:c->getSequence().getNotes()){
                int v=indexOf(n,dt);if(isPositiveAndBelow(v,364))on[size_t(v)]=true;
            }
            for(int i=0;i<visibleSteps;i++){
                auto pad=row.removeFromLeft(stepPixels);int num=firstStep+i;
                drawStep(g,pad.reduced(1,5),num,on[size_t(num)],cur==num);area(pad,"pad",key,num);
            }
        }
        if(r.getHeight()>21){
            area(r,"rackspace");auto b=r.removeFromTop(26).reduced(8,1);
            txt(g,b,"+    Suelta un sonido o instrumento",Colour(0xffced7da),11.5f,false,Justification::centredLeft);
        }
        flat(g,strip,base);
        btn(g,strip.removeFromLeft(25).reduced(1),"<","rackPrev");
        btn(g,strip.removeFromRight(25).reduced(1),">","rackNext");
        btn(g,strip.removeFromLeft(jmin(78,strip.getWidth()/3)).reduced(1),String(count())+" steps","length");
        auto bar=strip.reduced(9,8);flat(g,bar,shadow);
        int thumb=jmin(bar.getWidth(),jmax(10,bar.getWidth()*visibleSteps/count()));
        flat(g,bar.withWidth(thumb).translated((bar.getWidth()-thumb)*firstStep/jmax(1,count()-visibleSteps),0),line.brighter(.25f));
        area(strip,"rackScroll");
    }
    te::Clip* findClip(String key)const{
        if(key.isEmpty())return nullptr;
        for(auto* t:a.tracksList())for(auto* c:t->getClips())if(c->itemID.toString()==key)return c;
        return nullptr;
    }
    void playlist(Graphics& g,Rect r){
        flat(g,r,dark);
        auto bar=r.removeFromTop(25).reduced(3,1);
        StringArray actions{"Draw","Paint","Mute","Cut","Select"};
        for(int i=0;i<actions.size();i++)btn(g,bar.removeFromLeft(jmin(46,r.getWidth()/8)).reduced(0,1),actions[i],"tool",tool==i,{},i,blue);
        btn(g,bar.removeFromRight(23),"+","zoomIn");btn(g,bar.removeFromRight(23),"-","zoomOut");
        btn(g,bar.removeFromRight(jmin(92,bar.getWidth())),a.arrangementGrid.label(a.pxBeat),"snap");
        btn(g,bar.removeFromRight(42),"Auto","automation",a.automation);
        btn(g,bar.removeFromRight(43),"Clip","clipDock",a.showDetail&&a.detailMidi);
        btn(g,bar.removeFromRight(36),"FX","fxDock",a.showDetail&&!a.detailMidi);
        if(bar.getWidth()>41)btn(g,bar.reduced(2,0),"+ Pattern","stamp");
        if(int n=pickerWidth(r.getWidth())){
            auto pick=r.removeFromLeft(n);
            flat(g,pick,shadow);auto title=pick.removeFromTop(22);
            txt(g,title,"PATTERNS",dull,10,true);auto pats=patterns();
            if(pats.isEmpty())pats.add(-1);
            for(auto idx:pats){
                if(pick.getHeight()<24)break;
                auto row=pick.removeFromTop(24).reduced(2,1);Colour c=idx>=0?scenes()[idx]->colour.get():lane(1);
                flat(g,row,c.withAlpha(idx==scene()?1.f:.55f));
                if(idx==scene())flat(g,row.withWidth(3),lime);
                txt(g,row.reduced(6,0),patternName(idx),text,11,true,Justification::centredLeft);
                area(row,"pickPattern",{},idx);
            }
            if(pick.getHeight()>=23)btn(g,pick.removeFromTop(23).reduced(2),"+","newPat");
        }
        area(r,"nativeTimeline");
        if(!trackColumn.isEmpty())paintTrackColumn(g);
    }
    File pendingWave;
    void mixer(Graphics& g,Rect r){
        auto all=a.tracksList();
        auto* current=channel(fxID);if(!current)fxID="main";
        auto fx=r.removeFromRight(jmin(232,r.getWidth()/4));
        flat(g,fx,face);auto title=fx.removeFromTop(22);
        flat(g,title,shadow);txt(g,title.reduced(5,0),current?current->getName():String("Master"),text,12,true,Justification::centredLeft);
        auto& list=current?current->pluginList:edit().getMasterPluginList();
        int slot=0;
        for(int i=0;i<list.size()&&fx.getHeight()>=44;i++){
            auto* p=list[i];if(dynamic_cast<te::VolumeAndPanPlugin*>(p)||dynamic_cast<te::LevelMeterPlugin*>(p)||dynamic_cast<te::AuxSendPlugin*>(p)||dynamic_cast<te::AuxReturnPlugin*>(p))continue;
            auto b=fx.removeFromTop(21).reduced(2,1);flat(g,b,base);
            auto light=b.removeFromRight(19);led(g,light.withSizeKeepingCentre(10,10),p->isEnabled()?lime:ink);area(light,"bypass",fxID,i);
            txt(g,b.reduced(4,0),p->getName(),text,11.5f,false,Justification::centredLeft);area(b,"plugin",fxID,i);slot++;
        }
        while(slot<10&&fx.getHeight()>=45){
            auto b=fx.removeFromTop(21).reduced(2,1);flat(g,b,base.withAlpha(.48f));
            txt(g,b.reduced(6,0),"Slot "+String(++slot),dull,11,false,Justification::centredLeft);area(b,"slot",fxID);
        }
        btn(g,fx.removeFromTop(21).reduced(2,0),"+ FX","slot",false,fxID);
        if(current&&fx.getHeight()>49){
            btn(g,fx.removeFromTop(22).reduced(2,0),"Sends","send",false,fxID);
            btn(g,fx.removeFromTop(22).reduced(2,0),"Output","route",false,fxID);
        }
        flat(g,r,dark);int cw=jlimit(37,54,r.getWidth()/jmax(10,jmin(17,all.size()+1)));
        auto strip=[&](Track* t,Rect b,int n){
            if(b.getHeight()<89)return;
            auto key=id(t);auto c=t?colour(t):line;
            area(b,"mixSelect",key);flat(g,b,dark.interpolatedWith(c,t?.22f:.11f));
            auto label=b.removeFromTop(18);flat(g,label,c);txt(g,label,n<0?"M":String(n+1),text,11.5f,true);
            if(fxID==key)flat(g,label.withHeight(2),lime);
            if(auto* v=t?t->getVolumePlugin():edit().getMasterVolumePlugin().get()){
                int headH=jlimit(28,92,b.getHeight()/3);
                auto head=b.removeFromTop(headH);auto levels=head.removeFromRight(jmax(10,cw/4));meter(g,levels.reduced(1,3),t);
                {Graphics::ScopedSaveState ss(g);auto ctr=head.getCentre().toFloat();
                g.addTransform(AffineTransform::rotation(-MathConstants<float>::halfPi,ctr.x,ctr.y));
                txt(g,head.withSizeKeepingCentre(headH-3,head.getWidth()),t?t->getName():String("Master"),text,11.4f,fxID==key);}
                if(b.getHeight()>=76){
                    auto buttons=b.removeFromTop(17);
                    if(t){
                        auto mute=buttons.removeFromLeft(15);led(g,mute.withSizeKeepingCentre(11,11),t->isMuted(false)?ink:lime);area(mute,"mute",key);
                        auto solo=buttons.removeFromLeft(14);txt(g,solo,"S",t->isSolo(false)?gold:dull,11,true);area(solo,"solo",key);
                        if(session().regular(t)){led(g,buttons.withSizeKeepingCentre(9,9),bool(t->state["pvlseArmed"])?salmon:shadow);area(buttons,"arm",key);}
                    }else{led(g,buttons.withSizeKeepingCentre(10,10),lime);area(buttons,"master");}
                    auto pan=b.removeFromTop(25);knob(g,pan.withSizeKeepingCentre(21,21),.5f+.5f*v->getPan());area(pan,"pan",key);
                }
                auto gain=b.removeFromBottom(18);auto db=v->getVolumeDb();
                txt(g,gain,db<=-96?"-inf":String(db,1),fxID==key?lime:dull,10,true);area(gain,"gain",key);
                auto f=b.reduced(3,5);if(f.getHeight()>6){
                    for(int i=0;i<=10;i++)flat(g,{f.getX()+1,f.getY()+i*(f.getHeight()-1)/10,i%5?4:8,1},line);
                    flat(g,f.withSizeKeepingCentre(3,f.getHeight()),ink);
                    int y=f.getBottom()-roundToInt(mixfader::position(db)*f.getHeight());
                    Rect handle{f.getCentreX()-8,y-9,16,19};
                    bevel(g,handle,fxID==key?lime:Colour(0xffa3a6b0));
                    flat(g,handle.reduced(2,0).withSizeKeepingCentre(12,2),shadow);area(f,"fader",key);
                }
            }
        };
        if(r.getWidth()>145)meter(g,r.removeFromLeft(26).reduced(4,20),nullptr);
        strip(nullptr,r.removeFromLeft(cw).reduced(1,0),-1);
        firstMix=jlimit(0,jmax(0,all.size()-r.getWidth()/cw),firstMix);
        for(int j=firstMix;j<all.size()&&r.getWidth()>=cw;j++)strip(all[j],r.removeFromLeft(cw).reduced(1,0),j);
        if(r.getWidth()>20)btn(g,r.removeFromLeft(23).withSizeKeepingCentre(20,21),"+","addChannel");
    }
    void graph(Graphics& g,Rect r){
        auto line1=r.removeFromTop(24);StringArray labels{"Velocity","Pan","Pitch","Shift","Gate"};
        for(int i=0;i<5;i++)btn(g,line1.removeFromLeft(line1.getWidth()/(5-i)).reduced(1),labels[i],"graphType",graphType==i,{},i);
        flat(g,r,shadow);
        auto* t=channel(selected);if(!t)return;
        int n=jmin(visibleSteps,count()-firstStep);if(n<1)return;
        for(int i=0;i<n;++i){
            auto cell=r.removeFromLeft(r.getWidth()/(n-i));int s=firstStep+i;
            auto lab=cell.removeFromBottom(16);txt(g,lab,String(s+1),dull,10);
            flat(g,cell.reduced(1,0),s/4%2?base:dark);cell.reduce(1,7);area(cell,"bar",selected,s);
            auto* note=noteAt(t,s);if(!note)continue;
            double v=graphType==0?note->getVelocity()/127.:graphType==1?(64+int(note->state["flPan"]))/128.:
                graphType==2?.5+(note->getNoteNumber()-root(t))/48.:graphType==3?double(note->state["flOffset"])/.95:note->getLengthBeats().inBeats()/(step()*4);
            int y=cell.getBottom()-roundToInt(jlimit(0.,1.,v)*cell.getHeight());
            int ref=graphType==1||graphType==2?cell.getCentreY():cell.getBottom();
            flat(g,{cell.getCentreX()-1,jmin(y,ref),2,std::abs(ref-y)},lime);
            flat(g,{cell.getCentreX()-4,y-3,8,6},lime);
        }
    }
    int pianoW=24,pianoH=15;Rect pianoRect;
    void piano(Graphics& g,Rect r){
        auto* t=channel(selected);if(!t){txt(g,r,"Elige un canal",dull);return;}
        int n=jmin(visibleSteps,count()-firstStep);if(n<1)return;
        auto top=r.removeFromTop(19).withTrimmedLeft(48);
        pianoRect=r.withTrimmedLeft(48);pianoW=jmax(1,pianoRect.getWidth()/n);
        for(int i=0;i<n;i++)txt(g,top.removeFromLeft(pianoW),String(firstStep+i+1),dull,11);
        for(int p=pitchTop;p>=0&&r.getHeight()>=pianoH;--p){
            auto band=r.removeFromTop(pianoH);bool black=MidiMessage::isMidiNoteBlack(p);
            auto lab=band.removeFromLeft(48);flat(g,lab.reduced(0,1),black?ink:Colour(0xffd0dbd9));
            txt(g,lab,MidiMessage::getMidiNoteName(p,true,true,3),black?text:ink,10,true);area(lab,"pianoKey",selected,p);
            for(int i=0;i<n;i++){
                auto cell=band.removeFromLeft(pianoW);
                auto c=(i+firstStep)/4%2?base:face;
                flat(g,cell.reduced(1,1),black?c.darker(.3f):c);area(cell,"note",selected,p*400+i+firstStep);
            }
        }
        if(auto* m=clip(t)){
            Graphics::ScopedSaveState ss(g);g.reduceClipRegion(pianoRect);
            double dt=step();
            for(auto* note:m->getSequence().getNotes()){
                int x=pianoRect.getX()+roundToInt((note->getStartBeat().inBeats()/dt-firstStep)*pianoW);
                int y=pianoRect.getY()+(pitchTop-note->getNoteNumber())*pianoH;
                int w=jmax(4,roundToInt(note->getLengthBeats().inBeats()/dt*pianoW));
                Rect b{x,y,w,pianoH-1};bevel(g,b,Colour(0xff9edb9f));int val=note->getNoteNumber()*400+indexOf(note,dt);
                area(b.getIntersection(pianoRect),"note",selected,val);
                area(b.withTrimmedLeft(jmax(0,w-5)).getIntersection(pianoRect),"gate",selected,val);
            }
            if(tr().isPlaying())flat(g,{pianoRect.getX()+roundToInt((position()/dt-firstStep)*pianoW),pianoRect.getY(),1,pianoRect.getHeight()},lime);
        }
    }
    void paint(Graphics& g)override{
        hits.clear();if(!a.edit)return;
        clipOverlay(g);g.fillAll(Colour(0xff363e43));
        for(int p:order){
            auto& m=panels[p];if(!m.visible)continue;
            painting=p;auto r=frame(p);Graphics::ScopedSaveState clipped(g);g.reduceClipRegion(r);
            area(r,"surface");flat(g,r,shadow);r.reduce(1,1);
            if(p<BrowserPane){
                flat(g,r,p==Time?base:face);
                auto grip=r.removeFromLeft(8);
                for(int y=grip.getCentreY()-8;y<=grip.getCentreY()+8;y+=4)flat(g,{grip.getX()+2,y,3,2},dull.withAlpha(.58f));
                area(grip,"move");toolbar(g,r.reduced(2,1),p);
            }else{
                flat(g,r,base);auto head=r.removeFromTop(25);
                flat(g,head,Colour(0xff3f484e));flat(g,head.withHeight(1),line);
                auto close=head.removeFromRight(21);auto enlarge=head.removeFromRight(20);
                txt(g,close,"x",close.contains(hover)?salmon:dull,14);area(close,"close");
                g.setColour(dull);g.drawRect(enlarge.withSizeKeepingCentre(10,9));area(enlarge,"max");
                auto handle=head.removeFromLeft(19);
                for(int q=0;q<3;q++)flat(g,{handle.getX()+5,handle.getCentreY()+q*3-3,8,1},dull);
                area(handle,"move");area(head,"move");
                String name=StringArray{"Browser","Channel rack","Playlist   /   Arrangement","Mixer","Graph editor","Piano roll"}[p-BrowserPane];
                if(p==Rack||p==Playlist)name+="    /    "+patternName();
                if((p==Graph||p==PianoPane)&&channel(selected))name+="    /    "+channel(selected)->getName();
                if(p==Mixer)name+="    /    "+String(channel(fxID)?channel(fxID)->getName():"Master");
                txt(g,head.reduced(3,0),name,text,12.5f,true,Justification::centredLeft);
                if(p==BrowserPane)browser(g,r);
                if(p==Rack)rack(g,r);
                if(p==Playlist)playlist(g,r);
                if(p==Mixer)mixer(g,r);
                if(p==Graph)graph(g,r);
                if(p==PianoPane)piano(g,r);
            }
            auto corner=frame(p).withSizeKeepingCentre(10,10).withPosition(frame(p).getRight()-10,frame(p).getBottom()-10);
            g.setColour(dull.withAlpha(.55f));
            for(int j:{3,6})g.drawLine(float(corner.getRight()-j-1),float(corner.getBottom()-2),float(corner.getRight()-2),float(corner.getBottom()-j-1));
            area(corner,"resize");
        }
        painting=-1;
        if(!dock.isEmpty()){
            auto foot=getLocalBounds().withTrimmedTop(getHeight()-28);flat(g,foot,shadow);
            btn(g,foot.removeFromRight(115).reduced(2),"Cerrar editor","closeDock");
            txt(g,foot.reduced(10,0),a.status,text,11,false,Justification::centredLeft);
        }
        if(dragging&&drag.key=="file"&&isPositiveAndBelow(drag.i,int(files.size()))){
            Rect box{hover.x+9,hover.y+8,177,23};flat(g,box,ink);txt(g,box,files[drag.i].label,lime,12,true);
        }
    }
