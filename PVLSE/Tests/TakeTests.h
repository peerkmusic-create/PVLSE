#pragma once
void Main::runTakeTests(const File& dir,std::function<void(bool,String)> check){
 Logger::writeToLog("QA BEGIN Tomas / Comping");newProject(false);project=dir.getChildFile("Comp_Project.pvlse");edit->tempoSequence.getTempo(0)->setBpm(120);edit->getMasterVolumePlugin()->setVolumeDb(0);selectTrack(0);auto* t=track();auto trackID=t->itemID;
 auto make=[&](String name,float value,int length=192000){AudioBuffer<float> b(2,length);for(int ch=0;ch<2;++ch)for(int n=0;n<length;++n)b.setSample(ch,n,value*float(std::sin(2*MathConstants<double>::pi*440*n/48000.)));auto f=dir.getChildFile(name+".wav");editing::write(f,b,48000);return f;};
 auto first=make("Comp_First",.1f),second=make("Comp_Second",.4f);
 auto a=t->insertWaveClip("Primera",first,{{TP(0),TP(4)},TD(0)},false);a->setAutoTempo(false);transaction();auto takeA=captureTake(*t,*a);
 auto b=t->insertWaveClip("Segunda",second,{{TP(0),TP(4)},TD(.25)},false);b->setAutoTempo(false);b->setGainDB(-6.0206f);auto takeB=captureTake(*t,*b);auto bkey=takeB["key"].toString();b->removeFromParent();b=nullptr;
 check(takes::root(*t).getNumChildren()==2&&t->getClips().size()==1,"Capturar tomas conserva copias completas sin duplicar audio activo");
 check(takeHeight(0)==140,"Cada toma dispone de carril propio en Arrangement");
 edit->getUndoManager().clearUndoHistory();check(compTake(*t,takeB,1,2),"Comp inserta el fragmento seleccionado de otra toma");
 check(t->getClips().size()==3,"Comp conserva el material exterior a ambos lados del rango");te::WaveAudioClip* chosen=nullptr;
 for(auto* clip:t->getClips())if(clip->state["pvlseTakeKey"].toString()==bkey)chosen=dynamic_cast<te::WaveAudioClip*>(clip);
 check(chosen&&std::abs(chosen->getPosition().getOffset().inSeconds()-1.25)<.000001&&std::abs(chosen->getGainDB()+6.0206)<.001,"Comp mantiene offset sincronizado y ganancia de la toma");
 check(chosen&&chosen->getFadeIn().inSeconds()>=.0039&&chosen->getFadeOut().inSeconds()>=.0039,"Comp aplica fades cortos en las uniones");
 auto render=[&](String name){WavAudioFormat wav;te::Renderer::Parameters p(*edit);p.tracksToDo.setRange(0,te::getAllTracks(*edit).size(),true);p.destFile=dir.getChildFile(name+".wav");p.audioFormat=&wav;p.sampleRateForAudio=48000;p.bitDepth=32;p.canRenderInMono=false;p.useMasterPlugins=true;p.time={TP(0),TP(4)};p.endAllowance=TD(0);return renderDetached("Prueba comp",p);};
 AudioBuffer<float> mixed;double rate=0;String error;auto result=render("Comp_Result");bool read=editing::read(result,mixed,rate,error);
 auto peak=[&](double start){return read?mixed.getMagnitude(int(start*rate),int(rate*.2)):0.f;};
 check(read&&std::abs(peak(.5)-.1)<.001&&std::abs(peak(1.5)-.2)<.002&&std::abs(peak(2.5)-.1)<.001,"Audio del comp cambia solo en el rango elegido y conserva FX del clip");
 history(false);check(t->getClips().size()==1&&t->getClips()[0]->getPosition().getLength().inSeconds()==4,"Deshacer comp restaura la toma anterior completa");history(true);check(t->getClips().size()==3,"Rehacer comp recupera los tres fragmentos");
 auto broken=storeTake(*t,takeB.getChild(0),"Ausente");broken.getChild(0).setProperty(te::IDs::source,dir.getChildFile("missing.wav").getFullPathName(),nullptr);int before=t->getClips().size();check(!compTake(*t,broken,.5,1.5)&&t->getClips().size()==before,"Toma con archivo ausente no destruye material existente");
 bool reported=false;for(auto issue:inspectMedia())if(issue.code=="archived_audio_missing")reported=true;check(reported,"Revision de medios detecta audio ausente en tomas inactivas");
 auto missing=File(broken.getChild(0)[te::IDs::source].toString());check(relinkMedia(missing,second)==1,"Relocalizar audio recupera una toma inactiva");history(false);check(broken.getChild(0)[te::IDs::source].toString()==missing.getFullPathName(),"Deshacer relocalizacion restaura la referencia previa");
 transaction();takes::root(*t).removeChild(broken,&edit->getUndoManager());
 te::EditFileOperations(*edit).saveAs(project,true);auto saved=project;a=nullptr;takeA={};takeB={};load(saved);t=te::findAudioTrackForID(*edit,trackID);takeB=takeByKey(*t,bkey);
 check(t&&takeB.isValid()&&takeHeight(tracksList().indexOf(t))==140&&t->getClips().size()==3,"Reabrir conserva tomas, carriles y comp");
 check(save(false),"Guardar recoge los medios de clips y tomas");bool collected=true;auto media=project.getParentDirectory().getChildFile(project.getFileNameWithoutExtension()+"_Media");for(auto state:archivedAudioStates())collected&=!File::isAbsolutePath(state[te::IDs::source].toString())&&te::SourceFileReference::findFileFromString(*edit,state[te::IDs::source].toString()).getParentDirectory()==media;check(collected,"Todas las tomas apuntan a medios recogidos del proyecto");
 selectTrack(tracksList().indexOf(t));focus=tracks;selectedTracks.clear();selectedTracks.add(t->itemID);duplicateTracks();auto* copy=track();
 check(copy!=t&&takes::root(*copy).getNumChildren()==2&&copy->getClips().size()==3,"Duplicar pista conserva sus tomas y el comp");
 auto copyTake=takeByKey(*copy,bkey);transaction();copyTake.setProperty("name","Copia independiente",&edit->getUndoManager());check(takeByKey(*t,bkey)["name"].toString()=="Segunda","Modificar la toma duplicada no cambia la original");
 selectTrack(tracksList().indexOf(t));activeTakeTrack=t->itemID;activeTakeKey=bkey;focus=takeLane;edit->getUndoManager().clearUndoHistory();takeCommand(4);
 check(takes::root(*t).getNumChildren()==1&&t->getClips().size()==3&&second.existsAsFile(),"Eliminar un carril conserva sus clips usados y su archivo");history(false);check(takeByKey(*t,bkey).isValid(),"Deshacer recupera el carril eliminado");
 // A complete loop pass wins over the short final pass; pre-existing audio becomes a take.
 newProject(false);project=dir.getChildFile("Loop_Takes.pvlse");selectTrack(0);t=track();auto original=t->insertWaveClip("Anterior",first,{{TP(0),TP(2)},TD(0)},false);original->setAutoTempo(false);
 auto partial=make("Comp_Partial",.6f,24000);auto recording=t->insertWaveClip("Grabacion",second,{{TP(0),TP(2)},TD(0)},false);recording->setAutoTempo(false);
 ValueTree loop(te::IDs::TAKES);for(auto f:{second,second,partial}){ValueTree entry("TAKE");entry.setProperty(te::IDs::source,f.getFullPathName(),nullptr);loop.addChild(entry,-1,nullptr);}recording->state.addChild(loop,-1,nullptr);
 check(registerRecordedTakes({recording->itemID})==2,"Registro de loop elimina la referencia duplicada de la primera pasada");
 check(takes::root(*t).getNumChildren()==3&&t->getClips().size()==1,"Grabacion conserva material anterior y ambas pasadas como tomas");
 check(recording->getOriginalFile()==second&&recording->getPosition().getLength().inSeconds()==2,"El comp elige la ultima pasada completa y conserva la parcial");
 bool shortTake=false;for(auto take:takes::root(*t))if(take.getChild(0)[te::IDs::source].toString()==partial.getFullPathName())shortTake=std::abs(takes::end(take)-takes::start(take)-.5)<.00001;
 check(shortTake,"La toma parcial tiene su duracion real sin prolongar audio inexistente");
 // MIDI uses the native clip offset, preserving notes and expressional events in its snapshot.
 recording=nullptr;original=nullptr;newProject(false);selectTrack(0);t=track();auto midi=t->insertMIDIClip("MIDI toma",{TP(0),TP(4)},nullptr);midi->getSequence().addNote(60,BP(2),BD(.5),100,0,nullptr);auto midiTake=captureTake(*t,*midi);
 check(compTake(*t,midiTake,.5,1.5),"Comp de MIDI conserva el estado nativo del clip");
 bool hasNote=false;for(auto* c:t->getClips())if(auto* m=dynamic_cast<te::MidiClip*>(c))for(auto* n:m->getSequence().getNotes())hasNote|=n->getNoteNumber()==60;check(hasNote,"Comp MIDI mantiene sus notas");
 // Screen evidence uses real lanes and actual sample thumbnails.
 midi=nullptr;recording=nullptr;original=nullptr;load(saved);selectTrack(0);leftBeat=0;pxBeat=75;detailMidi=false;showDetail=true;resized();
 for(int n=0;n<10;++n)MessageManager::getInstance()->runDispatchLoopUntil(20);
 auto screenshot=createComponentSnapshot(getLocalBounds());FileOutputStream image(dir.getChildFile("PVLSE_Comping.png"));PNGImageFormat png;png.writeImageToStream(screenshot,image);
 newProject(true);Logger::writeToLog("QA END Tomas / Comping");
}
