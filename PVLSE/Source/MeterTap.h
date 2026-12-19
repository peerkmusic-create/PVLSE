#pragma once
#include "SoundCraftAdapted.h"
struct MeterTap {
    juce::WeakReference<tracktion::LevelMeasurer> source;
    float rmsDb[2]{-144,-144},midiLevel=0;
    soundcraft::PeakMeter peak[2];
    float left=-144,right=-144,highest[2]{-144,-144},displayPeak=-144;
    double lastTime=0,lastReadout=0;
    bool overload=false,showNumber=false;
    juce::String peakLabel(bool inspect=false) const {
        return (showNumber||(inspect&&displayPeak>-100.f))?juce::String(displayPeak,1)+" dBFS":juce::String();
    }
    void paintReadout(juce::Graphics& g,juce::Rectangle<int> bounds,bool inspect=false) const {
        if(!showNumber&&!inspect)return;
        g.setColour(overload?palette::orange:palette::text);g.setFont(11);
        g.drawText(peakLabel(inspect),bounds,juce::Justification::centredRight);
    }
    ~MeterTap(){if(source)source->mixerFeed.users.fetch_sub(1);}
    void reset(){
        rmsDb[0]=rmsDb[1]=-144; midiLevel=0;for(auto& p:peak)p.reset();
        left=right=highest[0]=highest[1]=displayPeak=-144;
        lastReadout=0;showNumber=overload=false;lastTime=juce::Time::getMillisecondCounterHiRes();
    }
    void attach(tracktion::LevelMeasurer* next){
        if(source.get()==next)return;
        if(source)source->mixerFeed.users.fetch_sub(1);
        source=next;reset();if(source)source->mixerFeed.users.fetch_add(1);
    }
    bool update(double now=juce::Time::getMillisecondCounterHiRes()){
        const float elapsed=lastTime?float((now-lastTime)/1000.):1.f/30;lastTime=now;
        const float before=displayPeak;
        bool changed=false;
        auto frame=source?source->mixerFeed.read(now):pvlse_meter::Feed::Frame{};
        midiLevel=std::max(frame.midi,midiLevel*float(std::exp(-std::max(0.f,elapsed)/.12f)));
        for(int ch=0;ch<2;++ch){
            rmsDb[ch]=juce::Decibels::gainToDecibels(frame.rms[ch],-144.f);
            const auto oldLevel=peak[ch].level;
            const float db=juce::Decibels::gainToDecibels(frame.peak[ch],-144.f);
            const bool signal=std::isfinite(db)&&db>-100.f;
            peak[ch].feedDb(signal?db:-144.f,elapsed);
            if(signal&&db>highest[ch]){highest[ch]=db;changed=true;}
            changed|=juce::jmax(-60.f,oldLevel)!=juce::jmax(-60.f,peak[ch].level);
        }
        left=peak[0].level;right=peak[1].level;
        displayPeak=juce::jmax(highest[0],highest[1]);
        const bool oldNumber=showNumber,oldClip=overload;
        if(juce::roundToInt(displayPeak*10)>juce::roundToInt(before*10)){
            lastReadout=now;showNumber=true;
        }else if(now-lastReadout>=2000.)showNumber=false;
        overload|=peak[0].clipped||peak[1].clipped;
        return changed||oldNumber!=showNumber||oldClip!=overload;
    }
    void paint(juce::Graphics& g,juce::Rectangle<int> r){
        g.setColour(palette::bg);g.fillRect(r);
        for(int ch=0;ch<2;++ch){
            const int x=r.getX()+ch*5;
            const int live=int(juce::jlimit(0.f,1.f,(peak[ch].level+60)/60)*r.getHeight());
            g.setColour(peak[ch].level>=0?palette::orange:palette::accent);
            g.fillRect(x,r.getBottom()-live,4,live);
            if(highest[ch]>-60){
                const int y=r.getBottom()-juce::roundToInt(juce::jlimit(0.f,1.f,(highest[ch]+60)/60)*r.getHeight());
                g.setColour(highest[ch]>=0?palette::orange:palette::text);
                g.fillRect(x,juce::jlimit(r.getY(),r.getBottom()-2,y),4,2);
            }
        }
        if(overload){g.setColour(palette::orange);g.fillRect(r.getX(),r.getY(),9,3);}
    }
};
