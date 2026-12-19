#pragma once
#include "LibraryBank.h"
namespace wave {
struct BrowserContext { juce::String library,bank,query,format,file; };
inline bool instrumentPreset(const juce::File& f){return f.hasFileExtension("fxp;SerumPreset;vital;pwave");}
inline std::vector<int> filterPresets(const std::vector<BankEntry>& entries,const BrowserContext& c){
 std::vector<int> out;for(int i=0;i<(int)entries.size();++i){const auto& e=entries[i];if(!instrumentPreset(e.file))continue;
 if(c.library.isNotEmpty()&&e.root.getFullPathName()!=c.library)continue;
 if(c.bank.isNotEmpty()&&e.file.getParentDirectory()!=juce::File(c.bank)&&!e.file.isAChildOf(juce::File(c.bank)))continue;
 if(c.format.isNotEmpty()&&!e.file.hasFileExtension(c.format))continue;
 if(c.query.isNotEmpty()&&!(e.name+" "+e.category).containsIgnoreCase(c.query))continue;out.push_back(i);}return out;
}
inline int adjacentPreset(int current,int delta,int count){if(count<=0)return -1;if(current<0)return delta<0?count-1:0;return (current+delta+count)%count;}
}
