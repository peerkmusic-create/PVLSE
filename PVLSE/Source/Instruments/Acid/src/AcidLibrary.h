#pragma once
#include "Engine.h"
namespace pae {
// Short community-transcribed excerpts. See ACID_LIBRARY_SOURCES.txt.
// MIDI note convention: C2 = 36. No audio recordings are embedded.
struct AcidSequence {
 const char* name;const char* source;int length,rate;Pattern steps;
};
inline AcidSequence acidSequence(const char* name,const char* source,std::initializer_list<int> notes,
 std::initializer_list<int> accents={},std::initializer_list<int> slides={},
 std::initializer_list<int> rests={},std::initializer_list<int> ties={},int rate=2){
 AcidSequence result{name,source,int(notes.size()),rate,{}};
 for(auto& s:result.steps)s.gate=0;
 int i=0;for(int n:notes){result.steps[i].note=n;result.steps[i++].gate=1;}
 for(int n:accents)result.steps[n-1].accent=1;
 for(int n:slides)result.steps[n-1].slide=1;
 for(int n:rests)result.steps[n-1].gate=0;
 for(int n:ties)result.steps[n-1].gate=2;
 return result;
}
inline const std::vector<AcidSequence>& acidLibrary(){
 static const std::vector<AcidSequence> bank={
  acidSequence("Phuture - Acid Tracks","Gearspace / eight-step community version",{59,35,36,48,36,51,39,48},{1,3,4,6,8},{1}),
  acidSequence("Josh Wink - Higher State of Consciousness","germs.dev / community version",{43,55,43,43,43,43,47,43,47,43,43,47,43,43,43,47},{10,13},{1,3,4,10,13,14}),
  acidSequence("Daft Punk - Da Funk","germs.dev / community version",{31,58,43,53,39,25,25,37,51,27,53,55,32,31,24,43},{5,6,7,8,12},{3,5,7,9,11,12,14,15}),
  acidSequence("DJ Misjah & DJ Tim - Access","JonDent / community version",{45,45,45,57,45,45,45,45,45,45,57,45,45,45,45,45},{5,13},{},{2,8,13,16}),
  acidSequence("Fast Eddie - Acid Thunder","JonDent / TB-303 tie version",{39,39,42,40,40,40,43,43,43,48,48,47,38,38,39,39},{3,7},{},{},{2,5,6,8,9,11,14,16}),
  acidSequence("Hardfloor - Funalogue (excerpt)","JonDent / first 12 steps, triplet timing adaptation",{33,33,33,33,50,50,52,52,52,55,55,50},{1,10},{1,2,4,5,7,10},{},{},4),
  acidSequence("The Prodigy - Claustrophobic Sting","Midimonster / eight-step community version",{41,42,42,42,54,37,54,53},{7,8},{2,5},{},{1}),
  acidSequence("Josh Wink - Are You There?","Midimonster / ten-step community version",{51,50,49,50,52,40,40,51,37,51},{},{5,6,8,9})
 };
 return bank;
}
}
