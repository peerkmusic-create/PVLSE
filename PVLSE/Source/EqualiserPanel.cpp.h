class EqualiserPanel final : public Component, private Timer {
    struct Skin final:LookAndFeel_V4 {
        Skin(){
            setColour(TextButton::textColourOffId,Colour(0xffeee6fa));setColour(TextButton::textColourOnId,Colours::white);
            setColour(ComboBox::backgroundColourId,Colour(0xff392657));setColour(ComboBox::outlineColourId,Colour(0xff615079));setColour(ComboBox::textColourId,Colour(0xffeee6fa));
            setColour(Slider::textBoxBackgroundColourId,Colour(0xff211331));setColour(Slider::textBoxOutlineColourId,Colour(0xff615079));setColour(Slider::textBoxTextColourId,Colour(0xffeee6fa));
            setColour(PopupMenu::backgroundColourId,Colour(0xff211331));setColour(PopupMenu::highlightedBackgroundColourId,Colour(0xff615079));
        }
        void drawButtonBackground(Graphics& g,Button& b,const Colour&,bool over,bool down) override {
            auto box=b.getLocalBounds();g.setColour(b.getToggleState()?Colour(0xff584178):over||down?Colour(0xff4f3e79):Colour(0xff291b42));g.fillRect(box);
            g.setColour(b.getToggleState()?Colour(0xffbffa00):Colour(0xff615079));g.drawRect(box);
        }
        void drawLinearSlider(Graphics& g,int x,int y,int w,int h,float pos,float,float,Slider::SliderStyle,Slider&) override {
            auto cy=y+h/2;g.setColour(Colour(0xff615079));g.fillRect(x,cy-1,w,2);
            g.setColour(Colour(0xffbffa00));g.fillRect(x,cy-1,jmax(0,int(pos)-x),2);g.fillRect(int(pos)-2,cy-6,4,12);
        }
    } skin;
    Main& app;
    te::Plugin::Ptr keep;
    EQ8& eq;
    const Colour ink{0xff211331}, paper{0xffeee6fa}, muted{0xffbeb1d4}, red{0xffbffa00}, gridLine{0xff43345d};
    ComboBox type, channel;
    TextButton on{"ACTIVA"}, second{"EDITAR B"}, adapt{"Q ADAPT."}, spectrum{"FFT"}, sub{"SUB 30,3 Hz"};
    std::array<TextButton,8> selectors;
    std::array<Slider,5> knobs;
    std::array<Label,5> captions;
    static constexpr int bins=EQ8::fftSize/2;
    dsp::FFT fft{12};
    EQ8::Frame captured {};
    std::array<float,EQ8::fftSize*2> fftWork {};
    std::array<float,bins> levels {}, nextLevels {};
    std::array<float,EQ8::fftSize> hann {};
    int selectedBand=0, bank=0, dragBand=-1, dragYParam=-1;
    float startQ=.707f;
    bool syncing=false;
    std::vector<DeviceParameterAction::Change> changes;
    std::vector<int> gestureIndices;
    const std::array<const char*,8> types {"Campana","Corte graves / 12 dB/oct","Corte graves / 48 dB/oct","Shelf graves","Muesca / notch","Shelf agudos","Corte agudos / 12 dB/oct","Corte agudos / 48 dB/oct"};
    int idx(EQ8::Field field) const { return EQ8::index(bank,selectedBand,field); }
    int sliderIndex(int i) const {
        if(i<3)return idx(static_cast<EQ8::Field>(i));
        return i==3?EQ8::scaleIndex:EQ8::trimIndex;
    }
    void begin(std::initializer_list<int> indices) {
        end(); app.transaction("Editar EQ 8"); changes.clear();gestureIndices.clear();
        for(int i:indices){
            auto p=eq.params[i]->parameter;
            changes.push_back({p->getOwnerID(),p->paramID,p->getCurrentValue(),p->getCurrentValue()});
            gestureIndices.push_back(i);p->parameterChangeGestureBegin();
        }
    }
    void put(int i,double value) {
        auto p=eq.params[i]->parameter;
        p->setParameter(p->valueRange.snapToLegalValue(jlimit(p->valueRange.start,p->valueRange.end,float(value))),sendNotification);
        app.autoParam=p;
    }
    void end() {
        bool modified=false;
        for(size_t n=0;n<changes.size();++n){
            auto p=eq.params[gestureIndices[n]]->parameter;
            p->parameterChangeGestureEnd();changes[n].after=p->getCurrentValue();
            modified|=changes[n].before!=changes[n].after;
        }
        if(modified&&app.edit)app.edit->getUndoManager().perform(new DeviceParameterAction(*app.edit,changes));
        changes.clear();gestureIndices.clear();
    }
    void discrete(int index,double v){begin({index});put(index,v);end();sync();}
    void sync(){
        ScopedValueSetter<bool> guard(syncing,true);
        const int mode=roundToInt(eq.val(EQ8::modeIndex));
        if(mode==0)bank=0;
        channel.setSelectedId(mode+1,dontSendNotification);
        second.setEnabled(mode!=0);second.setButtonText(mode==0?"L + R":mode==1?(bank?"DERECHA":"IZQUIERDA"):(bank?"SIDE":"MID"));
        second.setToggleState(bank!=0,dontSendNotification);
        type.setSelectedId(roundToInt(eq.val(idx(EQ8::shape)))+1,dontSendNotification);
        on.setToggleState(eq.val(idx(EQ8::enabled))>.5f,dontSendNotification);
        adapt.setToggleState(eq.val(EQ8::adaptiveIndex)>.5f,dontSendNotification);
        for(int i=0;i<5;++i)if(!knobs[i].isMouseButtonDown())knobs[i].setValue(eq.val(sliderIndex(i)),dontSendNotification);
        knobs[1].setEnabled(pvlseEq::hasGain(type.getSelectedId()-1));
        for(int n=0;n<8;++n){
            selectors[n].setToggleState(n==selectedBand,dontSendNotification);
            selectors[n].setAlpha(eq.val(EQ8::index(bank,n,EQ8::enabled))>.5f?1.f:.55f);
        }
        repaint();
    }
    void updateSpectrum(){
        if(!spectrum.getToggleState())return;
        const bool fresh=eq.takeFrame(captured);
        if(fresh){
            nextLevels.fill(0);
            for(const auto& lane:captured){
                for(int n=0;n<EQ8::fftSize;++n)fftWork[n]=lane[n]*hann[n];
                fft.performFrequencyOnlyForwardTransform(fftWork.data(),true);
                for(int k=0;k<bins;++k)nextLevels[k]=jmax(nextLevels[k],fftWork[k]*(4.f/EQ8::fftSize));
            }
        }
        for(int k=0;k<bins;++k)levels[k]=jmax(levels[k]*.90f,fresh?nextLevels[k]:0.f);
    }
    void timerCallback() override {updateSpectrum();sync();}
    float xx(double hz) const {auto a=plot();return a.getX()+a.getWidth()*float(std::log(jlimit(20.,20000.,hz)/20.)/std::log(1000.));}
    float yy(double db) const {auto a=plot();return a.getCentreY()-a.getHeight()*float(db/48.);}
    double frequencyAt(float x) const {auto a=plot();return 20.*std::pow(1000.,jlimit(0.f,1.f,(x-a.getX())/a.getWidth()));}
    std::array<pvlseEq::Design,8> designs(int side,double rate) const {
        std::array<pvlseEq::Design,8> result;
        for(int n=0;n<8;++n) result[n]=pvlseEq::design(eq.band(side,n),rate);
        return result;
    }
    static double response(const std::array<pvlseEq::Design,8>& ds,double f,double rate,double trim){
        const auto z=std::polar(1.,-2*pvlseEq::pi*f/rate);
        double g=1;for(auto& d:ds)g*=d.magnitude(z);
        return trim+Decibels::gainToDecibels(g,-150.);
    }
public:
    EqualiserPanel(Main& owner,EQ8& device):app(owner),keep(&device),eq(device){
        setLookAndFeel(&skin);for(int n=0;n<EQ8::fftSize;++n)hann[n]=float(.5-.5*std::cos(2*pvlseEq::pi*n/EQ8::fftSize));
        for(int n=0;n<8;++n){
            type.addItem(String::fromUTF8(types[n]),n+1);
            auto& b=selectors[n];b.setButtonText("0"+String(n+1));addAndMakeVisible(b);
            b.onClick=[this,n]{selectedBand=n;sync();};
        }
        for(auto* c:{&type,&channel})addAndMakeVisible(*c);
        channel.addItemList({"Stereo","L / R","M / S"},1);
        for(auto* b:{&on,&second,&adapt,&spectrum,&sub})addAndMakeVisible(*b);
        on.onClick=[this]{auto i=idx(EQ8::enabled);discrete(i,eq.val(i)>.5f?0:1);};
        type.onChange=[this]{if(!syncing)discrete(idx(EQ8::shape),type.getSelectedId()-1);};
        channel.onChange=[this]{if(!syncing)discrete(EQ8::modeIndex,channel.getSelectedId()-1);};
        second.onClick=[this]{bank=1-bank;sync();};
        adapt.onClick=[this]{discrete(EQ8::adaptiveIndex,eq.val(EQ8::adaptiveIndex)>.5f?0:1);};
        spectrum.setClickingTogglesState(true);
        spectrum.setToggleState(bool(eq.state.getProperty("showSpectrum",true)),dontSendNotification);
        spectrum.onClick=[this]{bool v=spectrum.getToggleState();eq.state.setProperty("showSpectrum",v,nullptr);eq.watching.store(v);levels.fill(0);};
        eq.watching.store(spectrum.getToggleState());
        sub.onClick=[this]{applySubCut();};
        const char* names[]={"FRECUENCIA","GANANCIA","Q","ESCALA","SALIDA"};
        const char* units[]={" Hz"," dB",""," %"," dB"};
        for(int n=0;n<5;++n){
            auto& l=captions[n];addAndMakeVisible(l);l.setText(names[n],dontSendNotification);l.setFont(Font(11,Font::bold));l.setColour(Label::textColourId,muted);
            auto& s=knobs[n];addAndMakeVisible(s);s.setSliderStyle(Slider::LinearHorizontal);s.setTextBoxStyle(Slider::TextBoxRight,false,78,23);
            if(n==0){s.setRange(20,20000,.1);s.setSkewFactorFromMidPoint(632.46);}
            if(n==1||n==4)s.setRange(-24,24,.01);
            if(n==2){s.setRange(.1,12,.001);s.setSkewFactorFromMidPoint(1.);}
            if(n==3)s.setRange(-200,200,.1);
            s.setTextValueSuffix(units[n]);
            s.valueFromTextFunction=[](String t){return t.replaceCharacter(',','.').getDoubleValue();};
            s.onDragStart=[this,n]{begin({sliderIndex(n)});};
            s.onDragEnd=[this]{end();};
            s.onValueChange=[this,n]{if(syncing)return;const int i=sliderIndex(n);if(changes.empty())discrete(i,knobs[n].getValue());else put(i,knobs[n].getValue());};
        }
        setSize(954,314);sync();startTimerHz(24);
    }
    ~EqualiserPanel() override { stopTimer();setLookAndFeel(nullptr);eq.watching.store(false);for(auto i:gestureIndices)eq.params[i]->parameter->parameterChangeGestureEnd(); }
    void applySubCut(){
        selectedBand=0;
        const auto t=idx(EQ8::shape),f=idx(EQ8::frequency),q=idx(EQ8::quality),e=idx(EQ8::enabled);
        begin({t,f,q,e});put(t,pvlseEq::highPass48);put(f,30.3);put(q,.72);put(e,1);end();sync();
    }
    Rectangle<float> plot() const {return {44,55,float(getWidth()-282),float(getHeight()-123)};}
    Point<float> node(int n) const {
        auto b=eq.band(bank,n);
        double y=pvlseEq::hasGain(b.shape)?jlimit(-24.,24.,b.gain):b.shape==pvlseEq::notch?0.:Decibels::gainToDecibels(pvlseEq::design(b,eq.sr.load()).magnitude(std::polar(1.,-2*pvlseEq::pi*jmin(b.hz,eq.sr.load()*.495)/eq.sr.load())),-100.);
        return {xx(b.hz),jlimit(plot().getY()+5,plot().getBottom()-5,yy(y))};
    }
    double responseDb(double f) const {double rate=eq.sr.load();return response(designs(bank,rate),f,rate,eq.val(EQ8::trimIndex));}
    void resized() override {
        const auto r=getWidth()-213;
        channel.setBounds(getWidth()-429,9,92,27);second.setBounds(getWidth()-331,9,94,27);
        adapt.setBounds(r,9,91,27);spectrum.setBounds(r+97,9,85,27);
        type.setBounds(r,61,195,26);on.setBounds(r,92,78,25);sub.setBounds(r+82,92,113,25);
        for(int n=0;n<5;++n){int y=125+33*n;captions[n].setBounds(r,y,78,26);knobs[n].setBounds(r+77,y,121,26);}
        for(int n=0;n<8;++n){const int width=(int(plot().getWidth())+30)/8;selectors[n].setBounds(15+n*width,getHeight()-38,width-5,25);}
    }
    void paint(Graphics& g) override {
        g.fillAll(ink);g.setColour(red);g.fillRect(0,0,getWidth(),3);g.setColour(paper);g.setFont(Font(21,Font::bold));
        g.drawText("EQ EIGHT",18,5,220,32,Justification::centredLeft);
        g.setColour(gridLine);g.drawHorizontalLine(42,0,float(getWidth()));g.drawVerticalLine(getWidth()-226,51,float(getHeight()-12));
        g.setColour(muted);g.setFont(Font(10,Font::bold));g.drawText("BANDA  0"+String(selectedBand+1),getWidth()-213,42,120,18,Justification::centredLeft);
        const auto a=plot();const auto rate=eq.sr.load();g.setColour(Colour(0xff180f2b));g.fillRect(a);
        for(int db:{-24,-12,0,12,24}){g.setColour(db==0?muted:gridLine);g.drawHorizontalLine(roundToInt(yy(db)),a.getX(),a.getRight());g.setColour(muted);g.drawText(String(db),4,int(yy(db))-7,32,14,Justification::centredRight);}
        for(int hz:{20,30,50,100,200,500,1000,2000,5000,10000,20000}){
            const auto x=xx(hz);g.setColour(gridLine);g.drawVerticalLine(roundToInt(x),a.getY(),a.getBottom());
            if(hz==30)continue;g.setColour(muted);g.drawText(hz>=1000?String(hz/1000)+"k":String(hz),int(x)-17,int(a.getBottom())+3,34,14,Justification::centred);
        }
        {Graphics::ScopedSaveState clip(g);g.reduceClipRegion(a.toNearestInt());
        if(spectrum.getToggleState()){
            Path spectrumPath;spectrumPath.startNewSubPath(a.getX(),a.getBottom());
            for(int x=0;x<=int(a.getWidth());x+=2){
                double k=frequencyAt(a.getX()+x)*EQ8::fftSize/rate;
                double kn=frequencyAt(a.getX()+x+2)*EQ8::fftSize/rate;
                int low=jlimit(0,bins-1,int(k)),high=jlimit(low,bins-1,int(kn));
                float amp=jmap(float(k-std::floor(k)),levels[low],levels[jmin(low+1,bins-1)]);
                for(int i=low+1;i<=high;++i)amp=jmax(amp,levels[i]);
                float db=Decibels::gainToDecibels(amp,-84.f);
                spectrumPath.lineTo(a.getX()+x,a.getBottom()-jlimit(0.f,1.f,(db+84.f)/84.f)*a.getHeight());
            }
            spectrumPath.lineTo(a.getRight(),a.getBottom());spectrumPath.closeSubPath();g.setColour(Colour(0xff81c6f6).withAlpha(.45f));g.fillPath(spectrumPath);
        }
        auto drawCurve=[&](int side,Colour colour,float weight){
            auto ds=designs(side,rate);Path path;const auto trim=eq.val(EQ8::trimIndex);
            for(int x=0;x<=int(a.getWidth());x+=2){auto hz=frequencyAt(a.getX()+x);if(hz>=rate*.5)break;auto y=yy(response(ds,hz,rate,trim));if(x==0)path.startNewSubPath(a.getX(),y);else path.lineTo(a.getX()+x,y);}
            g.setColour(colour);g.strokePath(path,PathStrokeType(weight));
        };
        if(roundToInt(eq.val(EQ8::modeIndex))!=0)drawCurve(1-bank,muted,1);
        drawCurve(bank,red,2.4f);}
        auto drawNode=[&](int n){
            if(!eq.band(bank,n).enabled && n!=selectedBand)return;
            auto p=node(n);auto box=Rectangle<float>(17,17).withCentre(p);
            g.setColour(n==selectedBand?red:ink);g.fillRect(box);g.setColour(n==selectedBand?paper:muted);g.drawRect(box,1.f);
            g.setColour(n==selectedBand?ink:paper);g.setFont(Font(11,Font::bold));g.drawText(String(n+1),box,Justification::centred);
        };
        for(int n=0;n<8;++n)if(n!=selectedBand)drawNode(n);drawNode(selectedBand);
    }
    void mouseDown(const MouseEvent& e) override {
        if(!plot().expanded(9.f).contains(e.position))return;
        int closest=-1;float distance=16;
        for(int n=0;n<8;++n){if(!eq.band(bank,n).enabled&&n!=selectedBand)continue;auto d=e.position.getDistanceFrom(node(n));if(d<distance){distance=d;closest=n;}}
        if(closest<0)return;selectedBand=dragBand=closest;
        const auto f=idx(EQ8::frequency);
        const bool useQ=e.mods.isAltDown()||!pvlseEq::hasGain(roundToInt(eq.val(idx(EQ8::shape))));
        dragYParam=idx(useQ?EQ8::quality:EQ8::gain);startQ=eq.val(idx(EQ8::quality));
        begin({f,dragYParam});sync();
    }
    void mouseDrag(const MouseEvent& e) override {
        if(dragBand<0)return;put(idx(EQ8::frequency),frequencyAt(e.position.x));
        if(dragYParam==idx(EQ8::quality))put(dragYParam,startQ*std::pow(2.,-e.getDistanceFromDragStartY()/42.));
        else if(std::abs(eq.val(EQ8::scaleIndex))>.01f)put(dragYParam,48.*(plot().getCentreY()-e.position.y)/plot().getHeight()*100./eq.val(EQ8::scaleIndex));
        sync();
    }
    void mouseUp(const MouseEvent&) override {if(dragBand>=0)end();dragBand=-1;}
    void mouseWheelMove(const MouseEvent& e,const MouseWheelDetails& w) override {
        if(!plot().contains(e.position))return;
        auto i=idx(EQ8::quality);discrete(i,eq.val(i)*std::pow(2.,w.deltaY));
    }
};
