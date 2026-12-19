#pragma once
// Only the visual layer belongs to F Loops. All beat, clip and lane geometry
// comes from the same functions that receive mouse and keyboard gestures.
namespace flCanvas {
using Rect=Rectangle<int>;
inline void paintClip(FLoops& f, Graphics& g,te::AudioTrack* t,te::Clip& c,int i){
    auto& a=f.a;
    auto r=a.clipRect(c,i);
    auto bounds=r.toNearestInt();
    Graphics::ScopedSaveState guard(g);
    if(!g.reduceClipRegion(bounds))return;
    bool picked=a.selected.contains(&c)&&!a.selectionIsRange;
    bool mute=c.isMuted();
    auto colour=f.colour(t);
    if(mute)colour=f.line;
    auto* midi=dynamic_cast<te::MidiClip*>(&c);
    auto* wave=dynamic_cast<te::WaveAudioClip*>(&c);
    const int height=jmin(22,bounds.getHeight());
    const auto body=bounds.withTrimmedTop(height);
    auto title=bounds.withHeight(height);
    const auto fill=f.shadow.interpolatedWith(colour,mute?.09f:.25f);
    f.flat(g,bounds,fill);
    auto cap=f.base.interpolatedWith(colour,mute?.26f:picked?.75f:.55f);
    if(picked)cap=f.salmon.darker(.14f);
    f.flat(g,title,cap);
    f.flat(g,title.withHeight(1),f.text.withAlpha(.22f));
    auto label=title.reduced(5,0);
    auto fg=cap.getPerceivedBrightness()>.62f?f.ink:f.text;
    if(label.getWidth()>=42){
        auto icon=label.removeFromLeft(17);
        auto x=icon.getX(), y=icon.getCentreY();
        if(midi){
            for(int j=0;j<3;++j)f.flat(g,{x+j*4,y+2-j*3,4,2},fg);
        }else{
            int h[]={2,5,3,7,3,4,1};
            for(int j=0;j<7;++j)f.flat(g,{x+j*2,y-h[j],1,h[j]*2},fg);
        }
    }
    auto name=c.getName();
    if(midi&&c.state.hasProperty("flSource")){
        auto idx=a.deck->sceneFor(c.state["flSource"].toString());
        if(idx>=0)name=f.patternName(idx);
    }
    g.setFont(Font(11.5f,Font::bold));g.setColour(fg);
    if(label.getWidth()>9)g.drawText((mute?String("x "):String())+name,label,Justification::centredLeft,true);
    if(body.getHeight()>1){
        Graphics::ScopedSaveState notes(g);g.reduceClipRegion(body);
        g.setColour(mute?f.dull.withAlpha(.38f):colour.interpolatedWith(f.text,.36f));
        if(midi)clipedges::paintNotes(a,g,*midi,r);
        if(wave){
            auto area=body.reduced(0,2).getIntersection({0,body.getY(),a.contentWidth(),body.getHeight()});
            if(!area.isEmpty()&&g.clipRegionIntersects(area))clipwave::draw(g,*wave,a.thumbnail(*wave),area,
                [&](int x){return a.seconds(a.beatAt(float(x)));},
                [&](double time){return a.xAt(a.beats(TP(time)));});
        }
    }
    if(wave&&r.getHeight()>25){
        float top=clipedges::fadeTop(r),bottom=r.getBottom()-3;
        for(bool end:{false,true}){
            float handle=clipwave::drawFade(g,*wave,end,top,bottom,
                [&](double time){return a.xAt(a.beats(TP(time)));});
            if(r.getWidth()>=30){
                g.setColour(f.text);g.fillRect(Rectangle<float>(clipedges::fadeHandle(r,handle,end)-2,top-2,4,4));
            }
        }
    }
    g.setColour(picked?f.salmon:f.ink.withAlpha(.82f));g.drawRect(r,picked?1.8f:1.f);
}
inline void paint(FLoops& f,Graphics& g,const Main::TrackLayout& layout){
    auto& a=f.a;
    int w=a.contentWidth(),start=Main::barRulerHeight,limit=a.trackAreaBottom();
    const auto scale=arrangementGuides::Scale(a.pxBeat);
    auto first=jmax(0.,a.beatAt(float(g.getClipBounds().getX()-3)));
    auto last=a.beatAt(float(g.getClipBounds().getRight()+3));
    g.fillAll(f.dark);
    auto rows=[&](const Array<int>& tracks,int y0,int bottom){
        Graphics::ScopedSaveState scope(g);
        if(bottom<=y0||!g.reduceClipRegion(0,y0,w,bottom-y0))return;
        double band=scale.band;
        for(auto n=int64(std::floor(first/band));n*band<=last;++n){
            if(n%2){
                int left=roundToInt(a.xAt(n*band)),right=roundToInt(a.xAt((n+1)*band));
                f.flat(g,{left,y0,right-left,bottom-y0},Colour(0xff363f45));
            }
        }
        auto lines=[&](double gap,Colour c){
            while(gap*a.pxBeat<7.)gap*=2;
            g.setColour(c);
            for(auto n=int64(std::ceil(first/gap));n*gap<=last;++n)
                g.drawVerticalLine(roundToInt(a.xAt(n*gap)),float(y0),float(bottom));
        };
        lines(a.arrangementGrid.quantum(a.pxBeat),Colour(0xff2b3338));
        lines(scale.line,Colour(0xff232c31));
        lines(jmax(4.,scale.line),Colour(0xff192328));
        for(auto i:tracks){
            auto* t=layout.tracks[i];
            int y=layout.top[i],h=layout.baseHeight[i];
            if(y>=bottom)break;
            if(y+layout.totalHeight[i]<=y0)continue;
            if(!a.masterSelected&&a.selectedTracks.contains(t->itemID))
                f.flat(g,{0,y,w,h},f.blue.withAlpha(.065f));
            f.flat(g,{0,y+h-1,w,1},f.ink);
            f.flat(g,{0,y,w,1},f.text.withAlpha(.065f));
            if(g.clipRegionIntersects({0,y,w,h}))
                for(auto* c:t->getClips())paintClip(f,g,t,*c,i);
            if(a.automation&&!a.rowFolded(*t)){
                if(i==a.trackIndex&&!a.masterSelected&&a.autoParam&&a.autoParam->getTrack()==t)
                    a.paintAutomation(g,{a.autoParam,{0,float(y),float(w),float(h)},i,-1});
                auto lanes=a.automationLanes(i);
                for(int n=0;n<lanes.size();++n)
                    a.paintAutomation(g,{lanes[n],{0,float(y+h+n*78),float(w),78},i,n});
            }
            if(a.selectionIsRange&&a.selB>a.selA&&i>=a.rangeFirst&&i<=a.rangeLast){
                Rectangle<float> range(a.xAt(a.selA),float(y),a.xAt(a.selB)-a.xAt(a.selA),float(h));
                g.setColour(f.salmon.withAlpha(.22f));g.fillRect(range);
                g.setColour(f.salmon);g.drawRect(range,1.3f);
            }
        }
    };
    rows(layout.visible,start,limit);
    rows(layout.returns,a.returnDockTop(),a.masterTop());
    a.paintTakes(g);
    if(a.returnDockHeight()>0&&layout.returnHeight>a.returnDockHeight()){
        auto h=a.returnDockHeight(),thumb=jmax(8,h*h/layout.returnHeight);
        auto offset=(h-thumb)*a.returnScrollPosition()/(layout.returnHeight-h);
        f.flat(g,{w-5,a.returnDockTop()+offset,3,thumb},f.dull);
    }
    f.flat(g,{0,0,w,start},f.base);
    f.flat(g,{0,22,w,start-22},f.shadow);
    auto step=jmax(4.,scale.label);
    g.setFont(Font(11.5f,Font::bold));
    for(auto n=int64(std::floor(jmax(0.,first-56./a.pxBeat)/step));n*step<=last;++n){
        auto x=roundToInt(a.xAt(n*step));
        f.flat(g,{x,0,1,22},f.shadow);
        g.setColour(f.text);g.drawText(arrangementGuides::position(n*step),x+5,0,roundToInt(step*a.pxBeat)-6,22,Justification::centredLeft);
        for(int j=1;j<4;++j)f.flat(g,{roundToInt(a.xAt((n+j*.25)*step)),17,1,5},f.dull);
    }
    auto loop=f.tr().getLoopRange();
    int l=roundToInt(a.xAt(a.beats(loop.getStart()))),r=roundToInt(a.xAt(a.beats(loop.getEnd())));
    if(r>l){
        auto tint=f.tr().looping?f.salmon:f.line;
        f.flat(g,{l,24,r-l,9},tint.withAlpha(.52f));
        f.flat(g,{l,24,r-l,2},tint);
        f.flat(g,{l,23,3,11},tint);f.flat(g,{r-3,23,3,11},tint);
    }
    int cursor=a.lastTransportX>=0?a.lastTransportX:roundToInt(a.xAt(a.marker));
    if(a.lastTransportX>=0)f.flat(g,{roundToInt(a.xAt(a.marker)),start,1,limit-start},f.dull);
    f.flat(g,{cursor,21,1,limit-21},f.lime);
    Path flag;flag.addTriangle(float(cursor-5),13.f,float(cursor+6),13.f,float(cursor),22.f);
    g.setColour(f.lime);g.fillPath(flag);
    f.flat(g,{0,limit,w,a.timeRulerTop()-limit},f.shadow);
    f.txt(g,{0,limit,w,20},"Suelta archivos y dispositivos",f.dull,10.5f);
    int timeTop=a.timeRulerTop();
    f.flat(g,{0,timeTop,w,Main::timeRulerHeight},f.base);
    f.flat(g,{0,timeTop+Main::timeRulerHeight,w,Main::horizontalBarHeight},f.shadow);
    double tick=arrangementClock::timeStep(a.pxBeat);
    g.setColour(f.dull);g.setFont(10.5f);
    for(double b=std::floor(jmax(0.,first-86./a.pxBeat)/tick)*tick;b<=last;b+=tick){
        int x=roundToInt(a.xAt(b));
        g.drawVerticalLine(x,float(timeTop),float(timeTop+6));
        g.drawText(arrangementClock::format(a.seconds(b),true),x+4,timeTop,78,Main::timeRulerHeight,Justification::centredLeft);
    }
    if(a.automation){
        f.flat(g,{0,a.masterTop(),w,a.masterHeight},f.shadow);
        if(a.masterSelected&&a.autoParam&&(!a.autoParam->getTrack()||a.autoParam->getTrack()==a.edit->getMasterTrack()))
            a.paintAutomation(g,{a.autoParam,{0,float(a.masterTop()+3),float(w),float(a.masterHeight-6)},-1,-1});
    }
}
}
