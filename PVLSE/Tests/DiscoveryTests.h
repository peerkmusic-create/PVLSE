#pragma once
// Private fixtures only: never scan or alter the user's actual library during QA.
template<typename Check> void runDiscoveryTests(const juce::File& output,Check check){
 using namespace juce;
 auto base=output.getChildFile("DiscoveryFixture");base.deleteRecursively();base.createDirectory();
 auto content=base.getChildFile(String::fromUTF8("Biblioteca Peerk á"));content.createDirectory();
 auto nested=content.getChildFile("Samples");nested.createDirectory();
 for(auto name:{"Kick.wav","Acid.mid","Utility.adg","Utility.adv","Session.als","Device.amxd","Pack.alp","Clip.alc","Groove.agr","Synth.vstpreset","ignore.exe"})nested.getChildFile(name).replaceWithText("fixture");
 auto config=base.getChildFile("Library.cfg");XmlElement cfg("Library");cfg.createNewChildElement("UserLibraryPath")->setAttribute("Value",content.getFullPathName());config.replaceWithText(cfg.toString());
 auto* places=cfg.createNewChildElement("UserFolders");places->createNewChildElement("UserFolderInfo")->setAttribute("Path",content.getFullPathName());places->createNewChildElement("UserFolderInfo")->setAttribute("Path",nested.getFullPathName());config.replaceWithText(cfg.toString());auto paths=Discovery::pathsFromConfig(config);check(paths.contains(content),"Biblioteca lee ruta personalizada desde Library.cfg XML");
 check(paths.size()==2&&paths.contains(nested),"Importa Places de Ableton y elimina rutas XML repetidas");
 auto binary=base.getChildFile("Preferences.cfg");MemoryOutputStream bytes;bytes.writeByte(1);bytes.write(content.getFullPathName().toRawUTF8(),content.getFullPathName().getNumBytesAsUTF8());bytes.writeByte(0);binary.replaceWithData(bytes.getData(),bytes.getDataSize());
 check(Discovery::pathsFromConfig(binary).contains(content),"Biblioteca lee ruta UTF8 con espacios y acentos desde preferencias binarias");
 MemoryOutputStream utf16;utf16.writeShort(0);for(auto c:content.getFullPathName())utf16.writeShort((short)c);utf16.writeShort(0);binary.replaceWithData(utf16.getData(),utf16.getDataSize());
 check(Discovery::pathsFromConfig(binary).contains(content),"Biblioteca lee ruta UTF16 desde preferencias binarias");
 auto vst=File(SystemStats::getEnvironmentVariable("PVLSE_QA_VST3",File::getSpecialLocation(File::currentExecutableFile).getSiblingFile("Peerk Snare Engine.vst3").getFullPathName()));bool hasPlugin=vst.isDirectory();if(hasPlugin){vst.copyDirectoryTo(content.getChildFile(vst.getFileName()));auto copy=content.getChildFile("Duplicate");copy.createDirectory();vst.copyDirectoryTo(copy.getChildFile(vst.getFileName()));}content.getChildFile("Invalid.vst3").replaceWithText("not a plugin");
 KnownPluginList list;PluginDescription stale;stale.name="Invalid cached plugin";stale.pluginFormatName="VST3";stale.fileOrIdentifier=content.getChildFile("Invalid.vst3").getFullPathName();list.addType(stale);auto storage=base.getChildFile("Index");
 auto wait=[](Discovery& scan){auto deadline=Time::getMillisecondCounterHiRes()+90000;while(scan.running()&&Time::getMillisecondCounterHiRes()<deadline)MessageManager::getInstance()->runDispatchLoopUntil(10);if(scan.running())scan.cancel();MessageManager::getInstance()->runDispatchLoopUntil(30);return !scan.running();};
 {
  Discovery scan(list,storage);int notifications=0;scan.onLibraryFolders=[&](const Array<File>& roots){if(roots.contains(content))++notifications;};check(scan.automatic(),"Deteccion automatica activada por defecto");scan.setAutomatic(false);scan.addFolder(content);scan.start(false,{content,nested});
  check(wait(scan),"Deteccion en segundo plano finaliza con proceso VST3 separado");auto snap=scan.snapshot();
  check(notifications>0&&snap.folders.contains(content),"Publica carpetas importadas en el hilo de interfaz");
  check(snap.total==10&&snap.assets.size()==10,"Biblioteca clasifica diez formatos sin duplicados ni ejecutables ajenos");
  check(scan.snapshot("Kick").assets.size()==1&&scan.snapshot("Samples").assets.size()==10,"Busqueda por nombre y ruta en todos los recursos");
  check(snap.failed==1&&list.getBlacklistedFiles().contains(content.getChildFile("Invalid.vst3").getFullPathName()),"VST3 invalido descartado sin interrumpir el DAW");check(list.getTypeForFile(stale.fileOrIdentifier)==nullptr,"Cuarentena retira descripciones antiguas de plugins que ya no cargan");
  if(hasPlugin)check(snap.plugins==2&&list.getTypes().size()==1,"Dos copias de VST3 real se examinan aisladas y producen una sola entrada");
  if(hasPlugin)list.clear();scan.start(false,{content});check(wait(scan),"Segunda deteccion termina reutilizando cache");auto second=scan.snapshot();
  check(second.report.contains("DESCARTADO (fallo anterior)")&&!second.report.contains("VST3 DISPONIBLE:"),"Cache evita reabrir VST3 ya analizados y fallos conocidos");
  if(hasPlugin)check(second.plugins==2&&list.getTypes().size()==1,"Cache restaura el VST3 en una lista vacia sin duplicar sus copias");
 }
 {
  Discovery reload(list,storage);check(!reload.automatic()&&reload.snapshot().total==10&&reload.snapshot().folders.contains(content),"Indice y preferencia automatica persisten al reiniciar");
  nested.getChildFile("New.wav").replaceWithText("fixture");reload.start(false,{base.getChildFile("Absent")});check(wait(reload)&&reload.snapshot().total==11,"Carpeta personalizada persiste y detecta contenido nuevo");
 }
}
