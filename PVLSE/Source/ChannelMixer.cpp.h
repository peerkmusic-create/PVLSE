ChannelMixer::SendCell::SendCell(ChannelMixer& owner,int number):mixer(owner),bus(number) {
    knob.setName("Envio "+channelui::letter(bus));
    knob.setSliderStyle(Slider::RotaryHorizontalVerticalDrag);
    knob.setTextBoxStyle(Slider::TextBoxRight,false,50,17);
    knob.setRange(0.,100.,0.1);knob.setTextValueSuffix(" %");
    knob.setNumDecimalPlacesToDisplay(1);
    knob.setDoubleClickReturnValue(true,0);
    knob.onDragStart=[this]{mixer.app.transaction();};
    knob.onValueChange=[this]{mixer.applySend(bus,float(knob.getValue()));};
    addAndMakeVisible(knob);
}
void ChannelMixer::SendCell::paint(Graphics& g) {
    g.setColour(palette::text);g.setFont(Font(11,Font::bold));
    g.drawText(channelui::letter(bus),0,0,getWidth(),15,Justification::centred);
    g.setColour(palette::dim);g.setFont(10);
    g.drawText(channelui::dbLabel(gainDb),0,getHeight()-13,getWidth(),13,Justification::centred);
}
void ChannelMixer::SendCell::resized(){knob.setBounds(getLocalBounds().withTrimmedTop(11).withTrimmedBottom(11));}

ChannelMixer::ChannelMixer(Main& a):app(a) {
    addAndMakeVisible(app.volume);addAndMakeVisible(app.pan);
    addAndMakeVisible(sendView);addAndMakeVisible(addReturn);
    sendView.setViewedComponent(&sendRow,false);
    sendView.setScrollBarsShown(false,true);sendView.setScrollBarThickness(7);
    addReturn.setName("Crear retorno");
    addReturn.onClick=[this]{app.createReturn(false);refresh();};
    app.volume.setName("Volumen del canal");
    app.volume.setSliderStyle(Slider::LinearHorizontal);
    app.volume.setTextBoxStyle(Slider::TextBoxRight,false,70,23);
    app.volume.setNormalisableRange(NormalisableRange<double>(-100.,6.,
        [](double,double,double p){return mixfader::db(p);},
        [](double,double,double db){return mixfader::position(db);}));
    app.volume.textFromValueFunction=[](double db){return channelui::dbLabel(float(db));};
    app.volume.valueFromTextFunction=[](const String& text){return text.containsIgnoreCase("inf")||text.contains(String::fromUTF8("∞"))?-100.:text.getDoubleValue();};
    app.volume.setDoubleClickReturnValue(true,0);
    app.pan.setName("Panorama del canal");app.pan.setSliderStyle(Slider::RotaryHorizontalVerticalDrag);
    app.pan.setTextBoxStyle(Slider::TextBoxBelow,false,58,16);
    app.pan.textFromValueFunction=[](double v){return v==0?String("C"):String(roundToInt(std::abs(v)*100))+(v<0?" L":" R");};
    app.pan.valueFromTextFunction=[](const String& text){auto n=text.getDoubleValue()/100.;return text.containsIgnoreCase("L")?-std::abs(n):n;};
    app.pan.setDoubleClickReturnValue(true,0);
    busGain.setName("Intensidad del bus");busGain.setSliderStyle(Slider::RotaryHorizontalVerticalDrag);
    busGain.setTextBoxStyle(Slider::TextBoxBelow,false,64,16);
    busGain.setRange(0.,double(channelui::percent(6.f)),.01);busGain.setNumDecimalPlacesToDisplay(1);
    busGain.setTextValueSuffix(" %");busGain.setDoubleClickReturnValue(true,100.);
    busGain.onDragStart=[this]{app.transaction();};
    busGain.onValueChange=[this]{
        auto* t=app.track();
        if(!app.syncing&&t&&(bool(t->state["pvlseBus"])||t->state.hasProperty("pvlseReturn"))){
            t->getVolumePlugin()->setVolumeDb(channelui::decibels(float(busGain.getValue())));
            refresh();app.timeline.repaint();
        }
    };
    addChildComponent(busGain);
    app.volume.updateText();app.pan.updateText();
}
void ChannelMixer::applySend(int bus,float percent) {
    auto* source=app.track();
    if(!source||source->state.hasProperty("pvlseReturn"))return;
    te::AudioTrack* target=nullptr;
    for(auto* t:app.tracksList())if(t->state.hasProperty("pvlseReturn")&&int(t->state["pvlseReturn"])==bus){target=t;break;}
    if(!target&&bus==0&&percent>0)target=app.createReturn(false);
    if(!target)return;
    if(auto* existing=source->getAuxSendPlugin(bus))existing->setGainDb(channelui::decibels(percent));
    else if(percent>0)app.setSend(source,target,channelui::decibels(percent),false);
    app.timeline.repaint();
}
Slider* ChannelMixer::sendControl(int bus)const {
    for(auto* cell:sends)if(cell->bus==bus)return &cell->knob;
    return nullptr;
}
void ChannelMixer::refresh() {
    if(!app.edit)return;
    auto* track=app.track();
    auto* channel=app.channelVolume();
    if(!channel)return;
    ScopedValueSetter<bool> updating(app.syncing,true);
    auto name=track?track->getName():String("MASTER");
    auto label=String("VOLUMEN");
    const bool bus=track&&(bool(track->state["pvlseBus"])||track->state.hasProperty("pvlseReturn"));
    if(busGain.isVisible()!=bus){busGain.setVisible(bus);resized();repaint();}
    if(bus&&!busGain.isMouseButtonDown())busGain.setValue(channelui::percent(channel->getVolumeDb()),dontSendNotification);
    if(name!=channelName||label!=volumeName){channelName=name;volumeName=label;repaint();}
    if(!app.volume.isMouseButtonDown())app.volume.setValue(channel->getVolumeDb(),dontSendNotification);
    if(!app.pan.isMouseButtonDown())app.pan.setValue(channel->getPan(),dontSendNotification);
    const bool show=app.showSends&&track&&!track->state.hasProperty("pvlseReturn");
    Array<int> buses;
    if(show){
        for(auto* ret:app.tracksList())if(ret->state.hasProperty("pvlseReturn"))buses.add(int(ret->state["pvlseReturn"]));
        buses.sort();if(buses.isEmpty())buses.add(0);
    }
    bool changed=buses.size()!=sends.size();
    for(int i=0;!changed&&i<buses.size();++i)changed=sends[i]->bus!=buses[i];
    if(changed){
        sends.clear();
        for(int bus:buses)sendRow.addAndMakeVisible(sends.add(new SendCell(*this,bus)));
        sendView.setVisible(show);addReturn.setVisible(show);resized();repaint();
    }
    sendView.setVisible(show);addReturn.setVisible(show);
    for(auto* cell:sends){
        auto* send=track->getAuxSendPlugin(cell->bus);
        const float gain=send?send->getGainDb():-100.f;
        if(cell->gainDb!=gain){cell->gainDb=gain;cell->repaint();}
        const double value=channelui::percent(gain);
        if(!cell->knob.isMouseButtonDown()){
            const auto maximum=jmax(100.,std::ceil(value));
            if(cell->knob.getMaximum()!=maximum)cell->knob.setRange(0.,maximum,.1);
            cell->knob.setValue(value,dontSendNotification);
        }
    }
}
void ChannelMixer::resized() {
    int width=getWidth();panX=jlimit(135,235,width/3);const int controlsEnd=panX+78+(busGain.isVisible()?72:0);
    sendsX=jmax(controlsEnd,width-48-88*sends.size());
    app.volume.setBounds(6,20,panX-12,34);app.pan.setBounds(panX,13,66,getHeight()-14);
    busGain.setBounds(panX+72,13,66,getHeight()-14);
    sendView.setBounds(sendsX,3,jmax(0,width-sendsX-48),getHeight()-5);
    addReturn.setBounds(width-32,23,27,26);
    int rowWidth=sends.size()*88;
    int h=sendView.getHeight()-(rowWidth>sendView.getWidth()?sendView.getScrollBarThickness():0);
    sendRow.setSize(rowWidth,jmax(0,h));
    for(int i=0;i<sends.size();++i)sends[i]->setBounds(88*i,0,86,sendRow.getHeight());
}
void ChannelMixer::paint(Graphics& g) {
    g.fillAll(palette::panel);g.setColour(palette::text);g.setFont(Font(12,Font::bold));
    g.drawText(channelName,8,1,panX-15,16,Justification::centredLeft);
    g.setColour(palette::dim);g.setFont(10);
    
    g.drawText("PAN",panX,1,66,15,Justification::centred);
    if(busGain.isVisible())g.drawText("BUS %",panX+72,1,66,15,Justification::centred);
    if(sendView.isVisible()){
        g.setColour(palette::line);g.drawVerticalLine(sendsX-4,4.f,float(getHeight()-4));
        g.setColour(palette::dim);g.setFont(9);
        g.drawText(String::fromUTF8("ENVÍOS"),getWidth()-47,8,44,17,Justification::centred);
    }
}
