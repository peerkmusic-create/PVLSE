// GUI work is drained on the message thread; audio callbacks only publish an address.
void Main::pluginParameterChanged(te::AutomatableParameter& parameter,bool fromAutomation){
 if(!fromAutomation)recoveryParameterChanges.fetch_add(1,std::memory_order_relaxed);
 if(!fromAutomation)if(auto* external=parameter.getPlugin();external&&(dynamic_cast<te::ExternalPlugin*>(external)||pvfx::mapping::learn.edit==&parameter.getEdit())){touchedOwner.store(external->itemID.getRawID(),std::memory_order_relaxed);pendingTouchedParameter.store(&parameter,std::memory_order_release);}
}
void Main::setAutomationVisible(bool visible){
 pendingTouchedParameter.exchange(nullptr,std::memory_order_acq_rel);
 automation=visible;
 autoPoint=-1;
 timeline.automationDrag=nullptr;
 timeline.automationCurve=timeline.automationRange=false;
 if(visible && !autoParam){
  if(auto* volume=channelVolume())autoParam=volume->volParam;
 }
 if(!visible && focus==envelopes)focus=arrangement;
 scrollVertical(verticalPosition());
 timeline.repaint();navigator.repaint();repaint();
}
void Main::chooseAutomationParameter(te::AutomatableParameter::Ptr parameter){
 if(pvfx::mapping::learn.take(parameter))return;
 if(deck&&deck->mode&&parameter){deck->pickParameter(parameter);return;}
 if(!automation || !parameter)return;
 if(auto* owner=parameter->getTrack();owner&&owner!=edit->getMasterTrack()){
  int index=tracksList().indexOf(dynamic_cast<te::AudioTrack*>(owner));if(index<0)return;
  if(masterSelected||trackIndex!=index){masterSelected=false;trackIndex=index;selectedTracks.clear();selectedTracks.add(owner->itemID);}
 }else masterSelected=true;
 autoParam=parameter;autoPoint=-1;focus=envelopes;
 setStatus("Automatizacion: "+(parameter->getPlugin()?parameter->getPlugin()->getName()+" / ":String())+parameter->getParameterName());timeline.repaint();
}
void Main::followTouchedParameter(){
 auto* pending=pendingTouchedParameter.exchange(nullptr,std::memory_order_acquire);if(!pending||!edit||(!automation&&!(deck&&deck->mode)&&!pvfx::mapping::learn.edit.load()))return;
 // Resolve against the current edit before dereferencing: a device may have been removed meanwhile.
 auto owner=te::findPluginForID(*edit,te::EditItemID::fromRawID(touchedOwner.load(std::memory_order_relaxed)));
 if(!owner)return;
 for(int i=0,n=owner->getNumAutomatableParameters();i<n;++i){
  auto parameter=owner->getAutomatableParameter(i);
  if(parameter.get()==pending){chooseAutomationParameter(parameter);return;}
 }
}
// Automation references live in the edit tree; pluginID participates in native ID remapping.
Array<te::AutomatableParameter::Ptr> Main::automationLanes(int index)const{
    Array<te::AutomatableParameter::Ptr> result;auto all=tracksList();if(!isPositiveAndBelow(index,all.size()))return result;
    auto lanes=all[index]->state.getChildWithName("PVLSE_LANES");if(!lanes.getNumChildren())return result;
    Array<te::AutomatableParameter*> others;bool loadedOthers=false;
    for(auto lane:lanes){
        auto owner=te::EditItemID::fromString(lane[te::IDs::pluginID].toString());
        auto id=lane["parameter"].toString();
        if(auto plugin=edit->getPluginCache().getPluginFor(owner)){
            if(auto parameter=plugin->getAutomatableParameterByID(id)){
                if(parameter->getTrack()==all[index])result.add(parameter);
                continue;
            }
        }
        // Macro and modifier owners need the track's complete parameter set.
        if(!loadedOthers){others=all[index]->getAllAutomatableParams();loadedOthers=true;}
        for(auto* parameter:others)if(parameter->getOwnerID()==owner&&parameter->paramID==id){result.add(parameter);break;}
    }
    return result;
}
int Main::trackHeight(int index)const{if(paintLayout&&isPositiveAndBelow(index,paintLayout->totalHeight.size()))return paintLayout->totalHeight[index];auto all=tracksList();if(isPositiveAndBelow(index,all.size())&&rowFolded(*all[index]))return foldedHeight;return trackBaseHeight(index)+(automation?automationLanes(index).size()*78:0)+takeHeight(index);}
void Main::addAutomationLane(int index,te::AutomatableParameter::Ptr parameter){
    auto all=tracksList();if(!parameter||!isPositiveAndBelow(index,all.size())||parameter->getTrack()!=all[index])return;
    auto& undo=edit->getUndoManager();auto root=all[index]->state.getOrCreateChildWithName("PVLSE_LANES",&undo);if(automationLanes(index).contains(parameter))return;
    ValueTree lane("LANE");lane.setProperty(te::IDs::pluginID,parameter->getOwnerID().toString(),nullptr);lane.setProperty("parameter",parameter->paramID,nullptr);root.addChild(lane,-1,&undo);autoParam=parameter;timeline.repaint();
}
void Main::removeAutomationLane(int index,int laneIndex){
    auto lanes=automationLanes(index);if(!isPositiveAndBelow(laneIndex,lanes.size()))return;auto parameter=lanes[laneIndex];auto root=tracksList()[index]->state.getChildWithName("PVLSE_LANES");
    for(auto lane:root)if(lane[te::IDs::pluginID].toString()==parameter->getOwnerID().toString()&&lane["parameter"].toString()==parameter->paramID){root.removeChild(lane,&edit->getUndoManager());break;}timeline.repaint();
}
void Main::automationMenu(int index){
    auto all=tracksList();if(index>=all.size())return;Array<te::AutomatableParameter*> parameters;
    auto& list=index<0?edit->getMasterPluginList():all[index]->pluginList;for(auto p:list)if(auto* external=dynamic_cast<te::ExternalPlugin*>(p))external->refreshAutomatableParameters();parameters=index<0?timeedit::masterParameters(*this):all[index]->getAllAutomatableParams();
    auto& manager=edit->getAutomationRecordManager();PopupMenu menu;menu.addItem(2,"Leer automatizacion",true,manager.isReadingAutomation());menu.addItem(3,"Armar escritura de automatizacion",true,manager.isWritingAutomation());
    if(index>=0){menu.addItem(4,"Anadir carril del parametro actual",autoParam&&autoParam->getTrack()==all[index]);menu.addItem(5,"Mostrar todos los parametros automatizados");menu.addItem(6,"Ocultar carriles (conservar automatizacion)",!automationLanes(index).isEmpty());}
    PopupMenu choices;std::map<te::Plugin*,PopupMenu> groups;for(int n=0;n<parameters.size();++n){auto* p=parameters[n];groups[p->getPlugin()].addItem(100+n,p->getParameterName(),true,autoParam.get()==p);}for(auto& entry:groups)choices.addSubMenu(entry.first?entry.first->getName():String("Canal"),entry.second);menu.addSubMenu(index<0?"Seleccionar parametro":"Anadir carril de parametro",choices);
    auto result=pvlseui::showMenu(menu);if(result==2)manager.setReadingAutomation(!manager.isReadingAutomation());if(result==3)manager.setWritingAutomation(!manager.isWritingAutomation());
    if(result>=4){transaction();if(result==4)addAutomationLane(index,autoParam);if(result==5)for(auto* p:parameters)if(p->getCurve().getNumPoints())addAutomationLane(index,p);if(result==6)all[index]->state.removeChild(all[index]->state.getChildWithName("PVLSE_LANES"),&edit->getUndoManager());
        if(result>=100&&isPositiveAndBelow(result-100,parameters.size())){autoParam=parameters[result-100];autoPoint=-1;if(index>=0)addAutomationLane(index,autoParam);else masterSelected=true;}}
    if(result==3)setStatus(manager.isWritingAutomation()?"Escritura armada: los cambios de controles se graban durante la reproduccion":"Escritura de automatizacion desarmada");timeline.repaint();
}
AutomationArea Main::automationAt(Point<float> point)const{
    if(!automation)return{};if(point.y>=masterTop()){if(masterSelected&&autoParam&&(!autoParam->getTrack()||autoParam->getTrack()==edit->getMasterTrack()))return{autoParam,{0,float(masterTop()+3),float(contentWidth()),float(masterHeight-6)},-1,-1};return{};}
    int index=trackAtY(int(point.y));if(index<0||rowFolded(*tracksList()[index]))return{};int top=trackY(index),rowHeight=trackBaseHeight(index);if(point.y>=top+rowHeight){int lane=int(point.y-top-rowHeight)/78;auto lanes=automationLanes(index);if(isPositiveAndBelow(lane,lanes.size()))return{lanes[lane],{0,float(top+rowHeight+lane*78),float(contentWidth()),78},index,lane};}
    else if(index==trackIndex&&!masterSelected&&autoParam&&autoParam->getTrack()==tracksList()[index])return{autoParam,{0,float(top),float(contentWidth()),float(rowHeight)},index,-1};return{};
}
static float automationY(te::AutomatableParameter& parameter,Rectangle<float> area,float value){return area.getBottom()-8-parameter.valueRange.convertTo0to1(value)*(area.getHeight()-16);}
void Main::paintAutomation(Graphics& g,AutomationArea area){
    if(!area.parameter)return;Graphics::ScopedSaveState state(g);g.reduceClipRegion(area.bounds.toNearestInt());auto& parameter=*area.parameter;auto& curve=parameter.getCurve();auto bounds=area.bounds;
    g.setColour((flLayout?fl->shadow:palette::bg).withAlpha(area.lane>=0?.96f:.65f));g.fillRect(bounds);if(!flLayout&&area.track>=0)arrangementGuides::View(leftBeat,pxBeat).paint(g,bounds.toNearestInt(),false);if(focus==envelopes&&autoParam==area.parameter&&selB>selA){g.setColour(palette::accent.withAlpha(.15f));g.fillRect(Rectangle<float>(xAt(selA),bounds.getY(),xAt(selB)-xAt(selA),bounds.getHeight()));}
    g.setColour(flLayout?fl->line:palette::line);g.drawHorizontalLine(int(bounds.getBottom()-1),0,float(contentWidth()));Path path;
    for(int x=0;x<=contentWidth();x+=2){float value=curve.getNumPoints()?curve.getValueAt(TP(seconds(beatAt(float(x))))):parameter.getCurrentValue();float y=automationY(parameter,bounds,value);if(x==0)path.startNewSubPath(float(x),y);else path.lineTo(float(x),y);}
    g.setColour(flLayout?fl->gold:palette::orange);g.strokePath(path,PathStrokeType(1.6f));for(int n=0;n<curve.getNumPoints();++n){float x=xAt(beats(curve.getPointTime(n))),y=automationY(parameter,bounds,curve.getPointValue(n));if(x<-5||x>contentWidth()+5)continue;g.setColour(autoParam==area.parameter&&n==autoPoint?palette::text:(flLayout?fl->gold:palette::orange));g.fillEllipse(x-3,y-3,6,6);}
    g.setFont(10);g.setColour(palette::dim);g.drawText(parameter.getParameterName()+"  /  "+parameter.valueToString(parameter.getCurrentValue()),6,int(bounds.getY()+1),jmax(20,contentWidth()-12),15,Justification::centredLeft);
}
void Main::automationEdit(int action){
    if(!autoParam||edit->getTransport().isRecording())return;auto& curve=autoParam->getCurve();double start=selA,end=selB;bool range=end>start;
    if(action==1||action==2||action==4){
        if(!range&&!isPositiveAndBelow(autoPoint,curve.getNumPoints()))return;automationClipboard=ValueTree("AUTOMATION_CLIPBOARD");if(!range)start=end=beats(curve.getPointTime(autoPoint));automationClipboard.setProperty("length",end-start,nullptr);
        auto add=[&](double beat,float value,float shape){ValueTree point("POINT");point.setProperty("beat",beat-start,nullptr);point.setProperty("value",autoParam->valueRange.convertTo0to1(value),nullptr);point.setProperty("shape",shape,nullptr);automationClipboard.addChild(point,-1,nullptr);};
        if(range){add(start,curve.getValueAt(TP(seconds(start))),0);for(int n=0;n<curve.getNumPoints();++n){double beat=beats(curve.getPointTime(n));if(beat>start&&beat<end)add(beat,curve.getPointValue(n),curve.getPointCurve(n));}add(end,curve.getValueAt(TP(seconds(end))),0);}else add(start,curve.getPointValue(autoPoint),curve.getPointCurve(autoPoint));
        if(action==1)return;
    }
    transaction();if(action==2||action==5){if(range)curve.removePointsInRegion({TP(seconds(start)),TP(seconds(end)+.0000001)});else if(isPositiveAndBelow(autoPoint,curve.getNumPoints()))curve.removePoint(autoPoint);autoPoint=-1;}
    if((action==3||action==4)&&automationClipboard.isValid()){
        double at=action==4?(range?end:end+arrangementGrid.quantum(pxBeat)):marker,length=automationClipboard["length"];at=jmax(0.,at);
        if(length>0){float after=curve.getValueAt(TP(seconds(at+length)+.000001));float before=curve.getValueAt(TP(jmax(0.,seconds(at)-.000001)));curve.removePointsInRegion({TP(seconds(at)),TP(seconds(at+length)+.0000001)});if(at>0)curve.addPoint(TP(seconds(at)-.000001),before,0);curve.addPoint(TP(seconds(at+length)+.000001),after,0);}
        for(auto point:automationClipboard)autoPoint=curve.addPoint(TP(seconds(at+double(point["beat"]))),autoParam->valueRange.convertFrom0to1(float(point["value"])),float(point["shape"]));selA=at;selB=at+length;marker=at;
    }timeline.repaint();
}
