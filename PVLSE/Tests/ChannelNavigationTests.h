#pragma once
void Main::runChannelNavigationTests(const File& dir,std::function<void(bool,String)> check){
 newProject(true,false);edit->getTransport().stop(false,false);computerMidi=false;automation=false;scrollVertical(0);
 auto pump=[](){MessageManager::getInstance()->runDispatchLoopUntil(40);};
 auto drag=[&](Component& component,Point<float> from,Point<float> to,int modifiers=0){
  auto event=[&](Point<float> p,bool held){return MouseEvent(Desktop::getInstance().getMainMouseSource(),p,ModifierKeys(modifiers|(held?ModifierKeys::leftButtonModifier:0)),1,0,0,0,0,&component,&component,Time::getCurrentTime(),from,Time::getCurrentTime(),1,p!=from);};
  component.mouseDown(event(from,true));component.mouseDrag(event(to,true));component.mouseUp(event(to,false));
 };
 {
  const auto formerSize=getLocalBounds();const bool formerDetail=showDetail,formerSends=showSends,formerRight=showRightLibrary;
  setSize(1280,800);showDetail=false;showSends=true;showRightLibrary=true;resized();selectTrack(0);setTrackBaseHeight(0,36);mixer->refresh();
  check(volume.getParentComponent()==mixer.get()&&volume.isVisible()&&volume.getWidth()>100&&pan.isVisible()&&mixer->getWidth()>360,"Fader y panorama visibles con pista de 36 px, editor cerrado y ambos laterales abiertos a 1280");
  auto* source=track();auto id=source->itemID;const auto count=tracksList().size();
  drag(timeline,{float(contentWidth()+42),float(trackY(0)+24)},{float(contentWidth()+22),float(trackY(0)+24)});
  check(source->getVolumePlugin()->getVolumeDb()<-1,"El fader de la propia cabecera responde al arrastre horizontal incluso a 36 px");
  volume.setValue(-12.,sendNotificationSync);pan.setValue(.25,sendNotificationSync);
  check(std::abs(source->getVolumePlugin()->getVolumeDb()+12)<.01&&std::abs(source->getVolumePlugin()->getPan()-.25)<.001,"Los controles permanentes modifican ganancia y panorama de la pista");
  if(auto* sendA=mixer->sendControl(0))sendA->setValue(50.,sendNotificationSync);
  check(tracksList().size()==count+1&&track()->itemID==id&&trackBaseHeight(0)==36&&source->getAuxSendPlugin(0)&&std::abs(source->getAuxSendPlugin(0)->getGainDb()+6.0206)<.01,"El primer envio al 50 % crea retorno A con la pista de origen seleccionada");
  auto* second=createReturn(false);mixer->refresh();
  if(auto* sendB=mixer->sendControl(1))sendB->setValue(25.,sendNotificationSync);
  check(second&&source->getAuxSendPlugin(1)&&std::abs(source->getAuxSendPlugin(1)->getGainDb()+12.0412)<.01,"Envio B independiente desde el control grafico");
  drag(timeline,{float(contentWidth()+44),float(masterTop()+41)},{float(contentWidth()+29),float(masterTop()+41)});
  check(masterSelected&&!showDetail&&edit->getMasterVolumePlugin()->getVolumeDb()<-1,"Mover fader de master mantiene el editor cerrado y modifica el master");
  selectMaster();volume.setValue(-3,sendNotificationSync);
  check(volume.isVisible()&&!mixer->sendControl(0)&&std::abs(edit->getMasterVolumePlugin()->getVolumeDb()+3)<.01&&std::abs(source->getVolumePlugin()->getVolumeDb()+12)<.01,"Fader del master independiente de la pista y sin ruta de retorno circular");
  selectTrack(tracksList().indexOf(second));mixer->refresh();mixer->busGain.setValue(50.,sendNotificationSync);
  check(mixer->busGain.isVisible()&&std::abs(second->getVolumePlugin()->getVolumeDb()+6.0206)<.02,"El rotativo porcentual de retorno controla el mismo nivel que el fader en dB");
  selectTrack(0);mixer->refresh();
  check(std::abs(volume.getValue()+12)<.01&&mixer->sendControl(0)&&std::abs(mixer->sendControl(0)->getValue()-50)<.11,"Cambiar de canal recupera los valores reales de la mezcla");
  {
   te::LevelMeasurer measured;MeterTap tap;tap.attach(&measured);
   AudioBuffer<float> stereo(2,512);stereo.clear();
   stereo.setSample(0,64,.25f);stereo.setSample(1,128,-.5f);
   measured.processBuffer(stereo,0,512);tap.update();
   check(std::abs(tap.displayPeak+6.0206)<.02&&!tap.overload,"El mayor pico estereo de amplitud 0,5 indica -6,0 dBFS y no satura");
   stereo.clear();stereo.setSample(0,1,1.25f);measured.processBuffer(stereo,0,512);tap.update(tap.lastReadout+200);
   check(std::abs(tap.displayPeak-1.9382)<.02&&tap.overload,"Un pico de amplitud 1,25 da +1,9 dBFS y activa el indicador de saturacion");
   const auto held=tap.displayPeak;auto clock=tap.lastReadout;stereo.clear();stereo.setSample(1,1,.25f);
   measured.processBuffer(stereo,0,512);tap.update(clock+2100);
   check(tap.displayPeak==held&&tap.peakLabel().isEmpty()&&tap.highest[0]==held,"El maximo permanece y se oculta la cifra tras dos segundos");
   stereo.setSample(0,1,1.25f);measured.processBuffer(stereo,0,512);tap.update(clock+2400);
   check(tap.peakLabel().isEmpty(),"Repetir exactamente el pico no vuelve a encender la cifra");
   stereo.setSample(0,1,1.5f);measured.processBuffer(stereo,0,512);tap.update(clock+2700);
   check(tap.displayPeak>held&&tap.peakLabel().isNotEmpty(),"Superar el maximo muestra el nuevo pico");
   tap.reset();stereo.clear();measured.processBuffer(stereo,0,512);tap.update();
   check(tap.displayPeak<=-100&&!tap.overload,"Silencio y reinicio del picometro no producen un falso pico");
  }
  auto sampleRoot=dir.getChildFile("Samples de estudio");
  auto sampleFile=sampleRoot.getChildFile("Drums/Kicks/Kick.wav");
  if(!sampleFile.existsAsFile()){sampleFile.getParentDirectory().createDirectory();AudioBuffer<float> fixture(1,512);fixture.clear();fixture.setSample(0,0,.5f);editing::write(sampleFile,fixture,48000);}
  rightLibrary->pin(sampleRoot);
  for(auto dirToOpen:{sampleFile.getParentDirectory().getParentDirectory(),sampleFile.getParentDirectory(),sampleFile}) {
      bool found=false;auto timeout=Time::getMillisecondCounter()+2000;
      while(!found&&Time::getMillisecondCounter()<timeout){
          pump();
          for(int i=0;i<rightLibrary->tree.getNumRowsInTree();++i){
              auto* item=rightLibrary->tree.getItemOnRow(i);
              if(item&&item->getUniqueName()==dirToOpen.getFullPathName()){
                  if(dirToOpen==sampleFile)item->setSelected(true,true);else item->setOpen(true);
                  found=true;break;
              }
          }
      }
  }
  auto deadline=Time::getMillisecondCounter()+3000;
  while(rightLibrary->tree.getSelectedFile()!=sampleFile&&Time::getMillisecondCounter()<deadline)pump();
  check(sampleFile.existsAsFile()&&rightLibrary->selectedFiles().contains(sampleFile.getFullPathName()),"Arbol real abre Drums/Kicks y entrega el WAV seleccionado");
  setSize(1600,1000);setTrackBaseHeight(0,160);detailMidi=false;showDetail=true;resized();
  refreshChain();edit->getTransport().setPosition(TP(0));edit->getTransport().play(false);
  startTimerHz(30);
  bool trackSignal=false, masterSignal=false;
  auto until=Time::getMillisecondCounter()+3000;
  while((!trackSignal||!masterSignal)&&Time::getMillisecondCounter()<until){
      pump();auto it=meters.find(source->itemID.toString());
      trackSignal|=it!=meters.end()&&it->second->displayPeak>-99;
      masterSignal|=masterMeter.displayPeak>-99;
  }
  check(trackSignal&&masterSignal,"La reproduccion llega a los lectores numericos de pista y salida master");
  {
      FileOutputStream shot(dir.getChildFile("PVLSE_0.5.7_Mezclador.png"));
      PNGImageFormat().writeImageToStream(createComponentSnapshot(getLocalBounds()),shot);
  }
  edit->getTransport().stop(false,false);stopTimer();
  showDetail=formerDetail;showSends=formerSends;showRightLibrary=formerRight;setSize(formerSize.getWidth(),formerSize.getHeight());resized();
  newProject(true,false);selectTrack(0);
 }
 auto* retA=createReturn();auto* retB=createReturn();check(trackBadge(tracksList().indexOf(retA))=="A"&&trackBadge(tracksList().indexOf(retB))=="B"&&channelui::letter(25)=="Z"&&channelui::letter(26)=="AA"&&channelui::letter(701)=="ZZ","Retornos A B y etiquetas sin repetir al superar Z");
 check(timeline.sendHit(0,40,89)==0,"El envio A aparece sin ampliar la pista");
 auto* source=tracksList()[0];check(setSend(source,retA,channelui::decibels(50),false)&&std::abs(source->getAuxSendPlugin(0)->getGainDb()+6.0206f)<.001,"Envio 50 por ciento equivale a la mitad de amplitud real");
 setTrackBaseHeight(0,200);int oldSecond=trackBaseHeight(1);auto id=source->itemID;edit->getUndoManager().clearUndoHistory();
 drag(timeline,{float(contentWidth()+150),float(trackY(0)+200)},{float(contentWidth()+150),float(trackY(0)+260)});
 check(trackBaseHeight(0)==260&&trackBaseHeight(1)==oldSecond&&trackY(1)==trackY(0)+260,"Arrastrar margen cambia solo la altura de esa pista y recoloca la siguiente");
 history(false);check(trackBaseHeight(0)==200,"Deshacer altura recupera el tamaño anterior");history(true);check(trackBaseHeight(0)==260,"Rehacer altura recupera el tamaño ampliado");
 auto saved=dir.getChildFile("ChannelSizes.pvlse");check(te::EditFileOperations(*edit).saveAs(saved,true),"Guardar tamaños independientes");load(saved);check(trackBaseHeight(tracksList().indexOf(te::findAudioTrackForID(*edit,id)))==260,"Reabrir conserva altura por pista");
 scrollVertical(0);selectTrack(0);setTrackBaseHeight(0,160);int y=trackY(0);drag(timeline,{float(contentWidth()+40),float(y+116)},{float(contentWidth()+40),float(y+16)});
 check(std::abs(tracksList()[0]->getAuxSendPlugin(0)->getGainDb())<.01,"Potenciometro A arrastrado llega a 100 por ciento y modifica el envio");
 drag(timeline,{float(contentWidth()+40),float(y+116)},{float(contentWidth()+40),float(y+316)});
 check(tracksList()[0]->getAuxSendPlugin(0)->getGainDb()<=-99,"Potenciometro A a cero silencia el envio");
 auto oldLeft=leftBeat;auto oldScale=pxBeat;focus=arrangement;fitWidth();fitWidth();check(leftBeat==oldLeft&&pxBeat==oldScale,"W alterna ancho completo y vista anterior");
 int oldH=trackBaseHeight(0);fitHeight();fitHeight();check(trackBaseHeight(0)==oldH,"H recupera las alturas independientes anteriores");
 leftBeat=2;pxBeat=32;drag(timeline,{200,10},{200,80});check(pxBeat>32,"Arrastre vertical de regla amplía sin editar clips");
 auto beforePan=leftBeat;drag(timeline,{200,90},{100,90},ModifierKeys::ctrlModifier|ModifierKeys::altModifier);check(leftBeat>beforePan,"Ctrl Alt arrastrar desplaza arrangement");
 newProject(true,false);scrollVertical(0);auto* c=tracksList()[0]->getClips()[0];c->setStart(TP(seconds(8)),false,true);leftBeat=0;pxBeat=24;edit->getTransport().setPosition(TP(0));
 drag(timeline,{xAt(9),float(trackY(0)+12)},{xAt(9),float(trackY(0)+12)});
 check(std::abs(beats(edit->getTransport().getPosition())-8)<.001,"Clic en MIDI coloca transporte al inicio del clip");
 selectClip(c);focus=notes;detailMidi=true;showDetail=true;resized();piano.viewStart=0;piano.viewBeats=16;piano.rows=18;piano.baseNote=36;piano.updatePitches();
 auto* midi=midiClip();piano.selection.clear();auto* note=midi->getSequence().addNote(48,BP(.13),BD(.34),100,0,&edit->getUndoManager());piano.selection.add(note->state);
 noteGrid.step=.25;noteGrid.adaptive=false;noteGrid.triplet=false;quantization=NoteQuantization{};keyPressed(KeyPress('u',ModifierKeys::ctrlModifier,0),&piano);check(std::abs(note->getStartBeat().inBeats()-.25)<.0001,"Ctrl U cuantiza notas del piano roll a la rejilla");
 double view=piano.viewBeats;keyPressed(KeyPress('z'),&piano);check(piano.viewBeats<view,"Z con foco en piano roll encuadra las notas");keyPressed(KeyPress('x'),&piano);check(piano.viewBeats==view,"X recupera el zoom del piano roll sin cambiar arrangement");
 draw=false;piano.updatePitches();auto rect=noteBounds(piano,*note);double start=note->getStartBeat().inBeats(),len=note->getLengthBeats().inBeats();
 drag(piano,{rect.getRight()-1,rect.getCentreY()},{rect.getRight()+float(piano.pixels()),rect.getCentreY()},ModifierKeys::altModifier);
 check(note->getLengthBeats().inBeats()>len+.9&&std::abs(note->getStartBeat().inBeats()-start)<1.e-5,"Borde derecho alarga nota libre con Alt manteniendo inicio");
 rect=noteBounds(piano,*note);double ending=note->getEndBeat().inBeats();drag(piano,{rect.getX()+1,rect.getCentreY()},{rect.getX()+float(piano.pixels()*.2),rect.getCentreY()},ModifierKeys::altModifier);
 check(note->getStartBeat().inBeats()>start&&std::abs(note->getEndBeat().inBeats()-ending)<1.e-5,"Borde izquierdo acorta nota manteniendo final");
 piano.viewStart=0;piano.viewBeats=1;edit->getTransport().setPosition(TP(seconds(11)));edit->getTransport().play(false);pump();piano.updatePlayback();check(piano.playbackBeat()>=0&&piano.viewStart>0,"Cursor MIDI avanza y seguimiento mantiene visible la posicion");edit->getTransport().stop(false,false);
 // Import a one-bar loop shorter than two seconds and preserve an unrelated one-shot.
 auto writeWave=[&](File f,double seconds){AudioBuffer<float> b(2,int(48000*seconds));for(int ch=0;ch<2;++ch)for(int n=0;n<b.getNumSamples();++n)b.setSample(ch,n,.1f*std::sin(n*.1f));WavAudioFormat wav;auto out=f.createOutputStream();std::unique_ptr<AudioFormatWriter> w(wav.createWriterFor(out.release(),48000,2,24,{},0));return w&&w->writeFromAudioSampleBuffer(b,0,b.getNumSamples());};
 auto loopFile=dir.getChildFile("Perc_Loop_160bpm.wav"),hit=dir.getChildFile("Kick_160bpm.wav");check(writeWave(loopFile,1.5)&&writeWave(hit,.2),"Fixtures loop corto y golpe suelto");
 newProject(false,false);arrangementGrid=GridSettings();warpLoops=true;quantizeImport=true;importFiles({loopFile.getFullPathName()},0,.14);auto* loop=audioClip();
 Logger::writeToLog("QA SAMPLE IMPORT auto="+String(int(loop&&loop->getAutoTempo()))+" tempo="+String(bpm())+" grid="+arrangementGrid.label(pxBeat)+(loop?" start="+String(beats(loop->getPosition().getStart()),8)+" beats="+String(beats(TP(0)+loop->getPosition().getLength()),8)+" sourceTempo="+loop->state.getProperty("pvlseImportedTempo").toString()+" method="+loop->state.getProperty("pvlseTempoMethod").toString():" missing clip"));
 check(loop&&loop->getAutoTempo()&&std::abs(beats(TP(0)+loop->getPosition().getLength())-4)<.001&&std::abs(beats(loop->getPosition().getStart())-.25)<.001,"Loop 160 BPM menor de dos segundos se adapta a 140 BPM y entra en rejilla");
 auto recording=dir.getChildFile("Recording.wav");check(writeWave(recording,1.5),"Fixture grabacion sin BPM ni nombre de loop");importFiles({recording.getFullPathName()},2,0);
 check(audioClip()&&!audioClip()->getAutoTempo()&&std::abs(audioClip()->getPosition().getLength().inSeconds()-1.5)<.0001,"El BPM por defecto del clip no se confunde con metadatos de una grabacion");
 importFiles({hit.getFullPathName()},1,0);check(audioClip()&&!audioClip()->getAutoTempo()&&std::abs(audioClip()->getPosition().getLength().inSeconds()-.2)<.0001,"Kick one-shot conserva duracion y tono sin estirado automatico");
 previewSync=true;previewFile(loopFile);auto deadline=Time::getMillisecondCounter()+10000;while(preview->pending&&Time::getMillisecondCounter()<deadline)pump();
 check(!preview->pending&&preview->transport.isPlaying()&&std::abs(preview->tempoUsed-140)<.001&&std::abs(preview->transport.getLengthInSeconds()-4*60./140)<.001,"Preescucha loop corto se renderiza y reproduce al tempo del proyecto");
 previewFile(loopFile);check(!preview->transport.isPlaying()&&!preview->pending,"Repetir clic detiene preescucha sin dejar trabajo pendiente");
 selectClip(tracksList()[0]->getClips()[0]);auto* audio=audioClip();audio->setStart(TP(seconds(8)),false,true);scrollVertical(0);leftBeat=0;pxBeat=24;edit->getTransport().setPosition(TP(0));
 drag(timeline,{xAt(9),float(trackY(0)+12)},{xAt(9),float(trackY(0)+12)});check(std::abs(beats(edit->getTransport().getPosition())-8)<.001,"Clic en audio coloca transporte al inicio del clip");
 newProject(true,false);
}
