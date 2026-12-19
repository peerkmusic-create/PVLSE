#pragma once
#include <array>
#include <vector>
#include <algorithm>
#include <cstdint>
namespace pae {
struct ScaleName {const char* group;const char* name;uint16_t mask;};
constexpr uint16_t scaleBits(std::initializer_list<int> notes){uint16_t m=0;for(int n:notes)m|=uint16_t(1u<<n);return m;}
inline const std::vector<ScaleName>& scaleNames(){static const std::vector<ScaleName> s={
 {"Diatonic","Major / Ionian",scaleBits({0,2,4,5,7,9,11})},
 {"Diatonic","Dorian",scaleBits({0,2,3,5,7,9,10})},
 {"Diatonic","Phrygian",scaleBits({0,1,3,5,7,8,10})},
 {"Diatonic","Lydian",scaleBits({0,2,4,6,7,9,11})},
 {"Diatonic","Mixolydian",scaleBits({0,2,4,5,7,9,10})},
 {"Diatonic","Natural minor / Aeolian",scaleBits({0,2,3,5,7,8,10})},
 {"Diatonic","Locrian",scaleBits({0,1,3,5,6,8,10})},
 {"Minor / harmonic","Harmonic minor",scaleBits({0,2,3,5,7,8,11})},
 {"Minor / harmonic","Melodic minor (ascending)",scaleBits({0,2,3,5,7,9,11})},
 {"Minor / harmonic","Harmonic major",scaleBits({0,2,4,5,7,8,11})},
 {"Minor / harmonic","Phrygian dominant",scaleBits({0,1,4,5,7,8,10})},
 {"Minor / harmonic","Double harmonic",scaleBits({0,1,4,5,7,8,11})},
 {"Minor / harmonic","Hungarian minor",scaleBits({0,2,3,6,7,8,11})},
 {"Melodic minor modes","Dorian b2",scaleBits({0,1,3,5,7,9,10})},
 {"Melodic minor modes","Lydian augmented",scaleBits({0,2,4,6,8,9,11})},
 {"Melodic minor modes","Lydian dominant",scaleBits({0,2,4,6,7,9,10})},
 {"Melodic minor modes","Mixolydian b6",scaleBits({0,2,4,5,7,8,10})},
 {"Melodic minor modes","Locrian natural 2",scaleBits({0,2,3,5,6,8,10})},
 {"Melodic minor modes","Altered",scaleBits({0,1,3,4,6,8,10})},
 {"Pentatonic / blues","Major pentatonic",scaleBits({0,2,4,7,9})},
 {"Pentatonic / blues","Minor pentatonic",scaleBits({0,3,5,7,10})},
 {"Pentatonic / blues","Minor blues",scaleBits({0,3,5,6,7,10})},
 {"Pentatonic / blues","Major blues",scaleBits({0,2,3,4,7,9})},
 {"Symmetric","Whole tone",scaleBits({0,2,4,6,8,10})},
 {"Symmetric","Diminished H-W",scaleBits({0,1,3,4,6,7,9,10})},
 {"Symmetric","Diminished W-H",scaleBits({0,2,3,5,6,8,9,11})},
 {"Symmetric","Augmented",scaleBits({0,3,4,7,8,11})},
 {"Symmetric","Chromatic",4095},
 {"Bebop","Dominant bebop",scaleBits({0,2,4,5,7,9,10,11})},
 {"Bebop","Major bebop",scaleBits({0,2,4,5,7,8,9,11})}
 };return s;}
inline int legacyScaleMask(int n){static constexpr int masks[]={scaleBits({0,2,3,5,7,8,10}),scaleBits({0,2,4,5,7,9,11}),scaleBits({0,1,3,5,7,8,10}),scaleBits({0,3,5,7,10})};return masks[std::max(0,std::min(3,n))];}
inline int resolvedScaleMask(int mask,int legacy){return mask>0?((mask&4095)|1):legacyScaleMask(legacy);}
inline bool inScale(int note,int root,int mask){return (mask&(1<<((note-root)%12+12)%12))!=0;}
inline int nearestScaleNote(int note,int root,int mask){for(int d=0;d<12;++d){if(note-d>=0&&inScale(note-d,root,mask))return note-d;if(note+d<=127&&inScale(note+d,root,mask))return note+d;}return note;}
inline std::vector<int> scaleCandidates(int root,int range,int mask){std::vector<int> notes;for(int n=36+root;n<=std::min(127,36+root+range);++n)if(inScale(n,root,mask))notes.push_back(n);if(notes.empty())notes.push_back(36+root);return notes;}
}
