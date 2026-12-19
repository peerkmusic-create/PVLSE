// Dragging never edits a track. The same positions and destination IDs drive
// painting and the single undoable commit, including Ctrl-drag.
void Timeline::cancelMove(){
    movePreview.clear(); dragging.clear(); sourceTracks.clear();
    freshLane=sliceDrag=stretchDrag=false;stretchPoint=-1;stretchMark=-1;pendingClipToggle={}; dragCopy=false; repaint();
}
void Timeline::previewMove(const MouseEvent& e){
    auto& a=app;
    movePreview.clear();
    dragCopy=e.mods.isCtrlDown();
    const int row=a.trackAtY(e.y);
    freshLane=row<0&&e.y>=Main::barRulerHeight&&e.y<a.timeRulerTop()&&!a.flLayout;
    if((row<0&&!freshLane)||e.y<Main::barRulerHeight||e.y>=a.timeRulerTop()||
       e.x<0||e.x>=a.contentWidth()||dragging.size()!=sourceTracks.size())return;
    if(e.x>a.contentWidth()-10)a.leftBeat+=.2;
    else if(e.x<8)a.leftBeat=jmax(0.,a.leftBeat-.2);
    const auto all=a.tracksList();
    const double beat=a.arrangementGrid.quantize(a.beatAt(e.position.x)+grabBeatOffset,a.pxBeat,e.mods.isAltDown());
    double delta=a.seconds(jmax(0.,beat))-origStart;
    if(!sliceDrag)for(auto c:dragging)delta=jmax(delta,-c->getPosition().getStart().inSeconds());
    for(int i=0;i<dragging.size();++i){
        if(freshLane){
            if(sourceTracks[i]!=originalTrack){movePreview.clear();return;}
            auto p=dragging[i]->getPosition();
            double l=(sliceDrag?sliceStart:p.getStart().inSeconds())+delta;
            double r=(sliceDrag?sliceEnd:p.getEnd().inSeconds())+delta;
            if(r>te::Edit::getMaximumEditEnd().inSeconds()){movePreview.clear();return;}
            movePreview.add({{},l,r});continue;
        }
        const int to=sourceTracks[i]+row-originalTrack;
        if(!isPositiveAndBelow(to,all.size())||!a.visibleTracks().contains(to)||a.isFrozen(all[to])||
           bool(all[to]->state["pvlseGroupBus"])||all[to]->state.hasProperty("pvlseReturn")||
           !dragging[i]->getTrack()){movePreview.clear();return;}
        auto pos=dragging[i]->getPosition();
        const double start=(sliceDrag?sliceStart:pos.getStart().inSeconds())+delta,end=(sliceDrag?sliceEnd:pos.getEnd().inSeconds())+delta;
        if(end>te::Edit::getMaximumEditEnd().inSeconds()){movePreview.clear();return;}
        movePreview.add({all[to]->itemID,start,end});
    }
}
void Timeline::paintMove(Graphics& g){
    if(movePreview.isEmpty()||movePreview.size()!=dragging.size())return;
    auto& a=app;
    Graphics::ScopedSaveState guard(g);
    if(!g.reduceClipRegion(0,Main::barRulerHeight,a.contentWidth(),a.trackAreaBottom()-Main::barRulerHeight))return;
    const auto all=a.tracksList();
    Array<int> lit;
    for(int i=0;i<movePreview.size();++i){
        auto pos=movePreview[i];
        const int to=freshLane?originalTrack:all.indexOf(te::findAudioTrackForID(*a.edit,pos.destination));
        auto* c=dragging[i].get();
        if(to<0||!c->getTrack())continue;
        Graphics::ScopedSaveState bounds(g);
        const int h=a.trackBaseHeight(to);
        int y=a.trackY(to);
        if(freshLane){
            auto vis=a.visibleTracks();int last=vis.getLast();
            y=jmax(Main::barRulerHeight,jmin(a.trackY(last)+a.trackHeight(last),a.trackAreaBottom()-h));
        }
        if(!lit.contains(to)){
            lit.add(to);g.setColour(palette::blue.withAlpha(.22f));g.fillRect(0,y,a.contentWidth(),h);
            g.setColour(palette::blue);g.drawRect(0,y,a.contentWidth(),h);
        }
        const float x=a.xAt(a.beats(TP(pos.start))),right=a.xAt(a.beats(TP(pos.end)));
        Rectangle<float> r(x,float(y+2),jmax(2.f,right-x),float(h-6));
        if(!g.reduceClipRegion(r.toNearestInt()))continue;
        auto colour=c->getTrack()->getColour();
        auto* midi=dynamic_cast<te::MidiClip*>(c);
        if(colour.isTransparent())colour=midi?palette::accent:palette::orange;
        g.setColour((a.flLayout?a.fl->ink:palette::bg).withAlpha(.68f));g.fillRect(r);
        g.setColour(colour.withAlpha(.72f));g.fillRect(r.withHeight(22));
        g.setColour(colour.withAlpha(.16f));g.fillRect(r.withTrimmedTop(22));
        g.setColour(palette::ink);g.setFont(Font(12,Font::bold));
        g.drawText((freshLane?String("+ NUEVA PISTA   /   "):dragCopy?String("+ "):String())+c->getName(),r.reduced(6,2).withHeight(19),Justification::centredLeft);
        g.setColour(colour);
        const double dt=pos.start-(sliceDrag?sliceStart:c->getPosition().getStart().inSeconds());
        if(midi)clipedges::paintNotes(a,g,*midi,r,a.beats(TP(pos.start))-a.beats(c->getPosition().getStart()),a.beats(TP(pos.end)));
        if(auto* wave=dynamic_cast<te::WaveAudioClip*>(c)){
            auto area=r.toNearestInt().withTrimmedTop(26).withTrimmedBottom(3).getIntersection(g.getClipBounds());
            if(!area.isEmpty())clipwave::draw(g,*wave,a.thumbnail(*wave),area,
                [&](int px){return a.seconds(a.beatAt(float(px)))-dt;},
                [&](double t){return a.xAt(a.beats(TP(t+dt)));});
        }
        g.setColour(palette::text.withAlpha(.9f));g.drawRect(r,1.5f);
    }
}
void Timeline::commitMove(){
    auto& a=app;
    if(movePreview.isEmpty()||movePreview.size()!=dragging.size()||!a.clipsEditable())return;
    Array<te::AudioTrack*> tracks;
    if(freshLane||sliceDrag){
        if(!a.edit||a.edit->getTransport().isRecording())return;
        auto* src=dynamic_cast<te::AudioTrack*>(dragging[0]->getTrack());
        if(!src||a.isFrozen(src))return;
        if(!freshLane&&movePreview[0].destination==src->itemID&&std::abs(movePreview[0].start-origStart)<1.e-9)return;
        a.transaction(dragCopy?"Copiar fragmento":"Mover fragmento");
        auto fail=[&]{a.edit->getUndoManager().undoCurrentTransactionOnly();a.refreshEditing();};
        te::AudioTrack::Ptr dst;
        if(freshLane){
            dst=a.edit->insertNewAudioTrack(a.lastRegularTrack(),nullptr);if(!dst)return;
            bool midi=dynamic_cast<te::MidiClip*>(dragging[0].get())!=nullptr;
            dst->setName(dragging[0]->getName());dst->setColour(src->getColour());
            dst->state.setProperty("pvlseMidi",midi,&a.edit->getUndoManager());
        }else dst=te::findAudioTrackForID(*a.edit,movePreview[0].destination);
        if(!dst||a.isFrozen(dst.get())){fail();return;}
        Array<te::Clip::Ptr> placed;
        for(int i=0;i<dragging.size();++i){
            auto c=dragging[i];
            if(!c->getTrack()||!c->canBeAddedTo(*dst)){fail();return;}
            auto* copy=dst->insertClipWithState(a.cloned(c->state));
            if(!copy){fail();return;}
            if(sliceDrag){
                copy->setStart(TP(sliceStart),true,false);
                copy->setEnd(TP(sliceEnd),true);
                if(!dragCopy)te::deleteRegion(*c,{TP(sliceStart),TP(sliceEnd)});
            }else if(!dragCopy)c->removeFromParent();
            copy->setStart(TP(movePreview[i].start),false,true);
            placed.add(copy);
        }
        arrangementClips::overwrite(placed);
        a.selected=placed;a.selectionIsRange=false;
        a.selectTrack(a.tracksList().indexOf(dst.get()));a.focus=Main::arrangement;
        int bottom=a.trackY(a.trackIndex)+a.trackHeight(a.trackIndex);
        if(bottom>a.trackAreaBottom())a.scrollVertical(a.verticalPosition()+bottom-a.trackAreaBottom());
        a.transaction();a.refreshEditing();return;
    }
    for(int i=0;i<dragging.size();++i){
        auto* to=te::findAudioTrackForID(*a.edit,movePreview[i].destination);
        if(!to||a.isFrozen(to)||!dragging[i]->getTrack()||!dragging[i]->canBeAddedTo(*to))return;
        tracks.add(to);
    }
    if(tracks[0]==dragging[0]->getTrack()&&std::abs(movePreview[0].start-origStart)<1.e-9)return;
    a.transaction(dragCopy?"Copiar clips":"Mover clips");
    Array<te::Clip::Ptr> placed;
    for(int i=0;i<dragging.size();++i){
        auto c=dragging[i];
        if(dragCopy){
            c=tracks[i]->insertClipWithState(a.cloned(c->state));
            if(!c){for(auto copy:placed)copy->removeFromParent();return;}
        }else if(c->getTrack()!=tracks[i]&&!c->moveTo(*tracks[i]))return;
        c->setStart(TP(movePreview[i].start),false,true);
        placed.add(c);
    }
    arrangementClips::overwrite(placed);
    placed.removeIf([](auto c){return !c->getTrack();});
    a.selected=placed;
    if(!placed.isEmpty())a.selectTrack(a.tracksList().indexOf(dynamic_cast<te::AudioTrack*>(placed[0]->getTrack())));
    a.transaction();
}
