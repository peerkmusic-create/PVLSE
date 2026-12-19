#pragma once
void Main::runDeviceOrderTests(const File& dir,std::function<void(bool,String)> check){
 newProject(false);stopTimer();automation=false;selectMaster();addDevice({"Saturator",Saturator::xmlTypeName});addDevice({"Utility",Utility::xmlTypeName});addDevice({"Loudness",Loudness::xmlTypeName});
 auto* first=currentPlugins()[0];auto* moved=currentPlugins()[1];auto* meter=currentPlugins()[2];auto movedID=moved->itemID;chain.setSelectedItemIndex(1,sendNotificationSync);auto* editor=devicePanel->editor();
 auto p=moved->getAutomatableParameter(0);p->setParameter(-18,sendNotification);p->getCurve().addPoint(TP(0),-18,0);p->getCurve().addPoint(TP(1),-18,0);
 edit->getUndoManager().clearUndoHistory();pluginStrip.offset=0;
 auto event=[&](Point<float> at,Point<float> from,bool held){return MouseEvent(Desktop::getInstance().getMainMouseSource(),at,ModifierKeys(held?ModifierKeys::leftButtonModifier:0),1,0,0,0,0,&pluginStrip,&pluginStrip,Time::getCurrentTime(),from,Time::getCurrentTime(),1,at!=from);};
 Point<float> from{210,20},to{32,20};pluginStrip.mouseDown(event(from,from,true));pluginStrip.mouseDrag(event(to,from,true));pluginStrip.mouseUp(event(to,from,false));
 check(currentPlugins()[0]==moved&&currentPlugins()[1]==first&&currentPlugins()[2]==meter,"Arrastrar dispositivo cambia el orden del Master antes del medidor");
 check(devicePanel&&devicePanel->editor()==editor&&devicePanel->plugin()==moved&&moved->getAutomatableParameter(0)==p,"Reordenar conserva procesador, editor y referencia del parametro");
 check(p->getCurve().getNumPoints()==2&&p->getCurrentValue()==-18,"Reordenar conserva parametros y automatizacion");p=nullptr;
 history(false);check(currentPlugins()[1]->itemID==movedID,"Deshacer restaura el orden anterior en un paso");history(true);check(currentPlugins()[0]->itemID==movedID,"Rehacer recupera el orden elegido");
 auto saved=dir.getChildFile("Master_Order.pvlse");te::EditFileOperations(*edit).saveAs(saved,true);load(saved);selectMaster();check(currentPlugins()[0]->itemID==movedID&&currentPlugins()[0]->getAutomatableParameter(0)->getCurve().getNumPoints()==2,"Reabrir conserva orden y automatizacion del Master");
 // A nonlinear chain must produce different audio when its order changes.
 auto wave=dir.getChildFile("Order_Source.wav");AudioBuffer<float> tone(2,48000);for(int c=0;c<2;++c)for(int n=0;n<48000;++n)tone.setSample(c,n,.5f*std::sin(n*2*MathConstants<double>::pi*220/48000));editing::write(wave,tone,48000);
 selectTrack(0);track()->insertWaveClip("Order",wave,{{TP(0),TP(1)},TD(0)},false);selectMaster();auto* saturation=dynamic_cast<Saturator*>(currentPlugins()[1]);saturation->params[0]->parameter->setParameter(18,sendNotification);saturation->params[2]->parameter->setParameter(0,sendNotification);
 auto render=[&](String name){WavAudioFormat wav;te::Renderer::Parameters settings(*edit);settings.tracksToDo.setRange(0,te::getAllTracks(*edit).size(),true);settings.audioFormat=&wav;settings.destFile=dir.getChildFile(name+".wav");settings.sampleRateForAudio=48000;settings.bitDepth=32;settings.canRenderInMono=false;settings.time={TP(0),TP(1)};settings.endAllowance=TD(0);settings.useMasterPlugins=true;auto output=renderDetached("Orden de dispositivos",settings);std::unique_ptr<AudioFormatReader> reader(format.createReaderFor(output));if(!reader)return 0.f;AudioBuffer<float> audio(2,24000);reader->read(&audio,0,24000,12000,true,true);return audio.getMagnitude(0,24000);};
 float gainFirst=render("Gain_Then_Saturator");reorderDevice(1,0);float saturatorFirst=render("Saturator_Then_Gain");check(gainFirst>.3f&&saturatorFirst>0&&saturatorFirst<gainFirst*.5f,"El orden elegido cambia la senal real exportada, no solo la interfaz");
 for(int kind=0;kind<3;++kind){if(kind==0)selectTrack(0);if(kind==1)createBus(false);if(kind==2)createReturn();addDevice({"Utility",Utility::xmlTypeName});addDevice({"Saturator",Saturator::xmlTypeName});auto indices=deviceOrder();auto id=currentPlugins()[indices.getLast()]->itemID;reorderDevice(indices.getLast(),0);check(currentPlugins()[deviceOrder()[0]]->itemID==id,"Orden libre de FX en "+String(kind==0?"pista":kind==1?"bus":"retorno"));}
 newProject(true);
}
