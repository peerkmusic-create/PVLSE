#pragma once
#include "Catalog/Factories.h"
struct CatalogEntry {const char* name;const char* type;bool synth;std::unique_ptr<juce::AudioProcessor>(*factory)();};
inline const CatalogEntry catalogEntries[]={
{"Peerk Circuit 338","pvlse_circuit338",true,makeCircuit338},
{"Peerk Snare Engine","pvlse_snare",true,makeSnare},
{"Peerk WAVE","pvlse_wave",true,makeWave},
{"Peerk 90s Generator","pvlse_nineties",true,makeNineties},
{"PEERK BASS 01","pvlse_bass",true,makeBass},
{"Peerk Rave","pvlse_rave",true,makeRave},
{"Peerk MIDI Extract","pvlse_midi_extract",false,makeMidiExtract},
{"Hardgroove Machine","pvlse_hardgroove",true,makeHardgroove},
{"LOOPEERK","pvlse_looper",false,makeLooper},
{"CHOP SUEY!","pvlse_chop",false,makeChop},
{"My Clipper","pvlse_clipper",false,makeClipper},
{"Peerk SpanK","pvlse_spank",false,makeSpanK},
{"Peerk Racks","pvlse_racks",false,makeRacks},
{"PEERK MASK","pvlse_mask",false,makeMask},
{"Pul Peerk","pvlse_pul",false,makePul},
{"Ghost Kick","pvlse_ghost",false,makeGhost},
{"PEERK DOOM","pvlse_doom",false,makeDoom},
};
class CatalogPlugin:public InstrumentBridge{
public:
 const CatalogEntry& entry;
 CatalogPlugin(te::PluginCreationInfo i,const CatalogEntry& e):InstrumentBridge(i,e.factory(),e.synth),entry(e){}
 juce::String getName()const override{return entry.name;}juce::String getPluginType()override{return entry.type;}
};
class CatalogType:public te::PluginManager::BuiltInType{
public:const CatalogEntry& e;CatalogType(const CatalogEntry& x):BuiltInType(x.type),e(x){}te::Plugin::Ptr create(te::PluginCreationInfo i)override{return new CatalogPlugin(i,e);}
};
inline void registerCatalog(te::PluginManager& pm){for(auto& e:catalogEntries)pm.registerBuiltInType(std::make_unique<CatalogType>(e));}
