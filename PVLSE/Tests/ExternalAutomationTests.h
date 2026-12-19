#pragma once
void Main::runExternalAutomationTests(const File& dir,std::function<void(bool,String)> check){
 Logger::writeToLog("QA BEGIN External automation");newProject(false);stopTimer();automation=false;
 auto pump=[this](int ms=80){
     if(SystemStats::getEnvironmentVariable("PVLSE_QA_035","").isNotEmpty()&&edit->getTransport().isPlaying()){
         auto& device=engine.getDeviceManager().getHostedAudioDeviceInterface();
         AudioBuffer<float> block(2,256);MidiBuffer midi;
         for(int n=0;n<ms*48;n+=256){block.clear();midi.clear();device.processBlock(block,midi);}
     }
     MessageManager::getInstance()->runDispatchLoopUntil(ms);
 };
 auto path=SystemStats::getEnvironmentVariable("PVLSE_QA_VST3",{});
 if(path.isEmpty()){Logger::writeToLog("SKIP External automation: PVLSE_QA_VST3 not provided");return;}
 File bundle(path);AudioPluginFormatManager fm;fm.addDefaultFormats();OwnedArray<PluginDescription> descriptions;
 for(auto* f:fm.getFormats())f->findAllTypesForFile(descriptions,bundle.getFullPathName());
 check(!descriptions.isEmpty(),"VST3 real de regresion descubierto por el formato JUCE");if(descriptions.isEmpty())return;
 engine.getPluginManager().knownPluginList.addType(*descriptions[0]);selectTrack(0);addDevice({descriptions[0]->name,te::ExternalPlugin::xmlTypeName,*descriptions[0],false});pump();
 auto* external=dynamic_cast<te::ExternalPlugin*>(currentPlugins()[0]);auto* pi=external?external->getAudioPluginInstance():nullptr;
 check(pi&&pi->getParameters().size()>=2,"VST3 externo instanciado con parametros del procesador");if(!pi)return;
 if(SystemStats::getEnvironmentVariable("PVLSE_QA_035","").isNotEmpty()){
     browserSection.setSelectedId(5,sendNotificationSync);browser.refresh();
     bool grouped=false;
     for(int i=0;i<browser.root->getNumSubItems();i++){
         auto* company=dynamic_cast<Browser::Node*>(browser.root->getSubItem(i));
         if(company&&company->label.equalsIgnoreCase(descriptions[0]->manufacturerName)&&company->getNumSubItems()>0)grouped=true;
     }
     check(grouped,"Navegador VST3 por fabricante");
     auto* view=devicePanel?devicePanel->editor():nullptr;
     auto* controls=view?dynamic_cast<Params*>(view->findChildWithID("vst-controls")):nullptr;
     check(controls&&controls->paged()&&controls->sliders.size()==Params::pageSize&&windows.isEmpty(),"VST3 con controles paginados sin ventana");
     if(controls&&controls->paged()){
         controls->next.onClick();auto par=external->getAutomatableParameter(Params::pageSize);
         controls->sliders[0]->setValue(.81,sendNotificationSync);
         check(controls->first==Params::pageSize&&par&&std::abs(par->getCurrentValue()-.81)<.005,"La segunda pagina modifica el parametro expuesto");
         controls->previous.onClick();
     }
 }
 auto parameterAt=[&](int index){return external->getAutomatableParameterForPluginIndex(index);};
 auto p=parameterAt(0);check(p!=nullptr,"Parametro automatizable expuesto por el VST3 en el host");if(!p)return;
 pendingTouchedParameter.store(nullptr);autoParam=nullptr;
 auto* control=pi->getParameters()[0];
 control->beginChangeGesture();control->setValueNotifyingHost(.31f);pump();control->endChangeGesture();pump();followTouchedParameter();
 check(!automation&&!autoParam,"Un movimiento del VST3 con la vista cerrada no abre automatizacion");
 keyPressed(KeyPress('A'),&timeline);control->beginChangeGesture();control->setValueNotifyingHost(.72f);pump();control->endChangeGesture();pump();followTouchedParameter();
 check(autoParam==p&&automation&&std::abs(p->getCurrentValue()-.72f)<.002,"Notificacion manual del VST3 selecciona carril y llega al parametro de PVLSE");
 transaction();addAutomationLane(0,p);p->getCurve().clear();p->getCurve().addPoint(TP(0),.2f,0);p->getCurve().addPoint(TP(1),.8f,0);
 pendingTouchedParameter.store(nullptr);p->updateToFollowCurve(TP(.5));check(std::abs(control->getValue()-.5f)<.01,"Curva del host devuelve el valor interpolado al parametro VST3");
 check(pendingTouchedParameter.load()==nullptr,"Lectura de automatizacion no se confunde con un movimiento manual");
 auto before=p;auto originalPoints=p->getCurve().getNumPoints();pi->setCurrentProgram(1);pump(180);external->refreshAutomatableParameters();auto newlyExposed=parameterAt(1);
 check(newlyExposed&&newlyExposed->getParameterName().containsIgnoreCase("cutoff"),"Parametro habilitado despues de cargar aparece con su nombre actualizado");
 check(parameterAt(0)==before&&p->getCurve().getNumPoints()==originalPoints&&automationLanes(0).contains(p),"Actualizar parametros conserva referencias, carriles y curvas existentes");
 if(newlyExposed){pi->getParameters()[1]->setValueNotifyingHost(.64f);pump();followTouchedParameter();check(autoParam==newlyExposed&&std::abs(newlyExposed->getCurrentValue()-.64f)<.01,"Parametro habilitado dinamicamente recibe movimientos posteriores");}
 // Render actual processor blocks following the same host curve at two positions.
 {auto& transport=edit->getTransport();te::TransportControl::ScopedContextAllocator restore(transport);transport.stop(false,true);transport.freePlaybackContext();external->initialise({TP(0),48000,256});AudioBuffer<float> block(2,256);te::PluginRenderContext ctx(&block,AudioChannelSet::stereo(),0,256,nullptr,0,{TP(0),TP(256./48000)},true,false,false,false);
 p->updateToFollowCurve(TP(0));block.clear();external->applyToBuffer(ctx);float low=block.getMagnitude(0,256);p->updateToFollowCurve(TP(1));block.clear();external->applyToBuffer(ctx);float high=block.getMagnitude(0,256);
 check(high>low*2&&low>0,"Audio procesado por el VST3 cambia de nivel siguiendo la curva");external->deinitialise();}
 auto owner=external->itemID;auto paramID=p->paramID;auto saved=dir.getChildFile("VST3_Automation.pvlse");te::EditFileOperations(*edit).saveAs(saved,true);p=nullptr;before=nullptr;newlyExposed=nullptr;autoParam=nullptr;load(saved);pump();
 external=dynamic_cast<te::ExternalPlugin*>(te::findPluginForID(*edit,owner).get());check(external&&external->getAudioPluginInstance(),"Reabrir proyecto recupera instancia VST3");
 te::AutomatableParameter::Ptr recovered;if(external)for(auto par:external->getAutomatableParameters())if(par->paramID==paramID)recovered=par;
 check(recovered&&recovered->getCurve().getNumPoints()==originalPoints&&automationLanes(0).contains(recovered),"Reabrir recupera curva VST3 y referencia de carril por ID");
 if(recovered){pendingTouchedParameter.store(recovered.get());recovered=nullptr;removeDevice(0);followTouchedParameter();check(!autoParam,"Eliminar plugin con un cambio pendiente no deja parametro colgante");}
 // Same VST3 lifecycle on the Master, while playback is running.
 newProject(true);edit->getTransport().play(false);pump();selectMaster();addDevice({descriptions[0]->name,te::ExternalPlugin::xmlTypeName,*descriptions[0],false});pump();
 external=dynamic_cast<te::ExternalPlugin*>(currentPlugins()[0]);pi=external?external->getAudioPluginInstance():nullptr;
 check(pi&&devicePanel&&devicePanel->plugin()==external&&edit->getTransport().isPlaying(),"VST3 se inserta en Master y abre controles con transporte activo");
 if(pi){p=external->getAutomatableParameterForPluginIndex(0);automation=true;pi->getParameters()[0]->setValueNotifyingHost(.35f);pump();followTouchedParameter();
  check(masterSelected&&autoParam==p&&automationAt({20.f,float(masterTop()+20)}).parameter==p,"Cambio VST3 del Master selecciona su area de automatizacion");
  auto& manager=edit->getAutomationRecordManager();manager.setReadingAutomation(false);manager.setWritingAutomation(true);p->getCurve().clear();pi->getParameters()[0]->beginChangeGesture();
  for(int n=0;n<6;++n){pi->getParameters()[0]->setValueNotifyingHost(.15f+n*.12f);pump(100);}pi->getParameters()[0]->endChangeGesture();pump();edit->getTransport().stop(false,false);pump(160);
  check(p->getCurve().getNumPoints()>1,"Escritura de automatizacion captura gestos VST3 durante reproduccion en Master");manager.setWritingAutomation(false);manager.setReadingAutomation(true);
  auto points=p->getCurve().getNumPoints();auto masterFile=dir.getChildFile("VST3_Master_Automation.pvlse");te::EditFileOperations(*edit).saveAs(masterFile,true);p=nullptr;autoParam=nullptr;load(masterFile);selectMaster();pump();external=dynamic_cast<te::ExternalPlugin*>(currentPlugins()[0]);
  check(external&&external->getAutomatableParameterForPluginIndex(0)->getCurve().getNumPoints()==points,"Proyecto conserva automatizacion grabada del VST3 en Master");
  removeDevice(0);pump();check(currentPlugins().size()==0,"Eliminar VST3 del Master libera editor y procesador");
 }
 newProject(true);Logger::writeToLog("QA END External automation");
}
