#pragma once
void Main::runDeviceEditorTests(const File& dir,std::function<void(bool,String)> check){
 Logger::writeToLog("QA BEGIN Docked editors");newProject(true);selectTrack(0);detailMidi=false;showDetail=true;detailHeight=480;resized();
 auto pump=[](){for(int n=0;n<6;++n)MessageManager::getInstance()->runDispatchLoopUntil(20);};pump();
 auto* kick=dynamic_cast<InstrumentBridge*>(track()->pluginList[0]);auto kickID=kick->itemID;
 check(devicePanel&&devicePanel->editor()==kick->processor->getActiveEditor()&&!parameters,"Kick muestra su editor original acoplado por defecto");
 auto* kickUI=kick->processor->getActiveEditor();bool helpControl=false;
 if(kickUI)for(int i=0;i<kickUI->getNumChildComponents();++i){
   auto* child=kickUI->getChildComponent(i);
   if(auto* button=dynamic_cast<Button*>(child))helpControl|=button->getButtonText().equalsIgnoreCase("ayuda")||button->getButtonText().equalsIgnoreCase("help");
 }
 check(kickUI&&!helpControl&&!kickUI->findChildWithID("help"),"El editor nativo de Kick Engine abre sin boton ni panel de ayuda");
 auto* editor=devicePanel?devicePanel->editor():nullptr;refreshDevicePanel();check(devicePanel&&devicePanel->editor()==editor,"Seleccionar el mismo dispositivo conserva su editor");
 kick->processor->getParameters()[0]->setValueNotifyingHost(.42f);pump();selectTrack(1);
 auto* acid=dynamic_cast<InstrumentBridge*>(track()->pluginList[0]);check(devicePanel&&devicePanel->editor()==acid->processor->getActiveEditor()&&!kick->processor->getActiveEditor(),"Cambiar canal abre Acid y libera el editor anterior");
 selectTrack(0);check(std::abs(kick->val(0)-.42)<.001,"Cambiar de editor conserva los parametros del instrumento");
 if(getPeer()){ editor=devicePanel->editor();openDevice();check(!devicePanel&&windows.size()&&windows.getLast()->getContentComponent()==editor&&kick->processor->getActiveEditor()==editor,"Ventana transfiere el editor sin duplicar su instancia");
 selectTrack(1);selectTrack(0);refreshDevicePanel();
 check(windows.size()==1&&windows[0]->isVisible()&&windows[0]->keep.get()==kick&&parameters,"Cambiar de pista conserva la ventana y el panel de controles");
 windows[0]->closeButtonPressed();pump();check(devicePanel&&windows.isEmpty()&&devicePanel->editor()==kick->processor->getActiveEditor(),"Cerrar la ventana devuelve el editor nativo al panel");
 }else Logger::writeToLog("SKIP OS floating editor transfer: headless run");
 showDeviceParameters=true;refreshDevicePanel();check(parameters&&!devicePanel&&!kick->processor->getActiveEditor(),"Vista de parametros solo se activa por eleccion explicita");
 showDeviceParameters=false;refreshDevicePanel();check(devicePanel&&!parameters,"Desactivar parametros recupera la interfaz grafica");
 auto snapshot=[&](String name){pump();FileOutputStream file(dir.getChildFile(name));PNGImageFormat().writeImageToStream(createComponentSnapshot(getLocalBounds()),file);};snapshot("PVLSE_0.5.6_Kick_Inferior.png");
 selectMaster();addDevice({"EQ 8",EQ8::xmlTypeName});auto* eq=dynamic_cast<EQ8*>(currentPlugins()[0]);eq->params[9]->parameter->setParameter(1000,sendNotification);eq->params[10]->parameter->setParameter(12,sendNotification);pump();
 auto* graph=devicePanel?dynamic_cast<EqualiserPanel*>(devicePanel->editor()):nullptr;
 check(graph&&std::abs(graph->responseDb(1000)-12)<.01,"EQ nativo dibuja la respuesta de sus coeficientes reales");
 if(graph){auto event=[&](Point<float> p){return MouseEvent(Desktop::getInstance().getMainMouseSource(),p,ModifierKeys(ModifierKeys::leftButtonModifier),1,0,0,0,0,graph,graph,Time::getCurrentTime(),p,Time::getCurrentTime(),1,false);};
  auto start=graph->node(3);Point<float> target{start.x+40,graph->plot().getCentreY()};graph->mouseDown(event(start));graph->mouseDrag(event(target));graph->mouseUp(event(target));
  check(eq->val(9)>1000&&std::abs(eq->val(10))<.01,"Arrastrar un punto EQ modifica frecuencia y ganancia del DSP");
  history(false);eq=dynamic_cast<EQ8*>(currentPlugins()[0]);check(eq&&std::abs(eq->val(9)-1000)<.01&&std::abs(eq->val(10)-12)<.01,"Deshacer un arrastre EQ restaura ambos parametros");
 }
 addDevice({"Channel EQ","pv37_channel"});pump();
 check(currentPlugins().size()==2&&dynamic_cast<pvfx::Effect*>(currentPlugins()[1])!=nullptr,"Channel EQ se inserta tras EQ Eight");
 snapshot("PVLSE_0.5.6_EQ_Inferior.png");
 edit->getUndoManager().clearUndoHistory();removeFx.onClick();check(currentPlugins().size()==1&&devicePanel&&devicePanel->plugin()==currentPlugins()[0],"Eliminar un dispositivo libera su editor y selecciona otro valido");
 history(false);check(currentPlugins().size()==2,"Deshacer eliminacion recupera el dispositivo sin editor colgante");
 auto saved=dir.getChildFile("Device_Editors.pvlse");te::EditFileOperations(*edit).saveAs(saved,true);load(saved);selectTrack(0);kick=dynamic_cast<InstrumentBridge*>(te::findPluginForID(*edit,kickID).get());
 check(kick&&devicePanel&&devicePanel->editor()==kick->processor->getActiveEditor()&&std::abs(kick->val(0)-.42)<.001,"Reabrir recupera instrumento, estado y editor grafico inferior");
 // Real external VST3 editor uses its natural size: scrolling must not distort native child windows.
 auto bundle=File::getSpecialLocation(File::currentExecutableFile).getSiblingFile("Peerk Snare Engine.vst3");if(bundle.exists()){
  AudioPluginFormatManager fm;fm.addDefaultFormats();OwnedArray<PluginDescription> descriptions;for(auto* f:fm.getFormats())f->findAllTypesForFile(descriptions,bundle.getFullPathName());
  if(!descriptions.isEmpty()){engine.getPluginManager().knownPluginList.addType(*descriptions[0]);addDevice({descriptions[0]->name,te::ExternalPlugin::xmlTypeName,*descriptions[0],true});auto* external=dynamic_cast<te::ExternalPlugin*>(currentPlugins()[0]);openDevice();pump();check(external&&external->getAudioPluginInstance()&&devicePanel&&devicePanel->plugin()==external&&external->getAudioPluginInstance()->getActiveEditor()&&devicePanel->editor()!=external->getAudioPluginInstance()->getActiveEditor(),"VST3 externo conserva el modulo inferior y su interfaz independiente");}
 }
 newProject(true);Logger::writeToLog("QA END Docked editors");
}
