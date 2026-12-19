#pragma once
#include <juce_core/juce_core.h>
#include <atomic>
#include <vector>
#include <unordered_set>
namespace wave {
struct BankEntry { juce::File file,root; juce::String name,category; };
inline bool bankPreset(const juce::File& f){return f.hasFileExtension("fxp;SerumPreset;vital;pwave;XferShape;SerumFX;SerumFXRack;XferClip;XferArp;XferClipBank;XferArpBank");}
inline std::vector<BankEntry> scanBanks(const juce::StringArray& roots,const std::atomic<bool>& cancel){
    std::vector<BankEntry> result;std::unordered_set<std::string> seen,seenDirs;int visited=0;
    for(auto& path:roots){juce::File root(path);if(!root.isDirectory())continue;std::vector<std::pair<juce::File,int>> todo{{root,0}};
        while(!todo.empty()&&!cancel){auto current=todo.back();todo.pop_back();if(!seenDirs.insert(current.first.getFullPathName().toLowerCase().toStdString()).second)continue;for(auto& f:current.first.findChildFiles(juce::File::findFilesAndDirectories,false,"*")){
            if(cancel)break;++visited;if(f.isSymbolicLink())continue;
            if(f.isDirectory()){todo.push_back({f,current.second+1});continue;}if(!bankPreset(f)||seen.count(f.getFullPathName().toLowerCase().toStdString())!=0)continue;
            seen.insert(f.getFullPathName().toLowerCase().toStdString());result.push_back({f,root,f.getFileNameWithoutExtension(),f.getParentDirectory().getRelativePathFrom(root)});
        }}
    }
    std::sort(result.begin(),result.end(),[](const auto& a,const auto& b){int order=a.name.compareNatural(b.name);return order?order<0:a.file.getFullPathName().compareNatural(b.file.getFullPathName())<0;});return result;
}
inline juce::File unpackBank(const juce::File& archive,const juce::File& parent,const std::atomic<bool>& cancel){
    using namespace juce;if(archive.getSize()>512LL*1024*1024)throw std::runtime_error("ZIP demasiado grande (maximo 512 MB).");ZipFile zip(archive);if(zip.getNumEntries()<1||zip.getNumEntries()>20000)throw std::runtime_error("ZIP vacio o con demasiadas entradas.");int64 total=0;
    for(int i=0;i<zip.getNumEntries();i++){auto* entry=zip.getEntry(i);auto name=entry->filename.replaceCharacter('\\','/');auto parts=StringArray::fromTokens(name,"/","");if(entry->isSymbolicLink||name.startsWithChar('/')||name.containsChar(':')||parts.contains("..")||entry->uncompressedSize<0||entry->uncompressedSize>64LL*1024*1024)throw std::runtime_error("ZIP con ruta o tamano no admitido.");for(auto& part:parts)if(part.isNotEmpty()&&part!="."&&(part.endsWithChar(' ')||part.endsWithChar('.')||part.containsAnyOf("<>\"|?*")))throw std::runtime_error("ZIP con nombre no compatible con Windows.");total+=entry->uncompressedSize;if(total>1024LL*1024*1024)throw std::runtime_error("ZIP supera 1 GB descomprimido.");}
    auto dest=parent.getNonexistentChildFile(File::createLegalFileName(archive.getFileNameWithoutExtension()),"",false);if(dest.createDirectory().failed())throw std::runtime_error("No se puede crear la carpeta de biblioteca.");
    try{int presets=0;for(int i=0;i<zip.getNumEntries();i++){if(cancel)throw std::runtime_error("Cancelado");auto* entry=zip.getEntry(i);auto name=entry->filename.replaceCharacter('\\','/');if(name.endsWithChar('/'))continue;auto f=dest.getChildFile(name);if(!bankPreset(f)&&!f.hasFileExtension("wav;aif;aiff;flac;sfz;XferPath;fxs;mid;txt;json;SerumMIDIMap;mmp"))continue;if(f.exists())throw std::runtime_error("Entradas duplicadas en el ZIP.");if(f.getParentDirectory().createDirectory().failed())throw std::runtime_error("No se puede crear una subcarpeta.");std::unique_ptr<InputStream> in(zip.createStreamForEntry(i));auto out=f.createOutputStream();if(!in||!out)throw std::runtime_error("No se puede abrir una entrada del ZIP.");int64 count=0;char bytes[65536];while(count<entry->uncompressedSize&&!cancel){int n=in->read(bytes,(int)std::min<int64>(sizeof(bytes),entry->uncompressedSize-count));if(n<=0||!out->write(bytes,n))throw std::runtime_error("Entrada ZIP truncada o error de escritura.");count+=n;}if(cancel)throw std::runtime_error("Cancelado");char extra;if(in->read(&extra,1)>0||count!=entry->uncompressedSize)throw std::runtime_error("Tamano ZIP inconsistente.");if(bankPreset(f))presets++;}if(!presets)throw std::runtime_error("El ZIP no contiene presets ni recursos compatibles.");return dest;}catch(...){dest.deleteRecursively();throw;}
}
}
