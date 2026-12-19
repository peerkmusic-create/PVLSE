#pragma once
// Exercise the real dispatch queue and the production 30 Hz timer together.
int Main::runLiveQA(const File& dir) {
    dir.createDirectory();StringArray lines;int failures=0;
    auto log=[&](String s){lines.add(s);dir.getChildFile("live-validation.txt").replaceWithText(lines.joinIntoString("\n"));};
    auto check=[&](bool ok,String s){log((ok?"PASS ":"FAIL ")+s);if(!ok)++failures;};
    auto pump=[](int ms){MessageManager::getInstance()->runDispatchLoopUntil(ms);};
    auto press=[&](Button& button){button.triggerClick();pump(160);};
    auto clickAt=[&](Component& component,Point<float> point){
        if(auto* peer=getPeer()){
            auto p=peer->getComponent().getLocalPoint(&component,point);
            auto send=[&](int mods){peer->handleMouseEvent(MouseInputSource::mouse,p,ModifierKeys(mods),1,0,Time::currentTimeMillis());};
            send(0);send(ModifierKeys::leftButtonModifier);send(0);pump(60);
        }
    };
    newProject(true);startTimerHz(30);computerMidi=false;
    check(AudioBehaviour::threadBudget(1)==1&&AudioBehaviour::threadBudget(2)==1&&AudioBehaviour::threadBudget(64)==16&&AudioBehaviour::threadBudget(8)==6,"Presupuesto de audio deja capacidad para interfaz y driver");
    log("BEGIN live dispatch / timer / audio");
    auto scanRoot=dir.getChildFile("LiveScanFixture");scanRoot.createDirectory();
    for(int n=0;n<1000;++n)scanRoot.getChildFile("Sample_"+String(n)+".wav").replaceWithText("catalogue fixture");
    scanRoot.getChildFile("Invalid.vst3").replaceWithText("isolated invalid probe");
    Discovery liveScan(engine.getPluginManager().knownPluginList,dir.getChildFile("LiveScanIndex"));
    liveScan.start(false,{scanRoot});
    int initialTick=tick;pump(1500);check(tick-initialTick>=15,"Temporizador de interfaz activo en reposo");
    press(play);check(edit->getTransport().isPlaying(),"PLAY mediante callback asincrono de boton");
    auto callbacks=playbackWatchdog->audioCallbacks();auto initialPosition=edit->getTransport().getPosition();pump(1200);
    check(edit->getTransport().getPosition()>initialPosition,"Reloj de reproduccion avanza con interfaz activa");
    check(playbackWatchdog->audioCallbacks()>callbacks,"El dispositivo entrega callbacks reales durante la reproduccion");
    bool selectedOK=true;
    for(int n=0;n<24;++n){
        log("STEP select "+String(n));
        int row=n%4;clickAt(timeline,{float(contentWidth()+35),float(trackY(row)+12)});
        selectedOK&=trackIndex==row;
        if(n%4==0){press(viewButton);press(viewButton);}
    }
    check(selectedOK&&edit->getTransport().isPlaying(),"24 selecciones de pistas con raton y cambios de editor durante audio");
    log("STEP plugin controls");selectTrack(0);detailMidi=false;resized();
    auto* native=dynamic_cast<InstrumentBridge*>(currentPlugins()[0]);
    if(native){
        for(int n=0;n<40;++n){auto* p=native->processor->getParameters()[0];p->setValueNotifyingHost(float(n%10)/10.f);pump(40);}
        check(std::abs(native->val(0)-.9f)<.01f,"Controles nativos llegan al host durante reproduccion");
    }else check(false,"Instrumento inicial disponible");
    log("STEP add remove");
    for(int n=0;n<8;++n){press(addAudio);focus=tracks;deleteTracks();pump(100);}
    check(visibleTracks().size()==4,"Crear y eliminar pistas con el motor funcionando");
    log("STEP stop");press(stop);check(!edit->getTransport().isPlaying(),"STOP responde despues de las interacciones");
    log("STEP keyboard");timeline.grabKeyboardFocus();if(auto* peer=getPeer())peer->handleKeyPress(KeyPress(KeyPress::spaceKey));pump(300);
    check(edit->getTransport().isPlaying(),"Espacio atraviesa el despachador de teclado");press(stop);
    log("STEP fullscreen");auto* window=findParentComponentOfClass<ProjectWindow>();
    if(window&&onToggleFullscreen){auto before=window->getBounds();onToggleFullscreen();pump(150);check(window->inPresentation()&&!window->isUsingNativeTitleBar()&&window->getTitleBarHeight()==0,"F11 elimina titulo y marco de ventana");onToggleFullscreen();pump(150);check(!window->inPresentation()&&window->isUsingNativeTitleBar()&&window->getBounds()==before,"Salir de pantalla completa restaura la ventana");}
    log("STEP plugin folders");browserSection.setSelectedId(2,dontSendNotification);browser.refresh();
    int catalogues=0;
    for(int i=0;i<getNumChildComponents();++i)if(dynamic_cast<Browser::FolderTree*>(getChildComponent(i)))++catalogues;
    check(catalogues==1&&browser.tree.getRootItem()&&browser.tree.getRootItem()->getNumSubItems()>0,"Un solo catalogo de plugins en el lateral izquierdo");
    showRightLibrary=true;resized();check(rightLibrary->isVisible()&&rightLibrary->getX()>browser.tree.getRight()&&rightLibrary->add.isShowing(),"El lateral derecho permite anclar carpetas");
    auto begin=Time::getMillisecondCounterHiRes();initialTick=tick;double maxGap=0,last=begin;
    while(Time::getMillisecondCounterHiRes()-begin<5000){pump(40);auto now=Time::getMillisecondCounterHiRes();maxGap=jmax(maxGap,now-last);last=now;}
    check(tick-initialTick>=50,"Interfaz sigue atendiendo eventos al terminar");log("MAX_DISPATCH_GAP_MS "+String(maxGap,2));
    check(!liveScan.running()&&liveScan.snapshot({},0).total==1000,"Exploracion de mil archivos y cuarentena VST3 junto a la interfaz y el audio");
    log("STEP native bridge regression");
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
    {FileOutputStream shot(dir.getChildFile("PVLSE_0.5.6_Live.png"));PNGImageFormat().writeImageToStream(createComponentSnapshot(getLocalBounds()),shot);}
    log("FAILURES "+String(failures));stopTimer();return failures?1:0;
}
