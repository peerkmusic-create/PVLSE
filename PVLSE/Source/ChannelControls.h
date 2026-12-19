#pragma once
#include "MixFaderScale.h"
namespace channelui {
inline juce::String letter(int index) {
    juce::String result;
    for (int n=juce::jmax(0,index)+1; n>0; n=(n-1)/26)
        result=juce::String::charToString(juce::juce_wchar('A'+(n-1)%26))+result;
    return result;
}
inline float percent(float db) { return db<=-100.f?0.f:juce::Decibels::decibelsToGain(db)*100.f; }
inline juce::String dbLabel(float db){return db<=-100.f?juce::String::fromUTF8("−∞ dB"):juce::String(db,1)+" dB";}
inline float decibels(float percent) { return percent<=0.f?-100.f:juce::Decibels::gainToDecibels(percent*.01f); }
inline void fader(juce::Graphics& g,juce::Rectangle<int> area,float position,juce::Colour colour) {
    auto rail=area.reduced(4,0);int y=rail.getCentreY();
    int x=rail.getX()+juce::roundToInt(juce::jlimit(0.f,1.f,position)*rail.getWidth());
    g.setColour(juce::Colour(0xff62696b));g.fillRect(rail.getX(),y-2,rail.getWidth(),4);
    g.setColour(colour);g.fillRect(rail.getX(),y-2,x-rail.getX(),4);
    g.setColour(juce::Colour(0xffe4e6df));g.fillRoundedRectangle(float(x-3),float(y-6),6.f,12.f,1.5f);
}
inline void knob(juce::Graphics& g,juce::Point<float> centre,float radius,float normal,juce::Colour colour) {
    const float start=juce::MathConstants<float>::pi*1.25f,end=start+juce::MathConstants<float>::pi*1.5f;
    juce::Path ring;ring.addCentredArc(centre.x,centre.y,radius,radius,0,start,end,true);
    g.setColour(juce::Colour(0xff111719));g.fillEllipse(centre.x-radius+2,centre.y-radius+2,2*radius-4,2*radius-4);
    g.setColour(juce::Colour(0xff596164));g.strokePath(ring,juce::PathStrokeType(2));
    float angle=start+juce::jlimit(0.f,1.f,normal)*(end-start);juce::Path active;
    active.addCentredArc(centre.x,centre.y,radius,radius,0,start,angle,true);
    g.setColour(colour);g.strokePath(active,juce::PathStrokeType(2));
    auto tip=centre.getPointOnCircumference(radius-3,angle);g.drawLine(centre.x,centre.y,tip.x,tip.y,2);
}
}
