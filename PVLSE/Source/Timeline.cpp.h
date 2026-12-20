namespace trackrecordui {
Rectangle<int> button(bool folded,int height)
{
    if (folded) return {182,4,36,16};
    if (height<58) return {125,1,39,15};
    return {86,31,34,23};
}
void paint(Graphics& g,Rectangle<int> r,bool armed,bool recording,bool frozen)
{
    const Colour red(0xffed545e);
    g.setColour(armed?red:palette::bg);g.fillRect(r);
    g.setColour(frozen?palette::dim:red);g.drawRect(r);
    g.setColour(armed?palette::bg:(frozen?palette::dim:red));
    auto dot=r.removeFromLeft(11).getCentre().toFloat();
    g.fillEllipse(dot.x-2.5f,dot.y-2.5f,5,5);
    g.setFont(Font(9,Font::bold));g.drawText("REC",r,Justification::centredLeft);
    if(armed&&recording){g.setColour(Colours::white);g.fillEllipse(dot.x-2,dot.y-2,4,4);}
}
}
#include "ClipEdges.cpp.h"
#include "ClipMove.cpp.h"
#include "StretchGesture.cpp.h"
#include "FLoops/PlaylistCanvas.h"
void Timeline::paint(Graphics& g){auto& a=app;auto layout=a.buildTrackLayout();ScopedValueSetter<const Main::TrackLayout*> frame(a.paintLayout,&layout);
 if(a.flLayout&&a.fl){flCanvas::paint(*a.fl,g,layout);paintMove(g);drawStretch(g);return;}
 g.fillAll(palette::lane);int cw=a.contentWidth(),limit=a.trackAreaBottom();const auto& all=layout.tracks;const auto& visible=layout.visible;
 auto paintRows=[&](const Array<int>& visible,int firstRow,int topEdge,int limit){
 if(topEdge>=limit||!g.clipRegionIntersects({0,topEdge,getWidth(),limit-topEdge}))return;
 const arrangementGuides::View guides(a.leftBeat,a.pxBeat);
 {
 Graphics::ScopedSaveState trackClip(g);
 g.reduceClipRegion(0,topEdge,cw,jmax(0,limit-topEdge));
 for(int row=firstRow;row<visible.size();row++){int i=visible[row],y=a.trackY(i),rh=a.trackBaseHeight(i);if(y>=limit)break;if(y+a.trackHeight(i)<=topEdge)continue;auto* t=all[i];if(!a.masterSelected&&a.selectedTracks.contains(t->itemID)){g.setColour(palette::selectedLane);g.fillRect(0,y,cw,rh);guides.paint(g,{0,y,cw,rh},false,true);}g.setColour(palette::line);g.drawHorizontalLine(y+rh-1,0,float(cw));for(auto* c:t->getClips()){auto r=a.clipRect(*c,i);if(r.getRight()<0||r.getX()>cw)continue;Graphics::ScopedSaveState clipBounds(g);if(!g.reduceClipRegion(r.getIntersection(Rectangle<float>(0.f,float(topEdge),float(cw),float(limit-topEdge))).getSmallestIntegerContainer()))continue;Colour colour=t->getColour();if(colour.isTransparent())colour=dynamic_cast<te::MidiClip*>(c)?palette::accent:palette::orange;g.setColour(colour.withAlpha(c->isMuted()?.18f:.82f));g.fillRect(r);g.setColour(palette::bg.withAlpha(.82f));g.fillRect(r.withTrimmedTop(23));guides.paint(g,r.withTrimmedTop(23).getIntersection(Rectangle<float>(0.f,float(topEdge),float(cw),float(limit-topEdge))).toNearestInt(),true);g.setColour(palette::bg);g.setFont(Font(12,Font::bold));g.drawText(c->getName(),r.reduced(6,2).withHeight(19),Justification::centredLeft,true);g.setColour(colour);if(auto* audio=dynamic_cast<te::WaveAudioClip*>(c)){auto area = r.getIntersection(Rectangle<float>(0.f,r.getY(),float(cw),r.getHeight())).toNearestInt().withTrimmedTop(26).withTrimmedBottom(3);
 area = area.getIntersection({0,area.getY(),cw,area.getHeight()});
 if(g.clipRegionIntersects(area))clipwave::draw(g,*audio,a.thumbnail(*audio),area,
    [&](int x){return a.seconds(a.beatAt(float(x)));},
    [&](double time){return a.xAt(a.beats(TP(time)));});
 const float top=clipedges::fadeTop(r),bottom=r.getBottom()-3;
 for (bool outgoing : {false,true}) {
     const float handle=clipwave::drawFade(g,*audio,outgoing,top,bottom,
         [&](double time){return a.xAt(a.beats(TP(time)));});
     g.setColour(palette::text);
     if(r.getWidth()>=30)g.fillRect(Rectangle<float>(clipedges::fadeHandle(r,handle,outgoing)-3,top-3,6,6));
 }}if(auto* midi=dynamic_cast<te::MidiClip*>(c))clipedges::paintNotes(a,g,*midi,r);g.setColour(a.selected.contains(c)?palette::text:colour.withAlpha(.45f));g.drawRect(r,a.selected.contains(c)?2.f:1.f);}
 if(a.automation&&!a.rowFolded(*t)){if(i==a.trackIndex&&!a.masterSelected&&a.autoParam&&a.autoParam->getTrack()==t)a.paintAutomation(g,{a.autoParam,{0,float(y),float(cw),float(rh)},i,-1});auto lanes=a.automationLanes(i);for(int n=0;n<lanes.size();++n)a.paintAutomation(g,{lanes[n],{0,float(y+rh+n*78),float(cw),78},i,n});}}

 if(a.selectionIsRange&&a.selB>a.selA){for(int row=a.rangeFirst;row<=a.rangeLast&&row<all.size();++row){if(row<0||!visible.contains(row))continue;Rectangle<float> selection(a.xAt(a.selA),float(a.trackY(row)),a.xAt(a.selB)-a.xAt(a.selA),float(a.trackBaseHeight(row)));g.setColour(palette::selection.withAlpha(.74f));g.fillRect(selection);g.setColour(palette::blue);g.drawRect(selection,1.5f);}}
 // Draw boundaries after selection and automation. Measure each end independently.
 for(int row=firstRow;row<visible.size();++row){
    const int ti=visible[row],y=a.trackY(ti),h=a.trackBaseHeight(ti);
    if(y>=limit)break;
    if(y+h<=topEdge||!g.clipRegionIntersects({0,y,cw,h}))continue;
    for(auto* clip:all[ti]->getClips()){
        auto pos=clip->getPosition();
        for(auto point:{pos.getStart(),pos.getEnd()}){
            float edge=a.xAt(a.beats(point));
            if(edge < -1 || edge>cw+1)continue;
            int x=roundToInt(edge);
            g.setColour(Colour(0xff090a0d));g.fillRect(x-1,y+2,2,h-5);
            g.setColour(palette::text.withAlpha(.76f));g.fillRect(x,y+2,1,jmin(19,h-5));
        }
    }
 }
 }
 for(int row=firstRow;row<visible.size();++row){
 int i=visible[row],y=a.trackY(i),rh=a.trackBaseHeight(i);if(y>=limit)break;
 {Graphics::ScopedSaveState clip(g);if(g.reduceClipRegion(cw,jmax(topEdge,y),a.headerWidth,jmax(0,jmin(y+rh,limit)-jmax(topEdge,y))))paintChannelControls(g,i,y,rh);}
 if(a.automation&&!a.rowFolded(*all[i])){auto lanes=a.automationLanes(i);for(int n=0;n<lanes.size();++n){int top=y+rh+n*78;
  Graphics::ScopedSaveState clip(g);g.reduceClipRegion(cw,jmax(topEdge,top),a.headerWidth,jmax(0,jmin(top+78,limit)-jmax(topEdge,top)));
  g.setColour(palette::bg);g.fillRect(cw,top,a.headerWidth,77);g.setColour(palette::orange);g.setFont(11);
  g.drawText(lanes[n]->getParameterName(),cw+10,top+6,a.headerWidth-22,22,Justification::centredLeft);
  g.setColour(palette::dim);g.drawText(lanes[n]->valueToString(lanes[n]->getCurrentValue()),cw+10,top+29,a.headerWidth-22,20,Justification::centredLeft);
  g.drawText("AUTOMATIZACION",cw+10,top+53,a.headerWidth-22,16,Justification::centredLeft);
 }}
 }

 };
 {Graphics::ScopedSaveState clip(g);g.reduceClipRegion(0,0,cw,limit);g.setColour(palette::panel);g.fillRect(0,0,cw,35);
 const arrangementGuides::View guides(a.leftBeat,a.pxBeat);
 guides.paint(g,{0,Main::barRulerHeight,cw,limit-Main::barRulerHeight},false);
 // Preserve visible editing subdivisions, including triplets, independently of the phrase guides.
 double step=a.arrangementGrid.quantum(a.pxBeat);
 while(step*a.pxBeat<8) step*=2;
 g.setColour(Colour(0x4426173f));
 for(double beat=std::ceil(a.leftBeat/step)*step;beat<=a.beatAt(float(cw));beat+=step){
     const double lines=beat/guides.scale.line;
     if(std::abs(lines-std::round(lines))>1.e-6)
         g.drawVerticalLine(roundToInt(a.xAt(beat)),float(Main::barRulerHeight),float(limit));
 }
 const auto labelStep=guides.scale.label;
 const auto minor=jmin(guides.scale.line,labelStep);
 for(auto n=(int64)std::ceil(a.leftBeat/minor);n*minor<=a.beatAt(float(cw));++n){
     const double beat=n*minor;
     const bool major=std::fmod(beat,labelStep)==0;
     const bool bar=std::fmod(beat,4.)==0;
     g.setColour(major?palette::text:palette::dim.withAlpha(bar?.8f:.48f));
     g.drawVerticalLine(roundToInt(a.xAt(beat)),major?6.f:bar?15.f:19.f,23.f);
 }
 g.setColour(palette::dim);g.setFont(12);
 for(double beat=std::floor(a.leftBeat/labelStep)*labelStep;beat<=a.beatAt(float(cw));beat+=labelStep){
     const int x=roundToInt(a.xAt(beat));
     g.drawText(arrangementGuides::position(beat),x+4,1,jmax(32,roundToInt(labelStep*a.pxBeat)-6),21,Justification::centredLeft);
 }
 auto loop=a.edit->getTransport().getLoopRange();g.setColour(a.edit->getTransport().looping?palette::accent:palette::dim);float lx=a.xAt(a.beats(loop.getStart())),rx=a.xAt(a.beats(loop.getEnd()));g.fillRect(Rectangle<float>(lx,25,rx-lx,5));g.fillRect(Rectangle<float>(lx,23,3,10));g.fillRect(Rectangle<float>(rx-3,23,3,10));
 }
 g.setColour(palette::panel);g.fillRect(cw,0,a.headerWidth,limit);g.setColour(palette::dim);g.setFont(12);g.drawText(juce::String::fromUTF8("CANALES"),cw+10,1,a.headerWidth-20,34,Justification::centredLeft);g.drawText("PICO",cw+a.headerWidth-120,1,86,34,Justification::centredRight);
 paintRows(visible,a.trackScroll,Main::barRulerHeight,limit);
 a.paintTakes(g);
 paintMove(g);drawStretch(g);
 { Graphics::ScopedSaveState cursorClip(g);g.reduceClipRegion(0,0,cw,limit); g.setColour(palette::dim);g.drawVerticalLine(int(a.xAt(a.marker)),35.f,float(limit));if(a.lastTransportX>=0){g.setColour(palette::text);g.drawVerticalLine(a.lastTransportX,0.f,float(limit));} }
 if(a.showReturns && a.returnDockHeight()>0){
     const int top=a.returnDockTop(),height=a.returnDockHeight();
     g.setColour(palette::bg);g.fillRect(0,top,getWidth(),height);
     arrangementGuides::View(a.leftBeat,a.pxBeat).paint(g,{0,top,cw,height},false);
     paintRows(layout.returns,0,top,a.masterTop());
     if(layout.returnHeight>height){
         const int thumb=jmax(8,height*height/layout.returnHeight);
         const int offset=(height-thumb)*a.returnScrollPosition()/(layout.returnHeight-height);
         g.setColour(palette::dim);g.fillRect(getWidth()-5,top+offset,3,thumb);
     }
 }
 g.setColour(palette::bg);g.fillRect(0,limit,getWidth(),Main::dropHeight);
 g.setColour(palette::line);g.drawHorizontalLine(limit,0,float(getWidth()));
 g.setColour(palette::dim);g.setFont(12);
 g.drawText("Suelta archivos y dispositivos",0,limit,cw,Main::dropHeight,Justification::centred);
 

 paintTimeRuler(g);
 limit=a.masterTop();
 g.setColour(palette::panel);g.fillRect(0,limit,getWidth(),a.masterHeight);g.setColour(palette::line);g.drawHorizontalLine(limit,0,float(getWidth()));g.setColour(palette::dim);g.setFont(12);g.setColour(a.masterSelected?palette::line:palette::panel);g.fillRect(cw,limit,a.headerWidth,a.masterHeight);g.setColour(palette::main);g.fillRect(cw,limit,a.nameWidth,a.masterHeight-1);g.setColour(palette::ink);g.setFont(Font(14,Font::bold));g.drawText("Main",cw+12,limit+4,a.nameWidth-14,24,Justification::centredLeft);g.setColour(palette::text);g.setFont(12);const int controls=a.channelControlsLeft();auto masterGain=a.edit->getMasterVolumePlugin();channelui::fader(g,{controls+9,limit+28,57,22},float(mixfader::position(masterGain->getVolumeDb())),palette::accent);g.setColour(palette::text);g.setFont(10);g.drawText(channelui::dbLabel(masterGain->getVolumeDb()),controls+69,limit+28,51,22,Justification::centredLeft);a.masterMeter.paintReadout(g,{controls+a.controlsWidth-120,limit+3,86,22},isMouseOver()&&Rectangle<int>(controls+a.controlsWidth-30,limit,30,a.masterHeight).contains(getMouseXYRelative()));channelui::knob(g,{float(controls+126),float(limit+41)},10,(a.edit->getMasterVolumePlugin()->getPan()+1)/2,palette::accent);g.drawText("PAN "+String(a.edit->getMasterVolumePlugin()->getPan(),2),controls+143,limit+30,83,22,Justification::centredLeft);g.setColour(palette::accent);g.drawText(juce::String::fromUTF8("EFECTOS  ·  ")+String(a.edit->getMasterPluginList().size())+"  >",controls+8,limit+4,a.controlsWidth-130,19,Justification::centredLeft);a.masterMeter.paint(g,{getWidth()-26,limit+7,9,a.masterHeight-14});if(a.automation&&a.masterSelected&&a.autoParam&&(!a.autoParam->getTrack()||a.autoParam->getTrack()==a.edit->getMasterTrack()))a.paintAutomation(g,{a.autoParam,{0,float(limit+3),float(cw),float(a.masterHeight-6)},-1,-1});
}
void Timeline::paintTimeRuler(Graphics& g)
{
    auto& a=app;
    const int y=a.timeRulerTop(), w=a.contentWidth(), h=Main::timeRulerHeight;
    if (!g.clipRegionIntersects({0,y,getWidth(),h+Main::horizontalBarHeight})) return;
    g.setColour(palette::panel);
    g.fillRect(0,y,getWidth(),h+Main::horizontalBarHeight);
    g.setColour(palette::line);
    g.drawHorizontalLine(y,0,float(getWidth()));
    g.setFont(12);
    {
        Graphics::ScopedSaveState scope(g);
        g.reduceClipRegion(0,y,w,h);
        const double step=arrangementClock::timeStep(a.pxBeat);
        for (double beat=std::floor(a.leftBeat/step)*step;beat<=a.beatAt(float(w));beat+=step) {
            const int x=roundToInt(a.xAt(beat));
            g.setColour(palette::dim);
            g.drawVerticalLine(x,float(y+1),float(y+7));
            g.setColour(palette::text);
            g.drawText(arrangementClock::format(a.seconds(beat),true),x+4,y+3,78,h-4,Justification::centredLeft);
        }
        const int cursor=a.lastTransportX>=0?a.lastTransportX:roundToInt(a.xAt(a.marker));
        g.setColour(palette::accent);
        g.drawVerticalLine(cursor,float(y+1),float(y+8));
    }
    g.setColour(palette::dim);
    g.drawText("TIEMPO",w+10,y,58,h,Justification::centredLeft);
    g.setColour(palette::text);
    g.setFont(Font(14,Font::bold));
    g.drawText(arrangementClock::format(a.edit->getTransport().getPosition().inSeconds(),false),
               w+70,y,a.headerWidth-80,h,Justification::centredLeft);
}
void Timeline::mouseDown(const MouseEvent& e){auto& a=app;grabKeyboardFocus();down=e.position;freshLane=sliceDrag=stretchDrag=false;stretchMark=-1;stretchPoint=-1;movePreview.clear();pendingClipToggle={};collapseClipSelection=false;edge=0;fadeDrag=0;fadeClip=nullptr;rangeDrag=false;headerDrag=-1;controlDrag=0;dragCopy=false;loopDrag=0;dragging.clear();sourceTracks.clear();a.focus=Main::arrangement;a.loopFocused=false;a.transaction();automationDrag=nullptr;automationPoint=-1;automationCurve=automationRange=false;
 resizeTrack=-1;navigationDrag=0;sendTarget=nullptr;resizeHeights.clear();
 if(a.flLayout&&a.fl->beginGesture(e))return;
 if(a.onDropArea(e.y)){
     // Return creation is in the send strip beside Main.
     return;
 }
 if(e.x>=a.contentWidth() && !e.mods.isPopupMenu()){
     int i=a.trackAtY(e.y);
     if(i>=0){
         int x=e.x-a.channelControlsLeft(),y=e.y-a.trackY(i);
         auto* t=a.tracksList()[i];
         if(e.x>=a.contentWidth()+5 && e.x<a.contentWidth()+28 && y>=2 && y<22){a.foldRows(i,e.mods.isAltDown());return;}
         if(trackrecordui::button(a.rowFolded(*t),a.trackBaseHeight(i)).contains(x,y)){a.selectHeader(i,e.mods);a.arm();repaint();return;}
         if(a.rowFolded(*t)){
             a.selectHeader(i,e.mods);
             if(x>=128&&x<154)t->setMute(!t->isMuted(false));
             else if(x>=155&&x<181)t->setSolo(!t->isSolo(false));
             
             else if(t->state.hasProperty("pvlseReturn")){a.detailMidi=false;a.reopenDetail();a.refreshChain();a.resized();}
             repaint();return;
         }
         if(!t->state.hasProperty("pvlseReturn")&&a.showSends&&a.trackBaseHeight(i)>=101&&y>=80&&y<102){
             const auto rows=a.returnRows();
             if(x>=202 && x<226 && rows.size()>3){a.sendPage=(jlimit(0,(rows.size()-1)/3,a.sendPage)+1)%((rows.size()+2)/3);repaint();return;}
             int bus=sendHit(i,x,y);
             if(bus>=0){a.selectHeader(i,e.mods);for(int ri:rows){auto* target=a.tracksList()[ri];if(int(target->state["pvlseReturn"])!=bus)continue;
                 sendTarget=target;controlDrag=4;auto* send=t->getAuxSendPlugin(bus);controlStart=te::decibelsToVolumeFaderPosition(send?send->getGainDb():-100.f);break;}return;}
         }
     }
 }
 if(a.onTimeStrip(e.y)){
     if(e.x<a.contentWidth() && e.y<a.timeRulerTop()+Main::timeRulerHeight && !e.mods.isPopupMenu()){
         a.marker=a.selectionBeat(e.position.x,e.mods.isAltDown());
         a.edit->getTransport().setPosition(TP(a.seconds(a.marker)));repaint();
     }
     return;
 }
 if(!e.mods.isPopupMenu()&&e.x>=a.contentWidth()&&(resizeTrack=resizeHit(e.y))>=0){
  resizeStart=a.trackBaseHeight(resizeTrack);if(e.mods.isAltDown())for(int i:a.visibleTracks())resizeHeights.add({i,a.trackBaseHeight(i)});else resizeHeights.add({resizeTrack,resizeStart});return;
 }
 if(!e.mods.isPopupMenu()&&e.x<a.contentWidth()&&((e.mods.isCtrlDown()&&e.mods.isAltDown())||e.y<22)){
  navigationDrag=e.mods.isCtrlDown()?2:1;navLeft=a.leftBeat;navScale=a.pxBeat;navVertical=a.verticalPosition();a.followPaused=true;return;
 }
 if(a.takeMouseDown(e))return;
 if(auto area=a.automationAt(e.position);area.parameter){
  if(e.x>=a.contentWidth()&&area.lane>=0){a.autoParam=area.parameter;PopupMenu menu;menu.addItem(1,"Ocultar este carril");menu.addItem(2,"Carriles y automatizacion...");int choice=pvlseui::showMenu(menu);if(choice==1)a.removeAutomationLane(area.track,area.lane);if(choice==2)a.automationMenu(area.track);return;}
  if(e.x<a.contentWidth()){a.autoParam=area.parameter;a.autoPoint=-1;a.focus=Main::envelopes;automationBounds=area.bounds;automationDrag=area.parameter;auto& curve=automationDrag->getCurve();float best=9;for(int n=0;n<curve.getNumPoints();++n){float distance=Point<float>(a.xAt(a.beats(curve.getPointTime(n))),automationY(*automationDrag,area.bounds,curve.getPointValue(n))).getDistanceFrom(e.position);if(distance<best){best=distance;automationPoint=n;}}
   double beat=a.selectionBeat(e.position.x,e.mods.isAltDown());a.marker=beat;a.autoPoint=automationPoint;
   if(e.mods.isPopupMenu()){PopupMenu menu;menu.addItem(1,"Eliminar punto",automationPoint>=0);menu.addItem(2,"Copiar tramo   Ctrl+C",a.selB>a.selA);menu.addItem(3,"Pegar automatizacion   Ctrl+V",a.automationClipboard.isValid());menu.addItem(4,"Eliminar tramo   Supr",a.selB>a.selA);menu.addItem(5,"Duplicar tramo   Ctrl+D",a.selB>a.selA);menu.addItem(6,"Carriles y automatizacion...");int result=pvlseui::showMenu(menu);if(result==1){curve.removePoint(automationPoint);a.autoPoint=-1;}if(result==2)a.automationEdit(1);if(result==3)a.automationEdit(3);if(result==4)a.automationEdit(5);if(result==5)a.automationEdit(4);if(result==6)a.automationMenu(area.track);automationDrag=nullptr;repaint();return;}
   if(e.mods.isShiftDown()){automationRange=true;automationStart=beat;a.selA=a.selB=beat;return;}
   if(e.mods.isAltDown()&&automationPoint<0){automationPoint=curve.indexBefore(TP(a.seconds(beat)));if(automationPoint>=0&&automationPoint+1<curve.getNumPoints()){automationCurve=true;originalCurve=curve.getPointCurve(automationPoint);return;}}
   if(e.getNumberOfClicks()>1){automationDrag=nullptr;return;}a.selA=a.selB=beat;if(automationPoint<0){float level=jlimit(0.f,1.f,(area.bounds.getBottom()-8-e.position.y)/(area.bounds.getHeight()-16));automationPoint=curve.addPoint(TP(a.seconds(beat)),automationDrag->valueRange.convertFrom0to1(level),0);}a.autoPoint=automationPoint;repaint();return;
  }
 }
 if(e.y>=a.masterTop()){if(e.x>=a.contentWidth()){if(e.x>=getWidth()-30){a.masterMeter.reset();repaint();return;}int y=e.y-a.masterTop(),x=e.x-a.channelControlsLeft();if(!a.masterSelected)a.selectMaster(y<28||y>=53);if(e.mods.isPopupMenu()){a.trackMenu(-1);return;}if(x<0){return;}if(y>=28&&y<53){controlDrag=x<116?1:2;controlStart=controlDrag==1?a.channelVolume()->getVolumeDb():a.channelVolume()->getPan();}else if(y>=53)a.openInstrument();}else if(e.mods.isPopupMenu())a.clipMenu();return;}int index=a.trackAtY(e.y);if(e.x>=a.contentWidth()){if(index<0){if(e.mods.isPopupMenu()){PopupMenu menu;menu.addItem(1,"Nueva pista de audio");menu.addItem(2,"Nueva pista MIDI");menu.addItem(3,"Nuevo retorno");auto choice=pvlseui::showMenu(menu);if(choice==1)a.addTrack(false);if(choice==2)a.addTrack(true);if(choice==3)a.createReturn();}return;}if(e.mods.isPopupMenu() && bool(a.tracksList()[index]->state["pvlseGroupBus"])){a.trackMenu(index);return;}a.selectHeader(index,e.mods);if(e.x>=a.contentWidth()+a.headerWidth-30){auto found=a.meters.find(a.track()->itemID.toString());if(found!=a.meters.end())found->second->reset();return;}int y=e.y-a.trackY(index),x=e.x-a.channelControlsLeft();if(e.mods.isPopupMenu()){a.trackMenu(index);return;}if(x<0){if(x+a.nameWidth>=28&&x+a.nameWidth<46&&y<28&&bool(a.track()->state["pvlseGroupBus"])){a.track()->state.setProperty("pvlseCollapsed",!bool(a.track()->state["pvlseCollapsed"]),&a.edit->getUndoManager());repaint();}else headerDrag=index;return;}
 if(a.trackBaseHeight(index)<80&&y>=17&&y<31&&x<223){
     controlDrag=x<121?1:2;controlStart=controlDrag==1?a.channelVolume()->getVolumeDb():a.channelVolume()->getPan();
 }else if(y<28){if(x>=28&&x<46&&bool(a.track()->state["pvlseGroupBus"])){a.track()->state.setProperty("pvlseCollapsed",!bool(a.track()->state["pvlseCollapsed"]),&a.edit->getUndoManager());repaint();}else headerDrag=index;}else if(y>=31&&y<55){if(x<45){bool on=!a.track()->isMuted(false);for(auto* t:a.selectedTrackObjects())t->setMute(on);}else if(x<83){bool on=!a.track()->isSolo(false);for(auto* t:a.selectedTrackObjects())t->setSolo(on);}else if(x>=122)switch(headerRouteAt(x,y)){
 case HeaderRoute::input:a.chooseInput();break;
 case HeaderRoute::output:a.channelOutputMenu();break;
 case HeaderRoute::sends:a.sendMenu();break;
 case HeaderRoute::none:break;
 }}else if(y>=55&&y<80){controlDrag=x<115?1:2;controlStart=controlDrag==1?a.channelVolume()->getVolumeDb():a.channelVolume()->getPan();}
 else if(y>=80&&y<103)a.openInstrument();
 else if(y>=104){int bus=sendHit(index,x,y);if(bus>=0)for(auto* ret:a.tracksList())if(ret->state.hasProperty("pvlseReturn")&&int(ret->state["pvlseReturn"])==bus){sendTarget=ret;controlDrag=3;auto* send=a.track()->getAuxSendPlugin(bus);controlStart=send?channelui::percent(send->getGainDb()):0;break;}}repaint();return;}double beat=a.selectionBeat(e.position.x,e.mods.isAltDown());if(e.y<36){auto loop=a.edit->getTransport().getLoopRange();loopA=a.beats(loop.getStart());loopB=a.beats(loop.getEnd());if(e.y>=22&&e.x>=a.xAt(loopA)-6&&e.x<=a.xAt(loopB)+6){a.loopFocused=true;if(!loop.isEmpty()&&!e.mods.isPopupMenu()){a.marker=loopA;repaint();}loopDrag=std::abs(e.x-a.xAt(loopA))<8?1:std::abs(e.x-a.xAt(loopB))<8?2:3;return;}if(e.mods.isPopupMenu()){a.gridMenu(false);return;}a.marker=beat;a.edit->getTransport().setPosition(TP(a.seconds(beat)));return;}if(index>=0)a.selectTrack(index);a.focus=Main::arrangement;auto hit=clipedges::hit(a,e.position);if(auto* c=hit.clip){
 bool wantsStretch=hit.side&&e.mods.isShiftDown()&&dynamic_cast<te::WaveAudioClip*>(c);
 if(!wantsStretch&&!e.mods.isPopupMenu()&&a.selectionIsRange&&a.selB>a.selA&&a.rangeFirst==index&&a.rangeLast==index&&a.selected.size()==1&&a.selected.contains(c)&&a.beatAt(e.position.x)>=a.selA&&a.beatAt(e.position.x)<a.selB&&e.y<a.trackY(index)+26){
    sliceStart=jmax(a.seconds(a.selA),c->getPosition().getStart().inSeconds());
    sliceEnd=jmin(a.seconds(a.selB),c->getPosition().getEnd().inSeconds());
    if(sliceEnd>sliceStart&&(sliceStart>c->getPosition().getStart().inSeconds()||sliceEnd<c->getPosition().getEnd().inSeconds())){
     sliceDrag=true;origStart=sliceStart;origEnd=sliceEnd;origBeat=a.beats(TP(origStart));originalTrack=index;
     grabBeatOffset=origBeat-a.beatAt(e.position.x);dragging.add(c);sourceTracks.add(index);return;
    }
 }
 if(!e.mods.isPopupMenu()&&!wantsStretch){a.marker=a.beats(c->getPosition().getStart());a.edit->getTransport().setPosition(c->getPosition().getStart());a.followPaused=false;}bool multi=!wantsStretch&&(e.mods.isCtrlDown()||e.mods.isShiftDown());if(!a.selected.contains(c))a.selectClip(c,multi);else if(!e.mods.isPopupMenu()&&(e.mods.isCtrlDown()||(!multi&&a.selected.size()>1))){pendingClipToggle=c->itemID;collapseClipSelection=!multi;}if(e.mods.isPopupMenu()){a.marker=beat;a.clipMenu();return;}auto r=a.clipRect(*c,index);edge=hit.side;
 if(wantsStretch){
    stretchDrag=true;pendingClipToggle={};a.selectionIsRange=false;
    origStart=c->getPosition().getStart().inSeconds();origEnd=c->getPosition().getEnd().inSeconds();
    originalTrack=index;grabBeatOffset=a.beats(TP(edge==1?origEnd:origStart))-a.beatAt(e.position.x);
    dragging.add(c);sourceTracks.add(index);return;
 }
 if(edge==0){
     if(auto* audio=dynamic_cast<te::WaveAudioClip*>(c);audio&&r.getWidth()>=30&&std::abs(e.position.y-clipedges::fadeTop(r))<6){
         for(int side=0;side<2;++side){
             auto time=side?audio->getPosition().getEnd()-audio->getFadeOut():audio->getPosition().getStart()+audio->getFadeIn();
             auto sourceBeat=a.beats(time);
             if(std::abs(e.position.x-clipedges::fadeHandle(r,a.xAt(sourceBeat),side!=0))<5){
                 fadeDrag=side+1;fadeClip=c;grabBeatOffset=sourceBeat-a.beatAt(e.position.x);return;
             }
         }
     }
 }
 if(edge==0&&e.y>r.getY()+23){a.selectionIsRange=true;a.selA=a.selB=origBeat=beat;rangeTrack=index;a.rangeFirst=a.rangeLast=jmax(0,index);rangeDrag=true;return;}a.selectionIsRange=false;origStart=c->getPosition().getStart().inSeconds();origEnd=c->getPosition().getEnd().inSeconds();origBeat=a.beats(c->getPosition().getStart());originalTrack=index;grabBeatOffset=(edge==1?a.beats(TP(origEnd)):origBeat)-a.beatAt(e.position.x);dragging=a.selected;dragging.removeFirstMatchingValue(c);dragging.insert(0,c);for(auto clip:dragging)sourceTracks.add(a.tracksList().indexOf(dynamic_cast<te::AudioTrack*>(clip->getTrack())));}else{if(e.mods.isPopupMenu()){a.marker=beat;a.clipMenu();return;}a.selectClip(nullptr);a.selectionIsRange=true;a.marker=beat;a.selA=a.selB=origBeat=beat;rangeTrack=index;a.rangeFirst=a.rangeLast=jmax(0,index);rangeDrag=true;}}
void Timeline::mouseDrag(const MouseEvent& e){auto& a=app;
 if(a.flLayout&&a.fl->flGesture){a.fl->paintPattern(e);return;}
 if(resizeTrack>=0){for(auto item:resizeHeights)a.setTrackBaseHeight(item.first,item.second+e.y-int(down.y));repaint();return;}
 if(navigationDrag){if(navigationDrag==1){double anchor=navLeft+down.x/navScale;a.pxBeat=jlimit(1.,Main::arrangementMaxZoom,navScale*std::pow(2.,(e.y-down.y)/100.));a.leftBeat=jmax(0.,anchor-e.x/a.pxBeat);}else{a.leftBeat=jmax(0.,navLeft-(e.x-down.x)/navScale);a.scrollVertical(navVertical-(e.y-down.y));}a.navigator.repaint();repaint();return;}
if(a.takeMouseDrag(e))return;if((!dragging.isEmpty()||fadeClip)&&!a.clipsEditable())return;if(automationDrag){auto& curve=automationDrag->getCurve();double beat=a.selectionBeat(e.position.x,e.mods.isAltDown());if(automationRange){a.selA=jmin(automationStart,beat);a.selB=jmax(automationStart,beat);}else if(automationCurve&&automationPoint>=0){curve.setCurveValue(automationPoint,jlimit(-1.f,1.f,originalCurve+(down.y-e.position.y)/100.f));}else if(automationPoint>=0){float level=jlimit(0.f,1.f,(automationBounds.getBottom()-8-e.position.y)/(automationBounds.getHeight()-16));double time=a.seconds(beat),minimum=automationPoint>0?curve.getPointTime(automationPoint-1).inSeconds()+.000001:0,maximum=automationPoint+1<curve.getNumPoints()?curve.getPointTime(automationPoint+1).inSeconds()-.000001:1.e9;time=jmax(minimum,jmin(maximum,time));automationPoint=curve.movePoint(automationPoint,TP(time),automationDrag->valueRange.convertFrom0to1(level),false);a.autoPoint=automationPoint;}repaint();return;}if(fadeDrag){
    if(auto* clip=dynamic_cast<te::WaveAudioClip*>(fadeClip.get())){
        const auto bounds=clip->getPosition();
        const double time=a.seconds(jmax(0.,a.beatAt(e.position.x)+grabBeatOffset));
        clip->setAutoCrossfade(false);
        const bool incoming=fadeDrag==1;
        const double opposite=(incoming?clip->getFadeOut():clip->getFadeIn()).inSeconds();
        const double limit=jmax(0.,bounds.getLength().inSeconds()-opposite);
        const double requested=incoming?time-bounds.getStart().inSeconds():bounds.getEnd().inSeconds()-time;
        const auto length=TD(jlimit(0.,limit,requested));
        if(incoming)clip->setFadeIn(length);else clip->setFadeOut(length);
        a.clipEditor.refresh(clip);
        repaint();
    }
    return;
}if(controlDrag){float delta=float(down.y-e.y);if(controlDrag==4&&sendTarget&&a.track()){
 float pos=jlimit(0.f,te::decibelsToVolumeFaderPosition(0.f),controlStart+delta*(e.mods.isShiftDown()?.0008f:.006f));
 float db=pos<=0?-100.f:te::volumeFaderPositionToDB(pos);auto* send=a.track()->getAuxSendPlugin(int(sendTarget->state["pvlseReturn"]));
 if(send)send->setGainDb(db);else if(pos>0)a.setSend(a.track(),sendTarget.get(),db,false);
 }else if(controlDrag==3&&sendTarget&&a.track()){
 float value=jlimit(0.f,100.f,controlStart+delta*(e.mods.isShiftDown()?.1f:.5f));auto* send=a.track()->getAuxSendPlugin(int(sendTarget->state["pvlseReturn"]));
 if(send)send->setGainDb(channelui::decibels(value));else a.setSend(a.track(),sendTarget.get(),channelui::decibels(value),false);
 }else if(controlDrag==1){
 float dx=float(e.x)-down.x;
 float movement=std::abs(dx)>=std::abs(delta)?dx:delta;
 float position=float(mixfader::position(controlStart))+movement/(e.mods.isShiftDown()?900.f:90.f);
 a.channelVolume()->setVolumeDb(float(mixfader::db(jlimit(0.f,1.f,position))));
 }else a.channelVolume()->setPan(jlimit(-1.f,1.f,controlStart+float(e.x-down.x)*(e.mods.isShiftDown()?.001f:.01f)));a.syncing=true;a.volume.setValue(a.channelVolume()->getVolumeDb(),dontSendNotification);a.pan.setValue(a.channelVolume()->getPan(),dontSendNotification);a.syncing=false;repaint();return;}if(loopDrag){double delta=(e.x-down.x)/a.pxBeat,start=loopA,end=loopB,min=a.arrangementGrid.quantum(a.pxBeat);if(loopDrag==1)start=jlimit(0.,end-min,a.arrangementGrid.quantize(loopA+delta,a.pxBeat,e.mods.isAltDown()));else if(loopDrag==2)end=jmax(start+min,a.arrangementGrid.quantize(loopB+delta,a.pxBeat,e.mods.isAltDown()));else{start=jmax(0.,a.arrangementGrid.quantize(loopA+delta,a.pxBeat,e.mods.isAltDown()));end=start+loopB-loopA;}a.edit->getTransport().setLoopRange({TP(a.seconds(start)),TP(a.seconds(end))});a.marker=start;repaint();return;}if(headerDrag>=0)return;if(rangeDrag){double priorA=a.selA,priorB=a.selB;int priorFirst=a.rangeFirst,priorLast=a.rangeLast;double beat=a.selectionBeat(e.position.x,e.mods.isAltDown());a.selA=jmin(beat,origBeat);a.selB=jmax(beat,origBeat);int last=a.trackAtY(e.y);if(last<0)last=e.y<36?0:a.tracksList().size()-1;a.rangeFirst=jmax(0,jmin(rangeTrack,last));a.rangeLast=jmin(a.tracksList().size()-1,jmax(rangeTrack,last));
 if(priorA!=a.selA||priorB!=a.selB||priorFirst!=a.rangeFirst||priorLast!=a.rangeLast){
  int l=jmax(0,int(a.xAt(jmin(priorA,a.selA)))-4),r=jmin(a.contentWidth(),int(a.xAt(jmax(priorB,a.selB)))+5);
  repaint(l,0,jmax(0,r-l),a.trackAreaBottom());
 }
 return;}if(dragging.isEmpty()||e.getDistanceFromDragStart()<3)return;if(edge==0){previewMove(e);repaint();return;}
 if(stretchDrag){previewStretch(e);return;}
 auto clip=dragging[0];{
 double endPoint=a.arrangementGrid.quantize(a.beatAt(e.position.x)+grabBeatOffset,a.pxBeat,e.mods.isAltDown());
 if(edge==1){
     // Tracktion's preserveSync flag keeps the source offset and loop phase fixed.
     clip->setEnd(TP(a.seconds(jmax(origBeat+GridSettings::minimum,endPoint))),true);
 }else clip->setStart(TP(jlimit(0.,origEnd-.000001,a.seconds(jmax(0.,endPoint)))),true,false);
 }if(e.x>a.contentWidth()-10)a.leftBeat+=.2;else if(e.x<8)a.leftBeat=jmax(0.,a.leftBeat-.2);repaint();}
void Timeline::mouseUp(const MouseEvent& e){auto& a=app;
 if(a.flLayout&&a.fl->finishGesture(e))return;
 if(pendingClipToggle.isValid() && e.getDistanceFromDragStart()<3){
     for(int i=0;i<a.selected.size();++i)if(a.selected[i]->itemID==pendingClipToggle){
         a.selectClip(a.selected[i].get(),!collapseClipSelection);rangeDrag=false;dragging.clear();break;
     }
 }
 pendingClipToggle={};if(resizeTrack>=0||navigationDrag){bool clicked=navigationDrag==1&&e.getDistanceFromDragStart()<3;if(clicked){a.marker=jmax(0.,a.arrangementGrid.quantize(a.beatAt(e.x),a.pxBeat));a.edit->getTransport().setPosition(TP(a.seconds(a.marker)));}resizeTrack=-1;navigationDrag=0;resizeHeights.clear();a.transaction();repaint();return;}if(a.takeMouseUp())return;if(automationDrag){automationDrag=nullptr;automationRange=automationCurve=false;repaint();return;}if(headerDrag>=0&&e.getDistanceFromDragStart()>5){int after=a.trackAtY(e.y);if(after>=0)a.moveSelectedTracks(after);}if(rangeDrag&&a.selB>a.selA){int end=a.trackAtY(e.y);if(end<0)end=a.tracksList().size()-1;a.selectTimeRange(a.selA,a.selB,rangeTrack,end);grabKeyboardFocus();}
 if(!dragging.isEmpty()&&a.clipsEditable()&&e.getDistanceFromDragStart()>=3){
    if(edge==0){
        if(e.x>=0&&e.x<a.contentWidth()&&e.y>=Main::barRulerHeight&&e.y<a.timeRulerTop()){
          previewMove(e);commitMove();
        }
    }else if(stretchDrag){
        previewStretch(e);applyStretch();
    }else{
        arrangementClips::overwrite(dragging);
        a.selected.removeIf([](auto clip){return !clip->getTrack();});
    }
 }
 freshLane=sliceDrag=stretchDrag=false;stretchMark=-1;stretchPoint=-1;movePreview.clear();sourceTracks.clear();
 headerDrag=-1;controlDrag=loopDrag=fadeDrag=0;fadeClip=nullptr;rangeDrag=false;dragging.clear();a.piano.repaint();repaint();}
void Timeline::mouseDoubleClick(const MouseEvent& e){auto& a=app;
 if(a.flLayout){
     if(a.fl->namedHeader(e))return;
     if(e.x<a.contentWidth()&&e.y>=Main::barRulerHeight&&e.y<a.trackAreaBottom()&&!e.mods.isPopupMenu()){
         if(a.fl->tool!=4&&!a.automation)return;
         if(auto* c=a.clipAt(e.position)){
             int i=a.deck->sceneFor(c->state["flSource"].toString());
             if(i>=0&&a.fl->scenes()[i]->state.hasProperty("flSteps")){
                 a.fl->selectPattern(i);a.fl->syncChannel();
                 a.fl->pitchTop=jmin(127,a.fl->root(a.track())+10);
                 a.fl->toggle(FLoops::PianoPane,true);a.fl->editFocus=false;a.fl->grabKeyboardFocus();
                 return;
             }
         }
         a.showConsole=false;a.reopenDetail();
     }
 }
 if(e.mods.isPopupMenu() || a.onTimeStrip(e.y) || a.onDropArea(e.y))return;
 if(e.x>=a.contentWidth() && e.x<a.contentWidth()+28)return;
 if(e.y<22&&e.x<a.contentWidth()){double from=0,to=0;if(a.arrangementSelection(from,to))a.zoomSelection();else a.fit();return;}
 if(e.x>=a.contentWidth()){
  int i=a.trackAtY(e.y);int border=resizeHit(e.y);if(border>=0){a.transaction();a.setTrackBaseHeight(border,a.rowHeight);return;}
  int y=i<0?e.y-a.masterTop():e.y-a.trackY(i),x=e.x-a.channelControlsLeft();
  if (i>=0 && a.rowFolded(*a.tracksList()[i]) && x>=0) return;
  if (x<0) {
      if (i>=0 && y>=0 && y<a.trackBaseHeight(i)) {
          if (y<28 && e.x<a.contentWidth()+46 && bool(a.tracksList()[i]->state["pvlseGroupBus"])) return;
          a.selectHeader(i,ModifierKeys());
          a.openChannelDevice();
      } else if (e.y>=a.masterTop()) {
          if (!a.masterSelected) a.selectMaster();
          a.openChannelDevice();
      }
      return;
  }
  if((i>=0&&((a.trackBaseHeight(i)<80&&y>=17&&y<31)||(a.trackBaseHeight(i)>=80&&y>=55&&y<80)))||(e.y>=a.masterTop()&&y>=28&&y<53)){a.transaction();if(i>=0)a.selectTrack(i);else a.selectMaster();if(x<115)a.channelVolume()->setVolumeDb(0);else a.channelVolume()->setPan(0);repaint();return;}
  int bus=i>=0?sendHit(i,x,y):-1;if(bus>=0){a.transaction();if(auto* send=a.tracksList()[i]->getAuxSendPlugin(bus))send->setGainDb(-100);repaint();return;}
 }
if(a.takeAt(e.position).track>=0){a.takeCommand(2);return;}if(auto area=a.automationAt(e.position);area.parameter&&e.x<a.contentWidth()){auto& curve=area.parameter->getCurve();for(int n=0;n<curve.getNumPoints();++n)if(Point<float>(a.xAt(a.beats(curve.getPointTime(n))),automationY(*area.parameter,area.bounds,curve.getPointValue(n))).getDistanceFrom(e.position)<9){a.transaction();curve.removePoint(n);a.autoPoint=-1;break;}repaint();return;}if(e.y>=a.masterTop()){if(e.x>=a.contentWidth() && e.x<getWidth()-30){if(!a.masterSelected)a.selectMaster();a.openChannelDevice();}return;}if(e.x>=a.contentWidth()){int index=a.trackAtY(e.y);if(index>=0 && e.y-a.trackY(index)<(a.trackBaseHeight(index)<80?17:28)
    && e.x<getWidth()-30 && !trackrecordui::button(false,a.trackBaseHeight(index)).contains(e.x-a.channelControlsLeft(),e.y-a.trackY(index))){
    a.openChannelDevice();
}return;}if(auto* c=a.clipAt(e.position)){a.selectClip(c);a.showDetail=true;a.detailMidi=true;if(auto* midi=dynamic_cast<te::MidiClip*>(c)){a.piano.fitClipWidth(*midi);if(!a.flLayout){if(!a.midiPanelHeight)a.midiPanelHeight=a.getHeight()*2/3;a.livePiano->frame(*midi);}}a.resized();}else if(e.y>36&&a.trackAtY(e.y)>=0){a.selectTrack(a.trackAtY(e.y));double beat=jmax(0.,a.arrangementGrid.quantize(a.beatAt(e.position.x),a.pxBeat));a.createMidi(beat,beat+4);}}
void Timeline::mouseWheelMove(const MouseEvent& e,const MouseWheelDetails& wheel){auto& a=app;
 if(a.onReturnDock(e.y)&&!e.mods.isCtrlDown()&&!e.mods.isAltDown()&&!e.mods.isShiftDown()){
     a.returnScroll=a.returnScrollPosition()-roundToInt(wheel.deltaY*130);a.returnScroll=a.returnScrollPosition();repaint();return;
 }
 if(e.mods.isCtrlDown()){const double x=jlimit(0.,double(jmax(0,a.contentWidth())),double(e.position.x));
    const double b=a.leftBeat+x/a.pxBeat;
    a.pxBeat=jlimit(1.,Main::arrangementMaxZoom,a.pxBeat*std::pow(1.3,wheel.deltaY*3));
    a.leftBeat=jmax(0.,b-x/a.pxBeat);a.followPaused=true;}
 else if(e.mods.isAltDown()){
  int index=a.trackAtY(e.y);if(index>=0){a.transaction();Array<int> targets;
   if(a.selectionIsRange&&a.selB>a.selA){for(int i=a.rangeFirst;i<=a.rangeLast;++i)targets.add(i);}else{for(auto* t:a.selectedTrackObjects())targets.add(a.tracksList().indexOf(t));if(!targets.contains(index)){targets.clear();targets.add(index);}}
   for(int i:targets)a.setTrackBaseHeight(i,roundToInt(a.trackBaseHeight(i)*std::pow(1.3,wheel.deltaY*3)));}
 }else if(e.mods.isShiftDown()||std::abs(wheel.deltaX)>std::abs(wheel.deltaY)){a.leftBeat=jmax(0.,a.leftBeat-(wheel.deltaX+wheel.deltaY)*18);a.followPaused=true;}
 else a.scrollVertical(a.verticalPosition()+(wheel.deltaY<0?60:-60));repaint();a.navigator.repaint();}

void Timeline::filesDropped(const StringArray& files,int x,int y){
    if(app.onTimeStrip(y)||y<Main::barRulerHeight)return;
    const bool master=y>=app.masterTop();const int row=app.trackAtY(y);
    if(row>=0&&!master)app.selectTrack(row);
    app.dropSurfaceFiles(files,row<0&&!master,jmax(0.,app.beatAt(float(x))),master);
}
bool Timeline::isInterestedInDragSource(const SourceDetails& details){return details.description.isObject()||details.description.toString().startsWith("library:");}
void Timeline::itemDropped(const SourceDetails& details){
    const int y=details.localPosition.y;
    if(app.onTimeStrip(y)||y<Main::barRulerHeight)return;
    const bool master=y>=app.masterTop();const int row=app.trackAtY(y);
    if(row>=0&&!master)app.selectTrack(row);
    app.handleDrop(details.description,row<0&&!master,jmax(0.,app.beatAt(float(details.localPosition.x))),master);
}
int Timeline::resizeHit(int y)const{for(int i:app.visibleTracks())if(std::abs(y-(app.trackY(i)+app.trackBaseHeight(i)))<=4&&y>=Main::barRulerHeight&&y<app.trackAreaBottom())return i;return -1;}
void Timeline::mouseMove(const MouseEvent& e){
 if(stretchMark>=0){stretchMark=-1;repaint();}
 if(e.mods.isShiftDown()){
  auto hit=clipedges::hit(app,e.position);
  if(hit.side&&dynamic_cast<te::WaveAudioClip*>(hit.clip)){
    stretchMark=e.x;markY=e.y;setMouseCursor(MouseCursor::LeftRightResizeCursor);repaint();return;
  }
 }
 if(e.y<22&&e.x<app.contentWidth())setMouseCursor(palette::zoomCursor());
 else if(e.y>=22&&e.y<Main::barRulerHeight&&e.x<app.contentWidth()&&app.edit){
     auto loop=app.edit->getTransport().getLoopRange();
     float l=app.xAt(app.beats(loop.getStart())),r=app.xAt(app.beats(loop.getEnd()));
     setMouseCursor(std::abs(e.x-l)<6||std::abs(e.x-r)<6?MouseCursor::LeftRightResizeCursor:e.x>=l&&e.x<=r?MouseCursor::DraggingHandCursor:MouseCursor::NormalCursor);
 }
 else if(e.x>=app.contentWidth()&&resizeHit(e.y)>=0)setMouseCursor(MouseCursor::UpDownResizeCursor);
 else setMouseCursor(clipedges::hit(app,e.position).side!=0?MouseCursor::LeftRightResizeCursor:MouseCursor::NormalCursor);
}
Timeline::HeaderRoute Timeline::headerRouteAt(int x,int y)const {
 if(y<31||y>=55||x<122)return HeaderRoute::none;
 if(x<159)return app.showIO?HeaderRoute::input:HeaderRoute::none;
 if(x<195)return app.showIO?HeaderRoute::output:HeaderRoute::none;
 return x<237&&app.showSends?HeaderRoute::sends:HeaderRoute::none;
}
int Timeline::sendHit(int index,int x,int y)const{
 if(!app.showSends)return -1;
 auto* t=app.tracksList()[index];if(t->state.hasProperty("pvlseReturn")||x<10)return -1;
 const auto rows=app.returnRows();int cell=-1;
 if(y>=80&&y<101&&x<196&&app.trackBaseHeight(index)>=101&&!rows.isEmpty()){
     cell=jlimit(0,(rows.size()-1)/3,app.sendPage)*3+(x-10)/62;
 }else if(y>=104&&x<226){
     int row=(y-104)/52;if(104+(row+1)*52<=app.trackBaseHeight(index))cell=row*4+(x-10)/54;
 }
 return isPositiveAndBelow(cell,rows.size())?int(app.tracksList()[rows[cell]]->state["pvlseReturn"]):-1;
}
void Timeline::paintChannelControls(Graphics& g,int i,int y,int rh){
 auto& a=app;int cw=a.contentWidth();auto* t=a.tracksList()[i];auto colour=t->getColour();if(colour.isTransparent())colour=palette::accent;
 bool selected=!a.masterSelected&&(i==a.trackIndex||a.selectedTracks.contains(t->itemID));bool bus=bool(t->state["pvlseBus"]),ret=t->state.hasProperty("pvlseReturn");
 g.setColour(selected?palette::line:palette::panel);g.fillRect(cw,y,a.headerWidth,rh-1);g.setColour(colour);g.fillRect(cw,y,a.nameWidth,rh-1);
 g.setFont(Font(13,Font::bold));int indent=t->state["pvlseGroup"].toString().isNotEmpty()?12:0;
 const bool folded=a.rowFolded(*t);
 Path chevron;if(folded)chevron.addTriangle(cw+11.f,y+6.f,cw+11.f,y+17.f,cw+18.f,y+11.5f);
 else chevron.addTriangle(cw+9.f,y+8.f,cw+20.f,y+8.f,cw+14.5f,y+14.f);
 g.setColour(palette::ink);g.fillPath(chevron);g.setColour(colour.contrasting(.9f));
 g.drawText((bool(t->state["pvlseGroupBus"])?(bool(t->state["pvlseCollapsed"])?"+ ":"− "):"")+(ret?a.trackBadge(i)+"  ":bus?"["+a.trackBadge(i)+"] ":"")+t->getName(),cw+29+indent,y+(rh<80?1:4),jmax(20,a.nameWidth-31-indent),rh<80?21:23,Justification::centredLeft,true);
 cw=a.channelControlsLeft();
 trackrecordui::paint(g,trackrecordui::button(folded,rh).translated(cw,y),bool(t->state["pvlseArmed"]),a.edit->getTransport().isRecording(),a.isFrozen(t));
 if(folded){
     for(int k=0;k<2;++k){const bool on=k==0?!t->isMuted(false):k==1?t->isSolo(false):bool(t->state["pvlseArmed"]);
         g.setColour(on?colour:palette::bg);g.fillRect(cw+128+k*27,y+4,25,16);
         g.setColour(on?palette::bg:palette::dim);g.setFont(10);
         g.drawText(k==0?a.trackBadge(i):k==1?"S":"C",cw+128+k*27,y+4,25,16,Justification::centred);
     }
     if(auto m=a.meters.find(t->itemID.toString());m!=a.meters.end())m->second->paint(g,{cw+a.controlsWidth-26,y+4,9,rh-8});
     return;
 }
 auto meter=a.meters.find(t->itemID.toString());
 if(rh>=58&&meter!=a.meters.end())meter->second->paintReadout(g,{cw+a.controlsWidth-120,y+3,86,22},isMouseOver()&&Rectangle<int>(cw+a.controlsWidth-30,y,30,rh).contains(getMouseXYRelative()));
 if(rh<80){auto* level=t->getVolumePlugin();
     channelui::fader(g,{cw+9,y+17,57,14},float(mixfader::position(level->getVolumeDb())),colour);
     g.setColour(palette::text);g.setFont(10);g.drawText(channelui::dbLabel(level->getVolumeDb()),cw+69,y+16,53,16,Justification::centredLeft);
     channelui::knob(g,{float(cw+131),float(y+24)},6,(level->getPan()+1)/2,colour);
     g.setColour(palette::text);g.drawText("PAN "+String(level->getPan(),2),cw+143,y+16,79,16,Justification::centredLeft);}
 if(rh>=58){for(int k=0;k<2;++k){bool on=k==0?!t->isMuted(false):k==1?t->isSolo(false):bool(t->state["pvlseArmed"]);g.setColour(on?(k==2?palette::orange:colour):palette::bg);g.fillRect(cw+10+k*38,y+31,32,23);g.setColour(on?palette::bg:palette::dim);g.setFont(Font(11,Font::bold));g.drawText(k==0?a.trackBadge(i):k==1?"S":"C",cw+10+k*38,y+31,32,23,Justification::centred);}
 g.setColour(palette::dim);g.setFont(11);if(a.showIO){g.drawText("IN",cw+128,y+31,28,23,Justification::centred);g.drawText("OUT",cw+161,y+31,33,23,Justification::centred);}if(a.showSends)g.drawText("SEND",cw+197,y+31,40,23,Justification::centred);}
 if(rh>=80){float db=t->getVolumePlugin()->getVolumeDb(),pan=t->getVolumePlugin()->getPan();channelui::fader(g,{cw+9,y+57,57,21},float(mixfader::position(t->getVolumePlugin()->getVolumeDb())),colour);
 g.setColour(palette::text);g.setFont(11);g.drawText(channelui::dbLabel(db),cw+69,y+55,53,bus||ret?13:22,Justification::centredLeft);if(bus||ret){g.setFont(9);g.drawText(String(channelui::percent(db),0)+" %",cw+69,y+69,53,11,Justification::centredLeft);g.setFont(11);}
 channelui::knob(g,{float(cw+128),float(y+67)},10,(pan+1)/2,colour);g.setColour(palette::text);g.drawText("PAN "+String(pan,2),cw+144,y+57,82,20,Justification::centredLeft);}
 if(rh>=101&&a.showSends&&!ret&&!a.returnRows().isEmpty()){
     const auto rows=a.returnRows();const int page=jlimit(0,(rows.size()-1)/3,a.sendPage);
     for(int k=0;k<3&&page*3+k<rows.size();++k){
         auto* target=a.tracksList()[rows[page*3+k]];int busNo=int(target->state["pvlseReturn"]);
         auto* send=t->getAuxSendPlugin(busNo);const float db=send?send->getGainDb():-100.f;
         int x=cw+10+k*62;g.setColour(palette::bg);g.fillRect(x,y+81,59,18);
         g.setColour(target->getColour());g.setFont(Font(11,Font::bold));g.drawText(channelui::letter(busNo),x+2,y+81,13,18,Justification::centred);
         g.setColour(palette::text);g.setFont(10);g.drawText(db<=-99.9f?String::fromUTF8("−∞"):String(db,1)+" dB",x+16,y+81,41,18,Justification::centred);
     }
     if(rows.size()>3){g.setColour(palette::dim);g.drawText("›",cw+202,y+80,24,21,Justification::centred);}
     g.setColour(colour);g.drawText(">",cw+226,y+80,12,21,Justification::centred);
 }else if(rh>=103){String instrument=a.isFrozen(t)?"CONGELADA":"Dispositivos";for(auto p:t->pluginList)if(p->isSynth()){instrument=p->getName();break;}g.setColour(colour);g.setFont(11);g.drawText(instrument+"  >",cw+10,y+80,a.controlsWidth-40,21,Justification::centredLeft);}
 if(a.showSends&&!ret){int n=0;for(auto* target:a.tracksList())if(target->state.hasProperty("pvlseReturn")){
 int row=n/4,column=n%4;++n;if(104+(row+1)*52>rh)break;int x=cw+10+column*54,top=y+104+row*52,busNo=int(target->state["pvlseReturn"]);
 auto* send=t->getAuxSendPlugin(busNo);float pct=send?channelui::percent(send->getGainDb()):0;g.setColour(palette::dim);g.setFont(10);g.drawText(channelui::letter(busNo),x,top,12,18,Justification::centred);
 channelui::knob(g,{float(x+30),float(top+12)},9,pct/100,colour);g.setColour(palette::text);g.drawText(String(pct,0)+" %",x,top+23,52,13,Justification::centred);g.setFont(9);g.drawText(channelui::dbLabel(send?send->getGainDb():-100),x,top+37,52,12,Justification::centred);
 }}
 if(meter!=a.meters.end())meter->second->paint(g,{cw+a.controlsWidth-26,y+5,9,rh-10});
 g.setColour(palette::dim.withAlpha(.6f));g.drawHorizontalLine(y+rh-1,float(cw),float(cw+a.controlsWidth));g.fillRect(cw+a.controlsWidth/2-12,y+rh-3,24,1);
}
