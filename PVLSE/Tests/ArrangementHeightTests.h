#pragma once
void Main::runArrangementHeightTests(const File& dir,std::function<void(bool,String)> check) {
    struct CancelledRender final : te::RenderManager::Job {
        CancelledRender(te::Engine& e,const File& f):Job(e,te::AudioFile(e,f)){}
        bool setUpRender() override{return false;}bool renderNextBlock() override{return true;}bool completeRender() override{return false;}
    };
    struct Observer final : te::RenderManager::Job::Listener {
        int starts=0,ends=0;
        void jobStarted(te::RenderManager::Job&) override {++starts;}
        void jobFinished(te::RenderManager::Job& job,bool) override {++ends;job.removeListener(this);}
    } observer;
    {
        te::RenderManager::Job::Ptr job=new CancelledRender(engine,dir.getChildFile("cancelled-background.wav"));
        job->addListener(&observer);job->cancelJob();
        for(int i=0;i<50&&!observer.ends;++i)MessageManager::getInstance()->runDispatchLoopUntil(10);
        check(observer.starts==0&&observer.ends==1&&!engine.getBackgroundJobs().getPool().contains(job.get()),"Cancelar una tarea de render antes de su inicio nunca la deja en la cola de audio");
        job->removeListener(&observer);
    }
    const bool wasVisible=isVisible();setVisible(true);
    const int width=getWidth(),height=getHeight(),preferred=detailHeight,restored=detailRestoreHeight;
    const bool shown=showDetail,overview=showOverview;
    newProject(true);showDetail=true;detailMidi=false;showOverview=true;detailHeight=310;
    setSize(1600,900);resized();
    auto pointer=[&](int y,bool held){
        Point<int> appPos(detailGrip.getX()+detailGrip.getWidth()/2,y);
        auto local=detailGrip.getLocalPoint(this,appPos).toFloat();
        return MouseEvent(Desktop::getInstance().getMainMouseSource(),local,ModifierKeys(held?ModifierKeys::leftButtonModifier:0),
              1,0,0,0,0,&detailGrip,&detailGrip,Time::getCurrentTime(),local,Time::getCurrentTime(),1,false);
    };
    auto dragHeight=[&](int target) {
        const int start=detailGrip.getBounds().getCentreY(),end=start+visibleDetailHeight()-target;
        detailGrip.mouseDown(pointer(start,true));
        for(int i=1;i<=5;i++)detailGrip.mouseDrag(pointer(start+(end-start)*i/5,true));
        detailGrip.mouseUp(pointer(end,false));
    };
    dragHeight(73);
    check(visibleDetailHeight()==73&&timeline.getBottom()==getHeight()-28-73,"El separador baja de 220 a 73 pixeles sin saltos al mover su propio componente");
    dragHeight(-20);
    auto available=getHeight()-28;
    auto centre=detailGrip.getBounds().getCentre();
    auto* target=getComponentAt(centre);
    Logger::writeToLog("QA ARRANGEMENT BOTTOM height="+String(visibleDetailHeight())+" bottom="+String(timeline.getBottom())+
                       " targetGrip="+String(int(target==&detailGrip))+" x="+String(centre.x)+" y="+String(centre.y));
    check(visibleDetailHeight()==0&&timeline.getBottom()==available&&target==&detailGrip&&!devices.isVisible()&&!pluginStrip.isVisible()&&!piano.isVisible(),
          "El Arrangement ocupa toda la altura util y el tirador inferior sigue accesible");
    saveUI();showDetail=true;detailHeight=400;detailRestoreHeight=400;restoreUI();resized();
    check(visibleDetailHeight()==0&&detailRestoreHeight==73,"Reabrir la configuracion conserva el panel plegado y su altura anterior");
    selectMaster();addDevice({"Utility",Utility::xmlTypeName});
    check(visibleDetailHeight()==0&&timeline.getBottom()==available,"Insertar un efecto mantiene el espacio elegido para el Arrangement");
    {
        FileOutputStream out(dir.getChildFile("PVLSE_0.5.8_Arrangement.png"));
        check(PNGImageFormat().writeImageToStream(createComponentSnapshot(getLocalBounds()),out),"Captura del Arrangement con el separador en el borde inferior");
    }
    detailGrip.mouseDoubleClick(pointer(detailGrip.getBounds().getCentreY(),false));
    check(visibleDetailHeight()==73,"El doble clic recupera la altura anterior");
    dragHeight(0);dragHeight(147);
    check(visibleDetailHeight()==147&&devices.isVisible()&&timeline.getBottom()==available-147,"Arrastrar hacia arriba desde el borde recupera el editor a la altura exacta");
    addDevice({"Utility",Utility::xmlTypeName});check(visibleDetailHeight()==147,"Un segundo efecto no agranda el panel de dispositivos");
    dragHeight(10000);
    auto wanted=detailHeight;
    check(visibleDetailHeight()==maximumDetailHeight()&&masterTop()>=48&&timeline.getY()>=113,"El extremo superior del separador conserva regla, master y desplazamiento");
    setSize(1280,800);resized();bool fits=timeline.getBottom()<=getHeight()-28&&masterTop()>=48;
    setSize(1600,900);resized();
    check(fits&&visibleDetailHeight()==wanted,"Cambiar el tamano de ventana conserva la altura preferida dentro del espacio disponible");
    dragHeight(0);viewButton.onClick();check(visibleDetailHeight()>0,"El boton CLIP / FX tambien recupera el panel plegado");
    newProject(true);showOverview=overview;showDetail=shown;detailHeight=preferred;detailRestoreHeight=restored;setSize(width,height);resized();saveUI();setVisible(wasVisible);
}
