#pragma once

namespace arrangementClock {
inline juce::String format(double seconds, bool fractions)
{
    const auto ms = std::llround(std::max(0.0, seconds) * 1000.0);
    const auto whole = fractions ? ms / 1000 : static_cast<long long>(std::floor(std::max(0.0, seconds)));
    auto text = juce::String(juce::int64(whole / 60)) + ":" + juce::String(int(whole % 60)).paddedLeft('0', 2);
    if (fractions && ms % 1000 != 0)
        text += "." + juce::String(int(ms % 1000)).paddedLeft('0', 3);
    return text;
}

// Powers of two keep marks on bars or on exact subdivisions when zoomed in.
inline double timeStep(double pixelsPerBeat)
{
    double step = 4;
    while (step * pixelsPerBeat < 82) step *= 2;
    while (step * pixelsPerBeat >= 164) step *= 0.5;
    return step;
}
}
