#pragma once
void Main::runAutomationTests(const File& dir,std::function<void(bool,String)> check){
    newProject(false);selectTrack(0);edit->tempoSequence.getTempo(0)->setBpm(120);trackScroll=0;
    const auto toggle = [this](Component* origin){keyPressed(KeyPress('A'),origin);};
    check(!automation,"Proyecto nuevo con la vista de automatizacion cerrada");
    auto originalFocus=focus;
    auto otherPan=tracksList()[1]->getVolumePlugin()->panParam;
    chooseAutomationParameter(otherPan);
    check(!automation && trackIndex==0 && focus==originalFocus,"Mover un parametro con la vista cerrada conserva la pista y el foco");
    addAutomationLane(0,channelVolume()->volParam);
    check(!automation,"Configurar un carril no abre la vista");
    toggle(&browser.search);toggle(&piano);toggle(&clipEditor);toggle(&devices);
    check(!automation,"A en busqueda, piano roll, editor de audio o dispositivos no activa los carriles");
    toggle(&timeline);
    check(automation,"A en Arrangement muestra la automatizacion");
    chooseAutomationParameter(channelVolume()->volParam);
    toggle(&timeline);
    check(!automation && focus!=envelopes,"Cerrar con A devuelve el foco de edicion al Arrangement");
    toggle(&timeline);
    {
        auto volume=track()->getVolumePlugin()->volParam,panParameter=track()->getVolumePlugin()->panParam;
        transaction();addAutomationLane(0,volume);addAutomationLane(0,panParameter);addAutomationLane(0,volume);
        check(automationLanes(0).size()==2&&trackHeight(0)==rowHeight+156,"Carriles multiples sin duplicar parametros y altura de pista ajustada");
        check(trackAtY(trackY(0)+rowHeight+90)==0&&trackY(1)==36+trackHeight(0),"Hit-testing y posiciones respetan los carriles de automatizacion");
        auto area=automationAt({10.f,float(trackY(0)+rowHeight+80)});check(area.parameter==panParameter&&area.lane==1,"Cada carril identifica su propio parametro");
        auto& curve=volume->getCurve();curve.addPoint(TP(0),.1f,0);curve.addPoint(TP(1),.8f,.55f);curve.addPoint(TP(2),.4f,0);curve.addPoint(TP(6),.2f,0);
        autoParam=volume;focus=envelopes;selA=0;selB=4;automationEdit(1);marker=8;automationEdit(3);
        check(curve.getNumPoints()>=7&&std::abs(curve.getValueAt(TP(5))-.8f)<.0001,"Copiar y pegar automatizacion conserva valores y puntos del tramo");
        int shape=curve.indexBefore(TP(5.000001));check(shape>=0&&std::abs(curve.getPointCurve(shape)-.55f)<.0001,"Pegar automatizacion conserva la curvatura interior");
        check(std::abs(curve.getValueAt(TP(6.01))-.2f)<.001,"Pegar automatizacion conserva el valor posterior al tramo");
        edit->getUndoManager().clearUndoHistory();selA=8;selB=12;int before=curve.getNumPoints();automationEdit(5);check(curve.getNumPoints()<before,"Eliminar seleccion afecta a los puntos de ese tramo");edit->getUndoManager().undo();check(curve.getNumPoints()==before,"Deshacer restaura el tramo de automatizacion en un paso");
        selectHeader(0,{});duplicateTracks();int copied=trackIndex;auto lanes=automationLanes(copied);check(lanes.size()==2&&lanes[0]!=volume&&lanes[0]->getTrack()==track(),"Duplicar pista remapea los carriles a los dispositivos copiados");
        if(lanes.size()){auto original=volume->getCurve().getNumPoints();lanes[0]->getCurve().clear();check(volume->getCurve().getNumPoints()==original,"La copia tiene automatizacion independiente");}
    }
    selectTrack(0);automation=true;autoParam=track()->getVolumePlugin()->volParam;focus=envelopes;showDetail=false;resized();timeline.repaint();
    {FileOutputStream out(dir.getChildFile("PVLSE_Automation.png"));PNGImageFormat().writeImageToStream(createComponentSnapshot(getLocalBounds()),out);}
    auto saved=dir.getChildFile("Automation_Lanes.pvlse");te::EditFileOperations(*edit).saveAs(saved,true);load(saved);check(!automation,"Reabrir un proyecto con carriles empieza con la vista cerrada");toggle(&timeline);check(automationLanes(0).size()==2&&automationLanes(0)[0]->getCurve().getNumPoints()>0,"Reabrir recupera carriles, referencias y curvas");
    showDetail=true;resized();scrollVertical(115);check(verticalOffset>0&&trackY(0)<36,"Desplazamiento vertical permite recorrer carriles dentro de una pista");scrollVertical(0);selectMaster();autoParam=channelVolume()->volParam;auto area=automationAt({20.f,float(masterTop()+20)});check(area.parameter==autoParam&&area.track==-1,"La automatizacion del Master dispone de area editable propia");area.parameter=nullptr;
    newProject(true);automation=false;showDetail=true;resized();
}
