#pragma once
#include <algorithm>
#include <cmath>

namespace mixfader {
// UI calibration based on the published Live fader measurements by Drum Stix
// (Cycling '74, "Getting curve of ableton's Track Volume slider", 2019/2021).
// Normalise the fitted segments at their joins. Project automation remains in
// Tracktion's own coordinates. The bottom 0.1% also accepts legacy levels below -70 dB.
constexpr double middle(double p) noexcept {return -199.8759*p*p+201.871345*p-66.76972;}
inline double low(double p) noexcept {return 118.426374*std::pow(p,.741871)-70.;}
inline double db(double position) noexcept {
    const double p=std::clamp(position,0.,1.);
    if(p>=.4)return 40.*p-34.;
    if(p>=.15){
        const double ratio=(middle(p)-middle(.15))/(middle(.4)-middle(.15));
        return low(.15)+ratio*(-18.-low(.15));
    }
    if(p>=.001)return low(p);
    return -100.+p*1000.*(100.+low(.001));
}
inline double position(double level) noexcept {
    if(level<=-100.)return 0.;
    if(level>=-18.)return std::min(1.,(level+34.)/40.);
    const double joint=low(.15);
    if(level>=joint){
        const double y=middle(.15)+(level-joint)*(middle(.4)-middle(.15))/(-18.-joint);
        constexpr double a=199.8759,b=201.871345;
        return 2.*(66.76972+y)/(b+std::sqrt(b*b-4.*a*(66.76972+y)));
    }
    if(level>=low(.001))return std::pow((level+70.)/118.426374,1./.741871);
    return .001*(100.+level)/(100.+low(.001));
}
}
