#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

namespace arrangementGuides {
// Four smaller bands always fit one band of the previous zoom level.
// All coordinates are absolute beats measured from the beginning of the edit.
struct Scale {
    explicit Scale(double pixelsPerBeat)
    {
        while (band * pixelsPerBeat < 80) band *= 4;
        while (band * pixelsPerBeat >= 320) band /= 4;
        while (line * pixelsPerBeat < 14) line *= 2;
        while (line * pixelsPerBeat >= 28) line /= 2;
        while (label * pixelsPerBeat < 48) label *= 2;
        while (label > 0.25 && label * pixelsPerBeat >= 96) label /= 2;
    }
    double band = 4, line = 1, label = 4;
};

inline juce::String position(double beat)
{
    const auto unit = static_cast<juce::int64>(std::llround(beat * 4));
    juce::String text(unit / 16 + 1);
    if (unit % 16) {
        text += "." + juce::String(int(unit / 4 % 4) + 1);
        if (unit % 4) text += "." + juce::String(int(unit % 4) + 1);
    }
    return text;
}

struct View {
    View(double leftBeat, double pixelsPerBeat)
        : left(leftBeat), pixels(pixelsPerBeat), scale(pixelsPerBeat) {}

    void paint(juce::Graphics& g, juce::Rectangle<int> area, bool clipBody, bool selected = false, bool bandsOnly = false) const
    {
        const auto bounds = g.getClipBounds().getIntersection(area);
        if (bounds.isEmpty()) return;
        const double first = left + (bounds.getX() - 1) / pixels;
        const double last = left + (bounds.getRight() + 1) / pixels;
        auto at = [&](double beat) {return juce::roundToInt((beat-left)*pixels);};

        g.setColour(clipBody ? juce::Colour(0x20ffffff) : selected ? juce::Colour(0xff564587) : juce::Colour(0xff402b62));
        auto index = static_cast<juce::int64>(std::floor(first / scale.band));
        if (index % 2 == 0) ++index;
        for (; index * scale.band <= last; index += 2) {
            const int start = std::max(bounds.getX(),at(index * scale.band));
            const int end = std::min(bounds.getRight(),at((index+1) * scale.band));
            if (end > start) g.fillRect(start,bounds.getY(),end-start,bounds.getHeight());
        }
        if (bandsOnly) return;
        const auto firstLine = static_cast<juce::int64>(std::ceil(first / scale.line));
        for (auto i = firstLine; i * scale.line <= last; ++i) {
            const double beat = i*scale.line;
            const int x = at(beat);
            if (x < bounds.getX() || x >= bounds.getRight()) continue;
            const bool phrase = std::fmod(beat,16.)==0;
            const bool strong = std::fmod(beat,scale.band)==0 || std::fmod(beat,4.)==0;
            const float alpha = phrase ? .42f : strong ? .30f : .175f;
            g.setColour(clipBody ? juce::Colours::white.withAlpha(alpha*.8f) : juce::Colour(0xff1e1134).withAlpha(juce::jmin(.81f,alpha*2.15f+.09f)));
            g.drawVerticalLine(x,float(bounds.getY()),float(bounds.getBottom()));
        }
    }
    double left, pixels;
    Scale scale;
};
}
