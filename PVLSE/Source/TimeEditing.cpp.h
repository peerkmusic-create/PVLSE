// Arrangement-wide and track-range editing. Native Tracktion operations keep clip offsets/loops.
namespace timeedit {
static void insertCurve(te::AutomationCurve& curve,te::TimePosition at,te::TimeDuration length){
    if(!curve.getNumPoints())return;float value=curve.getValueAt(at);for(int i=curve.getNumPoints();--i>=0;)if(curve.getPointTime(i)>=at)curve.movePoint(i,curve.getPointTime(i)+length,curve.getPointValue(i),false);
    curve.addPoint(at,value,0);curve.addPoint(at+length,value,0);
}
static Array<te::AutomatableParameter*> masterParameters(Main& app){Array<te::AutomatableParameter*> result;for(auto p:app.edit->getMasterPluginList())for(auto parameter:p->getAutomatableParameters())result.addIfNotAlreadyThere(raw(parameter));for(auto parameter:app.edit->getMasterVolumePlugin()->getAutomatableParameters())result.addIfNotAlreadyThere(raw(parameter));return result;}
}
void Main::selectTimeRange(double start,double end,int first,int last){
    selA=jmax(0.,jmin(start,end));selB=jmax(start,end);marker=selA;selectionIsRange=true;rangeFirst=jmax(0,jmin(first,last));rangeLast=jmin(tracksList().size()-1,jmax(first,last));selected.clear();
    for(int i=rangeFirst;i<=rangeLast;++i)for(auto* clip:tracksList()[i]->getClips())if(beats(clip->getPosition().getStart())<selB&&beats(clip->getPosition().getEnd())>selA)selected.add(clip);
    piano.selection.clear();piano.active=nullptr;focus=arrangement;refreshEditing();timeline.repaint();
}
void Main::shiftLocators(double from,double length,bool remove){
    auto root=locatorRoot(false);auto& undo=edit->getUndoManager();auto map=[&](double beat){return remove?(beat>=from+length?beat-length:beat>from?from:beat):(beat>=from?beat+length:beat);};
    for(int i=root.getNumChildren();--i>=0;){auto item=root.getChild(i);double start=item["beat"],end=item["end"];if(remove&&start>=from&&start<from+length&&(end<0||end<=from+length)){root.removeChild(item,&undo);continue;}item.setProperty("beat",map(start),&undo);if(end>=0)item.setProperty("end",jmax(map(start),map(end)),&undo);}
}
bool Main::editTime(int action,bool showDialog){
 if(action!=2)for(auto* t:tracksList())if(isFrozen(t)){setStatus("Descongela las pistas antes de editar tiempo global");return false;}
    // 1 insert silence, 2 copy, 3 cut, 4 paste, 5 duplicate, 6 delete.
    if(!edit||edit->getTransport().isRecording()){setStatus("Deten la grabacion antes de editar tiempo");return false;}
    double from=selA,to=selB;if(!(to>from)){from=marker;to=from+4;}
    if(action==1&&showDialog&&!(selB>selA)){AlertWindow dialog("Insertar silencio","Duracion en negras",AlertWindow::NoIcon);dialog.addTextEditor("beats","4","Negras");dialog.addButton("Insertar",1);dialog.addButton("Cancelar",0);if(dialog.runModalLoop()!=1)return false;from=marker;to=from+dialog.getTextEditorContents("beats").getDoubleValue();}
    if(!std::isfinite(from)||!std::isfinite(to)||from<0||(action==2 ? seconds(to)-seconds(from)<0.5/editSampleRate() : to-from<GridSettings::minimum)||to-from>1000000)return false;
    if(action==2||action==3||action==5){
        ValueTree copied("PVLSE_TIME_CLIPBOARD");copied.setProperty("length",to-from,nullptr);copied.setProperty("project",project.getFullPathName(),nullptr);
        auto temporary=te::createEmptyEdit(engine,File());temporary->tempoSequence.copyFrom(edit->tempoSequence);auto target=temporary->insertNewAudioTrack(te::TrackInsertPoint::getEndOfTracks(*temporary),nullptr);
        for(auto* track:tracksList()){ValueTree row("ROW");row.setProperty("track",track->itemID.toString(),nullptr);row.setProperty("name",track->getName(),nullptr);
            for(auto* clip:track->getClips()){double begin=beats(clip->getPosition().getStart()),end=beats(clip->getPosition().getEnd());if(end<=from||begin>=to)continue;
                if(seconds(jmin(end,to))-seconds(jmax(begin,from))<.5/editSampleRate())continue;
                auto state=clip->state.createCopy();te::EditItemID::remapIDs(state,nullptr,*temporary);auto* trimmed=target->insertClipWithState(state);if(!trimmed)return false;
                if(auto* wave=dynamic_cast<te::WaveAudioClip*>(trimmed))wave->getSourceFileReference().setToDirectFileReference(dynamic_cast<te::WaveAudioClip*>(clip)->getSourceFileReference().getFile(),false);
                if(begin<from)trimmed->setStart(TP(seconds(from)),true,false);if(end>to)trimmed->setEnd(TP(seconds(to)),true);
                ValueTree item("ITEM");item.setProperty("start",jmax(begin,from)-from,nullptr);item.setProperty("length",jmin(end,to)-jmax(begin,from),nullptr);item.addChild(trimmed->state.createCopy(),-1,nullptr);row.addChild(item,-1,nullptr);trimmed->removeFromParent();
            }copied.addChild(row,-1,nullptr);}
        for(auto* param:edit->getAllAutomatableParams(true)){auto& curve=param->getCurve();if(!curve.getNumPoints())continue;ValueTree envelope("ENVELOPE");envelope.setProperty("owner",param->getOwnerID().toString(),nullptr);envelope.setProperty("param",param->paramID,nullptr);
            auto point=[&](double beat,float value,float shape){ValueTree p("POINT");p.setProperty("beat",beat-from,nullptr);p.setProperty("value",value,nullptr);p.setProperty("shape",shape,nullptr);envelope.addChild(p,-1,nullptr);};
            point(from,curve.getValueAt(TP(seconds(from))),0);for(int i=0;i<curve.getNumPoints();++i){double b=beats(curve.getPointTime(i));if(b>from&&b<to)point(b,curve.getPointValue(i),curve.getPointCurve(i));}point(to,curve.getValueAt(TP(seconds(to))),0);copied.addChild(envelope,-1,nullptr);}
        for(auto location:locatorRoot(false)){double begin=location["beat"],end=location["end"];if(begin>=from&&begin<to){auto copy=location.createCopy();copy.setProperty("beat",begin-from,nullptr);copy.setProperty("end",end>=0?jmin(to,end)-from:-1.,nullptr);copied.addChild(copy,-1,nullptr);}}
        auto addTempo=[&](double beat,double bpm,float curve){ValueTree t("TEMPO_COPY");t.setProperty("beat",beat-from,nullptr);t.setProperty("bpm",bpm,nullptr);t.setProperty("curve",curve,nullptr);copied.addChild(t,-1,nullptr);};
        addTempo(from,edit->tempoSequence.getBpmAt(TP(seconds(from))),edit->tempoSequence.getTempoAt(BP(from)).getCurve());for(auto* t:edit->tempoSequence.getTempos())if(t->getStartBeat().inBeats()>from&&t->getStartBeat().inBeats()<to)addTempo(t->getStartBeat().inBeats(),t->getBpm(),t->getCurve());
        auto addSig=[&](double beat,const te::TimeSigSetting& sig){ValueTree t("SIG_COPY");t.setProperty("beat",beat-from,nullptr);t.setProperty("signature",sig.getStringTimeSig(),nullptr);copied.addChild(t,-1,nullptr);};addSig(from,edit->tempoSequence.getTimeSigAt(BP(from)));for(auto* t:edit->tempoSequence.getTimeSigs())if(t->getStartBeat().inBeats()>from&&t->getStartBeat().inBeats()<to)addSig(t->getStartBeat().inBeats(),*t);
        timeClipboard=copied;if(action==2){setStatus("Tiempo copiado: "+String(to-from,3)+" negras / todas las pistas");return true;}
    }
    if(action==4||action==5){if(!timeClipboard.isValid())return false;if(timeClipboard["project"].toString()!=project.getFullPathName()){setStatus("Este portapapeles de tiempo pertenece a otro proyecto");return false;}for(auto row:timeClipboard)if(row.hasType("ROW")&&!te::findAudioTrackForID(*edit,te::EditItemID::fromString(row["track"].toString()))){setStatus("Falta una pista del tiempo copiado; recuperala antes de pegar");return false;}from=action==5?to:marker;to=from+double(timeClipboard["length"]);}
    if(preview)preview->stop();edit->getTransport().stop(false,false);transaction();piano.active=nullptr;piano.selection.clear();selected.clear();double length=to-from;auto start=TP(seconds(from));
    if(action==3||action==6){auto range=te::TimeRange(start,TP(seconds(to)));for(auto* param:timeedit::masterParameters(*this))param->getCurve().removeRegionAndCloseGap(range);te::deleteRegionOfTracks(*edit,range,false,te::CloseGap::yes,nullptr);shiftLocators(from,length,true);selA=selB=marker=from;}
    else if(action==1||action==4||action==5){double bpmHere=edit->tempoSequence.getBpmAt(TP(jmax(0.,start.inSeconds()-.00001)));auto duration=TD(length*60./bpmHere);for(auto* param:timeedit::masterParameters(*this))timeedit::insertCurve(param->getCurve(),start,duration);te::insertSpaceIntoEditFromBeatRange(*edit,{BP(from),BP(to)});shiftLocators(from,length,false);
        if(action!=1){
            // Tempo changes remap existing material explicitly in beats before inserting the copied clips.
            struct ClipBeat {te::Clip::Ptr clip;double a,b;};std::vector<ClipBeat> oldClips;for(auto* t:tracksList())for(auto* c:t->getClips())oldClips.push_back({c,beats(c->getPosition().getStart()),beats(c->getPosition().getEnd())});
            struct CurveBeat{te::AutomatableParameter::Ptr param;std::vector<std::tuple<double,float,float>> points;};std::vector<CurveBeat> oldCurves;
            for(auto* p:edit->getAllAutomatableParams(true)){CurveBeat snapshot{p,{}};auto& curve=p->getCurve();for(int i=0;i<curve.getNumPoints();++i)snapshot.points.emplace_back(beats(curve.getPointTime(i)),curve.getPointValue(i),curve.getPointCurve(i));if(!snapshot.points.empty())oldCurves.push_back(std::move(snapshot));}
            double restoreBpm=edit->tempoSequence.getBpmAt(TP(seconds(to)));float restoreCurve=edit->tempoSequence.getTempoAt(BP(to)).getCurve();auto restoreSig=edit->tempoSequence.getTimeSigAt(BP(to)).getStringTimeSig();
            for(auto item:timeClipboard)if(item.hasType("TEMPO_COPY"))edit->tempoSequence.insertTempo(BP(from+double(item["beat"])),double(item["bpm"]),float(item["curve"]));else if(item.hasType("SIG_COPY"))edit->tempoSequence.insertTimeSig(BP(from+double(item["beat"])))->setStringTimeSig(item["signature"].toString());
            edit->tempoSequence.insertTempo(BP(to),restoreBpm,restoreCurve);edit->tempoSequence.insertTimeSig(BP(to))->setStringTimeSig(restoreSig);
            for(auto& c:oldClips){auto position=c.clip->getPosition();position.time={TP(seconds(c.a)),TP(seconds(c.b))};c.clip->setPosition(position);}
            for(auto& c:oldCurves){auto& curve=c.param->getCurve();curve.clear();for(auto [beat,value,shape]:c.points)curve.addPoint(TP(seconds(beat)),value,shape);}
            for(auto row:timeClipboard)if(row.hasType("ROW")){auto* track=te::findAudioTrackForID(*edit,te::EditItemID::fromString(row["track"].toString()));for(auto item:row){auto* clip=track->insertClipWithState(cloned(item.getChild(0)));if(clip){clip->setStart(TP(seconds(from+double(item["start"]))),false,true);clip->setEnd(TP(seconds(from+double(item["start"])+double(item["length"]))),true);selected.add(clip);}}}
            auto params=edit->getAllAutomatableParams(true);for(auto envelope:timeClipboard)if(envelope.hasType("ENVELOPE"))for(auto* param:params)if(param->getOwnerID().toString()==envelope["owner"].toString()&&param->paramID==envelope["param"].toString()){auto& curve=param->getCurve();float after=curve.getValueAt(TP(seconds(to)));curve.removePointsInRegion({TP(seconds(from)),TP(seconds(to))});for(auto point:envelope)curve.addPoint(TP(seconds(from+double(point["beat"]))),float(point["value"]),float(point["shape"]));curve.addPoint(TP(seconds(to)+.000001),after,0);}
            for(auto loc:timeClipboard)if(loc.hasType("LOCATION")){auto copy=loc.createCopy();copy.setProperty("id",Uuid().toString(),nullptr);copy.setProperty("beat",from+double(copy["beat"]),nullptr);if(double(copy["end"])>=0)copy.setProperty("end",from+double(copy["end"]),nullptr);locatorRoot().addChild(copy,-1,&edit->getUndoManager());}}
        selA=marker=from;selB=to;
    }else return false;
    selectionIsRange=true;rangeFirst=0;rangeLast=tracksList().size()-1;edit->getTransport().setPosition(TP(seconds(marker)));refreshEditing();timeline.repaint();setStatus("Edicion temporal aplicada a todas las pistas; Deshacer revierte la operacion");return true;
}
void Main::timeMenu(){PopupMenu menu;menu.addItem(1,"Insertar silencio   Ctrl+I");menu.addItem(2,"Copiar tiempo   Ctrl+Shift+C",selB>selA);menu.addItem(3,"Cortar tiempo   Ctrl+Shift+X",selB>selA);menu.addItem(4,"Pegar tiempo   Ctrl+Shift+V",timeClipboard.isValid());menu.addItem(5,"Duplicar tiempo   Ctrl+Shift+D",selB>selA);menu.addItem(6,"Eliminar tiempo   Ctrl+Shift+Supr",selB>selA);int result=pvlseui::showMenu(menu);if(result)editTime(result,true);}
bool Main::arrangementSelection(double& from,double& to)const{
 if(selectionIsRange){from=selA;to=selB;return std::isfinite(from)&&std::isfinite(to)&&from>=0&&to>from;}
 from=std::numeric_limits<double>::max();to=0;
 for(auto clip:selected)if(clip&&clip->getTrack()){
  from=jmin(from,beats(clip->getPosition().getStart()));to=jmax(to,beats(clip->getPosition().getEnd()));
 }
 return std::isfinite(from)&&std::isfinite(to)&&from>=0&&to>from;
}
void Main::zoomSelection(){followPaused=true;
 double a=0,b=0;if(!arrangementSelection(a,b)||contentWidth()<=0)return;
 zoomHistory.push_back({leftBeat,pxBeat});if(zoomHistory.size()>64)zoomHistory.erase(zoomHistory.begin());
 leftBeat=a;pxBeat=jlimit(1.,Main::arrangementMaxZoom,contentWidth()/(b-a));timeline.repaint();navigator.repaint();
}
void Main::zoomBack(){if(zoomHistory.empty()){fit();return;}auto previous=zoomHistory.back();zoomHistory.pop_back();leftBeat=previous.first;pxBeat=previous.second;timeline.repaint();navigator.repaint();}
void Main::zoomBy(double factor){followPaused=true;
 double a=0,b=0;const bool hasRange=arrangementSelection(a,b);
 const double anchor=hasRange?(a+b)*.5:marker;
 const double x=jlimit(0.,double(jmax(1,contentWidth())),(anchor-leftBeat)*pxBeat);
 pxBeat=jlimit(1.,Main::arrangementMaxZoom,pxBeat*factor);leftBeat=jmax(0.,anchor-x/pxBeat);
 timeline.repaint();navigator.repaint();
}
void Main::loopCommand(int command){auto range=edit->getTransport().getLoopRange();double start=beats(range.getStart()),end=beats(range.getEnd()),length=end-start,step=arrangementGrid.quantum(pxBeat);if(length<=0)return;
    if(command==1)start=jmax(0.,start-step);if(command==2)start+=step;if(command==3)start=jmax(0.,start-length);if(command==4)start+=length;
    if(command==5)length=jmax(step,length*.5);if(command==6)length*=2;if(command==7)length=jmax(step,length-step);if(command==8)length+=step;
    if(command==9){selectTimeRange(start,end,0,tracksList().size()-1);return;}transaction();edit->getTransport().setLoopRange({TP(seconds(start)),TP(seconds(start+length))});timeline.repaint();}
