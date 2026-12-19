class MixConsole::Strip final : public Component, public DragAndDropTarget, public FileDragAndDropTarget {
public:
    Strip(Main& owner,te::EditItemID trackID,bool isMain)
      : app(owner),id(trackID),master(isMain) {
        for(auto* c:std::initializer_list<Component*>{&name,&active,&solo,&armed,&gain,&pan,&bus,&send})
            addAndMakeVisible(c);
        for(auto* b:std::initializer_list<TextButton*>{&name,&active,&solo,&armed}) b->setWantsKeyboardFocus(false);
        name.onClick=[this]{select();};
        name.onOpen=[this]{select();app.openChannelDevice();};
        name.onPopup=[this]{return showGroupMenu();};
        active.onClick=[this]{if(auto* t=track()){app.transaction();t->setMute(!t->isMuted(false));}};
        solo.onClick=[this]{if(auto* t=track()){app.transaction();t->setSolo(!t->isSolo(false));}};
        armed.onClick=[this]{if(track()){select();app.arm();}};
        gain.setName("Volumen dB");gain.setSliderStyle(Slider::LinearVertical);
        gain.setTextBoxStyle(Slider::TextBoxBelow,false,74,19);
        gain.setNormalisableRange(NormalisableRange<double>(-100.,6.,
            [](double,double,double p){return mixfader::db(p);},
            [](double,double,double v){return mixfader::position(v);}));
        gain.textFromValueFunction=[](double v){return channelui::dbLabel(float(v));};
        gain.valueFromTextFunction=[](String s){return s.containsIgnoreCase("inf")||s.contains(String::fromUTF8("∞"))?-100.:s.replaceCharacter(',','.').replace(String::fromUTF8("−"),"-").getDoubleValue();};
        gain.setDoubleClickReturnValue(true,0.);
        gain.setVelocityModeParameters(1.,1,0.,true,ModifierKeys::shiftModifier);
        pan.setName("Pan");pan.setSliderStyle(Slider::LinearHorizontal);
        pan.setTextBoxStyle(Slider::TextBoxRight,false,42,18);pan.setRange(-1,1);
        pan.setDoubleClickReturnValue(true,0.);
        pan.textFromValueFunction=[](double v){return std::abs(v)<.005?String("C"):String(roundToInt(std::abs(v)*100))+(v<0?" L":" R");};
        pan.valueFromTextFunction=[](String s){return s.containsIgnoreCase("L")?-std::abs(s.getDoubleValue())*.01:s.getDoubleValue()*.01;};
        bindParameter(gain,true);bindParameter(pan,false);
        bus.setName("Retorno de envio");send.setName("Nivel de envio");
        send.setSliderStyle(Slider::LinearHorizontal);send.setTextBoxStyle(Slider::TextBoxRight,false,41,17);
        send.setRange(0,100,.1);send.setTextValueSuffix("%");send.setDoubleClickReturnValue(true,0.);
        bus.onChange=[this]{if(auto* t=track())readSend(*t);};
        send.onDragStart=[this]{app.transaction();};
        send.onValueChange=[this]{
            auto* t=track();const int number=bus.getSelectedId()-1;
            if(!t||number<0)return;
            auto db=channelui::decibels(float(send.getValue()));
            if(auto* existing=t->getAuxSendPlugin(number))existing->setGainDb(db);
            else for(auto* r:app.tracksList())if(r->state.hasProperty("pvlseReturn")&&int(r->state["pvlseReturn"])==number){
                if(send.getValue()>0)app.setSend(t,r,db,false);break;
            }
        };
        active.setVisible(!master);solo.setVisible(!master);armed.setVisible(!master);
        gain.updateText();pan.updateText();
    }
    void sync(te::AudioTrack* t,const Array<int>& returns) {
        if(!app.edit||(!master&&!t))return;
        auto* v=master?app.edit->getMasterVolumePlugin().get():t->getVolumePlugin();
        if(!v)return;
        if(!gain.isMouseButtonDown()&&!editingValue(gain))gain.setValue(v->getVolumeDb(),dontSendNotification);
        if(!pan.isMouseButtonDown()&&!editingValue(pan))pan.setValue(v->getPan(),dontSendNotification);
        auto colour=master?palette::main:t->getColour();
        name.setButtonText(master?"MAIN":t->getName());
        if(colour!=lastColour){lastColour=colour;name.setColour(TextButton::buttonColourId,colour);
            name.setColour(TextButton::textColourOffId,colour.contrasting(1.f));}
        const bool rec=t&&!t->state.hasProperty("pvlseReturn")&&!bool(t->state["pvlseBus"]);
        armed.setVisible(rec);
        if(t){active.setToggleState(!t->isMuted(false),dontSendNotification);solo.setToggleState(t->isSolo(false),dontSendNotification);armed.setToggleState(bool(t->state["pvlseArmed"]),dontSendNotification);}
        midi=t&&t->getOutput().canPlayMidi()&&!t->getOutput().canPlayAudio();
        bool sends=t&&!t->state.hasProperty("pvlseReturn")&&app.showSends&&!returns.isEmpty();
        if(sends && busNumbers!=returns){
            int old=bus.getSelectedId();busNumbers=returns;bus.clear(dontSendNotification);
            for(auto n:returns)bus.addItem(channelui::letter(n),n+1);
            bus.setSelectedId(returns.contains(old-1)?old:returns[0]+1,dontSendNotification);
        }
        bus.setVisible(sends);send.setVisible(sends);if(sends)readSend(*t);
        if(isShowing())repaint();
    }
    void resized() override {
        auto r=getLocalBounds().reduced(3);name.setBounds(r.removeFromTop(21));
        r.removeFromTop(3);auto sends=r.removeFromTop(20);bus.setBounds(sends.removeFromLeft(54));send.setBounds(sends);
        r.removeFromTop(2);auto p=r.removeFromTop(20);p.removeFromLeft(22);pan.setBounds(p);
        auto buttons=r.removeFromBottom(21);active.setBounds(buttons.removeFromLeft(46));solo.setBounds(buttons.removeFromLeft(31));armed.setBounds(buttons);
        auto peak=r.removeFromBottom(17);peakBox=peak; gain.setBounds(r.removeFromLeft(75).reduced(0,2));
        rail=r.withTrimmedTop(8).withTrimmedBottom(25);
    }
    void paint(Graphics& g) override {
        g.fillAll(palette::panel);g.setColour(palette::line);g.drawRect(getLocalBounds());
        g.setColour(palette::dim);g.setFont(10);g.drawText("PAN",5,49,26,17,Justification::centredLeft);
        if(rail.getHeight()<2)return;
        static const MeterTap silent;const MeterTap* m=tap();if(!m)m=&silent;
        auto bars=rail.withWidth(16);g.setColour(palette::bg);g.fillRect(bars);
        auto y=[&](double db){return bars.getBottom()-roundToInt(mixfader::position(db)*bars.getHeight());};
        if(midi){
            g.setColour(palette::accent);int h=roundToInt(bars.getHeight()*jlimit(0.f,1.f,m->midiLevel));
            g.fillRect(bars.withTop(bars.getBottom()-h));g.drawText("MIDI",peakBox,Justification::centred);
        }else{
            for(int c=0;c<2;++c){
                const int x=bars.getX()+c*8;
                g.setColour(palette::accent.darker(.55f));g.fillRect(x,y(m->peak[c].level),7,bars.getBottom()-y(m->peak[c].level));
                g.setColour(palette::accent);g.fillRect(x,y(m->rmsDb[c]),7,bars.getBottom()-y(m->rmsDb[c]));
                if(m->peak[c].held>=-60){g.setColour(m->peak[c].held>=0?palette::orange:palette::text);g.fillRect(x,jlimit(bars.getY(),bars.getBottom()-1,y(m->peak[c].held)),7,1);}
            }
            g.setColour(palette::dim);g.setFont(9);
            int last=-1000;
            for(int d:{6,0,-12,-24,-36,-48,-60}){int at=y(d);if(at-last<10)continue;g.drawText(String(d),bars.getRight()+2,at-6,23,12,Justification::centredLeft);last=at;}
            g.setColour(m->overload?palette::orange:palette::text);
            g.drawText((m->displayPeak<=-100?String::fromUTF8("−∞"):String(m->displayPeak,1))+" dBFS",peakBox,Justification::centred);
        }
    }
    void mouseDown(const MouseEvent& e) override {if(e.mods.isPopupMenu() && showGroupMenu())return;if(peakBox.contains(e.getPosition())||rail.contains(e.getPosition()))if(auto* m=tap()){m->reset();repaint();}}
    bool canDropInstrument()const{
        auto* t=track();
        return t&&bool(t->state["pvlseMidi"])&&!bool(t->state["pvlseGroupBus"])
            &&!t->state.hasProperty("pvlseReturn")&&!app.isFrozen(t);
    }
    bool isInterestedInDragSource(const SourceDetails& d)override{
        auto* obj=d.description.getDynamicObject();
        return obj&&obj->getProperty("kind").toString()=="browser"&&bool(obj->getProperty("synth"))&&canDropInstrument();
    }
    void itemDropped(const SourceDetails& d)override{
        if(!isInterestedInDragSource(d))return;
        app.selectTrack(app.tracksList().indexOf(track()));
        app.handleDrop(d.description,false,app.marker,false);
    }
    bool isInterestedInFileDrag(const StringArray& paths)override{
        return paths.size()==1&&File(paths[0]).hasFileExtension("vst3;adg;adv;pvlserack")&&canDropInstrument();
    }
    void filesDropped(const StringArray& paths,int,int)override{
        if(!isInterestedInFileDrag(paths))return;
        app.selectTrack(app.tracksList().indexOf(track()));
        app.dropSurfaceFiles(paths,false,app.marker,false);
    }
private:
    Main& app;te::EditItemID id;bool master,midi=false;Colour lastColour;
    struct TrackName final : TextButton {
        std::function<bool()> onPopup;
        std::function<void()> onOpen;
        void mouseDoubleClick(const MouseEvent& e) override {
            if (!e.mods.isPopupMenu() && onOpen) onOpen();
        }
        void mouseDown(const MouseEvent& e) override {
            if (e.mods.isPopupMenu() && onPopup && onPopup()) return;
            TextButton::mouseDown(e);
        }
        void paintButton(Graphics& g,bool hovered,bool pressed) override {
            auto c=findColour(buttonColourId);
            g.fillAll(pressed?c.darker(.15f):hovered?c.brighter(.10f):c);
            g.setColour(c.contrasting());g.setFont(Font(13.f,Font::bold));
            g.drawFittedText(getButtonText(),getLocalBounds().reduced(5,0),Justification::centredLeft,1);
        }
    } name;
    TextButton active{"ON"},solo{"S"},armed{"REC"};
    Slider gain,pan,send;ComboBox bus;Array<int> busNumbers;
    Rectangle<int> rail,peakBox;
    te::AudioTrack* track()const{return app.edit&&!master?te::findAudioTrackForID(*app.edit,id):nullptr;}
    te::VolumeAndPanPlugin* volumePlugin() const {
        if(master&&app.edit)return app.edit->getMasterVolumePlugin().get();
        if(auto* t=track())return t->getVolumePlugin();
        return nullptr;
    }
    bool showGroupMenu() {
        auto* t=track();
        if (!t || !bool(t->state["pvlseGroupBus"])) return false;
        app.trackMenu(app.tracksList().indexOf(t));
        return true;
    }
    void select(){
        if(master){if(!app.masterSelected)app.selectMaster(false);}
        else if(auto* t=track())app.selectHeader(app.tracksList().indexOf(t),ModifierKeys());
    }
    MeterTap* tap()const{if(master)return &app.masterMeter;auto i=app.meters.find(id.toString());return i==app.meters.end()?nullptr:i->second.get();}
    static bool editingValue(Slider& slider){auto* editor=dynamic_cast<TextEditor*>(Component::getCurrentlyFocusedComponent());return editor&&slider.isParentOf(editor);}
    void readSend(te::AudioTrack& t){if(send.isMouseButtonDown()||editingValue(send))return;
        auto* s=t.getAuxSendPlugin(bus.getSelectedId()-1);const double v=s?channelui::percent(s->getGainDb()):0.;
        auto limit=std::max(100.,std::ceil(v));if(send.getMaximum()!=limit)send.setRange(0,limit,.1);
        send.setValue(v,dontSendNotification);}
    void bindParameter(Slider& control,bool volume){
        auto parameter=[this,volume]()->te::AutomatableParameter::Ptr{if(auto* v=volumePlugin())return volume?v->volParam:v->panParam;return {};};
        struct Gesture{bool active=false;float start=0;};auto state=std::make_shared<Gesture>();
        auto record=[this](te::AutomatableParameter& p,float from){
            auto to=p.getCurrentValue();if(from==to)return;
            app.edit->getUndoManager().perform(new DeviceParameterAction(*app.edit,{{p.getOwnerID(),p.paramID,from,to}}));
        };
        control.onDragStart=[this,state,parameter]{if(auto p=parameter()){app.transaction();state->active=true;state->start=p->getCurrentValue();p->parameterChangeGestureBegin();}};
        control.onValueChange=[this,state,parameter,volume,&control,record]{auto p=parameter();auto* v=volumePlugin();if(!v||!p)return;
            float old=p->getCurrentValue();if(!state->active){app.transaction();p->parameterChangeGestureBegin();}
            if(volume)v->setVolumeDb(float(control.getValue()));else v->setPan(float(control.getValue()));
            if(!state->active){p->parameterChangeGestureEnd();record(*p,old);}app.timeline.repaint();};
        control.onDragEnd=[state,parameter,record]{if(auto p=parameter();p&&state->active){p->parameterChangeGestureEnd();record(*p,state->start);}state->active=false;};
    }
};
MixConsole::MixConsole(Main& m):app(m),mainStrip(std::make_unique<Strip>(m,te::EditItemID{},true)){
    scroll.setViewedComponent(&channels,false);scroll.setScrollBarsShown(false,true);scroll.setScrollBarThickness(9);
    addAndMakeVisible(scroll);addAndMakeVisible(*mainStrip);
}
MixConsole::~MixConsole(){scroll.setViewedComponent(nullptr,false);}
void MixConsole::refresh(){
    if(!isVisible()||!app.edit)return;
    auto all=app.tracksList();Array<te::EditItemID> ids;Array<int> returns;
    for(auto* t:all){ids.add(t->itemID);if(t->state.hasProperty("pvlseReturn"))returns.add(int(t->state["pvlseReturn"]));}
    returns.sort();
    if(ids!=order){strips.clear();order=ids;for(auto id:order)channels.addAndMakeVisible(strips.add(new Strip(app,id,false)));resized();}
    auto visible=scroll.getViewArea();for(int i=0;i<strips.size();++i)if(visible.intersects(strips[i]->getBounds()))strips[i]->sync(all[i],returns);
    mainStrip->sync(nullptr,returns);
}
void MixConsole::updateMeters(){
    auto area=scroll.getViewArea();
    for(auto* strip:strips)if(area.intersects(strip->getBounds()))strip->repaint(0,68,strip->getWidth(),jmax(0,strip->getHeight()-89));
    mainStrip->repaint(0,68,mainStrip->getWidth(),jmax(0,mainStrip->getHeight()-89));
}
void MixConsole::resized(){
    auto r=getLocalBounds().reduced(3,0);mainStrip->setBounds(r.removeFromRight(stripWidth));scroll.setBounds(r);
    const int w=stripWidth*strips.size(),h=std::max(0,r.getHeight()-(w>r.getWidth()?scroll.getScrollBarThickness():0));
    channels.setSize(std::max(w,r.getWidth()),h);for(int i=0;i<strips.size();++i)strips[i]->setBounds(i*stripWidth,0,stripWidth,h);
}
