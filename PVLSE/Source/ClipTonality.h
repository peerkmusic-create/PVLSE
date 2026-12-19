#pragma once
#include <cmath>
#include <optional>

namespace clipTonality {
inline int pitchClass(int semitone) {
    return (semitone % 12 + 12) % 12;
}

// Choose the nearest available register and retain any fine tuning. On a
// tritone tie prefer the higher note unless only the lower one is in range.
inline std::optional<double> targetPitch(int origin, int target, double current,
                                         double minimum, double maximum) {
    if (origin < 0 || origin > 11 || target < 0 || target > 11 || !std::isfinite(current))
        return {};
    const int whole = int(std::floor(current + 0.5));
    const int up = pitchClass(target - origin - whole);
    const double higher = current + up;
    const double lower = higher - 12;
    const bool highFits = higher >= minimum && higher <= maximum;
    const bool lowFits = lower >= minimum && lower <= maximum;
    if (highFits && (!lowFits || up <= 6)) return higher;
    if (lowFits) return lower;
    return {};
}
inline int soundingKey(int origin, double semitones) {
    return pitchClass(origin + int(std::floor(semitones + 0.5)));
}
}
