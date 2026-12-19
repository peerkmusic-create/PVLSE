newProject(false,true);setVisible(true);setSize(1600,960);
showBrowser=true;browserWidth=350;categoryWidth=126;showRightLibrary=false;showDetail=true;detailHeight=212;detailMidi=false;resized();scrollVertical(0);
auto drag=[&](ResizeGrip& grip,Point<int> delta){
    const auto start=grip.getBounds().getCentre();
    auto event=[&](Point<int> point,bool down){
        auto local=grip.getLocalPoint(this,point).toFloat();
        return MouseEvent(Desktop::getInstance().getMainMouseSource(),local,ModifierKeys(down?ModifierKeys::leftButtonModifier:0),
            1,0,0,0,0,&grip,&grip,Time::getCurrentTime(),local,Time::getCurrentTime(),1,false);
    };
    grip.mouseDown(event(start,true));
    for(int i=1;i<=8;++i)grip.mouseDrag(event(start+Point<int>(delta.x*i/8,delta.y*i/8),true));
    grip.mouseUp(event(start+delta,false));
};
check(categoryRail.isVisible()&&categoryRail.getRight()<browser.tree.getX(),"La biblioteca ancha muestra categorias y contenido en dos columnas");
drag(categoryGrip,{40,0});
check(categoryWidth==166&&browser.tree.getX()==170,"El divisor interior mueve la columna de resultados");
drag(leftGrip,{-370,0});
check(!showBrowser&&timeline.getX()==0&&getComponentAt(leftGrip.getBounds().getCentre())==&leftGrip,"Se cierra la biblioteca y se conserva el borde izquierdo");
drag(leftGrip,{370,0});
check(showBrowser&&browserWidth==370&&timeline.getX()==370,"Se reabre y dimensiona la biblioteca desde el mismo borde");
drag(rightGrip,{-246,0});
check(showRightLibrary&&rightWidth==246&&rightLibrary->isVisible(),"El borde derecho abre la biblioteca en el ancho arrastrado");
drag(rightGrip,{280,0});
check(!showRightLibrary&&getComponentAt(rightGrip.getBounds().getCentre())==&rightGrip,"El panel derecho se cierra y mantiene el tirador accesible");
drag(detailGrip,{0,240});
check(visibleDetailHeight()==0&&detailGrip.getWidth()==getWidth()&&getComponentAt(detailGrip.getBounds().getCentre())==&detailGrip,"El panel inferior se cierra por completo y su borde ocupa todo el ancho");
drag(detailGrip,{0,-28});
check(pluginStrip.isVisible()&&!chain.isVisible(),"Con 28 pixeles de apertura ya aparecen los modulos");
drag(detailGrip,{0,-184});
check(visibleDetailHeight()==212&&pluginStrip.isVisible()&&pluginStrip.getRight()<pluginOpen.getX()&&devices.getWidth()==1590&&browser.tree.getBottom()<=detailGrip.getBottom(),"El arrastre inferior descubre los modulos bajo todo el arreglo y la biblioteca");
const int total=tracksList().size();auto returns=returnRows();
auto drop=[&](const Browser::Item& item,int y){timeline.itemDropped({itemDescription(item),&browser.tree,{65,y}});};
Browser::Item util{"Utility",Utility::xmlTypeName};
selectTrack(0);drop(util,trackY(1)+12);
check(tracksList().size()==total&&trackIndex==1&&track()->pluginList.findFirstPluginOfType<Utility>()&&
      !tracksList()[0]->pluginList.findFirstPluginOfType<Utility>(),"Arrastrar al cuerpo de otra pista inserta el efecto solo en esa pista");
drop(util,trackY(returns[0])+8);
check(trackIndex==returns[0]&&currentPlugins().findFirstPluginOfType<Utility>()&&tracksList().size()==total,"Soltar un efecto en el retorno A usa su cadena");
drop(util,masterTop()+10);
check(masterSelected&&currentPlugins().findFirstPluginOfType<Utility>()&&tracksList().size()==total,"Soltar un efecto en Main usa la cadena master");
int count=currentPlugins().size();drop({"Peerk Kick Engine",KickInstrument::xmlTypeName,{},true},masterTop()+10);
check(currentPlugins().size()==count&&tracksList().size()==total,"Un instrumento en Main conserva las cadenas y el numero de pistas");
drop(util,trackAreaBottom()+8);
check(tracksList().size()==total+1&&currentPlugins().findFirstPluginOfType<Utility>(),"El margen vacio crea una pista con el efecto");
detailHeight=0;showDetail=false;resized();
drop({"Siksless","pvlse_factory_siksless"},trackY(1)+8);
auto* vst=currentPlugins().findFirstPluginOfType<factoryDevices::Instance>();
auto until=Time::getMillisecondCounterHiRes()+18000;
while(vst&&vst->isInitialisingAsync()&&Time::getMillisecondCounterHiRes()<until)MessageManager::getInstance()->runDispatchLoopUntil(25);
timerCallback();MessageManager::getInstance()->runDispatchLoopUntil(25);
check(windows.isEmpty(),"Carga con controles inferiores sin abrir una ventana");openDevice();
check(vst&&vst->getAudioPluginInstance()&&windows.size()==1&&windows[0]->isVisible()&&windows[0]->keep.get()==vst,
      "Ventana abre la interfaz original de Siksless");
check(visibleDetailHeight()>0&&devicePanel&&devicePanel->plugin()==vst&&pluginStrip.isVisible(),"La insercion reabre la cadena inferior y presenta el modulo");
if(!windows.isEmpty()&&vst){
   auto* floating=windows[0];auto* panel=devicePanel.getComponent();auto* native=vst->getAudioPluginInstance()->getActiveEditor();
   floating->closeButtonPressed();
   check(!floating->isVisible()&&devicePanel.getComponent()==panel&&vst->getAudioPluginInstance()->getActiveEditor()==native,
         "Cerrar la ventana conserva la instancia, el editor y el modulo de Siksless");
   selectTrack(0);selectTrack(1);
   for(int i:deviceOrder())if(currentPlugins()[i]==vst)chain.setSelectedItemIndex(i,sendNotificationSync);
   openDevice();check(windows.size()==1&&windows[0]==floating&&floating->isVisible()&&devicePanel&&devicePanel->plugin()==vst,
                     "Reabrir Siksless reutiliza la ventana al regresar a su canal");
   floating->closeButtonPressed();
}
auto wav=dir.getChildFile("Library_loop_120bpm.wav");
{
    AudioBuffer<float> data(2,96000);data.clear();
    for(int beat=0;beat<4;++beat)for(int ch=0;ch<2;++ch)data.setSample(ch,beat*24000,.77f);
    WavAudioFormat format;auto out=wav.createOutputStream();
    std::unique_ptr<AudioFormatWriter> writer(format.createWriterFor(out.release(),48000,2,24,{},0));
    if(writer)writer->writeFromAudioSampleBuffer(data,0,data.getNumSamples());
}
auto* audioTrack=tracksList()[0];auto beforeAudio=tracksList().size();
const int at=roundToInt(xAt(2.07));
timeline.filesDropped({wav.getFullPathName()},at,trackY(0)+7);
auto* added=dynamic_cast<te::WaveAudioClip*>(audioTrack->getClips().getFirst());
check(added&&added->getAutoTempo()&&std::abs(beats(added->getPosition().getStart())-importBeat(beatAt(float(at))))<.001&&tracksList().size()==beforeAudio,"Un loop de 120 BPM soltado sobre audio entra en su pista a tempo y cuantizado");
auto* returnTrack=tracksList()[returnRows()[0]];auto returnClips=returnTrack->getClips().size();
timeline.filesDropped({wav.getFullPathName()},60,trackY(returnRows()[0])+7);
check(returnTrack->getClips().size()==returnClips&&tracksList().size()==beforeAudio,"Soltar un clip de audio en retorno preserva su cadena");
selectTrack(1);detailMidi=false;
for(int i:deviceOrder())if(currentPlugins()[i]==vst)chain.setSelectedItemIndex(i,sendNotificationSync);
resized();
newProject(true,true);setSize(1920,1080);browserWidth=318;detailHeight=212;showDetail=true;detailMidi=false;resized();scrollVertical(0);
selectTrack(0);addDevice({"Siksless","pvlse_factory_siksless"});
auto* siksless=currentPlugins().findFirstPluginOfType<factoryDevices::Instance>();
until=Time::getMillisecondCounterHiRes()+18000;
while(siksless&&siksless->isInitialisingAsync()&&Time::getMillisecondCounterHiRes()<until)MessageManager::getInstance()->runDispatchLoopUntil(25);
timerCallback();MessageManager::getInstance()->runDispatchLoopUntil(120);
for(auto* window:windows)window->closeButtonPressed();
auto frame=createComponentSnapshot(getLocalBounds());auto out=dir.getChildFile("PVLSE_workspace.png").createOutputStream();
check(out&&PNGImageFormat().writeImageToStream(frame,*out),"Captura del Arrangement, biblioteca, retornos y modulo inferior");

auto rgb=[&](int row,int y){
    Point<int> point=timeline.getPosition()+Point<int>(contentWidth()+nameWidth-5,y);
    return frame.getPixelAt(point.x,point.y);
};
auto rows=visibleTracks();auto returnIndices=returnRows();
bool colours=rows.size()==4&&returnIndices.size()==2;
const Colour expected[]={palette::blue,palette::accent,palette::yellow,palette::aqua};
for(int i=0;colours&&i<4;++i){
    const int row=rows[i];
    colours=rgb(row,trackY(row)+trackBaseHeight(row)-6)==expected[i];
}
check(colours&&rgb(-1,trackY(returnIndices[0])+8)==palette::returnYellow&&rgb(-1,trackY(returnIndices[1])+8)==palette::orange&&rgb(-1,masterTop()+masterHeight-8)==palette::main,
      "La captura del DAW contiene los siete colores del video en las cabeceras a toda altura");
