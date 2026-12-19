// Take registration and comp-region workflow adapted from OpenDaw EditManager (GPL-3.0).
// PVLSE stores full clip states rather than only source/offset, and uses UUID keys.
namespace takes {
static const Identifier rootID{"PVLSE_TAKES"};
static ValueTree root(te::AudioTrack& t){return t.state.getChildWithName(rootID);}
static double start(ValueTree take){return double(take.getChild(0)[te::IDs::start]);}
static double end(ValueTree take){auto c=take.getChild(0);return double(c[te::IDs::start])+double(c[te::IDs::length]);}
static bool audio(ValueTree take){return take.getChild(0).hasType(te::IDs::AUDIOCLIP);}
}
int Main::takeHeight(int index)const{
 if(paintLayout&&isPositiveAndBelow(index,paintLayout->takesHeight.size()))return paintLayout->takesHeight[index];
 auto all=tracksList();if(!isPositiveAndBelow(index,all.size())||rowFolded(*all[index])||!bool(all[index]->state["pvlseShowTakes"]))return 0;
 return takes::root(*all[index]).getNumChildren()*70;
}
ValueTree Main::takeByKey(te::AudioTrack& t,String key)const{
 for(auto take:takes::root(t))if(take["key"].toString()==key)return take;return{};
}
ValueTree Main::storeTake(te::AudioTrack& t,ValueTree clipState,String name){
 if(isFrozen(&t)||bool(t.state["pvlseBus"])||t.state.hasProperty("pvlseReturn"))return{};
 auto& undo=edit->getUndoManager();auto root=t.state.getOrCreateChildWithName(takes::rootID,&undo);
 ValueTree take("TAKE");take.setProperty("key",Uuid().toString(),nullptr);
 take.setProperty("name",name.isNotEmpty()?name:"Toma "+String(root.getNumChildren()+1),nullptr);
 if(clipState.isValid()){auto copy=cloned(clipState);copy.removeProperty("pvlseTakeKey",nullptr);take.addChild(copy,-1,nullptr);}
 root.addChild(take,-1,&undo);t.state.setProperty("pvlseShowTakes",true,&undo);return take;
}
ValueTree Main::captureTake(te::AudioTrack& t,te::Clip& clip){
 if(clip.getTrack()!=&t||(!dynamic_cast<te::WaveAudioClip*>(&clip)&&!dynamic_cast<te::MidiClip*>(&clip)))return{};
 auto state=clip.state.createCopy();if(auto* w=dynamic_cast<te::WaveAudioClip*>(&clip))state.setProperty(te::IDs::source,w->getOriginalFile().getFullPathName(),nullptr);
 auto take=storeTake(t,state,clip.getName());if(take.isValid())clip.state.setProperty("pvlseTakeKey",take["key"],&edit->getUndoManager());return take;
}
void Main::captureTrackTakes(){
 if(masterSelected||!track()||isFrozen(track()))return;transaction();int added=0;for(auto* c:track()->getClips())if(captureTake(*track(),*c).isValid())++added;
 setStatus(String(added)+" tomas guardadas; los clips originales se conservan");timeline.repaint();
}
void Main::toggleTakes(){if(masterSelected||!track())return;transaction();track()->state.setProperty("pvlseShowTakes",!bool(track()->state["pvlseShowTakes"]),&edit->getUndoManager());timeline.repaint();}
void Main::addTakeLane(){if(masterSelected||!track())return;transaction();auto take=storeTake(*track(),{},{});if(take.isValid()){activeTakeTrack=track()->itemID;activeTakeKey=take["key"].toString();takeFrom=takeTo=0;focus=takeLane;}timeline.repaint();}
bool Main::compTake(te::AudioTrack& t,ValueTree take,double from,double to){
 if(isFrozen(&t)||edit->getTransport().isRecording()||take.getParent()!=takes::root(t)||!take.getChild(0).isValid())return false;
 from=jmax(from,takes::start(take));to=jmin(to,takes::end(take));if(!std::isfinite(from)||!std::isfinite(to)||to-from<.0001)return false;
 auto state=take.getChild(0);if(takes::audio(take)&&!te::SourceFileReference::findFileFromString(*edit,state[te::IDs::source].toString()).existsAsFile()){setStatus("Falta el archivo de la toma; no se ha cambiado el comp");return false;}
 Array<te::Clip::Ptr> previous;for(auto* c:t.getClips())if(c->getPosition().time.overlaps({TP(from),TP(to)}))previous.add(c);
 transaction();auto* inserted=t.insertClipWithState(cloned(state));if(!inserted)return false;
 inserted->setStart(TP(from),true,false);inserted->setEnd(TP(to),true);inserted->setName(take["name"].toString());
 inserted->state.setProperty("pvlseTakeKey",take["key"],&edit->getUndoManager());
 for(auto c:previous)te::deleteRegion(*c,{TP(from),TP(to)});
 if(auto* audio=dynamic_cast<te::WaveAudioClip*>(inserted)){
  double fade=jmin(.004,(to-from)*.25);audio->setAutoCrossfade(false);
  audio->setFadeIn(TD(from>takes::start(take)+.00001?fade:jmax(fade,audio->getFadeIn().inSeconds())));
  audio->setFadeOut(TD(to<takes::end(take)-.00001?fade:jmax(fade,audio->getFadeOut().inSeconds())));
  for(auto* c:t.getClips())if(auto* neighbour=dynamic_cast<te::WaveAudioClip*>(c);neighbour&&neighbour!=audio){
   auto p=neighbour->getPosition();double small=jmin(.004,p.getLength().inSeconds()*.25);
   if(std::abs(p.getEnd().inSeconds()-from)<.00001){neighbour->setAutoCrossfade(false);neighbour->setFadeOut(TD(jmax(small,neighbour->getFadeOut().inSeconds())));}
   if(std::abs(p.getStart().inSeconds()-to)<.00001){neighbour->setAutoCrossfade(false);neighbour->setFadeIn(TD(jmax(small,neighbour->getFadeIn().inSeconds())));}
  }
 }
 resetSelection();selectTrack(tracksList().indexOf(&t));activeTakeTrack=t.itemID;activeTakeKey=take["key"].toString();takeFrom=from;takeTo=to;focus=takeLane;
 refreshEditing();timeline.repaint();setStatus("Comp: "+take["name"].toString()+" / "+String(from,3)+" - "+String(to,3)+" s");return true;
}
void Main::takeCommand(int command){
 auto* t=te::findAudioTrackForID(*edit,activeTakeTrack);if(!t||isFrozen(t))return;auto take=takeByKey(*t,activeTakeKey);if(!take.isValid())return;
 if(command==1){compTake(*t,take,takeTo>takeFrom?takeFrom:takes::start(take),takeTo>takeFrom?takeTo:takes::end(take));return;}
 if(command==2){compTake(*t,take,takes::start(take),takes::end(take));return;}
 if(command==3){transaction();auto duplicate=storeTake(*t,take.getChild(0),take["name"].toString()+" copia");activeTakeKey=duplicate["key"].toString();}
 if(command==4){transaction();takes::root(*t).removeChild(take,&edit->getUndoManager());activeTakeKey={};takeFrom=takeTo=0;}
 if(command==5){AlertWindow dialog("Renombrar toma","",AlertWindow::NoIcon);dialog.addTextEditor("name",take["name"].toString());dialog.addButton("Aceptar",1,KeyPress(KeyPress::returnKey));dialog.addButton("Cancelar",0,KeyPress(KeyPress::escapeKey));if(dialog.runModalLoop()==1){transaction();take.setProperty("name",dialog.getTextEditorContents("name"),&edit->getUndoManager());}}
 if(command==6){FileChooser chooser("Cargar audio en la toma",{},"*.wav;*.aif;*.aiff;*.flac;*.mp3;*.ogg");if(chooser.browseForFileToOpen()){
  auto file=chooser.getResult();te::AudioFile audio(engine,file);if(!audio.isValid()){setStatus("No se puede leer el audio");return;}
  transaction();auto clip=t->insertWaveClip(file.getFileNameWithoutExtension(),file,{{TP(seconds(marker)),TP(seconds(marker)+audio.getLength())},TD(0)},false);
  if(clip){clip->setAutoTempo(false);auto snapshot=cloned(clip->state);snapshot.setProperty(te::IDs::source,file.getFullPathName(),nullptr);clip->removeFromParent();take.removeAllChildren(&edit->getUndoManager());take.addChild(snapshot,-1,&edit->getUndoManager());take.setProperty("name",file.getFileNameWithoutExtension(),&edit->getUndoManager());}
 }}
 timeline.repaint();
}
TakeArea Main::takeAt(Point<float> point)const{
 if(point.y<36||point.y>=trackAreaBottom())return{};int index=trackAtY(int(point.y));if(index<0||takeHeight(index)==0)return{};
 int top=trackY(index)+trackBaseHeight(index)+(automation?automationLanes(index).size()*78:0);int lane=int((point.y-top)/70);
 if(point.y<top||!isPositiveAndBelow(lane,takes::root(*tracksList()[index]).getNumChildren()))return{};
 return{index,lane,{0,float(top+lane*70),float(contentWidth()+headerWidth),70}};
}
bool Main::takeMouseDown(const MouseEvent& e){
 auto hit=takeAt(e.position);if(hit.track<0)return false;auto* t=tracksList()[hit.track];auto take=takes::root(*t).getChild(hit.lane);
 selectTrack(hit.track);resetSelection();activeTakeTrack=t->itemID;activeTakeKey=take["key"].toString();focus=takeLane;
 if(e.mods.isPopupMenu()){
  PopupMenu menu;bool editable=!isFrozen(t);menu.addItem(1,"Usar seleccion   Enter",editable&&take.getNumChildren()>0);menu.addItem(2,"Usar toma completa",editable&&take.getNumChildren()>0);
  menu.addItem(3,"Duplicar carril   Ctrl+D",editable);menu.addItem(4,"Eliminar carril (conserva clips)   Supr",editable);menu.addItem(5,"Renombrar   Ctrl+R",editable);menu.addItem(6,"Cargar audio en este carril...",editable);int choice=pvlseui::showMenu(menu);if(choice)takeCommand(choice);return true;
 }
 if(e.x>=contentWidth()){takeFrom=takes::start(take);takeTo=takes::end(take);timeline.repaint();return true;}
 takeFrom=takeTo=seconds(jmax(0.,arrangementGrid.quantize(beatAt(float(e.x)),pxBeat,e.mods.isAltDown())));takeOrigin=takeFrom;takeDragging=true;timeline.repaint();return true;
}
bool Main::takeMouseDrag(const MouseEvent& e){if(!takeDragging)return false;double time=seconds(jmax(0.,arrangementGrid.quantize(beatAt(float(e.x)),pxBeat,e.mods.isAltDown())));takeFrom=jmin(time,takeOrigin);takeTo=jmax(time,takeOrigin);timeline.repaint();return true;}
bool Main::takeMouseUp(){if(!takeDragging)return false;takeDragging=false;if(draw&&takeTo>takeFrom)takeCommand(1);return true;}
void Main::paintTakes(Graphics& g){
 Graphics::ScopedSaveState clipped(g);if (!g.reduceClipRegion(0,36,timeline.getWidth(),jmax(0,trackAreaBottom()-36))) return;
 auto all=tracksList();for(int index:visibleTracks()){if(rowFolded(*all[index])||takeHeight(index)==0)continue;auto* t=all[index];int top=trackY(index)+trackBaseHeight(index)+(automation?automationLanes(index).size()*78:0);
  int lane=0;for(auto take:takes::root(*t)){int y=top+70*lane++;if(y+70<36||y>=trackAreaBottom()||!g.clipRegionIntersects({0,y,timeline.getWidth(),70}))continue;auto state=take.getChild(0);auto key=take["key"].toString();bool selected=activeTakeTrack==t->itemID&&activeTakeKey==key;
   g.setColour(flLayout?fl->dark:palette::bg.brighter(.04f));g.fillRect(0,y,contentWidth(),69);if(!flLayout)arrangementGuides::View(leftBeat,pxBeat).paint(g,{0,y,contentWidth(),69},false);g.setColour(selected?palette::line:palette::panel);g.fillRect(contentWidth(),y,headerWidth,69);
   g.setColour(palette::accent);g.setFont(11);g.drawText(String(lane)+"  "+take["name"].toString(),contentWidth()+12,y+7,headerWidth-24,22,Justification::centredLeft);
   g.setColour(palette::dim);g.setFont(10);g.drawText("TOMA",contentWidth()+12,y+32,headerWidth-24,20,Justification::centredLeft);
   if(!state.isValid())continue;float x=xAt(beats(TP(takes::start(take)))),right=xAt(beats(TP(takes::end(take))));Rectangle<float> box(x,float(y+7),right-x,54);
   {Graphics::ScopedSaveState save(g);g.reduceClipRegion(0,y,contentWidth(),69);g.setColour(t->getColour().withAlpha(.18f));g.fillRect(box);
    if(takes::audio(take)&&g.clipRegionIntersects(box.toNearestInt())){File file=te::SourceFileReference::findFileFromString(*edit,state[te::IDs::source].toString());auto path=file.getFullPathName();auto& thumbnail=takeThumbs[path];if(!thumbnail){thumbnail=std::make_unique<AudioThumbnail>(256,format,thumbCache);thumbnail->setSource(new FileInputSource(file));}
     g.setColour(t->getColour().withAlpha(.8f));
     const auto bounds=box.toNearestInt();
     auto screen=bounds.getIntersection({0,y,contentWidth(),70});
     if (!screen.isEmpty()) {
       const auto offset=double(state[te::IDs::offset]);
       const auto secondsPerPixel=(takes::end(take)-takes::start(take))/jmax(1,bounds.getWidth());
       const auto from=offset+(screen.getX()-bounds.getX())*secondsPerPixel;
       thumbnail->drawChannels(g,screen,from,from+screen.getWidth()*secondsPerPixel,.8f);
     }
    }else if(!takes::audio(take)){g.setColour(palette::accent);g.setFont(11);g.drawText("MIDI / "+take["name"].toString(),box,Justification::centredLeft);}
    for(auto* c:t->getClips())if(c->state["pvlseTakeKey"].toString()==key){auto pos=c->getPosition();g.setColour(palette::accent);g.fillRect(Rectangle<float>(xAt(beats(pos.getStart())),float(y+63),xAt(beats(pos.getEnd()))-xAt(beats(pos.getStart())),3));}
    if(selected&&takeTo>takeFrom){g.setColour(palette::accent.withAlpha(.23f));g.fillRect(Rectangle<float>(xAt(beats(TP(takeFrom))),float(y),xAt(beats(TP(takeTo)))-xAt(beats(TP(takeFrom))),68));}
   }
  }
 }
}
void Main::recordingFinished(te::InputDeviceInstance&,te::EditItemID,const ReferenceCountedArray<te::Clip>& clips){
 Array<te::EditItemID> ids;for(auto* c:clips)if(c&&c->getTrack())ids.add(c->itemID);auto state=edit->state;
 MessageManager::callAsync([safe=Component::SafePointer<Main>(this),state,ids]{if(safe&&safe->edit&&safe->edit->state==state)safe->registerRecordedTakes(ids);});
}
int Main::registerRecordedTakes(const Array<te::EditItemID>& ids){
 int count=0;transaction();for(auto id:ids){auto* clip=te::findClipForID(*edit,id);if(!clip)continue;auto* t=dynamic_cast<te::AudioTrack*>(clip->getTrack());if(!t||isFrozen(t))continue;
  auto* wave=dynamic_cast<te::WaveAudioClip*>(clip);if(!wave){if(dynamic_cast<te::MidiClip*>(clip)){
   Array<te::Clip::Ptr> oldClips;for(auto* old:t->getClips())if(old!=clip&&!ids.contains(old->itemID)&&old->getPosition().time.overlaps(clip->getPosition().time))oldClips.add(old);
   if(captureTake(*t,*clip).isValid()){++count;for(auto old:oldClips){if(!takeByKey(*t,old->state["pvlseTakeKey"].toString()).isValid())captureTake(*t,*old);te::deleteRegion(*old,clip->getPosition().time);}}
  }continue;}
  auto position=wave->getPosition();Array<File> files;for(auto take:wave->state.getChildWithName(te::IDs::TAKES)){auto file=te::SourceFileReference::findFileFromString(*edit,take[te::IDs::source].toString());if(file.existsAsFile())files.addIfNotAlreadyThere(file);}if(files.isEmpty())files.add(wave->getOriginalFile());
  ValueTree chosen;int added=0;for(auto file:files){te::AudioFile audio(engine,file);if(!audio.isValid())continue;double available=jmin(position.getLength().inSeconds(),audio.getLength()-position.getOffset().inSeconds());if(available<=.0001)continue;
   auto state=wave->state.createCopy();state.removeChild(state.getChildWithName(te::IDs::TAKES),nullptr);state.setProperty(te::IDs::source,file.getFullPathName(),nullptr);state.setProperty(te::IDs::length,available,nullptr);
   auto take=storeTake(*t,state,wave->getName()+" / "+String(++added));if(!chosen.isValid()||available>=position.getLength().inSeconds()-.001)chosen=take;
  }
  if(!chosen.isValid())continue;
  Array<te::Clip::Ptr> covered;for(auto* old:t->getClips())if(old!=clip&&!ids.contains(old->itemID)&&old->getPosition().time.overlaps(position.time))covered.add(old);
  for(auto old:covered){if(!takeByKey(*t,old->state["pvlseTakeKey"].toString()).isValid())captureTake(*t,*old);te::deleteRegion(*old,position.time);}
  wave->clearTakes();wave->getSourceFileReference().setToDirectFileReference(File(chosen.getChild(0)[te::IDs::source].toString()),false);
  wave->setLength(TD(double(chosen.getChild(0)[te::IDs::length])),true);wave->state.setProperty("pvlseTakeKey",chosen["key"],&edit->getUndoManager());count+=added;
 }
 if(count)setStatus(String(count)+" tomas registradas; selecciona un tramo y pulsa Enter");refreshEditing();timeline.repaint();return count;
}
void Main::recordSettings(){
 if(edit->getTransport().isRecording())return;PopupMenu menu;menu.addItem(1,"Punch de entrada/salida en el loop",true,edit->recordingPunchInOut);menu.addItem(2,"MIDI overdub (combinar notas)",true,bool(edit->state.getProperty("pvlseOverdub",true)));
 int pre=edit->state.getProperty("pvlsePreRoll",0),post=edit->state.getProperty("pvlsePostRoll",0);PopupMenu before,after;for(int value:{0,4,8,16}){before.addItem(100+value,String(value)+" beats",true,pre==value);after.addItem(200+value,String(value)+" beats",true,post==value);}menu.addSubMenu("Pre-roll",before);menu.addSubMenu("Post-roll",after);
 int result=pvlseui::showMenu(menu);if(!result)return;transaction();if(result==1){bool punch=!bool(edit->recordingPunchInOut);edit->recordingPunchInOut=punch;if(punch)edit->getTransport().looping=false;}
 if(result==2)edit->state.setProperty("pvlseOverdub",!bool(edit->state.getProperty("pvlseOverdub",true)),&edit->getUndoManager());if(result>=100&&result<200)edit->state.setProperty("pvlsePreRoll",result-100,&edit->getUndoManager());if(result>=200)edit->state.setProperty("pvlsePostRoll",result-200,&edit->getUndoManager());configureInputs();
}
Array<ValueTree> Main::archivedAudioStates()const{
 Array<ValueTree> result;for(auto* t:tracksList()){
  for(auto take:takes::root(*t)){auto clip=take.getChild(0);if(clip.hasType(te::IDs::AUDIOCLIP))result.add(clip);}
  for(auto clip:t->state.getChildWithName("PVLSE_FREEZE").getChildWithName("CLIPS"))if(clip.hasType(te::IDs::AUDIOCLIP))result.add(clip);
 }return result;
}
