// Run inside the real DAW with a new session and a two-tone WAV fixture.
newProject(false);selectHeader(0,{});browser.refresh();
auto listed=[&](String type){for(const auto& item:browser.items)if(item.type==type)return true;return false;};
check(listed("pvlse_midi_extract")&&!listed("pvlse_station")&&!listed("pvlse_sphera"),"Catalogo nativo actualizado");
auto source=dir.getChildFile("Capas.wav");
auto samplerSlot=edit->getPluginCache().createNewPlugin(te::SamplerPlugin::xmlTypeName,{});
auto* sampler=dynamic_cast<te::SamplerPlugin*>(samplerSlot.get());
check(sampler!=nullptr,"Sampler nativo disponible");
if(sampler){
    auto& chainList=track()->pluginList;chainList.insertPlugin(samplerSlot,0,nullptr);
    sampler->addSound(source.getFullPathName(),"Primera",0.,.85,0.f);
    sampler->addSound(source.getFullPathName(),"Segunda",1.,.85,0.f);
    showDetail=true;detailMidi=false;refreshChain(chainList.indexOf(sampler));
    auto* panel=devicePanel?dynamic_cast<SamplerPanel*>(devicePanel->editor()):nullptr;
    check(panel!=nullptr,"Panel real del sampler abierto");
    if(panel){
        panel->layers.setSelectedId(2,sendNotificationSync);
        auto pos=panel->waveBounds().getCentre().toFloat();auto now=Time::getCurrentTime();
        MouseEvent right(Desktop::getInstance().getMainMouseSource(),pos,ModifierKeys(ModifierKeys::rightButtonModifier),1.f,0.f,0.f,0.f,0.f,panel,panel,now,pos,now,1,false);
        panel->mouseDown(right);MessageManager::getInstance()->runDispatchLoopUntil(80);
        auto* menu=Component::getCurrentlyModalComponent();check(menu!=nullptr,"Clic derecho en la muestra abre su menu");
        if(menu){menu->keyPressed(KeyPress(KeyPress::downKey));menu->keyPressed(KeyPress(KeyPress::returnKey));}
        MessageManager::getInstance()->runDispatchLoopUntil(140);
    }
    auto* bridge=dynamic_cast<CatalogPlugin*>(chainList[chainList.indexOf(sampler)+1]);
    auto* extractor=bridge?dynamic_cast<ExtractProcessor*>(bridge->processor.get()):nullptr;
    check(extractor&&devicePanel&&devicePanel->plugin()==bridge,"La opcion del menu abre el editor del efecto nativo tras el sampler");
    if(extractor){
        auto wait=[&]{auto end=Time::getMillisecondCounterHiRes()+12000.;while(extractor->progress()>=0&&Time::getMillisecondCounterHiRes()<end)MessageManager::getInstance()->runDispatchLoopUntil(10);};
        wait();uint64_t rev=0;auto state=extractor->snapshot(rev);
        check(state.path==source.getFullPathName()&&std::abs(state.sourceStart-1.)<.003&&std::abs(state.seconds-.85)<.003,"Analiza directamente el tramo de la segunda capa");
        check(!state.edited.empty(),"La extraccion de acordes produce notas MIDI");
        extractor->analyse(source,extract::Mode::melody,.5f,state.sourceStart,state.sourceLength);wait();state=extractor->snapshot(rev);
        check(std::any_of(state.edited.begin(),state.edited.end(),[](auto n){return n.key==72;})&&std::none_of(state.edited.begin(),state.edited.end(),[](auto n){return n.key==60;}),"Melodia detecta el Do de la capa elegida y excluye la primera octava");
        auto bytes=extract::midi(state.edited,extractor->bpm(),false,state.seconds);MemoryInputStream stream(bytes.data(),bytes.size(),false);MidiFile smf;
        check(smf.readFrom(stream)&&smf.getNumTracks()>0&&smf.getTrack(0)->getNumEvents()>1,"El resultado es un archivo MIDI legible");
        auto oldSize=chainList.size();auto id=bridge->itemID;
        refreshChain(chainList.indexOf(sampler));auto pressed=std::make_shared<bool>(false);
        Timer::callAfterDelay(100,[pressed]{
            if(auto* menu=Component::getCurrentlyModalComponent()){
                std::function<bool(Component*)> choose=[&](Component* component){
                    if(auto* handler=component->getAccessibilityHandler())
                        if(handler->getTitle()=="Peerk MIDI Extract")
                            return handler->getActions().invoke(AccessibilityActionType::press);
                    for(auto* child:component->getChildren())if(choose(child))return true;
                    return false;
                };
                *pressed=choose(menu);
                if(!*pressed){menu->keyPressed(KeyPress(KeyPress::upKey));menu->keyPressed(KeyPress(KeyPress::returnKey));}
            }
        });
        auto pos=Point<float>(48,12);auto now=Time::getCurrentTime();
        MouseEvent right(Desktop::getInstance().getMainMouseSource(),pos,ModifierKeys(ModifierKeys::rightButtonModifier),1.f,0.f,0.f,0.f,0.f,&pluginStrip,&pluginStrip,now,pos,now,1,false);
        pluginStrip.mouseDown(right);MessageManager::getInstance()->runDispatchLoopUntil(100);
        check(devicePanel&&devicePanel->plugin()->itemID==id,"Clic derecho en la cabecera abre el mismo extractor para la capa activa");
        uint64_t after=0;extractor->snapshot(after);
        check(chainList.size()==oldSize&&rev==after,"Reabrir la misma capa conserva las notas y no duplica el efecto");
    }
}
