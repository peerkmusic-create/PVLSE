#pragma once
void Main::runMasterPluginTests(const File& dir,std::function<void(bool,String)> check){
 Logger::writeToLog("QA BEGIN Master plugin lifecycle");newProject(true);stopTimer();automation=false;
 auto pump=[](int ms=60){MessageManager::getInstance()->runDispatchLoopUntil(ms);};
 // Exercise the same public insertion path used by the browser, with audio active.
 edit->getTransport().play(false);pump(150);
 std::vector<Browser::Item> effects{{"Utility",Utility::xmlTypeName},{"EQ 8",EQ8::xmlTypeName},{"Limiter",PeakLimiter::xmlTypeName},{"Saturator",Saturator::xmlTypeName},{"Loudness",Loudness::xmlTypeName}};
 for(auto& c:catalogEntries)if(!c.synth)effects.push_back({c.name,c.type});
 for(auto& item:effects){
  Logger::writeToLog("QA MASTER "+item.name);selectMaster();auto count=currentPlugins().size();addDevice(item);pump();
  check(masterSelected&&currentPlugins().size()==count+1&&devicePanel&&devicePanel->plugin()==currentPlugins()[count],"Master insercion y editor durante reproduccion / "+item.name);
  if(currentPlugins().size()!=count+1)continue;
  auto* plugin=currentPlugins()[count];auto id=plugin->itemID;plugin->setEnabled(false);pump(25);plugin->setEnabled(true);pump(25);
  selectTrack(0);pump(25);selectMaster();chain.setSelectedItemIndex(count,sendNotificationSync);pump(25);
  check(devicePanel&&devicePanel->plugin()->itemID==id&&edit->getTransport().isPlaying(),"Master conserva procesador y editor al cambiar canal / "+item.name);
  removeDevice(count);pump();check(currentPlugins().size()==count&&edit->getTransport().isPlaying(),"Master elimina efecto sin parar transporte / "+item.name);
 }
 edit->getTransport().stop(false,false);selectMaster();addDevice({"Utility",Utility::xmlTypeName});addDevice({"EQ 8",EQ8::xmlTypeName});
 auto saved=dir.getChildFile("Master_Lifecycle.pvlse");te::EditFileOperations(*edit).saveAs(saved,true);load(saved);selectMaster();check(currentPlugins().size()==2&&devicePanel,"Master recupera cadena y editor al reabrir");
 {FileOutputStream out(dir.getChildFile("PVLSE_0.5.6_Master.png"));PNGImageFormat().writeImageToStream(createComponentSnapshot(getLocalBounds()),out);}
 check(edit->getPluginCache().createNewPlugin(RetiredIgniteSlot::type,{})==nullptr &&
       std::none_of(std::begin(catalogEntries),std::end(catalogEntries),[](const auto& entry){return String(entry.type)==RetiredIgniteSlot::type;}),
       "Ignite retirado del catalogo y de la creacion de dispositivos nuevos");
 if(currentPlugins().size()==2){
     const auto firstID=currentPlugins()[0]->itemID,lastID=currentPlugins()[1]->itemID;
     MemoryOutputStream parameters;
     parameters.writeString("drive");parameters.writeFloat(.67f);
     ValueTree savedSlot(te::IDs::PLUGIN);
     savedSlot.setProperty(te::IDs::type,RetiredIgniteSlot::type,nullptr);
     savedSlot.setProperty(te::IDs::parameters,parameters.getMemoryBlock(),nullptr);
     savedSlot.setProperty("instrumentState","opaque-state",nullptr);
     ValueTree automationState("AUTOMATIONCURVE");
     automationState.setProperty("paramID","drive",nullptr);
     savedSlot.appendChild(automationState,nullptr);
     auto slot=currentPlugins().insertPlugin(savedSlot,1);
     check(slot!=nullptr,"Proyecto antiguo reconoce la referencia a Ignite");
     if(slot){
         auto slotID=slot->itemID;
         AudioBuffer<float> signal(2,32);
         for(int ch=0;ch<2;++ch)FloatVectorOperations::fill(signal.getWritePointer(ch),ch==0?.25f:-.5f,32);
         te::PluginRenderContext context(&signal,AudioChannelSet::stereo(),0,32,nullptr,0,{TP(0),TP(32./48000)},true,false,false,false);
         slot->applyToBuffer(context);
         bool transparent=true;
         for(int i=0;i<32;++i)transparent&=signal.getSample(0,i)==.25f&&signal.getSample(1,i)==-.5f;
         check(transparent&&slot->getNumOutputChannelsGivenInputs(6)==6,"Ignite retirado deja pasar el audio y conserva el numero de canales");
         auto legacy=dir.getChildFile("Master_Retired_Device.pvlse");
         slot=nullptr;
         te::EditFileOperations(*edit).saveAs(legacy,true);load(legacy);selectMaster();
         auto& chainAfterLoad=currentPlugins();
         bool preserved=false;
         if(chainAfterLoad.size()==3){
             auto* middle=chainAfterLoad[1];
             auto payload=middle->state[te::IDs::parameters];
             auto* bytes=payload.getBinaryData();
             preserved=chainAfterLoad[0]->itemID==firstID&&chainAfterLoad[2]->itemID==lastID&&middle->itemID==slotID
                 &&dynamic_cast<RetiredIgniteSlot*>(middle)!=nullptr&&middle->state["instrumentState"].toString()=="opaque-state"
                 &&bytes&&*bytes==parameters.getMemoryBlock()&&middle->state.getChildWithName("AUTOMATIONCURVE").isEquivalentTo(automationState);
         }
         check(preserved,"Guardar y reabrir preserva el orden, los ID, el estado y la automatizacion del dispositivo retirado");
     }
 }
 newProject(true);
    {
        auto probe=edit->getPluginCache().createNewPlugin(KickInstrument::xmlTypeName,{});
        auto* bridge=dynamic_cast<InstrumentBridge*>(raw(probe));
        bridge->initialise({TP(0),48000,256});AudioBuffer<float> block(2,256);block.clear();
        bridge->params[0]->parameter->setParameter(.42f,sendNotification);bridge->changes[0]=-1;
        te::PluginRenderContext context(&block,AudioChannelSet::stereo(),0,256,nullptr,0,{TP(0),TP(256./48000)},true,false,false,false);
        bridge->applyToBuffer(context);
        check(bridge->changes[0].load()==-1&&std::abs(bridge->processor->getParameters()[0]->getValue()-.42f)<.001f,"Automatizacion del host llega al DSP sin reenviarse como movimiento de usuario");
        bridge->processor->getParameters()[0]->setValueNotifyingHost(.73f);pump(80);
        check(std::abs(bridge->val(0)-.73f)<.001f,"Movimiento del plugin sigue llegando al host tras eliminar el eco");
        auto pos=bridge->getPosition();check(pos&&pos->getIsPlaying()&&pos->getBpm()&&std::abs(*pos->getBpm()-140)<.001,"Posicion del host publicada sin compartir estructuras mutables");
        WaitableEvent held,release;
        std::thread writer([&]{const ScopedLock lock(bridge->processor->getCallbackLock());held.signal();release.wait(2000);});
        held.wait(1000);for(int ch=0;ch<2;++ch)FloatVectorOperations::fill(block.getWritePointer(ch),.5f,256);
        auto begin=Time::getMillisecondCounterHiRes();bridge->applyToBuffer(context);double elapsed=Time::getMillisecondCounterHiRes()-begin;
        bool protectedAudio=block.getMagnitude(0,256)==0&&bridge->resumeMidiReset;release.signal();writer.join();
        check(protectedAudio&&elapsed<100,"Cambio de estado bloqueado emite silencio sin esperar al hilo de interfaz");
        bridge->applyToBuffer(context);check(!bridge->resumeMidiReset,"Reanudar DSP limpia notas tras cambio de estado");
        bridge->processor->suspendProcessing(true);bridge->applyToBuffer(context);check(bridge->resumeMidiReset,"Procesador suspendido no recibe callbacks de audio");bridge->processor->suspendProcessing(false);
        bridge->deinitialise();
    }
 Logger::writeToLog("QA END Master plugin lifecycle");
}
