    // Playlist only. The left column is drawn in the floating FL window so
    // it follows the same z order, clipping and drag targets as Channel rack.
    std::vector<std::pair<String,int>> laneHeights;

    void paintTrackColumn(Graphics& g){
        auto layout=a.buildTrackLayout();
        ScopedValueSetter<const Main::TrackLayout*> frameScope(a.paintLayout,&layout);
        const auto col=trackColumn;
        const int x=col.getX(), y=col.getY(), w=col.getWidth();
        flat(g,col,shadow);
        auto top=col.withHeight(Main::barRulerHeight);
        flat(g,top,base);
        btn(g,top.removeFromRight(32).reduced(3,6),"+","trackMenu");
        txt(g,top.reduced(9,0),"TRACKS",dull,10.5f,true,Justification::centredLeft);
        auto drawRows=[&](const Array<int>& tracks,int start,int finish){
            Rect band(x,y+start,w,jmax(0,finish-start));
            if(band.isEmpty())return;
            Graphics::ScopedSaveState clip(g);g.reduceClipRegion(band);
            for(auto i:tracks){
                auto* t=layout.tracks[i];
                auto key=id(t);
                int ty=y+layout.top[i], h=layout.baseHeight[i];
                if(ty>=band.getBottom())break;
                if(ty+layout.totalHeight[i]<=band.getY())continue;
                auto c=colour(t);
                bool selectedRow=!a.masterSelected&&a.selectedTracks.contains(t->itemID);
                bool folded=a.rowFolded(*t);
                bool group=bool(t->state["pvlseGroupBus"]);
                Rect row(x,ty,w-1,h-1);
                auto hit=[&](Rect b,String cmd,int j=0){
                    area(b.getIntersection(band),cmd,key,j);
                };
                auto fill=(selectedRow?face:shell).interpolatedWith(c,selectedRow?.23f:.08f);
                flat(g,row,fill);flat(g,row.withWidth(4),c);
                flat(g,row.withTrimmedLeft(4).withHeight(1),text.withAlpha(.12f));
                hit(row,"laneSelect");
                auto title=row.withTrimmedLeft(5).withHeight(23);
                auto fold=title.removeFromLeft(18);
                auto tri=fold.getCentre().toFloat();
                Path arrow;
                if(folded)arrow.addTriangle(tri.x-2,tri.y-4,tri.x-2,tri.y+4,tri.x+3,tri.y);
                else arrow.addTriangle(tri.x-4,tri.y-2,tri.x+4,tri.y-2,tri.x,tri.y+3);
                g.setColour(dull);g.fillPath(arrow);hit(fold,"laneFold");
                auto light=title.removeFromRight(19);
                led(g,light.withSizeKeepingCentre(11,11),t->isMuted(false)?ink:lime);
                hit(light,"laneMute");
                if(group){
                    auto b=title.removeFromLeft(16);
                    txt(g,b,bool(t->state["pvlseCollapsed"])?"+":"-",gold,14,true);
                    hit(b,"laneGroup");
                }
                txt(g,title.reduced(1,0),t->getName(),text,12.f,true,Justification::centredLeft);
                hit(title,"laneName");
                if(h>=48){
                    Rect controls(x+8,ty+24,w-15,20);
                    auto number=controls.removeFromLeft(22);
                    bevel(g,number,base);txt(g,number,a.trackBadge(i),dull,10,true);
                    auto solo=controls.removeFromLeft(21);
                    txt(g,solo,"S",t->isSolo(false)?gold:dull,12,true);hit(solo,"laneSolo");
                    auto rec=controls.removeFromLeft(17);
                    led(g,rec.withSizeKeepingCentre(11,11),bool(t->state["pvlseArmed"])?salmon:ink);
                    hit(rec,"laneArm");
                    if(auto* v=t->getVolumePlugin()){
                        auto pan=controls.removeFromRight(22);
                        knob(g,pan.withSizeKeepingCentre(17,17),(v->getPan()+1)*.5f);hit(pan,"pan");
                        auto gain=controls.removeFromRight(22);
                        knob(g,gain.withSizeKeepingCentre(17,17),float(mixfader::position(v->getVolumeDb())));
                        hit(gain,"gain");
                    }
                    if(h>=64){
                        auto routes=Rect(x+8,ty+44,w-16,16);
                        for(int j=0;j<3;++j){
                            auto b=routes.removeFromLeft(routes.getWidth()/(3-j)).reduced(1,0);
                            flat(g,b,shadow.withAlpha(.52f));
                            txt(g,b,j==0?"IN":j==1?"OUT":"SEND",dull,9.5f,true);
                            hit(b,j==0?"laneInput":j==1?"route":"send");
                        }
                    }
                    if(h>=85)if(auto* v=t->getVolumePlugin()){
                        txt(g,{x+10,ty+62,w-20,18},channelui::dbLabel(v->getVolumeDb()),dull,11,false,Justification::centredLeft);
                    }
                }
                if(!folded)hit(row.withTrimmedTop(h-5),"laneResize");
                int sub=ty+h;
                if(!folded&&a.automation){
                    auto lanes=a.automationLanes(i);
                    for(int n=0;n<lanes.size();++n){
                        Rect label(x+4,sub,w-6,77);
                        flat(g,label,base);
                        txt(g,label.reduced(7,3).withHeight(25),lanes[n]->getParameterName(),gold,11,true,Justification::centredLeft);
                        txt(g,label.reduced(7,3).withTrimmedTop(24),lanes[n]->valueToString(lanes[n]->getCurrentValue()),dull,11,false,Justification::centredLeft);
                        hit(label,"laneAutomation",n);sub+=78;
                    }
                }
                for(int n=1;sub<ty+layout.totalHeight[i];++n,sub+=70){
                    Rect label(x+4,sub,w-6,69);flat(g,label,base);
                    txt(g,label.reduced(7,0),"Take "+String(n),dull,11,true,Justification::centredLeft);
                    hit(label,"laneTake",n-1);
                }
            }
        };
        drawRows(layout.visible,Main::barRulerHeight,a.trackAreaBottom());
        drawRows(layout.returns,a.returnDockTop(),a.masterTop());
        btn(g,{x+3,y+a.trackAreaBottom(),w-6,20},"+ Return","laneReturn");
        txt(g,{x+4,y+a.timeRulerTop(),w-8,Main::timeRulerHeight},clock(tr().getPosition().inSeconds()),dull,11.5f,true);
        if(a.automation)btn(g,{x+4,y+a.masterTop()+2,w-8,a.masterHeight-5},"Master", "laneMaster",a.masterSelected);
    }

    void headerDown(const MouseEvent& e,const Hit& h,Track* t){
        const auto k=h.key;
        if(k=="laneReturn"){a.createReturn();return;}
        if(k=="laneMaster"){a.selectMaster(false);a.autoParam=a.channelVolume()->volParam;return;}
        auto i=a.tracksList().indexOf(t);if(!t||i<0)return;
        a.transaction();editFocus=true;
        if(e.mods.isPopupMenu()&&k!="laneMute"&&k!="laneAutomation"&&k!="laneTake"){
            a.selectHeader(i,e.mods);syncChannel();a.trackMenu(i);return;
        }
        if(k=="laneFold"){a.foldRows(i,e.mods.isAltDown());return;}
        if(k=="laneGroup"){
            t->state.setProperty("pvlseCollapsed",!bool(t->state["pvlseCollapsed"]),undo());
            a.updateScrollRanges();a.timeline.repaint();return;
        }
        if(k=="laneResize"){
            laneHeights.clear();
            if(e.mods.isAltDown()){
                for(int j:a.visibleTracks())laneHeights.emplace_back(id(a.tracksList()[j]),a.trackBaseHeight(j));
            }else laneHeights.emplace_back(id(t),a.trackBaseHeight(i));
            return;
        }
        if(k=="laneTake"){
            auto pt=e.getEventRelativeTo(&a.timeline);
            a.takeMouseDown(pt.withNewPosition(Point<float>{float(a.contentWidth()+12),pt.position.y}));
            return;
        }
        a.selectHeader(i,e.mods);syncChannel();
        if(k=="laneSolo"||(k=="laneMute"&&e.mods.isPopupMenu()))t->setSolo(!t->isSolo(false));
        else if(k=="laneMute")t->setMute(!t->isMuted(false));
        else if(k=="laneArm")a.arm();
        else if(k=="laneInput")a.chooseInput();
        else if(k=="laneAutomation"){
            auto lanes=a.automationLanes(i);
            if(!isPositiveAndBelow(h.i,lanes.size()))return;
            a.autoParam=lanes[h.i];
            if(e.mods.isPopupMenu()){
                int n=menu({"Ocultar este carril","Carriles y automatización"});
                if(n==1)a.removeAutomationLane(i,h.i);
                if(n==2)a.automationMenu(i);
            }
        }
        a.timeline.repaint();
    }
