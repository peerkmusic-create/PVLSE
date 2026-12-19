#pragma once
#include <cmath>
#include <array>

namespace peerk {
struct PitchName {
    int midiNote = 0, pitchClass = 0;
    double cents = 0;
    bool valid = false;
};
inline PitchName pitchName(double hz) {
    if (!std::isfinite(hz) || hz <= 0) return {};
    const double midi = 69.0 + 12.0 * std::log2(hz / 440.0);
    const int nearest = int(std::floor(midi + .5));
    return {nearest, (nearest % 12 + 12) % 12, (midi - nearest) * 100.0, true};
}
inline const char* pitchClassName(int pitchClass, bool spanish) {
    static constexpr std::array<const char*,12> es{"Do","Do#","Re","Re#","Mi","Fa","Fa#","Sol","Sol#","La","La#","Si"};
    static constexpr std::array<const char*,12> en{"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"};
    return (spanish?es:en)[size_t((pitchClass%12+12)%12)];
}
} // namespace peerk
