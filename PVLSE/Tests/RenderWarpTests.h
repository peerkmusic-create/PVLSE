#pragma once
#include "WarpDSPTests.h"
void Main::runRenderWarpTests(const File& dir,std::function<void(bool,String)> check){
    Logger::writeToLog("QA BEGIN Freeze / Warp");runWarpDSPTests(dir,check);
    newProject(false);project=dir.getChildFile("Freeze_Project.pvlse");edit->tempoSequence.getTempo(0)->setBpm(120);
    auto source=dir.getChildFile("Freeze_Source.wav");AudioBuffer<float> signal(2,96000);
    for(int ch=0;ch<2;++ch)for(int i=0;i<96000;++i)signal.setSample(ch,i,float(.2*std::sin(2*MathConstants<double>::pi*440*i/48000.)));
    editing::write(source,signal,48000);selectTrack(0);auto* t=track();auto trackID=t->itemID;
    auto c=t->insertWaveClip("Original",source,{{TP(0),TP(2)},TD(0)},false);c->setAutoTempo(false);auto clipID=c->itemID;
    addDevice({"Utility",Utility::xmlTypeName});auto* utility=dynamic_cast<Utility*>(t->pluginList[0]);
    utility->params[0]->parameter->setParameter(-6.0206f,sendNotification);auto utilityID=utility->itemID;t->getVolumePlugin()->setVolumeDb(-6.0206f);
    auto* bus=createBus(false);bus->getVolumePlugin()->setVolumeDb(-6.0206f);routeTrack(t,bus);auto busID=bus->itemID;edit->getMasterVolumePlugin()->setVolumeDb(-6.0206f);
    auto peak=[&](const File& file){AudioBuffer<float> b;double sr=0;String error;if(!editing::read(file,b,sr,error))return 0.f;int start=jmin(int(sr*.2),b.getNumSamples()-1),length=jmin(int(sr),b.getNumSamples()-start);return b.getMagnitude(start,length);};
    auto renderMix=[&](String name){WavAudioFormat wav;te::Renderer::Parameters p(*edit);p.tracksToDo.setRange(0,te::getAllTracks(*edit).size(),true);p.destFile=dir.getChildFile(name+".wav");p.audioFormat=&wav;p.sampleRateForAudio=48000;p.bitDepth=32;p.canRenderInMono=false;p.useMasterPlugins=true;p.time={TP(0),TP(2)};p.endAllowance=TD(0);return renderDetached("Prueba Freeze",p);};
    float before=peak(renderMix("Freeze_Before"));check(before>.01f&&before<.014f,"Fixture Freeze incluye FX, fader, bus y Master reales");
    selectTrack(tracksList().indexOf(t));
    auto armed=[&](te::EditItemID id){for(auto* input:edit->getAllInputDevices())if(input->isRecordingEnabled(id))return true;return false;};
    for(auto* input:edit->getAllInputDevices()){if(input->setTarget(t->itemID,true,nullptr,0)){input->setRecordingEnabled(t->itemID,true);t->state.setProperty("pvlseArmed",true,nullptr);break;}}
    check(armed(trackID),"Fixture Freeze dispone de entrada armada real del motor");
    edit->getUndoManager().clearUndoHistory();check(freezeTrack(*t)&&isFrozen(t),"Freeze sustituye DSP por audio con copia persistente del estado");
    check(!armed(trackID)&&!bool(t->state["pvlseArmed"]),"Freeze desarma entrada y control de grabacion de forma coherente");
    auto* frozen=dynamic_cast<te::WaveAudioClip*>(t->getClips().getFirst());
    check(frozen&&std::abs(peak(frozen->getOriginalFile())-.1f)<.002f,"Freeze renderiza pre-fader sin bus ni Master duplicados");
    check(t->getOutput().getDestinationTrack()==bus&&std::abs(t->getVolumePlugin()->getVolumeDb()+6.0206)<.01,"Freeze conserva salida al bus y fader editable");
    check(te::findClipForID(*edit,clipID)==nullptr&&t->pluginList.findFirstPluginOfType<Utility>()==nullptr,"Freeze retira clips originales y procesadores de la ruta activa");
    float after=peak(renderMix("Freeze_After"));check(std::abs(before-after)<.00015f,"Render antes/despues de Freeze mantiene nivel a traves del bus y Master");
    auto freezeFile=frozen?frozen->getOriginalFile():File();
    history(false);check(!isFrozen(t)&&te::findClipForID(*edit,clipID)!=nullptr,"Deshacer Freeze recupera clips con los mismos IDs");
    check(armed(trackID)&&bool(t->state["pvlseArmed"]),"Deshacer Freeze restaura armado del motor y del canal");
    history(true);check(isFrozen(t)&&freezeFile.existsAsFile(),"Rehacer Freeze recupera el audio sin borrar archivos del historial");
    check(!armed(trackID)&&!bool(t->state["pvlseArmed"]),"Rehacer Freeze vuelve a desarmar entrada y canal");
    te::EditFileOperations(*edit).saveAs(project,true);auto saved=project;c=nullptr;load(saved);t=te::findAudioTrackForID(*edit,trackID);bus=te::findAudioTrackForID(*edit,busID);
    check(t&&isFrozen(t)&&t->getOutput().getDestinationTrack()==bus,"Reabrir conserva congelacion, backup y routing");
    check(unfreezeTrack(*t)&&!isFrozen(t)&&te::findClipForID(*edit,clipID),"Unfreeze tras reabrir recupera los clips originales");
    auto* restored=t->pluginList.findFirstPluginOfType<Utility>();check(restored&&restored->itemID==utilityID&&std::abs(restored->val(0)+6.0206)<.01,"Unfreeze recupera ID, orden y parametros del procesador");
    check(std::abs(peak(renderMix("Freeze_Restored"))-before)<.00015f,"Unfreeze recupera la senal original tras guardar y cargar");
    history(false);check(isFrozen(t),"Deshacer Unfreeze restaura la pista congelada");history(true);check(!isFrozen(t),"Rehacer Unfreeze conserva la restauracion");
    freezeTrack(*t);check(flattenTrack(*t)&&!isFrozen(t)&&dynamic_cast<te::WaveAudioClip*>(t->getClips().getFirst()),"Flatten conserva audio y elimina el backup reversible");
    history(false);check(isFrozen(t),"Deshacer Flatten recupera el estado congelado");unfreezeTrack(*t);
    int tracksBefore=tracksList().size();check(bounceTrack(*t)&&tracksList().size()==tracksBefore+1,"Ctrl+B dispone de Bounce real hacia pista nueva");
    auto* bounced=audioClip();check(bounced&&std::abs(peak(bounced->getOriginalFile())-.05f)<.002f,"Bounce incluye fader de origen y excluye bus y Master posteriores");
    check(track()->getOutput().getDestinationTrack()==bus&&track()->getVolumePlugin()->getVolumeDb()==0,"Bounce conserva destino y no repite el fader renderizado");
    history(false);check(tracksList().size()==tracksBefore,"Deshacer Bounce retira la pista creada");
    selectTrack(tracksList().indexOf(t));edit->getUndoManager().clearUndoHistory();
    check(bounceTrackInPlace(*t)&&t->getClips().size()==1,"Volcar audio sustituye todos los clips de la pista por un unico WAV");
    auto* inPlace=dynamic_cast<te::WaveAudioClip*>(t->getClips()[0]);
    check(inPlace&&std::abs(peak(inPlace->getOriginalFile())-.05f)<.002f&&!t->pluginList.findFirstPluginOfType<Utility>()&&std::abs(t->getVolumePlugin()->getVolumeDb())<.001f,"Volcado imprime FX y fader sin aplicarlos dos veces");
    check(std::abs(peak(renderMix("InPlace_After"))-before)<.00015f,"Volcado conserva la senal a traves de bus y Master");
    history(false);check(te::findClipForID(*edit,clipID)&&t->pluginList.findFirstPluginOfType<Utility>()&&std::abs(t->getVolumePlugin()->getVolumeDb()+6.0206)<.01,"Un Deshacer recupera clips, FX y fader originales");
    history(true);check(t->getClips().size()==1&&!t->pluginList.findFirstPluginOfType<Utility>(),"Rehacer recupera el volcado a audio en la misma pista");history(false);
    check(!freezeTrack(*bus),"Freeze rechaza buses; no silencia ni duplica sus pistas de entrada");

    newProject(true);selectTrack(0);auto* midiTrack=track();auto midiTrackID=midiTrack->itemID;
    edit->getUndoManager().clearUndoHistory();
    check(bounceTrackInPlace(*midiTrack)&&midiTrack->getClips().size()==1&&dynamic_cast<te::WaveAudioClip*>(midiTrack->getClips()[0])&&!bool(midiTrack->state["pvlseMidi"]),"Volcar MIDI convierte el instrumento y sus notas en una pista de audio");
    check(!midiTrack->pluginList.findFirstPluginOfType<KickInstrument>(),"El instrumento renderizado deja de consumir DSP en la pista");
    history(false);midiTrack=te::findAudioTrackForID(*edit,midiTrackID);
    check(midiTrack&&midiTrack->pluginList.findFirstPluginOfType<KickInstrument>()&&dynamic_cast<te::MidiClip*>(midiTrack->getClips()[0]),"Deshacer el volcado MIDI restaura sintetizador y notas editables");
    newProject(false);project=dir.getChildFile("Warp_Project.pvlse");edit->tempoSequence.getTempo(0)->setBpm(120);selectTrack(0);t=track();
    AudioBuffer<float> impulse(2,96000);impulse.clear();
    for(int ch=0;ch<2;++ch)for(int i=22000;i<26000;++i){double x=(i-24000.)/400.;impulse.setSample(ch,i,float(.7*std::exp(-x*x)*std::sin(2*MathConstants<double>::pi*660*i/48000.)));}
    auto warpSource=dir.getChildFile("Warp_Source.wav");editing::write(warpSource,impulse,48000);
    auto wave=t->insertWaveClip("Warp",warpSource,{{TP(0),TP(2)},TD(0)},false);wave->setAutoTempo(false);selectClip(wave.get());auto warpID=wave->itemID;
    wave->getWarpTimeManager();edit->getUndoManager().clearUndoHistory();transaction();
    check(insertWarpMarker(*wave,.5,1.),"Warp crea marcador con tiempo de origen y destino independientes");
    auto& wm=wave->getWarpTimeManager();check(wm.getMarkers().size()==3&&std::abs(wm.sourceTimeToWarpTime(TP(.5)).inSeconds()-1)<1.e-6,"Mapa Warp aplica una deformacion temporal segmentada");
    check(!insertWarpMarker(*wave,.5,1.1)&&!insertWarpMarker(*wave,-1,1)&&!insertWarpMarker(*wave,1.5,.4),"Warp rechaza duplicados, negativos y cruces de marcadores");
    auto deadline=Time::getMillisecondCounterHiRes()+12000;File proxy;
    while(Time::getMillisecondCounterHiRes()<deadline){MessageManager::getInstance()->runDispatchLoopUntil(30);proxy=wave->getPlaybackFile().getFile();if(proxy!=warpSource&&proxy.existsAsFile()&&proxy.getSize()>10000&&!engine.getRenderManager().getRenderJobWithoutCreating(te::AudioFile(engine,proxy))&&!engine.getAudioFileManager().proxyGenerator.isProxyBeingGenerated(te::AudioFile(engine,proxy)))break;}
    AudioBuffer<float> warped;double sr=0;String error;bool read=editing::read(proxy,warped,sr,error);int strongest=0;float magnitude=0;
    if(read)for(int i=0;i<warped.getNumSamples();++i)if(std::abs(warped.getSample(0,i))>magnitude){magnitude=std::abs(warped.getSample(0,i));strongest=i;}
    proxy.copyFileTo(dir.getChildFile("Warp_Rendered.wav"));Logger::writeToLog("Warp audio: "+proxy.getFullPathName()+" / peak "+String(magnitude,6)+" / attack "+String(sr>0?strongest/sr:-1.,6));
    check(read&&proxy!=warpSource&&magnitude>.1f&&std::abs(strongest/sr-1.)<.001,"Audio Warp mueve el ataque de 0.5 s a 1 s mediante Rubber Band");
    history(false);auto* undoClip=dynamic_cast<te::WaveAudioClip*>(te::findClipForID(*edit,warpID));check(undoClip&&undoClip->getWarpTimeManager().getMarkers().size()==2,"Deshacer Warp recupera los marcadores anteriores");
    history(true);auto* redoClip=dynamic_cast<te::WaveAudioClip*>(te::findClipForID(*edit,warpID));check(redoClip&&redoClip->getWarpTimeManager().getMarkers().size()==3,"Rehacer Warp recupera la deformacion temporal");
    te::EditFileOperations(*edit).saveAs(project,true);saved=project;wave=nullptr;load(saved);auto* reopened=dynamic_cast<te::WaveAudioClip*>(te::findClipForID(*edit,warpID));
    check(reopened&&reopened->getWarpTime()&&std::abs(reopened->getWarpTimeManager().sourceTimeToWarpTime(TP(.5)).inSeconds()-1)<1.e-6,"Reabrir conserva estado Warp y tiempos de los marcadores");
    selectClip(reopened);if(getPeer()){openWarp();check(windows.size()&&dynamic_cast<WarpEditor*>(windows.getLast()->getContentComponent()),"Clip abre editor real de marcadores Warp");}else{WarpEditor panel(*this,*reopened);check(panel.getWidth()>0,"Editor Warp se construye sin ventana del sistema");Logger::writeToLog("SKIP OS Warp floating window: headless run");}
    if(windows.size()){auto* panel=windows.getLast()->getContentComponent();FileOutputStream output(dir.getChildFile("PVLSE_Warp.png"));PNGImageFormat png;png.writeImageToStream(panel->createComponentSnapshot(panel->getLocalBounds()),output);}windows.clear();
    newProject(true);Logger::writeToLog("QA END Freeze / Warp");
}
