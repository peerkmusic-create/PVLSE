// Included by Editor.cpp after the regular step sequencer, sharing its look and controls.
class PeerkEditor::MidiSteps final : public Component {
 using Note=pae::ClipNote;
 using Clip=pae::MidiClip;
 using Change=pae::ClipChange;
 PeerkProcessor& p;
 std::shared_ptr<const Clip> clip;
 TextButton previous{"<"},next{">"},follow{"FOLLOW"},lower{"OCT -"},higher{"OCT +"};
 Slider pageSlider;
 enum Field { steps,pitch,startTick,duration,velocity,channel,track,fieldCount };
 Label fields[fieldCount];
 const char* captions[fieldCount]={"STEPS","NOTE","START / TICKS","LENGTH / TICKS","VELOCITY","CHANNEL","TRACK"};
 int64_t page=0,pages=1,cursor=0;
 int selected=-1,lo=36,rows=24,lastPitch=48;
 std::optional<Note> clipboard,ghost;
 int copiedPpq=96;
 int gestureId=-1;
 bool resizeNote=false,eraseOnClick=false,dragged=false,adding=false;
 Point<float> origin;
 Note before{};
 std::function<bool()> pen;
 std::function<void()> togglePen;

 static constexpr int margin=80,gridRight=1200,top=69,bottom=251,lanes=259,laneH=22;
 float col()const{return float(gridRight-margin)/16;}
 float row()const{return float(bottom-top)/rows;}
 Point<float> local(const MouseEvent& e)const{return {e.position.x*1218/getWidth(),e.position.y*400/getHeight()};}
 int64_t first()const{return page*4*clip->ppq;}
 double ticksPerStep()const{return clip->ppq*.25;}
 int64_t stepTick(int64_t s)const{return std::llround(s*ticksPerStep());}
 int64_t stepAt(float x)const{return page*16+int((x-margin)/col());}
 float xAt(int64_t t)const{return margin+float((t-first())/ticksPerStep())*col();}
 int key(float y)const{return jlimit(0,127,lo+rows-1-int((y-top)/row()));}
 float yAt(int n)const{return top+(lo+rows-1-n)*row();}
 int64_t stepCount()const{return (clip->length*4+clip->ppq-1)/clip->ppq;}
 bool valid(int id)const{return clip&&id>=0&&size_t(id)<clip->notes.size();}
 void setPage(int64_t n,bool manual){
  page=jlimit(int64_t(0),pages-1,n);
  if(manual){follow.setToggleState(false,dontSendNotification);cursor=page*16;}
  pageSlider.setValue(double(page),dontSendNotification);repaint();
 }
 void stopFollow(){follow.setToggleState(false,dontSendNotification);}
 void scrollPitch(int n){lo=jlimit(0,128-rows,lo+n);repaint();}
 int noteAt(Point<float> xy,bool cycle)const{
  const auto t=first()+(xy.x-margin)*ticksPerStep()/col();
  const int wanted=key(xy.y);
  int found=-1,firstHit=-1,nextHit=-1;bool passedSelected=false;
  for(size_t i=std::lower_bound(clip->maxEnds.begin(),clip->maxEnds.end(),int64_t(std::floor(t)))-clip->maxEnds.begin();i<clip->notes.size();++i){
   const auto& n=clip->notes[i];if(n.start>t)break;
   if(n.pitch==wanted && t>=n.start && (t<n.end || xy.x<xAt(n.start)+2)){if(firstHit<0)firstHit=int(i);found=int(i);
    if(passedSelected&&nextHit<0)nextHit=int(i);
    if(int(i)==selected){if(!cycle)return selected;passedSelected=true;}}
  }
  return cycle&&passedSelected?(nextHit>=0?nextHit:firstHit):found;
 }
 int laneNote(int64_t s)const{
  auto belongs=[&](const Note& n){return n.start>=stepTick(s)&&n.start<stepTick(s+1);};
  if(valid(selected)&&belongs(clip->notes[selected]))return selected;
  auto it=std::lower_bound(clip->notes.begin(),clip->notes.end(),stepTick(s),[](auto& n,int64_t t){return n.start<t;});
  if(it!=clip->notes.end()&&belongs(*it))return int(it-clip->notes.begin());
  return -1;
 }
 void refreshFields(){
  if(!clip)return;
  bool active=valid(selected);
  auto n=active?clip->notes[selected]:Note{};
  int64_t values[]={stepCount(),n.pitch,n.start,n.end-n.start,n.velocity,n.channel+1,n.track+1};
  for(int i=0;i<fieldCount;++i){
   fields[i].setEnabled(i==steps||active);
   if(!fields[i].isBeingEdited())fields[i].setText(i==steps||active?String(values[i]):String("-"),dontSendNotification);
  }
 }
 void select(int id){
  selected=id;if(valid(id)){lastPitch=clip->notes[id].pitch;cursor=int64_t(std::floor(clip->notes[id].start/ticksPerStep()));}
  refreshFields();repaint();
 }
 static bool same(const Note& a,const Note& b){
  return a.start==b.start&&a.end==b.end&&a.pitch==b.pitch&&a.velocity==b.velocity&&a.track==b.track&&a.channel==b.channel&&a.glideFrom==b.glideFrom;
 }
 bool apply(const std::vector<Change>& edits,std::optional<Note> focus,int64_t length){
  if(!clip)return false;
  auto revised=p.editClip(clip,edits,length);
  if(!revised){refreshFields();return false;}
  clip=std::move(revised);setRange();
  int id=-1;
  if(focus){
   auto it=std::find_if(clip->notes.begin(),clip->notes.end(),[&](auto& n){return same(n,*focus);});
   if(it!=clip->notes.end())id=int(it-clip->notes.begin());
  }
  select(id);return true;
 }
 bool replace(int id,Note n){
  return valid(id)&&(same(n,clip->notes[id])||apply({{id,n}},n,clip->length));
 }
 void remove(int id){if(valid(id))apply({{id,std::nullopt}},std::nullopt,clip->length);}
 void listen(const Note& n){p.auditionMidi(n.pitch,n.velocity);}
 void setRange(){
  pages=std::max(int64_t(1),(stepCount()+15)/16);
  pageSlider.setRange(0,double(std::max(int64_t(1),pages-1)),1);setPage(page,false);
 }
 void changeLength(int64_t count){
  if(count<1||count>0x0fffffff){refreshFields();return;}
  auto ticks=std::max(int64_t(1),stepTick(count));if(ticks==clip->length)return;
  std::vector<Change> edits;
  for(size_t i=0;i<clip->notes.size();++i){
   auto n=clip->notes[i];
   if(n.start>=ticks)edits.push_back({int(i),std::nullopt});
   else if(n.end>ticks){n.end=ticks;edits.push_back({int(i),n});}
  }
  apply(edits,std::nullopt,ticks);
 }
 void editField(int field){
  if(!clip)return;
  auto val=fields[field].getText().trim();
  if(val.isEmpty()||!val.containsOnly("0123456789")){refreshFields();return;}
  const int64_t value=val.getLargeIntValue();stopFollow();
  if(field==steps){changeLength(value);return;}
  if(!valid(selected))return;
  auto n=clip->notes[selected];auto len=n.end-n.start;
  switch(field){
  case pitch:n.pitch=int(jlimit(int64_t(0),int64_t(127),value));break;
  case startTick:n.start=jlimit(int64_t(0),clip->length-len,value);n.end=n.start+len;break;
  case duration:n.end=n.start+jlimit(int64_t(1),clip->length-n.start,value);break;
  case velocity:n.velocity=int(jlimit(int64_t(1),int64_t(127),value));break;
  case channel:n.channel=int(jlimit(int64_t(1),int64_t(16),value))-1;break;
  case track:n.track=int(jlimit(int64_t(1),int64_t(clip->tracks),value))-1;break;
  default:return;
  }
  if(replace(selected,n)){setPage(n.start/(4*clip->ppq),false);if(n.pitch<lo||n.pitch>=lo+rows)scrollPitch(n.pitch-lo-rows/2);listen(n);}
 }
 Note newNote(int64_t s,int pitchValue)const{
  Note n;
  if(valid(selected)){auto& parent=clip->notes[selected];n.track=parent.track;n.channel=parent.channel;}
  n.start=stepTick(s);n.end=std::min(clip->length,n.start+std::max(int64_t(1),int64_t(std::llround(ticksPerStep()*.65))));
  n.pitch=pitchValue;n.velocity=96;return n;
 }
 void repeat(int id,int count){
  if(!valid(id))return;auto n=clip->notes[id];int64_t length=n.end-n.start;if(length<count)return;
  std::vector<Change> edits{{id,std::nullopt}};Note firstNote=n;
  for(int i=0;i<count;++i){auto sub=n;sub.start=n.start+i*length/count;sub.end=n.start+(i+1)*length/count;if(i)sub.glideFrom=-1;else firstNote=sub;edits.push_back({-1,sub});}
  apply(edits,firstNote,clip->length);
 }
 void toggleSlide(int id){
  if(!valid(id))return;auto n=clip->notes[id];
  if(n.glideFrom>=0)n.glideFrom=-1;
  else{
   n.glideFrom=std::max(0,n.pitch-12);
   for(int i=id-1;i>=0;--i){const auto& prev=clip->notes[i];if(prev.start<n.start&&prev.channel==n.channel&&prev.track==n.track){n.glideFrom=prev.pitch;break;}}
  }
  replace(id,n);
 }
 void laneAction(int lane,int64_t s,bool left){
  const int id=laneNote(s);if(id<0){
   if(lane==4){auto n=newNote(s,lastPitch);if(apply({{-1,n}},n,clip->length))listen(n);}
   return;
  }
  select(id);auto n=clip->notes[id];int d=left?-1:1;
  if(lane==0){n.pitch=jlimit(0,127,n.pitch+d*12);if(replace(id,n))listen(n);}
  if(lane==1){n.velocity=jlimit(1,127,n.velocity+d*8);if(replace(id,n))listen(n);}
  if(lane==2)toggleSlide(id);
  if(lane==3)repeat(id,2);
  if(lane==4){auto amount=std::max(int64_t(1),int64_t(std::llround(ticksPerStep()/8)));n.end=jlimit(n.start+1,clip->length,n.end+d*amount);replace(id,n);}
 }
public:
 MidiSteps(PeerkProcessor& processor,std::function<bool()> drawing,std::function<void()> toggle):p(processor),pen(std::move(drawing)),togglePen(std::move(toggle)){
  setName("midiSteps");setWantsKeyboardFocus(true);
  previous.onClick=[this]{setPage(page-1,true);};next.onClick=[this]{setPage(page+1,true);};
  lower.onClick=[this]{scrollPitch(-12);};higher.onClick=[this]{scrollPitch(12);};
  follow.setClickingTogglesState(true);follow.setToggleState(true,dontSendNotification);
  pageSlider.setName("midiPages");pageSlider.setSliderStyle(Slider::LinearHorizontal);pageSlider.setTextBoxStyle(Slider::NoTextBox,false,0,0);
  pageSlider.onValueChange=[this]{setPage(int64_t(pageSlider.getValue()),true);};
  for(Component* c:std::initializer_list<Component*>{&previous,&next,&follow,&lower,&higher,&pageSlider})addAndMakeVisible(c);
  for(int i=0;i<fieldCount;++i){
   auto& f=fields[i];f.setName(captions[i]);f.setEditable(true,true,false);f.setJustificationType(Justification::centred);
   f.setColour(Label::backgroundColourId,Colour(0xff303c46));f.setColour(Label::textColourId,paper);
   f.onTextChange=[this,i]{editField(i);};addAndMakeVisible(f);
  }
 }
 void update(std::shared_ptr<const Clip> nextClip){
  if(clip!=nextClip){
   const bool sameFile=clip&&nextClip&&clip->name==nextClip->name&&clip->bankIndex==nextClip->bankIndex;
   clip=std::move(nextClip);ghost.reset();gestureId=-1;adding=false;selected=-1;
   if(clip){
    if(!sameFile){page=cursor=0;rows=jlimit(12,36,clip->high-clip->low+5);lo=jlimit(0,128-rows,clip->low-2);follow.setToggleState(true,dontSendNotification);}
    setRange();refreshFields();
   }
  }
  if(!clip)return;
  auto beat=p.clipPosition.load();if(beat>=0&&follow.getToggleState()&&!ghost)setPage(int64_t(beat/4),false);
  previous.setEnabled(page>0);next.setEnabled(page+1<pages);pageSlider.setEnabled(pages>1);repaint();
 }
 void copyNote(){if(valid(selected)){clipboard=clip->notes[selected];copiedPpq=clip->ppq;p.status="MIDI note copied";}}
 void pasteNote(){
  if(!clip||!clipboard)return;auto n=*clipboard;
  auto len=std::max(int64_t(1),int64_t(std::llround((n.end-n.start)*double(clip->ppq)/copiedPpq)));
  n.start=stepTick(cursor);if(n.start>=clip->length)return;
  n.end=n.start+std::min(len,clip->length-n.start);n.track=std::min(n.track,clip->tracks-1);
  if(apply({{-1,n}},n,clip->length))listen(n);
 }
 bool vary(bool mutate){
  if(!clip)return false;
  juce::Random rng;std::vector<Change> edits;auto params=p.parameters();
  const int mask=pae::resolvedScaleMask(params.scaleMask,params.genScale);
  int64_t old=-1;int shift=0;
  for(size_t i=0;i<clip->notes.size();++i){
   auto n=clip->notes[i];if(n.start!=old){old=n.start;shift=mutate&&rng.nextFloat()>.27f?0:rng.nextInt(13)-6;}
   if(!shift&&(!params.scaleEnabled||mutate))continue;
   n.pitch=jlimit(0,127,n.pitch+shift);if(params.scaleEnabled)n.pitch=pae::nearestScaleNote(n.pitch,params.genRoot,mask);
   edits.push_back({int(i),n});
  }
  return !edits.empty()&&apply(edits,std::nullopt,clip->length);
 }
 void resized()override{
  auto place=[this](Component& c,float x,float y,float w,float h){c.setBounds(roundToInt(x*getWidth()/1218),roundToInt(y*getHeight()/400),roundToInt(w*getWidth()/1218),roundToInt(h*getHeight()/400));};
  for(int i=0;i<fieldCount;++i){
   fields[i].setFont(font(std::max(11.f,17.f*getHeight()/450)));
   fields[i].setBorderSize(BorderSize<int>(1));
   place(fields[i],12+i*143,17,129,25);
  }
  place(lower,1018,17,85,25);place(higher,1109,17,88,25);
  place(previous,4,375,37,23);place(pageSlider,45,375,934,23);place(follow,982,375,155,23);place(next,1143,375,59,23);
 }
 void paint(Graphics& g)override{
  g.addTransform(AffineTransform::scale(getWidth()/1218.f,getHeight()/400.f));g.fillAll(Colour(0xff151c23));if(!clip)return;
  g.setFont(font(11));g.setColour(muted);
  for(int i=0;i<fieldCount;++i)g.drawText(captions[i],12+i*143,0,129,17,Justification::centred);
  g.setColour(acid);g.drawText(String(page+1)+"/"+String(pages),1,45,margin-4,20,Justification::centred);
  for(int k=0;k<rows;++k){int n=lo+k;float y=yAt(n);bool black=(0x54a&(1<<(n%12)))!=0;
   g.setColour(black?Colour(0xff1a222a):Colour(0xff26303a));g.fillRect(float(margin),y,float(gridRight-margin),std::max(1.f,row()-.6f));
   if(n%12==0||(row()>=12&&!black)){g.setColour(paper);g.drawText(MidiMessage::getMidiNoteName(n,true,true,3),0,int(y),margin-5,std::max(10,int(row())),Justification::centredRight);}
  }
  const char* names[]={"OCTAVE","VELOCITY","SLIDE IN","REPEAT","GATE"};
  for(int l=0;l<5;++l){g.setColour(muted);g.drawText(names[l],2,lanes+l*laneH,margin-6,laneH,Justification::centredRight);}
  for(int i=0;i<16;++i){
   int64_t s=page*16+i;if(s>=stepCount())break;float x=margin+i*col();int id=laneNote(s);bool on=valid(id);
   auto n=on?clip->notes[id]:Note{};
   g.setColour(s==cursor?acid:paper);g.drawText(String(s+1),int(x),45,int(col()),21,Justification::centred);
   g.setColour(i%4==0?Colour(0xff647582):Colour(0xff35424e));g.drawVerticalLine(int(x),top,bottom);
   const String labels[]={on?"-    +":"-",on?String(n.velocity):"-",n.glideFrom>=0?"ON":"-",on?"x2":"-",on?String(n.end-n.start):"REST"};
   for(int l=0;l<5;++l){Rectangle<float> box(x+1,float(lanes+l*laneH+1),col()-2,laneH-2.f);physicalButton(g,box,on&&s==cursor,false);g.setColour(on?paper:muted);g.drawText(labels[l],box.toNearestInt(),Justification::centred);}
  }
  auto draw=[&](const Note& n,bool focus){
   if(n.pitch<lo||n.pitch>=lo+rows||n.end<first()||n.start>=first()+4*clip->ppq)return;
   float x=std::max(float(margin),xAt(n.start));float end=std::min(float(gridRight),xAt(n.end));
   Rectangle<float> b(x,yAt(n.pitch)+.5f,std::max(1.f,end-x-.4f),std::max(1.f,row()-1));
   g.setColour(acid.withAlpha(.42f+n.velocity/127.f*.58f));g.fillRect(b);
   if(focus){g.setColour(paper);g.drawRect(b,1.3f);}
  };
  size_t i=size_t(std::lower_bound(clip->maxEnds.begin(),clip->maxEnds.end(),first())-clip->maxEnds.begin());
  for(;i<clip->notes.size()&&clip->notes[i].start<first()+4*clip->ppq;++i)if(!ghost||int(i)!=gestureId)draw(clip->notes[i],int(i)==selected);
  if(ghost)draw(*ghost,true);
  double beat=p.clipPosition.load();if(beat>=page*4.&&beat<(page+1)*4.){float x=margin+float(beat-page*4)*col()*4;g.setColour(paper);g.drawLine(x,top,x,bottom,1.5f);}
 }
 void mouseDown(const MouseEvent& e)override{
  if(!clip)return;grabKeyboardFocus();auto pt=local(e);if(pt.x<margin||pt.x>=gridRight)return;
  auto s=stepAt(pt.x);if(s>=stepCount())return;
  stopFollow();cursor=s;ghost.reset();gestureId=-1;adding=dragged=eraseOnClick=false;
  if(pt.y>=lanes&&pt.y<lanes+5*laneH){int l=int((pt.y-lanes)/laneH);laneAction(l,s,std::fmod(pt.x-margin,col())<col()/2);return;}
  if(pt.y<top||pt.y>=bottom){select(-1);return;}
  int id=noteAt(pt,e.mods.isCtrlDown());origin=pt;
  if(valid(id)){
   select(id);before=clip->notes[id];
   if(e.mods.isPopupMenu()){menu(id);return;}
   if(e.mods.isAltDown()||(!pen()&&e.getNumberOfClicks()>1)){remove(id);return;}
   resizeNote=xAt(before.end)-pt.x<=std::min(8.f,std::max(2.f,(xAt(before.end)-xAt(before.start))*.35f));
   eraseOnClick=pen()&&!resizeNote;gestureId=id;ghost=before;listen(before);
  }else if(!e.mods.isPopupMenu()&&(pen()||e.getNumberOfClicks()>1)){
   before=newNote(s,key(pt.y));ghost=before;adding=true;resizeNote=false;listen(before);
  }else select(-1);
  repaint();
 }
 void mouseDrag(const MouseEvent& e)override{
  if(!clip||!ghost||!e.mouseWasDraggedSinceMouseDown())return;
  auto pt=local(e);auto n=before;
  int64_t dx=e.mods.isShiftDown()?int64_t(std::llround((pt.x-origin.x)*ticksPerStep()/col())):
     int64_t(std::llround(std::round((pt.x-origin.x)/col())*ticksPerStep()));
  if(resizeNote)n.end=jlimit(n.start+1,clip->length,n.end+dx);
  else{
   dx=jlimit(-n.start,clip->length-n.end,dx);n.start+=dx;n.end+=dx;
   n.pitch=jlimit(0,127,n.pitch+int(std::lround((origin.y-pt.y)/row())));
  }
  if(n.pitch!=ghost->pitch)listen(n);ghost=n;dragged=true;repaint();
 }
 void mouseUp(const MouseEvent&)override{
  if(!ghost)return;auto n=*ghost;ghost.reset();
  if(adding)apply({{-1,n}},n,clip->length);
  else if(eraseOnClick&&!dragged)remove(gestureId);
  else if(dragged)replace(gestureId,n);
  adding=eraseOnClick=dragged=false;gestureId=-1;repaint();
 }
 void mouseWheelMove(const MouseEvent&,const MouseWheelDetails& w)override{scrollPitch(w.deltaY>0?3:-3);}
 void menu(int id){
  PopupMenu m;m.addItem(1,"Delete note");m.addItem(2,"Copy note");m.addItem(3,"Slide into note");m.addItem(4,"Repeat x2");m.addItem(5,"Repeat x3");m.addItem(6,"Repeat x4");m.addItem(7,"Repeat x8");
  auto original=clip;Component::SafePointer<MidiSteps> safe(this);
  m.showMenuAsync(PopupMenu::Options().withTargetComponent(this),[safe,id,original](int result){if(!safe||!result||safe->clip!=original)return;
   if(result==1)safe->remove(id);if(result==2)safe->copyNote();if(result==3)safe->toggleSlide(id);
   if(result>=4){int counts[]={2,3,4,8};safe->repeat(id,counts[result-4]);}
  });
 }
 bool keyPressed(const KeyPress& k)override{
  if(!clip)return false;
  if(k.getKeyCode()=='B'&&!k.getModifiers().isAnyModifierKeyDown()){togglePen();return true;}
  if(k.getModifiers().isCommandDown()){
   if(k.getKeyCode()=='C'){copyNote();return true;}if(k.getKeyCode()=='V'){pasteNote();return true;}
   if(k.getKeyCode()=='Z'){if(k.getModifiers().isShiftDown())p.redo();else p.undo();return true;}
  }
  if(!valid(selected))return false;
  int code=k.getKeyCode();auto n=clip->notes[selected];
  if(code==KeyPress::deleteKey||code==KeyPress::backspaceKey){remove(selected);return true;}
  if(code==KeyPress::upKey||code==KeyPress::downKey){
   int d=(k.getModifiers().isShiftDown()?12:1)*(code==KeyPress::upKey?1:-1);n.pitch=jlimit(0,127,n.pitch+d);
  }else if(code==KeyPress::leftKey||code==KeyPress::rightKey){
   int64_t dx=(k.getModifiers().isAltDown()?1:std::max(int64_t(1),stepTick(1)))*(code==KeyPress::rightKey?1:-1);
   dx=jlimit(-n.start,clip->length-n.end,dx);n.start+=dx;n.end+=dx;
  }else return false;
  stopFollow();if(replace(selected,n)){setPage(n.start/(4*clip->ppq),false);if(n.pitch<lo||n.pitch>=lo+rows)scrollPitch(n.pitch-lo-rows/2);listen(n);}return true;
 }
};
