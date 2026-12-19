    // The timeline, its scroll bars and the editing dock keep Main as their
    // parent. This overlay only paints the FL panels around the real controls.
    Rect viewport, songRect, dock, overview, trackColumn;
    // The F Loops header is outside Timeline. Its zero beat stays at local x=0.
    static int trackColumnWidth(int w){return jlimit(128,176,w/5);}
    void playlistStyle(bool on){
        if(a.mixer)a.mixer->setVisible(!on);
        LookAndFeel* flTheme=&a.playlistDetailTheme;
        for(auto* c:std::initializer_list<Component*>{&a.piano,&a.clipEditor})
            c->setLookAndFeel(on?flTheme:&a.detailTheme);
        for(auto* c:std::initializer_list<Component*>{&a.pluginOpen,&a.parameterView,&a.removeFx,&a.bypassFx,
            &a.devices.getHorizontalScrollBar(),&a.devices.getVerticalScrollBar()})
            c->setLookAndFeel(on?flTheme:nullptr);
        for(auto* bar:{&a.verticalScroll,&a.horizontalScroll}){
            if(on){
                bar->setColour(ScrollBar::thumbColourId,line);
                bar->setColour(ScrollBar::backgroundColourId,shadow);
                bar->setColour(ScrollBar::trackColourId,shadow);
            }else{
                bar->removeColour(ScrollBar::thumbColourId);
                bar->removeColour(ScrollBar::backgroundColourId);
                bar->removeColour(ScrollBar::trackColourId);
            }
        }
    }
    bool previousDetail=false,previousConsole=false,previousMidi=false,previousOverview=false;
    bool editFocus=false,flGesture=false;
    int previousHeight=0;
    double lastStamp=-1;
    static int pickerWidth(int w){return w>=780?jlimit(88,136,w/7):0;}
    Rect frame(int part)const{
        auto r=panels[part].r;
        if(part!=Playlist)return r;
        const int bottom=jmax(0,getHeight()-(dock.isEmpty()?0:dock.getHeight()+28));
        r.setSize(jmin(getWidth(),jmax(580,r.getWidth())),jmin(jmax(0,bottom-79),jmax(354,r.getHeight())));
        return r.constrainedWithin({0,79,getWidth(),jmax(0,bottom-79)});
    }
    void saveView(){
        previousDetail=a.showDetail;previousMidi=a.detailMidi;previousConsole=a.showConsole;
        previousHeight=a.detailHeight;previousOverview=a.showOverview;
        a.showDetail=a.showConsole=a.showOverview=false;
        a.flLayout=true;playlistStyle(true);
    }
    void restoreView(){
        a.flLayout=false;playlistStyle(false);trackColumn={};
        a.showDetail=previousDetail;a.showConsole=previousConsole;a.detailMidi=previousMidi;
        a.showOverview=previousOverview;a.detailHeight=previousHeight;
        viewport=songRect=dock=overview=Rect();editFocus=flGesture=false;
    }
    void placeEditor(){
        if(!isVisible()||!a.edit||!getWidth()||!getHeight())return;
        int dh=a.visibleDetailHeight();
        dock=dh?Rect(0,getHeight()-28-dh,getWidth(),dh):Rect();
        auto r=frame(Playlist).reduced(1).withTrimmedTop(50);
        r.removeFromLeft(pickerWidth(r.getWidth()));
        r.removeFromBottom(9);
        bool show=panels[Playlist].visible&&r.getWidth()>Main::headerWidth+50&&r.getHeight()>=230;
        overview=show&&a.showOverview?r.removeFromTop(36):Rect();
        trackColumn=show?r.removeFromLeft(trackColumnWidth(r.getWidth())):Rect();
        viewport=show?r:Rect();
        a.timeline.setVisible(show);a.verticalScroll.setVisible(show);a.horizontalScroll.setVisible(show);
        a.navigator.setVisible(!overview.isEmpty());
        if(show){
            a.navigator.setBounds(overview);a.timeline.setBounds(viewport);
            a.horizontalScroll.setBounds(r.getX(),r.getY()+a.timeRulerTop()+Main::timeRulerHeight,a.contentWidth(),Main::horizontalBarHeight);
            a.verticalScroll.setBounds(r.getRight()-10,r.getY()+Main::barRulerHeight,10,jmax(0,a.trackAreaBottom()-Main::barRulerHeight));
            if(a.mixer)a.mixer->setVisible(false);
            a.updateScrollRanges();
            songRect={r.getX(),r.getY()+Main::barRulerHeight,a.contentWidth(),jmax(0,a.trackAreaBottom()-Main::barRulerHeight)};
            a.timeline.toFront(false);a.navigator.toFront(false);
            a.horizontalScroll.toFront(false);a.verticalScroll.toFront(false);
        }else songRect={};
        if(dh){
            for(auto* c:std::initializer_list<Component*>{&a.piano,&a.clipEditor,&a.devices,&a.pluginStrip,&a.pluginOpen,
                  &a.parameterView,&a.bypassFx,&a.removeFx,a.mixConsole.get(),&a.detailGrip})
                if(c&&c->isVisible())c->toFront(false);
        }
        if(session().mode){
            session().panel={0,79,jmin(375,getWidth()),getHeight()-79};
            session().toFront(false);
        }
        toFront(false);
        if(a.undoHistoryPanel&&a.undoHistoryPanel->isVisible())a.undoHistoryPanel->toFront(false);
    }
    bool covered(Point<int> pos)const{
        for(auto it=order.rbegin();it!=order.rend();++it){
            if(*it==Playlist)return false;
            if(panels[*it].visible&&frame(*it).contains(pos))return true;
        }
        return true;
    }
    bool hitTest(int x,int y)override{
        const Point<int> pos{x,y};
        if(!a.edit)return true;
        if(session().mode&&session().panel.contains(pos))return false;
        if(dock.contains(pos))return false;
        if(viewport.contains(pos)||overview.contains(pos))return covered(pos);
        return true;
    }
    void clipOverlay(Graphics& g)const{
        RectangleList<int> open;
        open.add(viewport);open.add(overview);
        for(auto it=order.rbegin();it!=order.rend()&&*it!=Playlist;++it)
            if(panels[*it].visible)open.subtract(frame(*it));
        if(!dock.isEmpty())open.add(dock);
        if(session().mode)open.add(session().panel);
        for(auto rect:open)g.excludeClipRegion(rect);
    }
    bool nativeKeys(Component* c)const{
        if(!c||c==this||c==&a)return editFocus;
        for(auto* p:std::initializer_list<Component*>{&a.timeline,&a.navigator,&a.horizontalScroll,&a.verticalScroll,
                &a.piano,&a.clipEditor,&a.devices,&a.pluginStrip,a.mixConsole.get()})
            if(p&&(p==c||p->isParentOf(c)))return true;
        return editFocus;
    }
    void focusSong(){
        if(patMode)song(true);
        editFocus=true;hint.clear();
        if(a.focus==Main::notes||a.focus==Main::device)a.focus=Main::arrangement;
    }
    void syncChannel(){
        auto* t=a.masterSelected?nullptr:a.track();
        fxID=t?id(t):String("main");
        if(t&&rows().contains(t))selected=id(t);
    }
    void closeDock(){
        a.showDetail=a.showConsole=false;
        a.focus=Main::arrangement;editFocus=true;a.resized();
        if(a.timeline.isVisible())a.timeline.grabKeyboardFocus();
    }
    double beatAt(int x)const{
        return jmax(0.,a.arrangementGrid.quantize(a.beatAt(float(x-viewport.getX())),a.pxBeat));
    }
    Track* trackAt(Point<int> pos)const{
        if((!viewport.contains(pos)&&!trackColumn.contains(pos))||covered(pos))return nullptr;
        return a.tracksList()[a.trackAtY(pos.y-viewport.getY())];
    }
    bool beginGesture(const MouseEvent& e){
        flGesture=false;lastStamp=-1;editFocus=true;hint.clear();
        if(e.x>=a.contentWidth())return false;
        focusSong();
        if(tool==4||e.mods.isPopupMenu()||e.mods.withoutMouseButtons().isAnyModifierKeyDown()
            ||e.y<Main::barRulerHeight||e.y>=a.trackAreaBottom()||a.automation||a.takeAt(e.position).track>=0)return false;
        auto* c=a.clipAt(e.position);
        double b=beatAt(e.x+viewport.getX());
        if(!c&&(tool==0||tool==1)){
            stamp(b);lastStamp=b;flGesture=true;
        }else if(c&&(tool==2||tool==3)){
            auto* t=dynamic_cast<Track*>(c->getTrack());
            if(!available(t))return true;
            a.selectClip(c);a.focus=Main::arrangement;a.marker=b;
            if(tool==2)c->setMuted(!c->isMuted());
            else{
                auto time=TP(a.seconds(b));
                if(time>c->getPosition().getStart()&&time<c->getPosition().getEnd())t->splitClip(*c,time);
            }
            flGesture=true;
        }
        return flGesture;
    }
    void paintPattern(const MouseEvent& e){
        if(tool!=1||lastStamp<0||!songRect.contains(e.getPosition()+viewport.getPosition()))return;
        const double end=beatAt(e.x+viewport.getX());
        for(int i=0;i<64&&lastStamp+length()<=end+1.e-6;++i){lastStamp+=length();stamp(lastStamp);}
    }
    bool namedHeader(const MouseEvent& e)const{
        if(e.mods.isPopupMenu()||e.mods.withoutMouseButtons().isAnyModifierKeyDown())return false;
        const int i=a.trackAtY(e.y),x=e.x-a.contentWidth();
        if(i<0||x<28||x>=a.nameWidth||e.y>=a.trackY(i)+a.trackBaseHeight(i))return false;
        return x>=46||!bool(a.tracksList()[i]->state["pvlseGroupBus"]);
    }
    bool finishGesture(const MouseEvent& e){
        syncChannel();
        if(flGesture){flGesture=false;lastStamp=-1;return true;}
        if(a.timeline.rangeDrag&&a.selA==a.selB&&!a.selected.isEmpty()&&e.getDistanceFromDragStart()<3)
            a.selectionIsRange=false;
        if(e.getDistanceFromDragStart()<3&&e.getNumberOfClicks()==1&&namedHeader(e)
           &&a.timeline.resizeTrack<0&&a.trackIndex==a.trackAtY(e.y)
           &&(a.timeline.headerDrag==a.trackIndex||a.rowFolded(*a.track()))){
            a.timeline.headerDrag=-1;
            a.openChannelDevice(true);
            return true;
        }
        return false;
    }
