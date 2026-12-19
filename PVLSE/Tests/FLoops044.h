// Validate the actual FL header hit areas and the geometry used by the mouse.
// Run inside the 043 test fixture, sharing its hosted transport and instruments.
{
    check(ui.trackColumn.getRight()==timeline.getX()&&contentWidth()==timeline.getWidth()
          &&!mixer->isVisible(),"Cabeceras a la izquierda sin canal lateral ni mezclador de Arrangement");
    auto lookup=[&](String action,int row){
        auto tid=ui.id(tracksList()[row]);
        for(const auto& hit:ui.hits)if(hit.part==FLoops::Playlist&&hit.obj==tid&&hit.key==action)
            return hit.r.getCentre();
        return Point<int>{-1,-1};
    };
    auto clickHeader=[&](String key,int row,int mods=0){
        auto img=createComponentSnapshot(getLocalBounds());
        auto p=lookup(key,row);
        if(p.x<0||getComponentAt(p)!=&ui||ui.find(p).key!=key)return false;
        auto event=[&](int flags){
            auto now=Time::getCurrentTime();
            return MouseEvent(Desktop::getInstance().getMainMouseSource(),p.toFloat(),ModifierKeys(flags),1,0,0,0,0,
               &ui,&ui,now,p.toFloat(),now,1,false);
        };
        ui.mouseDown(event(mods|ModifierKeys::leftButtonModifier));ui.mouseUp(event(mods));return true;
    };
    auto muted=track0->isMuted(false);
    check(clickHeader("laneMute",0)&&track0->isMuted(false)!=muted&&windows.isEmpty(),"LED de pista silencia sin abrir el instrumento");
    clickHeader("laneMute",0);
    check(clickHeader("laneSolo",0)&&track0->isSolo(false)&&windows.isEmpty(),"Solo independiente del instrumento");
    clickHeader("laneSolo",0);
    check(clickHeader("laneName",1,ModifierKeys::shiftModifier)&&windows.isEmpty(),"Seleccion con modificador sin abrir el instrumento");
    if(isShowing()||SystemStats::getEnvironmentVariable("PVLSE_QA_WINDOWS","").isNotEmpty()){
        check(clickHeader("laneName",0)&&!windows.isEmpty()&&windows[0]->keep->isSynth()&&ui.isVisible(),"Un clic de pista abre el instrumento");
        windows.clear();
    }
    check(clickHeader("laneFold",0)&&rowFolded(*track0)&&trackY(1)==Main::barRulerHeight+Main::foldedHeight,"Plegar conserva la alineacion con la rejilla");
    check(clickHeader("laneFold",0)&&!rowFolded(*track0),"Desplegar pista");
    const auto normal=timeline.createComponentSnapshot(timeline.getLocalBounds());
    const auto pixel=normal.getPixelAt(9,8);
    check(pixel==ui.base&&pixel!=palette::panel,"Regla de Playlist independiente de la paleta de Arrangement");
    photo("FLoops_Canales");
    setAutomationVisible(true);resized();photo("FLoops_Auto");
    setAutomationVisible(false);resized();
}
