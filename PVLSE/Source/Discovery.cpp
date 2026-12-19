#include "Discovery.h"
#include <set>
#if JUCE_WINDOWS
#include <windows.h>
#endif
using namespace juce;
namespace {
String canonical(const File& f){
 auto p=f.getFullPathName();
 #if JUCE_WINDOWS
 p=p.toLowerCase();
 #endif
 return p;
}
void addExisting(Array<File>& roots,const File& f){if(!f.isDirectory())return;for(auto& r:roots)if(canonical(r)==canonical(f))return;roots.add(f);}
String expandPath(String s){s=s.trim().unquoted();if(s.startsWithIgnoreCase("file://"))s=URL::removeEscapeChars(s.substring(7));
 for(auto key:{"USERPROFILE","APPDATA","LOCALAPPDATA","PROGRAMDATA","PROGRAMFILES","COMMONPROGRAMFILES"})s=s.replace("%"+String(key)+"%",SystemStats::getEnvironmentVariable(key,""),true);
 #if JUCE_WINDOWS
 s=s.replaceCharacter('/','\\');
 #endif
 return s;
}
bool candidatePath(String text,Array<File>& roots){text=expandPath(text);if(text.isEmpty()||text.length()>2048||!File::isAbsolutePath(text))return false;File f(text);if(f.isDirectory()){addExisting(roots,f);return true;}return false;}
void readXMLPaths(const XmlElement& x,Array<File>& roots,int depth=0){if(depth>64)return;if(x.isTextElement())candidatePath(x.getText(),roots);for(int i=0;i<x.getNumAttributes();i++){auto tag=x.getTagName().toLowerCase();auto key=x.getAttributeName(i).toLowerCase();if(key.contains("path")||key.contains("directory")||tag.contains("path")||tag.contains("directory")||tag.contains("folder")||tag.contains("library"))candidatePath(x.getAttributeValue(i),roots);}for(auto* c:x.getChildIterator())readXMLPaths(*c,roots,depth+1);}
void inspectString(const String& s,Array<File>& roots){if(candidatePath(s,roots))return;for(int i=0;i<s.length()-3;i++)if(CharacterFunctions::isLetter(s[i])&&s[i+1]==':'&&(s[i+2]=='\\'||s[i+2]=='/')){candidatePath(s.substring(i),roots);break;}}
String pluginKey(const PluginDescription& d){return d.pluginFormatName+":"+d.manufacturerName+":"+String(d.uniqueId)+(d.uniqueId==0?":"+d.name:String());}
}
Discovery::Discovery(KnownPluginList& list,File folder):Thread("PVLSE Library"),known(list),storage(folder){storage.createDirectory();if(auto xml=parseXML(storage.getChildFile("DiscoverySettings.xml"))){autoSearch=xml->getBoolAttribute("automatic",true);for(auto* c:xml->getChildIterator())extras.addIfNotAlreadyThere(c->getStringAttribute("path"));}loadCache();}
Discovery::~Discovery(){cancel();stopThread(10000);cancelPendingUpdate();}
void Discovery::cancel(){signalThreadShouldExit();}
void Discovery::setAutomatic(bool on){autoSearch=on;saveSettings();}
void Discovery::addFolder(const File& f){if(!f.isDirectory())return;{const ScopedLock guard(lock);extras.addIfNotAlreadyThere(f.getFullPathName());}saveSettings();}
void Discovery::saveSettings(){XmlElement xml("DISCOVERY_SETTINGS");xml.setAttribute("automatic",autoSearch);StringArray paths;{const ScopedLock guard(lock);paths=extras;}for(auto& path:paths)xml.createNewChildElement("FOLDER")->setAttribute("path",path);storage.getChildFile("DiscoverySettings.xml").replaceWithText(xml.toString());}
void Discovery::loadCache(){auto f=storage.getChildFile("LibraryIndex.xml");if(f.getSize()>64*1024*1024)return;if(auto xml=parseXML(f)){report=xml->getStringAttribute("report");for(auto* c:xml->getChildIterator()){if(c->hasTagName("ASSET"))assets.add({c->getStringAttribute("name"),c->getStringAttribute("path"),c->getStringAttribute("kind")});if(c->hasTagName("PLUGINS"))pluginCache=ValueTree::fromXml(*c);if(c->hasTagName("LIBRARY"))addExisting(libraryFolders,File(c->getStringAttribute("path")));}status="Biblioteca: "+String(assets.size())+" archivos";}}
void Discovery::start(bool failed,const Array<File>& roots,bool allDrives){if(isThreadRunning())return;handleAsyncUpdate();scanBlacklist=known.getBlacklistedFiles();retry=failed;wholeComputer=allDrives;explicitRoots=roots;startThread(Priority::low);}
void Discovery::setProgress(const String& s){const ScopedLock guard(lock);status=s;}
Discovery::Snapshot Discovery::snapshot(const String& query,int limit)const{Snapshot out;const ScopedLock guard(lock);out.status=status;out.report=report;out.folders=libraryFolders;out.running=isThreadRunning();out.total=assets.size();out.plugins=pluginCount;out.failed=failureCount;for(auto& a:assets){if(out.assets.size()>=limit)break;if(query.isEmpty()||a.name.containsIgnoreCase(query)||a.path.containsIgnoreCase(query))out.assets.add(a);}return out;}
String Discovery::kindFor(const File& f){auto x=f.getFileExtension().toLowerCase();if(x==".vst3")return "vst3";if(x==".adg"||x==".pvlserack")return "rack";if(x==".adv")return "device";if(x==".mid"||x==".midi")return "midi";if(StringArray{".wav",".aif",".aiff",".flac",".ogg",".mp3"}.contains(x))return "audio";if(x==".amxd")return "max";if(x==".als")return "set";if(x==".alc")return "clip";if(x==".alp")return "pack";if(x==".agr")return "groove";if(x==".vstpreset"||x==".fxp"||x==".fxb")return "preset";return{};}
Array<File> Discovery::pathsFromConfig(const File& file){Array<File> roots;if(!file.existsAsFile()||file.getSize()>8*1024*1024)return roots;MemoryBlock bytes;if(!file.loadFileAsData(bytes))return roots;if(auto xml=parseXML(bytes.toString())){readXMLPaths(*xml,roots);return roots;}auto* p=static_cast<const uint8*>(bytes.getData());size_t size=bytes.getSize();String text;
 std::string raw;for(size_t i=0;i<=size;i++){auto ch=i<size?p[i]:0;if(ch>=32&&ch!=127){if(raw.size()<4096)raw.push_back((char)ch);}else{if(raw.size()>3)inspectString(String::fromUTF8(raw.data(),int(raw.size())),roots);raw.clear();}}
 // Preferences files from some versions store UTF-16LE strings.
 for(int align=0;align<2;align++){text.clear();for(size_t i=(size_t)align;i+1<size;i+=2){auto ch=(juce_wchar)(p[i]|(unsigned)p[i+1]<<8);if(ch>=32&&ch!=127&&ch<0xd800){if(text.length()<2048)text+=String::charToString(ch);}else{if(text.length()>3)inspectString(text,roots);text.clear();}}if(text.length()>3)inspectString(text,roots);}return roots;}
Array<File> Discovery::defaultRoots(StringArray& notes){Array<File> roots;auto user=File::getSpecialLocation(File::userHomeDirectory),docs=File::getSpecialLocation(File::userDocumentsDirectory),app=File::getSpecialLocation(File::currentExecutableFile).getParentDirectory();Array<File> abletonConfig;addExisting(roots,app.getChildFile("Presets/Racks"));
 #if JUCE_WINDOWS
 auto local=File(SystemStats::getEnvironmentVariable("LOCALAPPDATA",user.getChildFile("AppData/Local").getFullPathName()));auto roaming=File(SystemStats::getEnvironmentVariable("APPDATA",user.getChildFile("AppData/Roaming").getFullPathName()));
 addExisting(roots,local.getChildFile("Programs/Common/VST3"));addExisting(roots,File(SystemStats::getEnvironmentVariable("COMMONPROGRAMFILES","C:\\Program Files\\Common Files")).getChildFile("VST3"));addExisting(roots,app.getChildFile("VST3"));
 addExisting(roots,roaming.getChildFile("VST3 Presets"));abletonConfig.add(roaming.getChildFile("Ableton"));auto data=File(SystemStats::getEnvironmentVariable("PROGRAMDATA","C:\\ProgramData"));abletonConfig.add(data.getChildFile("Ableton/CommonConfiguration"));for(auto base:{data.getChildFile("Ableton"),File::getSpecialLocation(File::globalApplicationsDirectory).getChildFile("Ableton")}){for(auto& version:base.findChildFiles(File::findDirectories,false,"Live*"))addExisting(roots,version.getChildFile("Resources/Core Library"));}
 #elif JUCE_MAC
 addExisting(roots,user.getChildFile("Library/Audio/Plug-Ins/VST3"));addExisting(roots,File("/Library/Audio/Plug-Ins/VST3"));abletonConfig.add(user.getChildFile("Library/Preferences/Ableton"));for(auto& live:File("/Applications").findChildFiles(File::findDirectories,false,"Ableton Live*.app"))addExisting(roots,live.getChildFile("Contents/App-Resources/Core Library"));
 #else
 addExisting(roots,user.getChildFile(".vst3"));for(auto p:{"/usr/lib/vst3","/usr/lib64/vst3","/usr/local/lib/vst3","/usr/local/lib64/vst3"})addExisting(roots,File(p));addExisting(roots,app.getChildFile("vst3"));
 #endif
 addExisting(roots,docs.getChildFile("Ableton/User Library"));addExisting(roots,docs.getChildFile("Ableton/Factory Packs"));addExisting(roots,docs.getChildFile("Ableton/Packs"));addExisting(roots,user.getChildFile("Music/Ableton/User Library"));addExisting(roots,app.getChildFile("Examples"));
 for(auto& base:abletonConfig){auto versions=base.findChildFiles(File::findDirectories,false,"Live*");versions.add(base);for(auto& version:versions)for(auto relative:{"Preferences/Library.cfg","Preferences/Preferences.cfg","Library.cfg","Preferences.cfg"}){auto f=version.getChildFile(relative);if(f.existsAsFile()){notes.add("Configuracion leida: "+f.getFullPathName());for(auto& root:pathsFromConfig(f))addExisting(roots,root);}}}return roots;}
String Discovery::signature(const File& f)const{int64 stamp=f.getLastModificationTime().toMilliseconds(),size=f.getSize();if(f.isDirectory())for(auto& file:f.findChildFiles(File::findFiles,true,"*.vst3;*.dll;*.so;*.json")){stamp=std::max(stamp,file.getLastModificationTime().toMilliseconds());size+=file.getSize();}return String(stamp)+":"+String(size);}
int Discovery::runPluginProbe(const File& requestFile){auto req=parseXML(requestFile);if(!req||!req->hasTagName("PVLSE_PLUGIN_PROBE"))return 2;File plugin(req->getStringAttribute("plugin")),result(req->getStringAttribute("result"));if(!result.getParentDirectory().isDirectory()||!plugin.hasFileExtension("vst3"))return 2;AudioPluginFormatManager manager;manager.addDefaultFormats();XmlElement output("PVLSE_PLUGIN_RESULT");output.setAttribute("plugin",plugin.getFullPathName());for(auto* format:manager.getFormats())if(format->getName()=="VST3"){OwnedArray<PluginDescription> types;format->findAllTypesForFile(types,plugin.getFullPathName());for(auto* type:types)output.addChildElement(type->createXml().release());}return result.replaceWithText(output.toString())?0:3;}
void Discovery::scanPlugin(const File& file,StringArray& messages,StringArray& seenIds){auto path=file.getFullPathName(),stamp=signature(file);auto cached=pluginCache.getChildWithProperty("path",path);bool unchanged=cached.isValid()&&cached["stamp"].toString()==stamp;bool failed=bool(cached.getProperty("failed",false));auto removeFailed=[&]{publishProbe({path,{},false});};
 if(unchanged&&(!retry||!failed)){if(failed){removeFailed();failureCount++;messages.add("DESCARTADO (fallo anterior): "+path);return;}Array<PluginDescription> cachedTypes;for(auto child:cached)if(auto xml=child.createXml()){PluginDescription d;if(d.loadFromXml(*xml)){auto id=pluginKey(d);if(!seenIds.contains(id)){cachedTypes.add(d);seenIds.add(id);}}}if(cached.getNumChildren()>0){publishProbe({path,cachedTypes,true});pluginCount++;return;}bool present=known.getTypeForFile(path)!=nullptr&&!scanBlacklist.contains(path);if(present){for(auto& d:known.getTypes())if(d.fileOrIdentifier==path)seenIds.addIfNotAlreadyThere(pluginKey(d));pluginCount++;return;}}
 if(!cached.isValid()){cached=ValueTree("PLUGIN_FILE");pluginCache.addChild(cached,-1,nullptr);}cached.setProperty("path",path,nullptr);cached.setProperty("stamp",stamp,nullptr);cached.setProperty("failed",true,nullptr);
 setProgress("VST3: "+file.getFileName());auto jobs=storage.getChildFile("ScanJobs");jobs.createDirectory();auto token=Uuid().toString();auto request=jobs.getChildFile(token+".request.xml"),result=jobs.getChildFile(token+".result.xml");XmlElement req("PVLSE_PLUGIN_PROBE");req.setAttribute("plugin",path);req.setAttribute("result",result.getFullPathName());request.replaceWithText(req.toString());
 // The marker survives an interrupted app so a broken plugin is not retried at every startup.
 storage.getChildFile("ScanInProgress.txt").replaceWithText(path+"\n"+stamp);
 ChildProcess child;bool launched=child.start(StringArray{File::getSpecialLocation(File::currentExecutableFile).getFullPathName(),"--scan-vst",request.getFullPathName()},0);auto began=Time::getMillisecondCounterHiRes();bool timeout=false;while(launched&&child.isRunning()){if(threadShouldExit()||Time::getMillisecondCounterHiRes()-began>60000){timeout=!threadShouldExit();child.kill();child.waitForProcessToFinish(1000);break;}child.waitForProcessToFinish(50);}
 bool ok=false;Array<PluginDescription> descriptions,allDescriptions;
 if(launched&&!threadShouldExit()&&!timeout)if(auto xml=parseXML(result);xml&&xml->hasTagName("PVLSE_PLUGIN_RESULT")&&xml->getStringAttribute("plugin")==path){for(auto* c:xml->getChildIterator()){PluginDescription d;if(!d.loadFromXml(*c))continue;allDescriptions.add(d);auto id=pluginKey(d);if(!seenIds.contains(id)){descriptions.add(d);seenIds.add(id);}ok=true;}}
 if(ok){cached.removeAllChildren(nullptr);for(auto& d:allDescriptions)cached.addChild(ValueTree::fromXml(*d.createXml()),-1,nullptr);publishProbe({path,descriptions,true});pluginCount++;cached.setProperty("failed",false,nullptr);messages.add("VST3 DISPONIBLE: "+file.getFileName());}else if(!threadShouldExit()){failureCount++;removeFailed();messages.add((timeout?"TIEMPO AGOTADO (60 s): ":"VST3 NO CARGADO: ")+path);}else pluginCache.removeChild(cached,nullptr);
 request.deleteFile();result.deleteFile();storage.getChildFile("ScanInProgress.txt").deleteFile();}
void Discovery::run(){StringArray messages;auto roots=explicitRoots.isEmpty()?defaultRoots(messages):explicitRoots;StringArray extraRoots;{const ScopedLock guard(lock);extraRoots=extras;}for(auto& extra:extraRoots)if(File::isAbsolutePath(extra))addExisting(roots,File(extra));Array<Asset> found;Array<File> plugins;std::set<String> seen,visited;pluginCount=0;failureCount=0;int examined=0;
 // Preserve a quarantine entry if the previous discovery was interrupted.
 auto interrupted=storage.getChildFile("ScanInProgress.txt");if(interrupted.existsAsFile()){auto lines=StringArray::fromLines(interrupted.loadFileAsString());if(lines.size()>=2){auto old=pluginCache.getChildWithProperty("path",lines[0]);if(!old.isValid()){old=ValueTree("PLUGIN_FILE");pluginCache.addChild(old,-1,nullptr);}old.setProperty("path",lines[0],nullptr);old.setProperty("stamp",lines[1],nullptr);old.setProperty("failed",true,nullptr);}interrupted.deleteFile();}
 Array<File> imported;for(auto& root:roots)if(!root.getFullPathName().containsIgnoreCase("vst3"))addExisting(imported,root);
 {const ScopedLock guard(lock);libraryFolders=imported;}foldersChanged.store(true);triggerAsyncUpdate();
 bool limited=false;int unavailable=0;
 std::function<void(const File&,int,bool)> walk=[&](const File& folder,int depth,bool catalog){
  if(threadShouldExit())return;if(depth>128){limited=true;return;}auto key=canonical(folder);if(!visited.insert(key).second)return;
  if(!folder.hasReadAccess()){++unavailable;return;}setProgress("Buscando: "+folder.getFullPathName());
  DirectoryIterator iterator(folder,false,"*",File::findFilesAndDirectories);
  while(iterator.next()&&!threadShouldExit()){
   auto file=iterator.getFile();++examined;auto kind=kindFor(file);
   if(kind=="vst3"){if(seen.insert(canonical(file)).second)plugins.add(file);continue;}
   if(file.isDirectory()){
    if(file.getFileName()==".git"||file.getFileName()=="$RECYCLE.BIN"||file.getFileName()=="System Volume Information")continue;
    if(file.isSymbolicLink())continue;walk(file,depth+1,catalog);
   }else if(catalog&&kind.isNotEmpty()&&seen.insert(canonical(file)).second){if(found.size()<100000)found.add({file.getFileNameWithoutExtension(),file.getFullPathName(),kind});else limited=true;}
   if(examined%512==0)Thread::sleep(1);
  }
 };
 for(auto& root:roots){messages.add("CARPETA: "+root.getFullPathName());walk(root,0,true);if(threadShouldExit())break;}
 if(wholeComputer&&explicitRoots.isEmpty()){
  Array<File> volumes;File::findFileSystemRoots(volumes);
  for(auto& volume:volumes){
   #if JUCE_WINDOWS
   auto driveType=GetDriveTypeW(volume.getFullPathName().toWideCharPointer());if(driveType!=DRIVE_FIXED&&driveType!=DRIVE_REMOVABLE)continue;
   #else
   // Whole-computer discovery is a Windows feature; never traverse Linux host mounts.
   continue;
   #endif
   messages.add("VST3 EN UNIDAD: "+volume.getFullPathName());walk(volume,0,false);if(threadShouldExit())break;
  }
 }
 if(!threadShouldExit()){std::sort(found.begin(),found.end(),[](const Asset& a,const Asset& b){return a.name.compareIgnoreCase(b.name)<0;});{const ScopedLock guard(lock);assets.swapWith(found);}assetRevision.fetch_add(1,std::memory_order_relaxed);}
 StringArray seenIds;for(auto& plugin:plugins){if(threadShouldExit())break;scanPlugin(plugin,messages,seenIds);}
 auto ending=threadShouldExit()?"Busqueda cancelada":"Busqueda completada";if(limited)messages.add("INDICE PARCIAL: limite de 100000 recursos o profundidad 128; las carpetas importadas permiten navegar el resto. La busqueda VST3 no tiene limite de archivos examinados.");if(unavailable)messages.add("Carpetas sin permiso de lectura: "+String(unavailable));messages.add("Archivos y carpetas examinados: "+String(examined));messages.add("ADG/ADV: emulacion compatible al cargar. ALS, ALC, ALP, AGR, AMXD y presets VST se catalogan; no se convierten ni instalan automaticamente.");
 // UI snapshots must never wait for XML construction or disk writes.
 Array<Asset> cacheAssets;String cacheReport;
 {const ScopedLock guard(lock);status=String(ending)+": "+String(assets.size())+" archivos / "+String(pluginCount)+" VST3 / "+String(failureCount)+" pendientes";report=status+"\n\n"+messages.joinIntoString("\n");cacheAssets=assets;cacheReport=report;}
 XmlElement xml("PVLSE_LIBRARY");xml.setAttribute("report",cacheReport);
 for(auto& a:cacheAssets){auto* child=xml.createNewChildElement("ASSET");child->setAttribute("name",a.name);child->setAttribute("path",a.path);child->setAttribute("kind",a.kind);}
 for(auto& folder:imported)xml.createNewChildElement("LIBRARY")->setAttribute("path",folder.getFullPathName());
 xml.addChildElement(pluginCache.createXml().release());TemporaryFile tmp(storage.getChildFile("LibraryIndex.xml"));if(tmp.getFile().replaceWithText(xml.toString()))tmp.overwriteTargetFileWithTemporary();
}

// KnownPluginList's blacklist is exposed by reference. All mutations therefore
// belong to the message thread, including discoveries made by the worker.
void Discovery::publishProbe(ProbeUpdate update){
 {const ScopedLock guard(probeLock);pendingProbes.add(std::move(update));}
 triggerAsyncUpdate();
}
void Discovery::handleAsyncUpdate(){
 jassert(MessageManager::getInstance()->isThisTheMessageThread());
 if(foldersChanged.exchange(false)&&onLibraryFolders){Array<File> folders;{const ScopedLock guard(lock);folders=libraryFolders;}onLibraryFolders(folders);}
 Array<ProbeUpdate> updates;{const ScopedLock guard(probeLock);updates.swapWith(pendingProbes);}
 for(auto& update:updates){
  if(!update.success){for(auto old:known.getTypes())if(old.fileOrIdentifier==update.path)known.removeType(old);known.addToBlacklist(update.path);continue;}
  for(auto& d:update.types){for(auto old:known.getTypes())if(pluginKey(old)==pluginKey(d)&&old.fileOrIdentifier!=d.fileOrIdentifier)known.removeType(old);known.addType(d);}
  known.removeFromBlacklist(update.path);
 }
}
