// The row owns editors only. Reordering moves the existing cells and never
// reparents, reconstructs or serialises the audio processor.
class DeviceRow final : public Component, private Timer {
public:
    struct Cell final : Component {
        te::Plugin::Ptr plugin;
        Viewport view;
        std::unique_ptr<DeviceEditorHost> host;
        bool generic=false, folded=false;
        explicit Cell(te::Plugin::Ptr p):plugin(p) {
            addAndMakeVisible(view);view.setScrollBarThickness(9);
            view.setScrollBarsShown(true,false);
            setInterceptsMouseClicks(false,true);
        }
        ~Cell()override {view.setViewedComponent(nullptr,false);}
        void clear(){
            view.setViewedComponent(nullptr,false);host.reset();
        }
        void mount(std::unique_ptr<Component> editor,bool isGeneric) {
            clear();generic=isGeneric;
            if(dynamic_cast<EQ8*>(plugin.get()))editor->getProperties().set("fitHeight",true);
            if(dynamic_cast<KickInstrument*>(plugin.get())&&!generic){
                editor->getProperties().set("pvlseDock",true);
                editor->setSize(804,264);
            }
            host=std::make_unique<DeviceEditorHost>(plugin,std::move(editor),!generic);
            view.setViewedComponent(host.get(),false);
        }
        void resized()override{
            view.setVisible(!folded);
            if(folded||!host)return;
            view.setBounds(2,26,getWidth()-4,jmax(0,getHeight()-28));
            const int w=jmax(120,view.getWidth()-10);
            if(generic)host->editor()->setSize(w,host->editor()->getHeight());
            host->fit(w,view.getHeight());
        }
    };
    Main& app;
    std::vector<std::unique_ptr<Cell>> cells;
    String dragId;
    int slot=-1, cursorX=0;
    explicit DeviceRow(Main& owner):app(owner) {}
    ~DeviceRow()override{stopTimer();}
    bool floating(te::Plugin* p)const{
        for(auto* w:app.windows)if(w->keep.get()==p)return true;
        return false;
    }
    void sync(){
        auto old=std::move(cells);cells.clear();
        const auto order=app.deviceOrder();
        for(int index:order){
            te::Plugin::Ptr p=app.currentPlugins()[index];
            std::unique_ptr<Cell> cell;
            for(auto& c:old)if(c&&c->plugin==p){cell=std::move(c);break;}
            if(!cell){cell=std::make_unique<Cell>(p);addAndMakeVisible(*cell);cell->addMouseListener(this,true);}
            cell->folded=app.foldedDevices.count(p->itemID.toString())!=0;
            const bool generic=(index==app.chain.getSelectedItemIndex()&&app.showDeviceParameters)
                               ||(floating(p.get())&&!dynamic_cast<te::ExternalPlugin*>(p.get()));
            if(!cell->host||!cell->host->editor()||cell->generic!=generic){
                cell->clear();
                if(generic){
                    auto params=std::make_unique<Params>(p);
                    params->onParam=[this](auto par){app.chooseAutomationParameter(par);};
                    cell->mount(std::move(params),true);
                }else if(auto editor=app.makeDeviceEditor(p))cell->mount(std::move(editor),false);
            }
            cells.push_back(std::move(cell));
        }
        layout(true);
    }
    void layout(bool reveal){
        int x=0, left=-1, right=-1;
        const int vw=jmax(320,app.devices.getWidth()-4);
        const int h=jmax(100,app.devices.getHeight()-14);
        app.devicePanel=nullptr;app.parameters=nullptr;
        for(auto& c:cells){
            int width=jlimit(570,825,vw/2-3);
            if(dynamic_cast<te::ExternalPlugin*>(c->plugin.get())||c->generic)width=548;
            if(c->host&&c->host->editor()&&bool(c->host->editor()->getProperties()["fitRackViewport"]))width=850;
            if(!app.flLayout&&c->host&&c->host->editor()&&!c->generic){
                auto* editor=c->host->editor();
                if(bool(editor->getProperties()["fitHeight"])&&!bool(editor->getProperties()["fitRackViewport"])){
                    float ratio=float(editor->getWidth())/jmax(1,editor->getHeight());
                    width=jlimit(360,width,roundToInt(jmax(150,h-29)*ratio)+15);
                }
            }
            if(c->folded)width=38;
            c->setBounds(x,0,width,h);c->resized();
            if(app.currentPlugins().indexOf(c->plugin.get())==app.chain.getSelectedItemIndex()){
                left=x;right=x+width;
                if(c->generic&&c->host)app.parameters=dynamic_cast<Params*>(c->host->editor());
                else app.devicePanel=c->host.get();
            }
            x+=width+5;
        }
        setSize(jmax(vw,x-5),h);
        if(reveal&&left>=0){
            int scroll=app.devices.getViewPositionX();
            if(left<scroll)scroll=left;
            else if(right>scroll+vw)scroll=jmax(left,right-vw);
            app.devices.setViewPosition(scroll,0);
        }
        repaint();
    }
    void paint(Graphics& g)override{
 const auto& skin=palette::dock(app.flLayout);

        g.fillAll(skin.bg);
        if(!app.flLayout){
            int x=cells.empty()?0:cells.back()->getRight()+5;
            if(getWidth()-x>180){
                auto area=Rectangle<int>(x,0,getWidth()-x,getHeight());
                g.setColour(skin.panel);g.fillRect(area);
                bool needs=app.track()&&bool(app.track()->state["pvlseMidi"])&&!app.masterSelected;
                for(auto& c:cells)if(c->plugin->isSynth())needs=false;
                g.setColour(skin.text.withAlpha(.74f));g.setFont(13);
                g.drawFittedText(needs?String::fromUTF8("Suelta aquí un instrumento o una muestra"):String::fromUTF8("Deposita aquí los efectos de audio"),area.reduced(8),Justification::centred,1);
            }
        }
        for(auto& c:cells){
            const bool selected=app.currentPlugins().indexOf(c->plugin.get())==app.chain.getSelectedItemIndex();
            auto r=c->getBounds();
            g.setColour(selected?skin.blue:skin.line);
            g.drawRect(r);
            g.fillRect(r.withHeight(24));
            g.setColour(selected?skin.ink:skin.text);g.setFont(Font(12,Font::bold));
            const int x=r.getX();
            Path arrow;
            if(c->folded)arrow.addTriangle(x+14.f,7.f,x+14.f,17.f,x+22.f,12.f);
            else arrow.addTriangle(x+9.f,9.f,x+19.f,9.f,x+14.f,16.f);
            g.fillPath(arrow);
            if(c->folded){
                Graphics::ScopedSaveState save(g);g.setColour(skin.text);
                g.addTransform(AffineTransform::rotation(-MathConstants<float>::halfPi).translated(float(x),float(r.getBottom()-5)));
                g.drawText(c->plugin->getName(),0,0,r.getHeight()-36,38,Justification::centredLeft);
                continue;
            }
            g.drawText(c->plugin->getName(),x+29,0,r.getWidth()-(app.flLayout?140:264),24,Justification::centredLeft);
            if(!app.flLayout){
                g.setFont(Font(11,Font::bold));
                g.drawText(c->generic?"INTERFAZ":String::fromUTF8("PARÁMETROS"),r.getRight()-232,0,85,24,Justification::centred);
                g.setFont(Font(17,Font::bold));g.drawText(String::fromUTF8("×"),r.getRight()-141,0,24,24,Justification::centred);
                g.setFont(Font(12,Font::bold));
            }
            g.drawText("VENTANA",r.getRight()-85,0,74,24,Justification::centredRight);
            g.setColour(c->plugin->isEnabled()?skin.accent:skin.dim);
            g.fillEllipse(float(r.getRight()-98),8.f,8.f,8.f);
        }
    }
    void paintOverChildren(Graphics& g)override{
        if(slot<0)return;
        g.setColour(palette::orange);
        g.fillRect(slot==int(cells.size())?getWidth()-4:jmax(0,cells[size_t(slot)]->getX()-3),0,3,getHeight());
    }
    void mouseDown(const MouseEvent& e)override{
        const auto pt=e.getEventRelativeTo(this).getPosition();
        dragId.clear();slot=-1;stopTimer();
        for(auto& c:cells)if(c->getBounds().contains(pt)){
            auto* p=c->plugin.get();const int index=app.currentPlugins().indexOf(p);
            if(index<0)return;
            const int x=pt.x-c->getX();auto id=p->itemID.toString();
            app.focus=Main::device;
            if(app.chain.getSelectedItemIndex()!=index){
                app.chain.setSelectedItemIndex(index,dontSendNotification);
                app.bypassFx.setToggleState(p->isEnabled(),dontSendNotification);
                app.showDeviceParameters=c->generic;
                app.parameterView.setToggleState(c->generic,dontSendNotification);
                layout(false);app.pluginStrip.repaint();
            }
            if(pt.y>=25&&!c->folded)return;
            if(e.mods.isPopupMenu()){app.pluginMenu(index);return;}
            if(c->folded||x<26){
                if(!app.foldedDevices.erase(id))app.foldedDevices.insert(id);
                c->folded=!c->folded;layout(true);return;
            }
            if(x>c->getWidth()-85){
                MessageManager::callAsync([safe=Component::SafePointer<Main>(&app),id]{
                    if(safe&&safe->edit)for(int n:safe->deviceOrder())if(safe->currentPlugins()[n]->itemID.toString()==id){
                        safe->chain.setSelectedItemIndex(n,dontSendNotification);safe->openDevice();return;
                    }
                });return;
            }
            if(x>c->getWidth()-111){
                if(p->canBeDisabled()){app.transaction();p->setEnabled(!p->isEnabled());app.bypassFx.setToggleState(p->isEnabled(),dontSendNotification);}
                repaint();app.pluginStrip.repaint();return;
            }
            if(!app.flLayout&&x>c->getWidth()-232){
                bool remove=x>c->getWidth()-145;
                MessageManager::callAsync([safe=Component::SafePointer<Main>(&app),id,remove]{
                    if(safe&&safe->edit)for(int n:safe->deviceOrder())if(safe->currentPlugins()[n]->itemID.toString()==id){
                        if(remove)safe->removeDevice(n);
                        else{
                            safe->chain.setSelectedItemIndex(n,dontSendNotification);
                            safe->showDeviceParameters=!safe->showDeviceParameters;safe->refreshDevicePanel();
                        }
                        return;
                    }
                });return;
            }
            dragId=id;return;
        }
    }
    void updateSlot(){
        int x=cursorX+app.devices.getViewPositionX();slot=0;
        for(auto& c:cells)if(x>c->getBounds().getCentreX())++slot;
        repaint();
    }
    void mouseDrag(const MouseEvent& e)override{
        if(dragId.isEmpty()||e.getDistanceFromDragStart()<5)return;
        cursorX=e.getEventRelativeTo(&app.devices).x;updateSlot();startTimerHz(30);
    }
    void timerCallback()override{
        int d=cursorX<25?-18:cursorX>app.devices.getWidth()-25?18:0;
        if(d){app.devices.setViewPosition(app.devices.getViewPositionX()+d,0);updateSlot();}
    }
    void mouseUp(const MouseEvent&)override{
        auto id=dragId;int to=slot;stopTimer();dragId.clear();slot=-1;repaint();
        if(to<0||id.isEmpty())return;
        for(int n:app.deviceOrder())if(app.currentPlugins()[n]->itemID.toString()==id){app.reorderDevice(n,to);return;}
    }
};
