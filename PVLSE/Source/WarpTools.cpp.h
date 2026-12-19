// Native Tracktion segmented warp; markers belong to the clip's undoable state.
bool Main::enableWarp(te::WaveAudioClip& clip) {
    if(isFrozen(dynamic_cast<te::AudioTrack*>(clip.getTrack())))return false;
    if(clip.getAutoTempo()) {setStatus("Desactiva AUTO TEMPO antes de editar marcadores Warp");return false;}
    if(clip.getIsReversed()) {setStatus("Consolida primero el audio invertido antes de editar Warp");return false;}
    if(!te::AudioFile(engine,clip.getOriginalFile()).isValid())return false;
    clip.getWarpTimeManager();clip.setTimeStretchMode(te::TimeStretcher::soundtouchBetter);clip.setWarpTime(true);return true;
}
bool Main::insertWarpMarker(te::WaveAudioClip& clip,double source,double destination) {
    if(!std::isfinite(source)||!std::isfinite(destination)||destination<0)return false;
    if(!enableWarp(clip))return false;
    auto& manager=clip.getWarpTimeManager();auto& markers=manager.getMarkers();
    if(source<=0||source>=manager.getSourceLength().inSeconds())return false;
    int index=0;while(index<markers.size()&&markers[index]->sourceTime.inSeconds()<source)++index;
    if(index<=0||index>=markers.size()||std::abs(markers[index]->sourceTime.inSeconds()-source)<1.e-5)return false;
    if(destination<=markers[index-1]->warpTime.inSeconds()+1.e-5||destination>=markers[index]->warpTime.inSeconds()-1.e-5)return false;
    // Native moveMarker enforces monotonicity and legal local stretch ratios.
    auto mapped=manager.sourceTimeToWarpTime(TP(source));int added=manager.insertMarker(te::WarpMarker(TP(source),mapped));
    manager.moveMarker(added,TP(destination));return true;
}

class WarpEditor final:public Component,private Timer {
    Main& app;te::EditItemID clipID;AudioThumbnail thumbnail;
    ToggleButton enabled{"WARP ACTIVO"};TextButton detect{"TRANSITORIOS"},quantize{"CUANTIZAR"},reset{"REINICIAR"},play{"ESCUCHAR"};
    ComboBox mode;Label info;int active=-1;bool detecting=false;double viewStart=0,viewLength=1,insertSeconds=0;
    te::WaveAudioClip* clip()const{return dynamic_cast<te::WaveAudioClip*>(te::findClipForID(*app.edit,clipID));}
    Rectangle<int> area()const{return {16,100,getWidth()-32,getHeight()-146};}
    float x(double t)const{return float(area().getX()+(t-viewStart)/viewLength*area().getWidth());}
    double time(float px)const{return viewStart+(px-area().getX())/area().getWidth()*viewLength;}
    int hit(float px)const{auto* c=clip();if(!c)return -1;auto& m=c->getWarpTimeManager().getMarkers();int result=-1;float best=8;
        for(int n=0;n<m.size();++n){float d=std::abs(px-x(m[n]->warpTime.inSeconds()));if(d<best){best=d;result=n;}}return result;}
    void fit(){if(auto* c=clip()){viewStart=0;viewLength=jmax(.01,c->getWarpTimeManager().getWarpedEnd().inSeconds())*1.04;}}
    double snapTime(te::WaveAudioClip& c,double value,bool bypass)const{
        double speed=c.getSpeedRatio(),start=c.getPosition().getStart().inSeconds(),offset=c.getPosition().getOffset().inSeconds();
        double absolute=start+(value-offset)/speed;double b=app.beats(TP(absolute));
        double snapped=app.arrangementGrid.quantize(b,app.pxBeat,bypass);return (app.seconds(snapped)-start)*speed+offset;
    }
    void changed(bool endpoint=false){if(auto* c=clip()){auto& m=c->getWarpTimeManager();
        if(endpoint){auto end=m.getMarkers().getLast()->warpTime;m.setWarpEndMarkerTime(end);
            c->setLength(TD(jmax(.001,(end.inSeconds()-c->getPosition().getOffset().inSeconds())/c->getSpeedRatio())),true);}
        enabled.setToggleState(c->getWarpTime(),dontSendNotification);app.refreshEditing();app.timeline.repaint();repaint();}}
public:
    WarpEditor(Main& a,te::WaveAudioClip& c):app(a),clipID(c.itemID),thumbnail(256,a.format,a.thumbCache){
        thumbnail.setSource(new FileInputSource(c.getOriginalFile()));setSize(1000,560);setWantsKeyboardFocus(true);
        for(auto* child:std::initializer_list<Component*>{&enabled,&detect,&quantize,&reset,&play,&mode,&info})addAndMakeVisible(child);
        enabled.setToggleState(c.getWarpTime(),dontSendNotification);fit();
        mode.addItemList({"Percusivo","Melodico","Complejo"},1);mode.setSelectedId(int(c.state.getProperty("pvlseWarpMode",0))+1,dontSendNotification);
        mode.onChange=[this]{if(auto* c=clip()){app.transaction();c->state.setProperty("pvlseWarpMode",mode.getSelectedId()-1,&app.edit->getUndoManager());c->markAsDirty();c->updateSourceFile();changed();}};
        enabled.onClick=[this]{if(auto* c=clip()){app.transaction();if(enabled.getToggleState())app.enableWarp(*c);else c->setWarpTime(false);changed();}};
        reset.onClick=[this]{if(auto* c=clip()){app.transaction();c->getWarpTimeManager().removeAllMarkers();active=-1;changed(true);fit();}};
        detect.onClick=[this]{detecting=true;info.setText("Analizando transitorios...",dontSendNotification);};
        quantize.onClick=[this]{if(auto* c=clip()){app.transaction();if(!app.enableWarp(*c))return;auto& m=c->getWarpTimeManager();
            for(int n=1;n<m.getMarkers().size()-1;++n)m.moveMarker(n,TP(snapTime(*c,m.getMarkers()[n]->warpTime.inSeconds(),false)));changed();}};
        play.onClick=[this]{if(auto* c=clip()){app.marker=app.beats(c->getPosition().getStart());app.togglePlay();}};
        startTimerHz(10);
    }
    void resized()override{enabled.setBounds(16,12,150,28);detect.setBounds(174,12,135,28);quantize.setBounds(317,12,125,28);reset.setBounds(450,12,120,28);play.setBounds(578,12,120,28);mode.setBounds(706,12,190,28);info.setBounds(16,48,getWidth()-32,36);}
    void timerCallback()override{
        auto* c=clip();if(!c){setEnabled(false);return;}
        if(detecting){auto result=c->getWarpTimeManager().getTransientTimes();if(result.first){detecting=false;app.transaction();int count=0;
            for(auto t:result.second){if(count>=2048)break;auto mapped=c->getWarpTimeManager().sourceTimeToWarpTime(t);if(app.insertWarpMarker(*c,t.inSeconds(),mapped.inSeconds()))++count;}
            info.setText(String(count)+" marcadores de transitorios; Rubber Band / tono conservado",dontSendNotification);changed();}}
        repaint();
    }
    void paint(Graphics& g)override{
        g.fillAll(palette::bg);auto* c=clip();if(!c)return;auto box=area();g.setColour(palette::panel);g.fillRect(box);
        auto& manager=c->getWarpTimeManager();auto& markers=manager.getMarkers();
        {Graphics::ScopedSaveState save(g);g.reduceClipRegion(box);g.setColour(palette::orange);
            for(int n=1;n<markers.size();++n){auto* a=markers[n-1];auto* b=markers[n];int left=roundToInt(x(a->warpTime.inSeconds())),right=roundToInt(x(b->warpTime.inSeconds()));
                if(right>left)thumbnail.drawChannels(g,{left,box.getY()+24,right-left,box.getHeight()-30},a->sourceTime.inSeconds(),b->sourceTime.inSeconds(),.85f);}
            double speed=c->getSpeedRatio(),offset=c->getPosition().getOffset().inSeconds(),start=c->getPosition().getStart().inSeconds();
            double first=app.beats(TP(start+(viewStart-offset)/speed)),last=app.beats(TP(start+(viewStart+viewLength-offset)/speed));
            double q=app.arrangementGrid.quantum(box.getWidth()/jmax(.001,last-first));while((last-first)/q>200)q*=2;
            g.setFont(10);for(double b=std::floor(first/q)*q;b<=last;b+=q){float px=x((app.seconds(b)-start)*speed+offset);g.setColour(palette::line);g.drawVerticalLine(int(px),float(box.getY()),float(box.getBottom()));g.setColour(palette::dim);g.drawText(String(b+1,2),int(px)+3,box.getY()+2,65,17,Justification::centredLeft);}
            for(int n=0;n<markers.size();++n){int px=roundToInt(x(markers[n]->warpTime.inSeconds()));g.setColour(n==active?palette::text:palette::accent);g.drawVerticalLine(px,float(box.getY()),float(box.getBottom()));Path flag;flag.addTriangle(float(px-5),float(box.getY()),float(px+5),float(box.getY()),float(px),float(box.getY()+10));g.fillPath(flag);}
        }
        g.setColour(palette::text);g.setFont(12);String label=c->getName()+"  /  RUBBER BAND / "+String(markers.size())+" MARCADORES";
        if(isPositiveAndBelow(active,markers.size()))label+="  /  FUENTE "+String(markers[active]->sourceTime.inSeconds(),3)+" s > "+String(markers[active]->warpTime.inSeconds(),3)+" s";
        g.drawText(label,16,getHeight()-33,getWidth()-32,24,Justification::centredLeft);
    }
    void mouseDown(const MouseEvent& e)override{grabKeyboardFocus();if(!area().contains(e.getPosition()))return;active=hit(e.position.x);insertSeconds=time(e.position.x);app.transaction();
        if(e.mods.isPopupMenu()){PopupMenu m;m.addItem(1,"Eliminar marcador",active>0&&clip()&&active<clip()->getWarpTimeManager().getMarkers().size()-1);m.addItem(2,"Ver archivo completo");int action=pvlseui::showMenu(m);if(action==1)removeActive();if(action==2)fit();}repaint();}
    void mouseDoubleClick(const MouseEvent& e)override{auto* c=clip();if(!c||!area().contains(e.getPosition())||e.mods.isPopupMenu())return;
        if(hit(e.position.x)>=0){active=hit(e.position.x);removeActive();return;}app.transaction();double dest=time(e.position.x);double source=c->getWarpTimeManager().warpTimeToSourceTime(TP(dest)).inSeconds();
        if(app.insertWarpMarker(*c,source,dest)){active=hit(e.position.x);changed();}}
    void mouseDrag(const MouseEvent& e)override{auto* c=clip();if(!c||active<=0)return;if(!app.enableWarp(*c))return;auto& manager=c->getWarpTimeManager();
        manager.moveMarker(active,TP(jmax(0.,snapTime(*c,time(e.position.x),e.mods.isAltDown()))));changed(active==manager.getMarkers().size()-1);}
    void removeActive(){if(auto* c=clip()){auto& m=c->getWarpTimeManager();if(active>0&&active<m.getMarkers().size()-1){app.transaction();m.removeMarker(active);active=-1;changed();}}}
    bool keyPressed(const KeyPress& key) override {
        auto* c = clip();
        if (!c) return false;
        const auto mods = key.getModifiers().withoutMouseButtons();
        const int code = key.getKeyCode();
        const bool control = mods == ModifierKeys::ctrlModifier;
        auto& manager = c->getWarpTimeManager();
        const int count = manager.getMarkers().size();
        const bool right = code == KeyPress::rightKey;
        if ((right || code == KeyPress::leftKey) && (control || !mods.isAnyModifierKeyDown())) {
            if (count < 2) return true;
            if (control) {
                active = active < 0 ? (right ? 0 : count - 1) : jlimit(0, count - 1, active + (right ? 1 : -1));
            } else if (active > 0 && active < count && app.enableWarp(*c)) {
                const double speed = c->getSpeedRatio();
                const double start = c->getPosition().getStart().inSeconds();
                const double offset = c->getPosition().getOffset().inSeconds();
                const double origin = manager.getMarkers()[active]->warpTime.inSeconds();
                const double beat = app.beats(TP(start + (origin - offset) / speed));
                const double step = app.arrangementGrid.quantum(app.pxBeat);
                const double targetBeat = right ? (std::floor(beat / step + 1e-7) + 1) * step
                                                : (std::ceil(beat / step - 1e-7) - 1) * step;
                app.transaction();
                manager.moveMarker(active, TP(jmax(0., (app.seconds(targetBeat) - start) * speed + offset)));
                changed(active == count - 1);
            }
            if (isPositiveAndBelow(active, count)) {
                insertSeconds = manager.getMarkers()[active]->warpTime.inSeconds();
                if (insertSeconds < viewStart || insertSeconds > viewStart + viewLength)
                    viewStart = jmax(0., insertSeconds - viewLength * .5);
            }
            repaint();
            return true;
        }
        const int letter = CharacterFunctions::toLowerCase(code);
        if (control && letter == 'i') {
            app.transaction();
            const double source = manager.warpTimeToSourceTime(TP(insertSeconds)).inSeconds();
            if (app.insertWarpMarker(*c, source, insertSeconds)) {
                active = hit(x(insertSeconds));
                changed();
            }
            return true;
        }
        if (control && letter == 'u') { quantize.onClick(); return true; }
        if (!mods.isAnyModifierKeyDown() && (code == KeyPress::deleteKey || code == KeyPress::backspaceKey)) {
            removeActive();
            return true;
        }
        if (!mods.isAnyModifierKeyDown() && code == KeyPress::escapeKey) {
            if (auto* window = findParentComponentOfClass<DocumentWindow>()) window->closeButtonPressed();
            return true;
        }
        if (control && (letter == 'z' || letter == 'y')) {
            Component::SafePointer<Main> safe(&app);
            MessageManager::callAsync([safe, redo = letter == 'y'] { if (safe) safe->history(redo); });
            return true;
        }
        if (code == KeyPress::spaceKey || (control && letter == 's')) return app.keyPressed(key, this);
        return false;
    }
    void mouseWheelMove(const MouseEvent& e,const MouseWheelDetails& w)override{
        if(e.mods.isShiftDown())viewStart=jmax(0.,viewStart-w.deltaY*viewLength*.3);else{double anchor=time(e.position.x),fraction=(e.position.x-area().getX())/area().getWidth();viewLength=jlimit(.01,36000.,viewLength*std::pow(2.,-w.deltaY*2.));viewStart=jmax(0.,anchor-fraction*viewLength);}repaint();}
};
void Main::openWarp(){if(auto* c=audioClip()){if(!clipsEditable())return;transaction();c->getWarpTimeManager();windows.add(new FloatWindow("Warp / "+c->getName(),new WarpEditor(*this,*c)));}}
