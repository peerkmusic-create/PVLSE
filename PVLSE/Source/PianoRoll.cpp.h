#include "PianoCommands.cpp.h"
#include "PianoMulti.cpp.h"
#include "PianoGridDrawing.h"
static Rectangle<float> noteBounds(Piano& piano,te::MidiNote& note){float h=piano.noteHeight();int row=piano.pitchRow(note.getNoteNumber());return {56+float((note.getStartBeat().inBeats()-piano.viewStart)*piano.pixels()),51+row*h,jmax(3.f,float(note.getLengthBeats().inBeats()*piano.pixels())),jmax(1.f,h-1)};}
void Piano::paint(Graphics& g){
 const auto& skin=palette::dock(app.flLayout);
auto& a=app;auto* c=a.midiClip();updatePitches();g.fillAll(skin.panel);if(a.flLayout){g.setColour(skin.lane);g.fillRect(0,0,getWidth(),29);g.setColour(skin.text);g.setFont(Font(12,Font::bold));int w=getWidth();int left=w>=600?442:w>=485?331:222;
 if(w>820)g.drawFittedText(c?pianoLayerTitle(*c):"Sin clip MIDI",left,0,w-left-300,29,Justification::centredLeft,1);
 if(w-left>=90){g.setColour(skin.clipHighlight);g.drawFittedText(a.noteGrid.label(pixels()),jmax(left,w-125),0,jmin(w-left,115),29,Justification::centredRight,1);}
 if(w-left>=190){g.setColour(setting("pvlseFold")?skin.clipHighlight:skin.text);g.drawText("FOLD",w-182,0,54,29,Justification::centred);}
 if(w-left>=280){g.setColour(setting("pvlseScaleOnly")?skin.clipHighlight:skin.text);g.drawText("SCALE",w-257,0,72,29,Justification::centred);}
 }else a.livePiano->header(g);if(!c||getWidth()<=56||velocityTop()<=51)return;
 if(a.flLayout){g.setColour(skin.bg);g.fillRect(0,30,getWidth(),20);}g.setColour(skin.dim);g.setFont(10);
 pianoGrid::draw(g,*this,*c,true);
 if(!a.flLayout&&a.livePiano->tab){a.livePiano->curves(g,*c);return;}
 Colour noteInk=skin.clipHighlight;
 if(!a.flLayout){noteInk=c->getTrack()?c->getTrack()->getColour():palette::accent;if(noteInk.isTransparent())noteInk=palette::accent;}
 float h=noteHeight();int bottom=velocityTop();{Graphics::ScopedSaveState guard(g);g.reduceClipRegion(0,50,getWidth(),bottom-50);if(!a.flLayout){pianoGrid::draw(g,*this,*c,false,true);a.livePiano->keys(g);}else for(int row=0;row<pitches.size();row++){int n=pitches[pitches.size()-1-row];bool black=n%12==1||n%12==3||n%12==6||n%12==8||n%12==10;g.setColour(black?skin.bg:skin.lane);g.fillRect(Rectangle<float>(0,51+row*h,float(getWidth()),h));g.setColour(black?skin.panel:skin.selectedLane);g.fillRect(Rectangle<float>(0,51+row*h,53,h-1));if(h>=8.f||(n%12==0&&h*12.f>=12.f)){g.setColour(skin.text);g.setFont(jlimit(8.f,12.f,h-1));g.drawText(MidiMessage::getMidiNoteName(n,true,true,3),4,int(51+row*h),47,jmax(9,int(h)),Justification::centredLeft);}if(!setting("pvlseHideScaleHighlight")&&music_tables::inScale(n,scaleKey(),scaleType())){g.setColour(skin.clipHighlight.withAlpha(n%12==scaleKey() ? .60f : .22f));g.fillRect(Rectangle<float>(56,51+row*h,float(getWidth()-56),h));}g.setColour(skin.line);g.drawHorizontalLine(int(51+row*h),56.f,float(getWidth()));}pianoGrid::draw(g,*this,*c,false);g.reduceClipRegion(56,50,getWidth()-56,bottom-50);
 paintLayers(g);
 const auto dirty=g.getClipBounds();
 const double left=viewStart+(dirty.getX()-60)/pixels(),right=viewStart+(dirty.getRight()-52)/pixels();
 for(auto* n:c->getSequence().getNotes()){
 if(n->getStartBeat().inBeats()>right)break;
 if(n->getEndBeat().inBeats()<left||pitchRow(n->getNoteNumber())<0)continue;
 auto r=noteBounds(*this,*n);if(!dirty.intersects(r.getSmallestIntegerContainer()))continue;g.setColour(n->isMute()?skin.dim:(a.flLayout?skin.clipHighlight.withAlpha(.61f+.39f*n->getVelocity()/127.f):noteInk));g.fillRect(r);
 if(r.getHeight()>=9&&r.getWidth()>=6&&int(n->state.getProperty("pvlseNoteChance",100))<100){
     const float x=r.getX()+1,y=r.getY()+1;Path triangle;triangle.addTriangle(x,y,x+5,y,x,y+5);
     g.setColour(skin.bg);g.fillPath(triangle);
 }
 if(selection.contains(n->state)){g.setColour(skin.text);g.drawRect(r,1.5f);}if(r.getWidth()>32&&r.getHeight()>10){g.setColour(skin.bg);g.setFont(10);g.drawText(MidiMessage::getMidiNoteName(n->getNoteNumber(),true,true,3),r.reduced(3,0),Justification::centredLeft);}}if(marquee){g.setColour(skin.clipHighlight.withAlpha(.12f));g.fillRect(selectionRect);g.setColour(skin.clipHighlight);g.drawRect(selectionRect);}}
 if(!a.flLayout)a.livePiano->footer(g);else{g.setColour(skin.bg);g.fillRect(0,bottom,getWidth(),64);}g.setColour(skin.dim);g.setFont(10);String laneLabel;
 if(velocityDigits.isNotEmpty())laneLabel=velocityDigits;
 else if(pointerVelocity>=0)laneLabel=String(pointerVelocity);
 else if(!selection.isEmpty()&&g.getClipBounds().getX()<54){
     int lo=laneMax(),hi=-1;for(const auto& state:selection)if(state.getParent()==c->getSequence().state){
         int value=laneValue(te::MidiNote(state));lo=jmin(lo,value);hi=jmax(hi,value);
     }
     if(hi>=0)laneLabel=lo==hi?String(lo):String(lo)+"-"+String(hi);
 }
 if(laneLabel.isNotEmpty()&&chanceLane)laneLabel+=" %";
 if(laneLabel.isEmpty())laneLabel=chanceLane?"0-100 %":"1-127";
 if(a.flLayout)g.drawText(laneLabel,4,bottom+26,49,19,Justification::centred);else if(pointerVelocity>=0||!selection.isEmpty()||velocityDigits.isNotEmpty())g.drawFittedText(laneLabel,1,bottom+25,31,20,Justification::centred,1);
 g.setColour(skin.line);g.drawHorizontalLine(bottom,0,float(getWidth()));const auto& sortedNotes=c->getSequence().getNotes();
 const auto bounds=g.getClipBounds();
 const double firstStem=viewStart+(jmax(56,bounds.getX()-4)-56)/pixels();
 const auto firstVisible=std::lower_bound(sortedNotes.begin(),sortedNotes.end(),firstStem,[](const te::MidiNote* note,double beat){return note->getStartBeat().inBeats()<beat;});
 for(auto it=firstVisible;it!=sortedNotes.end();++it){auto* n=*it;float x=56+float((n->getStartBeat().inBeats()-viewStart)*pixels());if(x>bounds.getRight()+4)break;float y=laneY(*n);
 if(!chanceLane){int d=n->state.getProperty("pvlseVelocityDeviation",0);if(d){float end=velocityBottom()-6-48.f*jlimit(1,127,n->getVelocity()+d)/127.f;g.setColour(skin.blue);g.drawLine(x+3,y,x+3,end,1.7f);g.drawLine(x+1,end,x+5,end);}}
 g.setColour(selection.contains(n->state)?skin.text:chanceLane?skin.blue:noteInk);g.drawLine(x,float(velocityBottom()-5),x,y,2);g.fillEllipse(x-3,y-3,6,6);}
 g.setColour(skin.dim);g.setFont(9);if(a.flLayout||getWidth()<=640)g.drawText("CLIP",5,velocityBottom(),47,overviewHeight,Justification::centredLeft);
 if(a.focus==Main::notes && !a.edit->getTransport().isPlaying()) {
  const auto cursor=insertBeat(*c);
  auto x=roundToInt(56.+(cursor-viewStart)*pixels());
  if(timeRangeFocused && rangeAnchor && rangeClipID==c->itemID) {
   const auto from=jlimit(56,getWidth(),roundToInt(56.+(jmin(cursor,*rangeAnchor)-viewStart)*pixels()));
   const auto to=jlimit(56,getWidth(),roundToInt(56.+(jmax(cursor,*rangeAnchor)-viewStart)*pixels()));
   g.setColour(skin.clipHighlight.withAlpha(.14f)); g.fillRect(from,50,to-from,jmax(0,bottom-50));
  }
  if(x>=56 && x<getWidth()){g.setColour(skin.clipHighlight);g.drawVerticalLine(x,32, float(bottom));}
 }
 double play=playbackBeat();if(play>=0){float x=56+float((play-viewStart)*pixels());if(x>=56&&x<getWidth()){g.setColour(skin.text);g.drawVerticalLine(roundToInt(x),30.f,float(getHeight()));Path flag;flag.addTriangle(x-4,30,x+4,30,x,36);g.fillPath(flag);}}

 paintStretch(g,*c);
}
#include "PianoStretch.cpp.h"
#include "PianoGestures.cpp.h"
#include "PianoNavigation.cpp.h"
void Piano::updatePlayback(){
 if(auditionTicks>0&&--auditionTicks==0)stopAudition();
 if(!app.edit||!app.edit->getTransport().isPlaying())noteFollowPaused=false;
 if(!isVisible()){lastPlayheadPixel=-1;return;}
 const auto beat=playbackBeat();
 overview.updatePlayback(beat);
 bool viewMoved=followPlayback&&!noteFollowPaused&&beat>=0&&navigationDrag==0&&!active&&!marquee&&(beat<viewStart||beat>=viewStart+viewBeats);
 if(viewMoved)viewStart=jmax(0.,beat-viewBeats*.1);
 const int current=beat<0?-1:roundToInt(56.+(beat-viewStart)*pixels());
 if(viewMoved)repaint();
 else if(current!=lastPlayheadPixel){
  auto stripe=[this](int x){if(x>=52&&x<=getWidth()+4) repaint(x-5,30,11,jmax(1,getHeight()-30));};
  stripe(lastPlayheadPixel);stripe(current);
  if(current<0||lastPlayheadPixel<0){auto* clip=app.midiClip();if(clip)stripe(roundToInt(56.+(insertBeat(*clip)-viewStart)*pixels()));}
 }
 lastPlayheadPixel=current;
}

