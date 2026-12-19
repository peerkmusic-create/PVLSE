// Shift-edge changes duration, never the source file. Do all DSP invalidation
// on release so the audio graph stays intact throughout a mouse drag.
void Timeline::modifierKeysChanged(const ModifierKeys& m){
 if(!m.isShiftDown()&&!stretchDrag){stretchMark=-1;repaint();return;}
 if(m.isShiftDown()&&dragging.isEmpty()&&isMouseOver()){
  auto p=getMouseXYRelative();auto hit=clipedges::hit(app,p.toFloat());
  if(hit.side&&dynamic_cast<te::WaveAudioClip*>(hit.clip)){stretchMark=p.x;markY=p.y;repaint();}
 }
}
void Timeline::previewStretch(const MouseEvent& e){
 auto& a=app;
 double beat=a.arrangementGrid.quantize(a.beatAt(e.position.x)+grabBeatOffset,a.pxBeat,e.mods.isAltDown());
 double first=a.beats(TP(origStart)),last=a.beats(TP(origEnd));
 double span=last-first;
 if(span<=0)return;
 double len=jlimit(span/16.,span*16.,edge==1?beat-first:last-beat);
 stretchPoint=edge==1?first+len:jmax(0.,last-len);
 stretchMark=roundToInt(a.xAt(stretchPoint));markY=a.trackY(originalTrack)+14;
 repaint();
}
void Timeline::drawStretch(Graphics& g){
 if(stretchMark<0)return;
 auto& a=app;
 Graphics::ScopedSaveState save(g);g.reduceClipRegion(0,Main::barRulerHeight,a.contentWidth(),a.trackAreaBottom()-Main::barRulerHeight);
 String caption="STRETCH";
 if(stretchDrag&&!dragging.isEmpty()&&stretchPoint>=0){
  auto* wave=dynamic_cast<te::WaveAudioClip*>(dragging[0].get());if(!wave)return;
  double start=edge<0?a.seconds(stretchPoint):origStart,end=edge>0?a.seconds(stretchPoint):origEnd;
  double factor=(end-start)/(origEnd-origStart);if(factor<=0)return;
  int left=roundToInt(a.xAt(a.beats(TP(start)))),right=roundToInt(a.xAt(a.beats(TP(end))));
  Rectangle<int> r(left,a.trackY(originalTrack)+2,jmax(2,right-left),a.trackBaseHeight(originalTrack)-6);
  g.setColour(palette::ink.withAlpha(.92f));g.fillRect(r);
  g.setColour(palette::blue);g.drawRect(r,2);
  auto area=r.reduced(2).withTrimmedTop(21).getIntersection(g.getClipBounds());
  if(!area.isEmpty())clipwave::draw(g,*wave,a.thumbnail(*wave),area,
    [&](int px){return origStart+(a.seconds(a.beatAt(float(px)))-start)/factor;},
    [&](double t){return a.xAt(a.beats(TP(start+(t-origStart)*factor)));});
  caption+="   "+String(factor*100.,1)+" %";
 }
 int px=jlimit(0,jmax(0,a.contentWidth()-152),stretchMark-72);
 g.setColour(palette::accent);g.fillRect(stretchMark-1,markY-11,3,33);
 g.fillRect(px,markY-10,149,20);g.setColour(palette::ink);g.setFont(Font(12,Font::bold));
 g.drawText(String::fromUTF8("↔  ")+caption,px,markY-10,149,20,Justification::centred);
}
void Timeline::applyStretch(){
 if(dragging.isEmpty()||stretchPoint<0)return;
 auto* w=dynamic_cast<te::WaveAudioClip*>(dragging[0].get());if(!w)return;
 auto& a=app;
 double start=edge<0?a.seconds(stretchPoint):origStart,end=edge>0?a.seconds(stretchPoint):origEnd;
 if(end<=start||origEnd<=origStart||end>te::Edit::getMaximumEditEnd().inSeconds())return;
 double factor=(end-start)/(origEnd-origStart);
 if(std::abs(factor-1.)<1.e-7)return;
 auto pos=w->getPosition();auto& info=w->getLoopInfo();
 const bool loops=w->isLooping(),warped=w->getAutoTempo()&&info.getNumBeats()>0.;
 double oldBeats=a.beats(TP(origEnd))-a.beats(TP(origStart));
 double ratio=(a.beats(TP(end))-a.beats(TP(start)))/oldBeats;
 if(!std::isfinite(ratio)||ratio<=0)return;
 auto oldLoopStart=w->getLoopStartBeats().inBeats(),oldLoopLength=w->getLoopLengthBeats().inBeats();
 auto duration=w->getAudioFile().getLength();
 if(!warped&&duration<=0){a.setStatus("Fuente de audio no disponible");return;}
 double total=(warped?info.getNumBeats():duration*oldBeats/((origEnd-origStart)*w->getSpeedRatio()))*ratio;
 double offset=pos.getOffset().inSeconds()*factor;
 a.transaction("Time stretch");
 if(!warped){info.setNumerator(4);info.setDenominator(4);w->setSpeedRatio(1);}
 info.setNumBeats(total);
 w->setSyncType(te::Clip::syncBarsBeats);w->setUsesProxy(false);
 w->setTimeStretchMode(te::TimeStretcher::soundtouchBetter);w->setAutoTempo(true);
 if(loops)w->setLoopRangeBeats({BP(oldLoopStart*ratio),BD(oldLoopLength*ratio)});
 w->setPosition({{TP(start),TP(end)},TD(offset)});
 arrangementClips::overwrite({w});
 a.transaction();a.setStatus("Time stretch   /   "+String(ratio*100.,1)+" %");
 a.refreshEditing();
}
