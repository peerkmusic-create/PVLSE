#pragma once
#include <algorithm>
namespace myclipper {
inline int faceIndex(bool enabled,float drive) {return enabled?1+std::min(4,int(std::clamp(drive,0.f,24.f)/4.8f)):0;}
inline float dragValue(float start,float dy,float range,bool fine){return std::clamp(start-dy/(fine?1800.f:300.f),0.f,1.f);}
}
