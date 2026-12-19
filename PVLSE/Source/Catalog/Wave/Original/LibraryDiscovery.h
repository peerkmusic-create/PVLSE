#pragma once
#include <juce_core/juce_core.h>
namespace wave {
inline juce::var discoveryIndex(){
  using namespace juce;
  const File f=File::getSpecialLocation(File::commonApplicationDataDirectory).getChildFile("PeerkWAVE/discovered.json");
  static CriticalSection mutex;static var cached;static Time stamp;
  const ScopedLock lock(mutex);auto changed=f.getLastModificationTime();
  if(changed!=stamp){cached=f.getSize()<=128*1024*1024?JSON::parse(f):var();stamp=changed;}
  return cached;
}
inline juce::StringArray discoveredLibraryRoots(bool resources=false){
  using namespace juce;StringArray roots;auto index=discoveryIndex();
  auto paths=index[juce::Identifier(resources?"resourceRoots":"roots")];
  if(paths.isArray())for(auto& p:*paths.getArray())if(p.isString()&&File::isAbsolutePath(p.toString())&&File(p.toString()).isDirectory())roots.addIfNotAlreadyThere(p.toString());
  auto docs=File::getSpecialLocation(File::userDocumentsDirectory);
  for(auto name:{"Xfer/Serum Presets","Xfer/Serum 2 Presets","Vital","Splice"}){
    auto f=docs.getChildFile(name);if(f.isDirectory())roots.addIfNotAlreadyThere(f.getFullPathName());
  }
  auto home=File::getSpecialLocation(File::userHomeDirectory);
  for(auto name:{"Splice","Splice/Sounds","Music/Splice","Music/Vital"}){auto f=home.getChildFile(name);if(f.isDirectory())roots.addIfNotAlreadyThere(f.getFullPathName());}
  return roots;
}
inline juce::File discoveredResource(juce::String reference){
  using namespace juce;reference=reference.replaceCharacter('\\','/');
  auto name=reference.fromLastOccurrenceOf("/",false,false).toLowerCase();
  if(name.isEmpty())name=reference.toLowerCase();
  auto index=discoveryIndex();auto matches=index[juce::Identifier("resources")][juce::Identifier(name)];if(!matches.isArray())return {};
  Array<File> exact,all;
  for(auto& value:*matches.getArray()){
    if(!value.isString()||!File::isAbsolutePath(value.toString()))continue;
    File file(value.toString());if(!file.existsAsFile())continue;all.addIfNotAlreadyThere(file);
    if(file.getFullPathName().replaceCharacter('\\','/').endsWithIgnoreCase(reference))exact.addIfNotAlreadyThere(file);
  }
  if(exact.size()==1)return exact[0];
  if(all.size()==1)return all[0];
  return {}; // Ambiguous names must not silently select the wrong audio.
}
}
