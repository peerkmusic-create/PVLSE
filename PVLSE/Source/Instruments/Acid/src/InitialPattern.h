#pragma once
#include "Engine.h"
namespace pae {
// User-provided TB-303 pitch/time sheet: Confusion / Blade Theme.
// Pitch memory advances on NOTE only. TIE and REST do not consume pitches.
inline Pattern initialPattern(){
 constexpr int pitch[]={43,43,31,43,46,34,34,46,34};
 constexpr int timing[]={1,2,2,1,0,1,1,0,1,0,1,2,1,1,0,1};
 Pattern pattern;int p=0,held=43;
 for(auto& step:pattern)step.gate=0;
 for(int i=0;i<16;++i){auto& step=pattern[i];step.gate=timing[i];
  if(step.gate==1){held=pitch[p];step.accent=p==0;++p;}
  step.note=held;
 }
 return pattern;
}
}
