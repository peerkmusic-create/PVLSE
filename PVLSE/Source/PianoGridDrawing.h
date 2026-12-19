#pragma once
namespace pianoGrid {
static String label(double beat,int numerator,double spacing){
    const int whole=int(std::floor(beat+1.e-9));
    const int bar=whole/numerator+1, inBar=whole%numerator+1;
    if(spacing>=numerator)return String(bar);
    String position=String(bar)+"."+String(inBar);
    if(spacing>=1.)return position;
    const double quarters=(beat-whole)*4.;
    const int subdivision=int(std::floor(quarters+1.e-9));
    position+="."+String(subdivision+1);
    if(spacing<.25){
        // Keep sub-sixteenth labels musical even on a deeply magnified fixed grid.
        const int denominator=roundToInt(4./spacing);
        const int remainder=roundToInt((quarters-subdivision)*.25/spacing);
        if(remainder>0)position+="+"+String(remainder)+"/"+String(denominator);
    }
    return position;
}
template<class Draw>
static void ticks(double start,double end,double step,Draw draw){
    if(!(step>0.)||!(end>=start))return;
    const auto first=static_cast<int64>(std::ceil(start/step-1.e-8));
    const auto last=static_cast<int64>(std::floor(end/step+1.e-8));
    for(auto i=first;i<=last;++i)draw(double(i)*step);
}
static void bands(Graphics& g,Piano& p,const te::MidiClip& clip,int top,int bottom,bool keys){
    const auto area=g.getClipBounds().getIntersection(Rectangle<int>(56,top,p.getWidth()-56,bottom-top));
    if(area.isEmpty())return;
    const auto& sig=p.app.edit->tempoSequence.getTimeSigAt(clip.getPosition().getStart());
    const int num=jlimit(1,32,int(clip.state.getProperty("pvMeter",int(sig.numerator))));
    const double unit=4./jlimit(1,32,int(clip.state.getProperty("pvUnit",int(sig.denominator))));
    const double origin=p.app.selected.size()>1?pianoLayers::activeOrigin(p,clip):0.;
    const double phase=double(clip.state["pvBarOrigin"])-origin;
    const double px=p.pixels();
    // Same 4:1 band changes as Arrangement, including magnified sub-beats.
    const auto scale=arrangementGuides::Scale(px*unit);
    double width=scale.band*unit;
    if(num!=4&&scale.band>=4.) {
        width=num*unit;
        while(width*px<80.)width*=4.;
    }
    const auto first=(int64)std::floor((p.viewStart+(area.getX()-57)/px-phase)/width);
    const auto last=(int64)std::floor((p.viewStart+(area.getRight()-55)/px-phase)/width);
    auto at=[&](int64 i){return roundToInt(56.+(i*width+phase-p.viewStart)*px);};
    for(auto i=first;i<=last;++i){
        int l=jmax(area.getX(),at(i)),r=jmin(area.getRight(),at(i+1));
        if(r<=l)continue;
        g.setColour(Colour(i%2?0xff49336f:0xff412e65));g.fillRect(l,area.getY(),r-l,area.getHeight());
        if(!keys)continue;
        g.setColour(Colour(i%2?0xff3e2b60:0xff372757));
        const auto h=p.noteHeight();
        for(int j=0;j<p.pitches.size();++j)if(MidiMessage::isMidiNoteBlack(p.pitches[p.pitches.size()-1-j])){
            const int y=top+roundToInt(j*h),end=top+roundToInt((j+1)*h);
            if(end>y)g.fillRect(l,y,r-l,end-y);
        }
    }
}
static void draw(Graphics& g,Piano& piano,const te::MidiClip& clip,bool ruler,bool background=false){
 const auto& skin=palette::dock(piano.app.flLayout);

    const double px=piano.pixels(),start=piano.viewStart;
    const auto dirty=g.getClipBounds();
    const double left=start+(jmax(56,dirty.getX()-(ruler?104:1))-56)/px;
    const double right=start+(jmin(piano.getWidth(),dirty.getRight()+1)-56)/px;
    const int sig=piano.app.edit->tempoSequence.getTimeSigAt(clip.getPosition().getStart()).numerator;
    const bool live=!piano.app.flLayout;
    const int numerator=jmax(1,live?int(clip.state.getProperty("pvMeter",int(sig))):int(sig));
    const double unit=live?4./jlimit(1,32,int(clip.state.getProperty("pvUnit",int(piano.app.edit->tempoSequence.getTimeSigAt(clip.getPosition().getStart()).denominator)))):1.;
    const double originShift=live?double(clip.state["pvBarOrigin"]):0.;
    const auto xAt=[&](double beat){return roundToInt(56.+(beat-start)*px);};
    const double origin=piano.app.selected.size()>1?pianoLayers::activeOrigin(piano,clip):0.;
    const double phase=originShift-origin;
    if(background){bands(g,piano,clip,51,piano.velocityTop(),true);return;}
    if(ruler){
        double spacing=numerator;
        if(spacing*px<56.){
            while(spacing*px<56.)spacing*=2.;
        }else if(px>=56.){
            spacing=1.;
            while(spacing*.5*px>=90.)spacing*=.5;
        }
        g.setColour(live?Colour(0xffddd7ef):skin.dim);g.setFont(live?11:10);
        ticks((left+origin-originShift)/unit,(right+origin-originShift)/unit,spacing,[&](double b){
            const int x=xAt(b*unit+originShift-origin);
            auto text=b<0?"-"+label(-b,numerator,spacing):label(b,numerator,spacing);
            if(live&&std::abs(b-std::round(b))<1.e-7&&b>=0)
                text=std::abs(std::remainder(b,double(numerator)))<1.e-7?String(int(b/numerator)+1):label(b,numerator,1.);
            g.drawText(text,x+2,live?22:29,100,16,Justification::centredLeft);
            g.drawVerticalLine(x,live?33.f:45.f,live?38.f:50.f);
        });
        if(live){
            auto r=piano.clipViewRange(clip);
            auto tint=clip.getTrack()?clip.getTrack()->getColour():palette::aqua;
            if(tint.isTransparent())tint=palette::aqua;
            g.setColour(tint.withAlpha(clip.isLooping()?1.f:.78f));
            int x=xAt(r.getStart()),end=xAt(r.getEnd()),sx=jmax(56,x),ex=jmin(piano.getWidth(),end);
            if(ex>sx)g.fillRect(sx,39,ex-sx,10);
            g.setColour(Colour(0xffddd6eb));Path t;
            if(x>=56)t.addTriangle(x,39,x,49,x+7,44);
            if(end<=piano.getWidth()&&end>=63)t.addTriangle(end,39,end,49,end-7,44);
            g.fillPath(t);return;
        }
        if(clip.isLooping()){
            const auto begin=clip.getLoopStartBeats().inBeats();
            const auto end=begin+clip.getLoopLengthBeats().inBeats();
            if(right<=begin||left>=end)return;
            g.setColour(skin.clipHighlight.withAlpha(.65f));
            const int x=jmax(56,xAt(jmax(left,begin))),y=jmin(piano.getWidth(),xAt(jmin(right,end)));
            if(y>x)g.fillRect(x,48,y-x,2);
        }
        return;
    }
    double fine=piano.app.noteGrid.quantum(px);
    while(fine*px<4.)fine*=2.;
    const float bottom=float(piano.velocityTop());
    auto lines=[&](double interval,Colour colour){
        g.setColour(colour);
        const auto offset=live?phase:originShift; ticks(left-offset,right-offset,interval,[&](double b){g.drawVerticalLine(xAt(b+offset),51.f,live?float(piano.velocityBottom()):bottom);});
    };
    if(live){
        const auto scale=arrangementGuides::Scale(px*unit);
        const double step=scale.line*unit;
        if(fine<step)lines(fine,Colour(0x381e1134));
        lines(step,Colour(0x761e1134));
        if(scale.band<4.||numerator==4)lines(scale.band*unit,Colour(0xc11e1134));
    }else lines(fine,skin.line);
    if(px>=12.)lines(unit,live?Colour(0xbe1e1134):skin.line.interpolatedWith(skin.dim,.4f));
    double bars=numerator*unit;while(bars*px<9.)bars*=2.;
    lines(bars,live?Colour(0xcf1e1134):skin.dim);
}
}
