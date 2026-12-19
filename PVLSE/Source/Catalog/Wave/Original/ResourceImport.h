#pragma once
#include "Processor.h"
namespace wave {
struct ImportedResource {
    int kind=0;bool arp=false,bank=false;Curve shape;std::vector<FxSpec> fx;std::vector<NoteClip> clips;juce::String report;
};
inline ImportedResource readResource(const juce::File& file,const juce::File& root){ImportedResource r;
    if(file.hasFileExtension("XferShape")){r.kind=1;r.shape=readXferShape(file);r.report="Forma LFO cargada en el destino seleccionado.";}
    else if(file.hasFileExtension("SerumFX;SerumFXRack")){r.kind=2;r.bank=file.hasFileExtension("SerumFXRack");r.fx=readXferEffects(file,root,r.report);}
    else{r.kind=3;r.bank=file.hasFileExtension("XferClipBank;XferArpBank");r.clips=readXferClips(file,r.arp,r.report);}
    return r;
}
inline void applyResource(WaveProcessor& p,const ImportedResource& resource,int slot){p.editHybrid([&](auto& h){
    if(resource.kind==1)h.lfo[juce::jlimit(0,9,slot)]=resource.shape;
    if(resource.kind==2){if(resource.bank){h.fx.clear();h.routes.erase(std::remove_if(h.routes.begin(),h.routes.end(),[](auto& r){return r.dest>=HMFX&&r.dest<HMGlobal;}),h.routes.end());}if(h.fx.size()+resource.fx.size()>48)throw std::runtime_error("Limite de 48 efectos");h.fx.insert(h.fx.end(),resource.fx.begin(),resource.fx.end());}
    if(resource.kind==3){auto& dest=resource.arp?h.arps:h.clips;for(int i=0;i<(int)resource.clips.size();i++)dest[resource.bank?i:juce::jlimit(0,11,slot)]=resource.clips[i];}
},resource.kind==2);if(resource.kind==3){bool nonempty=false;for(auto& c:resource.clips)nonempty|=!c.notes.empty();p.setValue(ClipSlot,resource.bank?0:(float)slot);p.setValue(ClipBankMode,resource.arp?1:0);p.setValue(ClipEnable,nonempty?1:0);p.setValue(SeqEnable,0);}}
}
