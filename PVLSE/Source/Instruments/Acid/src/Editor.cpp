#include "RollNotes.h"
#include "Editor.h"
#include "EmbeddedFont.h"
#include <map>
using namespace juce;
static Colour acid(0xffff633d),ink(0xff15191e),muted(0xff929da6),paper(0xffebe8de);
static Font font(float n,bool=false){static auto face=Typeface::createSystemTypefaceFor(pae::industrialFont,sizeof(pae::industrialFont));return Font(face).withHeight(n).withHorizontalScale(1.18f);}
PeerkLook::PeerkLook(){setColour(Slider::thumbColourId,acid);setColour(Slider::trackColourId,acid.withAlpha(.6f));setColour(Slider::backgroundColourId,Colour(0xff303b45));setColour(Slider::textBoxTextColourId,paper);setColour(Slider::textBoxOutlineColourId,Colours::transparentBlack);setColour(Slider::textBoxBackgroundColourId,Colours::transparentBlack);setColour(TextButton::buttonColourId,Colour(0xff252a2d));setColour(TextButton::buttonOnColourId,Colour(0xff70402e));setColour(TextButton::textColourOffId,paper);setColour(TextButton::textColourOnId,acid);setColour(ComboBox::backgroundColourId,Colour(0xff222b34));setColour(ComboBox::textColourId,paper);setColour(ComboBox::outlineColourId,Colour(0xff505e69));setColour(PopupMenu::backgroundColourId,Colour(0xff202831));setColour(PopupMenu::textColourId,paper);setColour(PopupMenu::highlightedBackgroundColourId,Colour(0xff633b2d));setColour(Label::textColourId,paper);}
Label* PeerkLook::createSliderTextBox(Slider&s){auto*l=LookAndFeel_V4::createSliderTextBox(s);l->setColour(Label::outlineColourId,Colours::transparentBlack);l->setColour(Label::backgroundColourId,Colours::transparentBlack);l->setColour(Label::textColourId,Colour(0xffd4d8da));l->setFont(font(14));return l;}
static void physicalButton(Graphics&g,Rectangle<float>r,bool active,bool down){
 Path shape;shape.startNewSubPath(r.getX(),r.getY());shape.lineTo(r.getRight()-5,r.getY());shape.lineTo(r.getRight(),r.getY()+5);shape.lineTo(r.getRight(),r.getBottom());shape.lineTo(r.getX(),r.getBottom());shape.closeSubPath();
 g.setColour(down?Colour(0xff3a454f):active?Colour(0xff3b2a27):Colour(0xff272e35));g.fillPath(shape);
 g.setColour(active?acid:Colour(0xff505b65));g.strokePath(shape,PathStrokeType(1));
 if(active){g.setColour(acid);g.fillRect(r.getX(),r.getY()+3,3.f,r.getHeight()-6);}
}
void PeerkLook::drawButtonBackground(Graphics&g,Button&b,const Colour&,bool over,bool down){physicalButton(g,b.getLocalBounds().toFloat().reduced(2),b.getToggleState()||over,down);}
void PeerkLook::drawButtonText(Graphics&g,TextButton&b,bool,bool){
 if(b.getName()=="presetPrevious" || b.getName()=="presetNext"){
  const auto centre=b.getLocalBounds().toFloat().getCentre();const float direction=b.getName()=="presetNext"?1.f:-1.f;
  const float size=b.getWidth()*.17f;Path arrow;
  arrow.startNewSubPath(centre.x-direction*size,centre.y-size);
  arrow.lineTo(centre.x+direction*size,centre.y);arrow.lineTo(centre.x-direction*size,centre.y+size);
  arrow.closeSubPath();g.setColour(acid);g.fillPath(arrow);return;
 }
 g.setFont(font(std::min(18.f,b.getHeight()*.48f)));g.setColour(b.getToggleState()?acid:paper);g.drawFittedText(b.getButtonText(),b.getLocalBounds().reduced(7,3),Justification::centred,1,.6f);}
Font PeerkLook::getComboBoxFont(ComboBox& b){
 if(b.getName()!="presets")return font(std::min(18.f,b.getHeight()*.42f));
 const float h=b.getHeight()*.65f;
 const auto base=font(h);const float width=base.getStringWidthFloat(b.getText());
 const float available=float(std::max(1,b.getWidth()-37));
 return width*.72f>available?base.withHeight(std::max(10.f,h*available/(width*.72f))):base;
}
void PeerkLook::positionComboBoxText(ComboBox&b,Label&label){label.setBounds(4,1,b.getWidth()-24,b.getHeight()-2);label.setFont(getComboBoxFont(b));label.setMinimumHorizontalScale(.7f);}
void PeerkLook::drawComboBox(Graphics&g,int w,int h,bool down,int,int,int,int,ComboBox&b){if(b.getName()=="presets"){g.setColour(Colour(0xff252e37));g.fillRect(0,0,w,h);}else physicalButton(g,Rectangle<float>(1,1,float(w-2),float(h-2)),false,down);g.setColour(acid.withAlpha(.8f));Path a;a.addTriangle(float(w-19),h*.43f,float(w-9),h*.43f,float(w-14),h*.64f);g.fillPath(a);}
void PeerkLook::drawRotarySlider(Graphics&g,int x,int y,int w,int h,float pos,float start,float end,Slider&slider){
 // Every part fits inside the supplied rotary area; labels occupy their own rows.
 float scale=std::max(.5f,slider.getHeight()/114.f);
 auto area=Rectangle<float>(float(x),float(y),float(w),std::max(1.f,h-20*scale)).reduced(11.f*scale);
 float size=std::min(area.getWidth(),area.getHeight());if(size<5)return;
 auto c=area.getCentre();float r=size*.5f,angle=start+pos*(end-start);
 for(int i=0;i<29;++i){float t=i/28.f,a=start+t*(end-start);g.setColour(t<=pos?acid:Colour(0xff414b54));
  g.drawLine(c.x+std::sin(a)*(r+4*scale),c.y-std::cos(a)*(r+4*scale),c.x+std::sin(a)*(r+7*scale),c.y-std::cos(a)*(r+7*scale),(i%7==0?2.f:1.3f)*scale);}
 Path body;for(int i=0;i<8;++i){float a=float(pae::pi*.125+i*pae::pi*.25),xx=c.x+std::sin(a)*r,yy=c.y-std::cos(a)*r;if(i==0)body.startNewSubPath(xx,yy);else body.lineTo(xx,yy);}body.closeSubPath();
 g.setColour(Colour(0xff101419));g.fillPath(body,AffineTransform::translation(0,2));
 g.setColour(Colour(0xff313b45));g.fillPath(body);g.setColour(Colour(0xff6a7782));g.strokePath(body,PathStrokeType(1));
 auto rotation=AffineTransform::rotation(angle,c.x,c.y);Path cap;
 for(int i=0;i<8;++i){float a=float(pae::pi*.125+i*pae::pi*.25),xx=c.x+std::sin(a)*r*.77f,yy=c.y-std::cos(a)*r*.77f;if(i==0)cap.startNewSubPath(xx,yy);else cap.lineTo(xx,yy);}cap.closeSubPath();
 g.setColour(Colour(0xff20272e));g.fillPath(cap,rotation);g.setColour(Colour(0xff87939c).withAlpha(.4f));g.strokePath(cap,PathStrokeType(.7f),rotation);
 Path pointer;pointer.addRectangle(c.x-r*.065f,c.y-r*.89f,r*.13f,r*.48f);g.setColour(paper);g.fillPath(pointer,rotation);
 g.setColour(acid);g.fillEllipse(c.x-2,c.y-2,4,4);
}
static String valueText(const char*id,double v){String s(id);if(s=="cutoff"||s=="loCross"||s=="hiCross"||s=="delayLow"||s=="delayHigh"||s=="lowMono"||s=="reverbLow"||s=="reverbHigh")return v>=1000?String(v/1000,2)+" kHz":String(int(v))+" Hz";
 if(s=="decay"||s=="slide"||s=="attack"||s=="release"||s=="accDecay")return String(v*1000,v<.01?1:0)+" ms";
 if(s=="output"||s=="lowGain"||s=="midGain"||s=="highGain")return String(v,1)+" dB";
 if(s=="reverbDecay")return String(v,2)+" s";
 if(s=="reverbPredelay")return String(v*1000,0)+" ms";
 if(s=="delayMode"){static const char*n[]={"STEREO","PING PONG","DUAL 3:2"};return n[pae::clamp(int(v),0,2)];}
 if(s.startsWith("bandType")){static const char*n[]={"CLASSIC","ASYMMETRIC","WAVEFOLD","HARD CLIP","DIODE","CRUSH"};return n[pae::clamp(int(v),0,5)];}
 if(s=="engineMode")return v>.5?"EVOLVE":"CLASSIC";
 if(s.endsWith("Length"))return v<.5?"FOLLOW":String(int(v))+" steps";
 if(s.startsWith("morph")&&s!="morphAmount")return v>.5?"ON":"OFF";
 if(s=="scaleEnabled")return v>.5?"ON":"OFF";
 if(s=="detune")return String(v,1)+" ct";if(s=="solo"){static const char*n[]={"OFF","LOW","MID","HIGH"};return n[pae::clamp(int(v),0,3)];}if(s=="autoGain"||s.endsWith("sync"))return v>.5?"ON":"OFF";if(s=="model")return v<.5?"DIODE":"TRANSISTOR";if(s=="quality")return String(1<<int(v))+"x";if(s=="wave")return v<.01?"SAW":v>.99?"PULSE":String(int(v*100))+"% PULSE";
 if(s.contains("shape")){static const char*names[]={"SINE","TRIANGLE","SAW","SQUARE","S&H","PUMP","PUMP SOFT","STUTTER","SAW STUT","RISE"};return names[pae::clamp(int(v),0,9)];}
 if(s.contains("dest")){static const char*names[]={"CUTOFF","RESONANCE","DRIVE","VOLUME","PITCH","PULSE WIDTH"};return names[pae::clamp(int(v),0,5)];}
 if(s=="delayTime"){static const char*names[]={"1/32","1/16","1/8 T","1/8","1/8 D","1/4","1/4 D","1/2"};return names[pae::clamp(int(v),0,7)];}
 if(s=="direction"){static const char*names[]={"FORWARD","REVERSE","PING PONG","RANDOM"};return names[pae::clamp(int(v),0,3)];}
 if(s=="rate"){static const char*names[]={"1/4","1/8","1/16","1/32","1/8 T","1/16 T"};return names[pae::clamp(int(v),0,5)];}
 if(s=="genScale"){static const char*names[]={"MINOR","MAJOR","PHRYGIAN","PENTATONIC"};return names[pae::clamp(int(v),0,3)];}
 if(s=="genRoot")return MidiMessage::getMidiNoteName(60+int(v),true,false,3);
 if(s=="repeatMode")return v<.5?"RATCHET":"AUDIO REPEAT";
 for(auto&sp:specs())if(s==sp.id){if(sp.integral)return String(int(v));if(sp.lo>=0&&sp.hi<=1)return String(int(std::round(v*100)))+"%";}
 return String(v,2);
}
class PeerkEditor::Dial:public Component{
public:PeerkProcessor&p;String id,label;Slider slider;std::unique_ptr<AudioProcessorValueTreeState::SliderAttachment>att;
 Dial(PeerkProcessor&pr,const char*name):p(pr),id(name){for(auto&s:specs())if(id==s.id)label=s.label;addAndMakeVisible(slider);slider.setName(id);slider.setSliderStyle(Slider::RotaryHorizontalVerticalDrag);slider.setTextBoxStyle(Slider::TextBoxBelow,false,104,18);slider.setRotaryParameters(float(pae::pi*1.25),float(pae::pi*2.75),true);if(id=="intensity"){slider.setSliderStyle(Slider::LinearHorizontal);slider.setTextBoxStyle(Slider::TextBoxRight,false,43,18);}slider.setPopupMenuEnabled(false);slider.onDragStart=[this]{p.snapshot();};slider.setTooltip(label+" / double click: reset / right-click label: MIDI learn");att=std::make_unique<AudioProcessorValueTreeState::SliderAttachment>(p.state,id,slider);slider.textFromValueFunction=[this](double v){return valueText(id.toRawUTF8(),v);};slider.valueFromTextFunction=[this](const String&s){double v=s.getDoubleValue();if(s.containsIgnoreCase("khz"))v*=1000;else if(s.containsIgnoreCase("ms"))v/=1000;else if(s.contains("%"))v/=100;return v;};slider.updateText();}
 void resized()override{
  bool linear=id=="intensity";float scale=getHeight()/(linear?30.f:114.f);
  int labelHeight=std::max(10,int(14*scale));slider.setBounds(linear?getLocalBounds().withTrimmedTop(labelHeight):getLocalBounds());
  slider.setTextBoxStyle(linear?Slider::TextBoxRight:Slider::TextBoxBelow,false,linear?std::max(30,int(43*scale)):std::min(int(112*scale),getWidth()-8),std::max(12,int(18*scale)));
  for(auto*child:slider.getChildren())if(auto*l=dynamic_cast<Label*>(child))l->setFont(font(std::max(10.f,14*scale)));
 }
 void paint(Graphics&g)override{
  bool linear=id=="intensity";float scale=getHeight()/(linear?30.f:114.f);
  g.setFont(font(linear?std::max(10.f,12*scale):std::min(17.f,17*scale),true));g.setColour(paper);
  g.drawText(label,0,linear?0:int(getHeight()-41*scale),getWidth(),linear?std::max(10,int(14*scale)):int(21*scale),Justification::centred);
 }
 void mouseDown(const MouseEvent&e)override{if(e.mods.isPopupMenu()){PopupMenu m;m.addItem(1,"MIDI Learn");m.addItem(2,"Clear MIDI mapping");Component::SafePointer<Dial>safe(this);m.showMenuAsync(PopupMenu::Options().withTargetComponent(this),[safe](int n){if(!safe)return;int ix=0;for(auto&s:specs()){if(safe->id==s.id)break;++ix;}if(n==1)safe->p.midiLearn=ix;if(n==2)for(auto&cc:safe->p.ccMap)if(cc==ix)cc=-1;});}}
};
class PeerkEditor::Face:public Component{
 PeerkProcessor&p;float down=0,mood=0;Point<float>mouse{};
public:explicit Face(PeerkProcessor&pr):p(pr){setMouseCursor(MouseCursor::UpDownResizeCursor);setTitle("INTENSITY");setDescription("Drag up to increase intensity. Shift for fine adjustment.");}
 void paint(Graphics&g)override{
  g.addTransform(AffineTransform::scale(getWidth()/224.f,getHeight()/290.f));
  float target=pae::clamp(p.get("intensity")+(1-p.get("intensity"))*(p.get("drive")*.08f+p.get("resonance")*.04f),0.f,1.f);
  mood+=(target-mood)*.23f;float a=mood,hit=p.get("reducedMotion")?0:pae::clamp(p.accentLevel.load(),0.f,1.f);
  g.setColour(Colour(0xff53606c));g.drawLine(10,18,10,40,1);g.drawLine(10,18,31,18,1);g.drawLine(214,18,193,18,1);g.drawLine(214,18,214,40,1);
  g.drawLine(10,239,10,219,1);g.drawLine(10,239,31,239,1);g.drawLine(214,239,193,239,1);g.drawLine(214,239,214,219,1);
  g.saveState();g.addTransform(AffineTransform::rotation(-a*.075f,112,125));
  // Solid, clean smiley: no distressed outline, teeth, drips or borrowed artwork.
  g.setColour(Colour(0xff0e1216));g.fillEllipse(26,43+hit,176,176);
  g.setColour(paper.interpolatedWith(acid,pae::clamp((a-.35f)/.65f,0.f,1.f)*.98f));g.fillEllipse(24,39,176,176);
  g.setColour(ink);g.drawEllipse(24,39,176,176,1.5f);
  g.saveState();Path eyes;
  eyes.startNewSubPath(61,76-a*8);eyes.lineTo(101,76+a*25);eyes.lineTo(101,124);eyes.lineTo(61,124);eyes.closeSubPath();
  eyes.startNewSubPath(163,76-a*8);eyes.lineTo(123,76+a*25);eyes.lineTo(123,124);eyes.lineTo(163,124);eyes.closeSubPath();g.reduceClipRegion(eyes);
  g.setColour(ink);g.fillRoundedRectangle(70,83,19,30-a*5,9);g.fillRoundedRectangle(135,83,19,30-a*5,9);g.restoreState();
  if(a>.35f){g.setColour(ink.withAlpha(pae::clamp((a-.35f)*1.8f,0.f,1.f)));g.drawLine(64,75-a*7,98,75+a*25,5);g.drawLine(160,75-a*7,126,75+a*25,5);}
  Path smile;float edge=145+a*17,centre=190-a*64;smile.startNewSubPath(65,edge);smile.quadraticTo(112,centre,159,edge);g.setColour(ink);g.strokePath(smile,PathStrokeType(9,PathStrokeType::curved,PathStrokeType::rounded));
  // Three offset registration dots form the character's own small cheek mark.
  for(int i=0;i<3;++i){g.setColour(ink.withAlpha(.7f));g.fillRect(43.f+i*6,128.f+i*3,3.f,3.f);}
  g.restoreState();
  g.setColour(muted);g.setFont(font(12));g.drawText("PEERK / INTENSITY",22,248,180,19,Justification::centred);
  for(int i=0;i<20;++i){g.setColour(i/20.f<p.get("intensity")?acid:Colour(0xff3c4751));g.fillRect(32+i*8,276,5,3);}
 }
 void mouseDown(const MouseEvent&)override{down=p.get("intensity");p.snapshot();p.state.getParameter("intensity")->beginChangeGesture();}
 void mouseDrag(const MouseEvent&e)override{float v=pae::clamp(down-e.getDistanceFromDragStartY()*(e.mods.isShiftDown()?.001f:.005f),0.f,1.f);p.state.getParameter("intensity")->setValueNotifyingHost(v);repaint();}
 void mouseUp(const MouseEvent&)override{p.state.getParameter("intensity")->endChangeGesture();}
 void mouseDoubleClick(const MouseEvent&)override{p.set("intensity",.2f);}
};
class PeerkEditor::Sequence : public Component {
 PeerkProcessor& p;
 int page=0, selected=-1, dragStart=-1, dragBank=0, mouseStep=-1;
 int lastDragPitch=-1;
 bool resizeDrag=false, drawing=false, hasSnapshot=false, pendingErase=false;
 pae::Pattern original{};
 static constexpr int left=78, top=30, rowH=18, gridH=12*rowH, lanes=252, laneH=28;
 int length() const { return int(p.get("length")); }
 int columns() const { return pae::clamp(length()-page*16,1,16); }
 float cw() const { return 1120.f/columns(); }
 Point<float> local(const MouseEvent& e) const { return {e.x*1218.f/getWidth(),e.y*400.f/getHeight()}; }
 int index(float x) const { return x>=left && x<1198 ? page*16+int((x-left)/cw()) : -1; }
 int key(float y) const { return pae::clamp(11-int((y-top)/rowH),0,11); }
 bool editable() {
  if(p.get("morphEnabled")<.5f)return true;
  p.status="BAKE morph or switch MORPH OFF to edit"; return false;
 }
 void snapshotOnce(){ if(!hasSnapshot){p.snapshot();hasSnapshot=true;} }
 void commit(const pae::Pattern& pat){snapshotOnce();p.putPattern(dragBank,pat);repaint();}
 int source(const pae::Pattern& pat,int ix)const{
  return pat[ix].gate==2 ? pae::roll::start(pat,ix) : ix;
 }
 void changeOctave(int ix,int delta) {
  auto pat=p.pattern(int(p.get("pattern")));
  const int bank=int(p.get("pattern")), owner=source(pat,ix), before=pat[owner].note;
  p.snapshot();pae::roll::transpose(pat,ix,length(),delta);
  p.putPattern(bank,pat);
  if(pat[owner].gate==1 && pat[owner].note!=before)p.auditionStep(bank,owner);
  repaint();
 }
 void menu(int bank,int ix) {
  PopupMenu m; m.addItem(1,"Rest / remove note");m.addItem(2,"Lock cutoff");m.addItem(3,"Lock decay");
  m.addItem(4,"Lock drive");m.addItem(5,"Clear locks");m.addItem(6,"Protect note in morph",true,p.morphLocks[ix]);
  for(int prob:{25,50,75,100})m.addItem(100+prob,"Probability "+String(prob)+"%");
  Component::SafePointer<Sequence> safe(this);
  m.showMenuAsync(PopupMenu::Options().withTargetComponent(this),[safe,bank,ix](int id){
   if(!safe||!id)return;auto& processor=safe->p;
   if(id==6){processor.snapshot();processor.morphLocks[ix]=!processor.morphLocks[ix];safe->repaint();return;}
   if(!safe->editable())return;
   processor.snapshot();auto& step=processor.bank[bank][ix];
   if(id==1){auto pat=processor.pattern(bank);pae::roll::erase(pat,safe->source(pat,ix),safe->length());processor.putPattern(bank,pat);}
   if(id==2)step.cutoff=processor.get("cutoff");
   if(id==3)step.decay=processor.get("decay");
   if(id==4)step.drive=processor.get(processor.get("engineMode")>.5f?"postDrive":"drive");
   if(id==5){step.cutoff=-1;step.decay=-1;step.drive=-1;}
   if(id>=100)step.probability=id-100;safe->repaint();
  });
 }
public:
 explicit Sequence(PeerkProcessor& processor):p(processor){setName("pianoRoll");setWantsKeyboardFocus(true);}
 void setPage(int n){page=pae::clamp(n,0,(length()-1)/16);selected=-1;repaint();}
 void toggleDraw(){drawing=!drawing;repaint();}
 bool isDrawing()const{return drawing;}
 void paint(Graphics& g)override{
  if(getNumChildComponents()&&getChildComponent(0)->isVisible())return;
  g.addTransform(AffineTransform::scale(getWidth()/1218.f,getHeight()/400.f));g.fillAll(Colour(0xff151c23));
  const auto pat=p.effectivePattern(int(p.get("pattern")));
  const int mask=pae::resolvedScaleMask(int(p.get("scaleMask")),int(p.get("genScale")));
  for(int row=0;row<12;++row){
   int pc=11-row,y=top+row*rowH;bool black=(0x54a & (1<<pc))!=0;
   g.setColour(black?Colour(0xff1b222a):Colour(0xff242e38));g.fillRect(left,y,1120,rowH-1);
   if(p.get("scaleEnabled")>.5f && pae::inScale(pc,int(p.get("genRoot")),mask)){g.setColour(acid.withAlpha(.06f));g.fillRect(left,y,1120,rowH-1);}
   g.setColour(black?Colour(0xff303d48):Colour(0xffc4ccd0));g.fillRect(1,y,left-2,rowH-1);
   g.setColour(black?paper:ink);g.setFont(font(13));g.drawText(MidiMessage::getMidiNoteName(pc,true,false,3),4,y,left-14,rowH,Justification::centredRight);
  }
  const int playing=p.soundingPattern==int(p.get("pattern"))?p.step.load():-1;
  for(int col=0;col<columns();++col){
   int ix=page*16+col;float x=left+col*cw();const auto& step=pat[ix];int owner=source(pat,ix);
   g.setColour(ix==playing?acid:muted);g.setFont(font(12));g.drawText(String(ix+1)+(p.morphLocks[ix]?" *":""),int(x),2,int(cw()),24,Justification::centred);
   g.setColour(Colour(0xff4c5e6b));g.drawVerticalLine(int(x),top,top+gridH);
   if(step.gate){
    const int midi=pat[owner].note;const int y=top+(11-midi%12)*rowH;
    auto bounds=Rectangle<float>(x+1,y+2,cw()-2,float(rowH-4));
    g.setColour(pat[owner].accent?acid:Colour(0xffb1bbc2));g.fillRect(bounds);
    g.setColour(ink);g.setFont(font(11));if(step.gate!=2||col==0)g.drawText(MidiMessage::getMidiNoteName(midi,true,true,3),bounds.toNearestInt().reduced(3,0),Justification::centredLeft);
    if(ix+1==length()||pat[ix+1].gate!=2)g.drawVerticalLine(int(bounds.getRight()-4),bounds.getY()+2,bounds.getBottom()-2);
    if(owner==selected){g.setColour(paper);g.drawRect(bounds,1.5f);}
   }
   const char* labels[]={"OCTAVE","ACCENT","SLIDE","REPEAT","GATE"};
   for(int row=0;row<5;++row){
    int y=lanes+row*laneH;int oct=pae::roll::octave(pat[owner].note);
    String txt;bool active=false;
    switch(row){
     case 0:txt=(oct>0?"+":"")+String(oct);active=oct!=0;break;
     case 1:txt=step.accent?"ON":"-";active=step.accent;break;
     case 2:txt=step.slide?"ON":"-";active=step.slide;break;
     case 3:txt=String(step.repeat);active=step.repeat>1;break;
     default:txt=step.gate==0?"REST":step.gate==2?"TIE":"NOTE";active=step.gate!=0;
    }
    auto r=Rectangle<float>(x+2,float(y),cw()-4,23);
    physicalButton(g,r,active,false);g.setColour(active?acid:muted);g.setFont(font(12));
    g.drawText(txt,r.toNearestInt(),Justification::centred);
    if(row==0){auto half=r.toNearestInt().reduced(4,0);g.drawText("-",half,Justification::centredLeft);g.drawText("+",half,Justification::centredRight);}
    if(col==0){g.setColour(muted);g.drawText(labels[row],1,y,left-7,23,Justification::centredRight);}
   }
  }
  if(playing>=page*16&&playing<page*16+columns()){
   const float phase=p.stepPhase;float x=left+(playing-page*16+(p.get("direction")==1?1-phase:phase))*cw();
   g.setColour(acid);g.drawLine(x,top,x,top+gridH,1.5f);
  }
 }
 void mouseDown(const MouseEvent& e)override{
  auto pos=local(e);int ix=index(pos.x);if(ix<0||ix>=length())return;
  grabKeyboardFocus();dragStart=-1;pendingErase=false;hasSnapshot=false;dragBank=int(p.get("pattern"));
  if(e.mods.isPopupMenu()){menu(dragBank,ix);return;}
  if(!editable())return;
  original=p.pattern(dragBank);auto pat=original;int owner=source(pat,ix);
  float offset=pos.x-left-(ix%16)*cw();
  if(pos.y>=lanes&&pos.y<lanes+5*laneH){
   int lane=int((pos.y-lanes)/laneH);auto& step=pat[ix];
   if(lane==0){changeOctave(ix,offset<cw()*.5f?-1:1);return;}
   if(lane==1)step.accent=!step.accent;
   if(lane==2)step.slide=!step.slide;
   if(lane==3)step.repeat=step.repeat==1?2:step.repeat==2?3:step.repeat==3?4:step.repeat==4?8:1;
   if(lane==4)step.gate=(step.gate+1)%3;
   commit(pat);return;
  }
  if(pos.y<top||pos.y>=top+gridH)return;
  bool hit=pat[ix].gate&&pat[owner].note%12==key(pos.y);
  if(hit&&(e.mods.isAltDown()||(!drawing&&e.getNumberOfClicks()==2))){
   pae::roll::erase(pat,owner,length());selected=-1;commit(pat);return;
  }
  if(!hit){
   selected=-1;
   if(e.mods.isAltDown()||(!drawing&&e.getNumberOfClicks()<2)){repaint();return;}
   if(pat[ix].gate==1)pae::roll::erase(pat,ix,length());
   // A resting step retains its own octave, including an explicit OCT edit.
   pat[ix].note=pae::clamp(pae::roll::pitch(key(pos.y),pae::roll::octave(pat[ix].note)),0,127);
   pat[ix].gate=1;owner=ix;commit(pat);original=pat;
   p.auditionStep(dragBank,ix);
  }
  selected=dragStart=owner;mouseStep=ix;lastDragPitch=pat[owner].note;
  resizeDrag=hit&&ix+1==pae::roll::end(pat,owner,length())&&offset>cw()-9;
  pendingErase=hit&&drawing&&!resizeDrag;
  repaint();
 }
 void mouseDrag(const MouseEvent& e)override{
  if(dragStart<0||!e.mouseWasDraggedSinceMouseDown()||dragBank!=int(p.get("pattern"))||!editable())return;
  pendingErase=false;auto pos=local(e);int ix=index(pos.x);if(ix<0||ix>=length())return;
  auto pat=original;
  if(resizeDrag)pae::roll::resize(pat,dragStart,ix,length());
  else {
   const int count=pae::roll::end(original,dragStart,length())-dragStart;
   const int dest=pae::clamp(dragStart+ix-mouseStep,0,length()-count);
   const int sourcePitch=original[dragStart].note;
   const int midi=pae::clamp(pae::roll::pitch(key(pos.y),pae::roll::octave(sourcePitch)),0,127);
   pae::roll::erase(pat,dragStart,length());
   for(int j=dest;j<dest+count;++j)if(pat[j].gate==1)pae::roll::erase(pat,j,length());
   for(int j=0;j<count;++j){pat[dest+j]=original[dragStart+j];pat[dest+j].note=midi;}
   selected=dest;
  }
  commit(pat);
  if(!resizeDrag && pat[selected].note!=lastDragPitch){
   lastDragPitch=pat[selected].note;
   p.auditionStep(dragBank,selected);
  }
 }
 void mouseUp(const MouseEvent&)override{
  if(pendingErase&&dragStart>=0&&dragBank==int(p.get("pattern"))&&editable()){
   auto pat=original;pae::roll::erase(pat,dragStart,length());commit(pat);selected=-1;
  }
  dragStart=-1;pendingErase=false;
 }
 bool keyPressed(const KeyPress& k)override{
  if(k.getKeyCode()=='B'&&!k.getModifiers().isAnyModifierKeyDown()){toggleDraw();return true;}
  if(selected<0||selected>=length()||!editable())return false;
  if(k==KeyPress::deleteKey||k==KeyPress::backspaceKey){
   auto bank=int(p.get("pattern"));auto pat=p.pattern(bank);p.snapshot();pae::roll::erase(pat,selected,length());p.putPattern(bank,pat);selected=-1;repaint();return true;
  }
  if(k.getModifiers().isShiftDown()&&(k.getKeyCode()==KeyPress::upKey||k.getKeyCode()==KeyPress::downKey)){
   changeOctave(selected,k.getKeyCode()==KeyPress::upKey?1:-1);return true;
  }
  return false;
 }
};

#include "MidiStepEditor.h"

PeerkEditor::PeerkEditor(PeerkProcessor&pr):AudioProcessorEditor(pr),p(pr){setLookAndFeel(&look);setSize(1280,1024);setResizable(true,true);setResizeLimits(960,768,1920,1536);getConstrainer()->setFixedAspectRatio(1280./1024.);metal=Image(Image::RGB,1280,1024,true);
 {Image::BitmapData data(metal,Image::BitmapData::writeOnly);Random grain(73519);
 for(int y=0;y<1024;++y)for(int x=0;x<1280;++x){int n=grain.nextInt(3)-1;data.setPixelColour(x,y,Colour(uint8(24+n),uint8(29+n),uint8(35+n)));}}
 {Graphics surface(metal);surface.setColour(Colour(0xff596775).withAlpha(.13f));
 for(int y=8;y<1024;y+=8)for(int x=8;x<1280;x+=8)surface.fillRect(x,y,1,1);
 surface.setColour(Colour(0xff8995a0).withAlpha(.08f));for(int x=32;x<1280;x+=84)surface.drawVerticalLine(x,130,1000);
 surface.setColour(Colour(0xff14191f));surface.fillRect(32,22,1216,108);
 surface.setColour(Colour(0xff606e7a));surface.drawHorizontalLine(129,32,1248);
 surface.setColour(acid);surface.fillRect(32,22,4,108);
 for(int i=0;i<18;++i){surface.setColour(i%3?Colour(0xff75818c):acid);surface.fillRect(1140+i*5,1007,i%3?1:3,6);}}

 face=std::make_unique<Face>(p);addAndMakeVisible(*face);sequence=std::make_unique<Sequence>(p);addAndMakeVisible(*sequence);intensity=std::make_unique<Dial>(p,"intensity");output=std::make_unique<Dial>(p,"output");addAndMakeVisible(*intensity);addAndMakeVisible(*output);
 presets.setName("presets");
 presets.setWantsKeyboardFocus(true);
 presets.setTextWhenNothingSelected("0.4.4 / SAVED SESSION");
 rebuildPresetMenu();
 presets.step=[this](int direction){
  const int count=p.getNumPrograms();
  const int current=p.visibleProgram();
  const bool inBank=current>=0 && (!p.legacySelection || current>=p.fm1PresetCount());
  const int origin=inBank?current:(direction>0?-1:0);
  selectFactoryPreset((origin+direction+count)%count);
 };
 presets.onChange=[this]{const int id=presets.getSelectedId();if(id>0&&id<=p.getNumPrograms())selectFactoryPreset(id-1);};
 addAndMakeVisible(presets);syncFactorySelector();

 for(int i=0;i<16;++i)patterns.addItem("P"+String(i+1).paddedLeft('0',2),i+1);patterns.setSelectedId(int(p.get("pattern"))+1,dontSendNotification);patterns.onChange=[this]{p.set("pattern",float(patterns.getSelectedId()-1));};addAndMakeVisible(patterns);
 length.setName("length");length.setEditableText(true);for(int n=1;n<=64;++n)length.addItem(String(n)+" steps",n);length.setSelectedId(int(p.get("length")),dontSendNotification);length.onChange=[this]{int n=pae::clamp(length.getText().getIntValue(),1,64);p.snapshot();p.set("length",float(n));sequence->setPage(0);pages.setSelectedId(1,dontSendNotification);};addAndMakeVisible(length);
 mode.addItemList({"HOST","KEY","MIDI"},1);mode.setSelectedId(int(p.get("mode"))+1,dontSendNotification);mode.onChange=[this]{p.set("mode",float(mode.getSelectedId()-1));};addAndMakeVisible(mode);
 for(int i=0;i<4;++i)pages.addItem(String(i*16+1)+" - "+String(i*16+16),i+1);pages.setSelectedId(1,dontSendNotification);pages.onChange=[this]{sequence->setPage(pages.getSelectedId()-1);};addAndMakeVisible(pages);
 const char*names[]={"SYNTH","DIST","MOD","ECHO","REVERB","EVOLVE"};for(int i=0;i<6;++i){tabs[i].setButtonText(names[i]);tabs[i].onClick=[this,i]{showTab(i);};addAndMakeVisible(tabs[i]);}
 auto button=[this](TextButton&b,const char*name,std::function<void()>fn){b.setButtonText(name);b.onClick=std::move(fn);addAndMakeVisible(b);};
 for(auto* arrow:{&previousPreset,&nextPreset}){
  const int direction=arrow==&previousPreset?-1:1;
  arrow->setName(direction<0?"presetPrevious":"presetNext");
  arrow->setTitle(direction<0?"Previous preset":"Next preset");
  button(*arrow,direction<0?"<":">",[this,direction]{presets.step(direction);presets.grabKeyboardFocus();});
 }
 button(globalRandom,"RANDOM",[this]{if(showingClip){if(midiSteps->vary(false))p.randomiseAll(true);return;}p.randomiseAll();sequence->repaint();});
 globalRandom.setName("globalRandom");globalRandom.setTooltip("New acid sound and forward phrase, using the current length, rate and scale");
 generate.setName("sequenceRandom");generate.setTooltip("Random sequence with the current sound");
 midiSteps=std::make_unique<MidiSteps>(p,[this]{return sequence->isDrawing();},[this]{sequence->toggleDraw();});sequence->addChildComponent(*midiSteps);
 trance.setName("tranceBank");trance.setTextWhenNothingSelected("TRANCE MIDI / 75");trance.setWantsKeyboardFocus(true);
 for(int i=0;i<int(std::size(pae::tranceBank));++i)trance.addItem(String::fromUTF8(pae::tranceBank[i].title),i+1);
 trance.onChange=[this]{if(trance.getSelectedId()>0){p.loadTrance(trance.getSelectedId()-1);syncClip(true);}};
 trance.step=[this](int d){
  auto clip=p.currentClip();int n=int(std::size(pae::tranceBank));
  int origin=clip&&clip->bankIndex>=0?clip->bankIndex:(d>0?-1:0);
  p.loadTrance((origin+d+n)%n);syncClip(true);
 };
 addAndMakeVisible(trance);
 button(trancePrev,"<",[this]{trance.step(-1);trance.grabKeyboardFocus();});
 button(tranceNext,">",[this]{trance.step(1);trance.grabKeyboardFocus();});
 button(closeClip,"EXIT MIDI",[this]{p.leaveClip();syncClip();});
 clipDetails.setFont(font(14));clipDetails.setColour(Label::textColourId,acid);clipDetails.setJustificationType(Justification::centredRight);addChildComponent(clipDetails);
 button(acidLibraryButton,"ACID LIBRARY / 31",[this]{acidLibraryMenu();});
 acidLibraryButton.setTooltip("Load an FM1 sequence with the current sound, in its original or selected scale.");
 button(captureA,"CAPTURE A",[this]{p.captureScene(0);});button(captureB,"CAPTURE B",[this]{p.captureScene(1);});
 button(recallA,"A",[this]{if(p.sceneValid[0]&&p.sceneValid[1]){p.snapshot();p.set("morphAmount",0);p.set("morphEnabled",1);}else p.status="Capture both A and B first";});
 button(recallB,"B",[this]{if(p.sceneValid[0]&&p.sceneValid[1]){p.snapshot();p.set("morphAmount",1);p.set("morphEnabled",1);}else p.status="Capture both A and B first";});button(bake,"BAKE TO PATTERN",[this]{p.bakeMorph();});
 button(preview,"PLAY",[this]{p.preview=!p.preview.load();});button(generate,"RANDOM",[this]{if(showingClip){midiSteps->vary(false);return;}p.randomise(false);sequence->repaint();});button(mutate,"MUTATE",[this]{if(showingClip){midiSteps->vary(true);return;}p.randomise(true);sequence->repaint();});button(undo,"UNDO",[this]{p.undo();});button(redo,"REDO",[this]{p.redo();});button(save,"SAVE",[this]{fileAction(0);});button(load,"LOAD",[this]{fileAction(1);});button(midiIn,"MIDI IN",[this]{fileAction(2);});button(midiOut,"MIDI OUT",[this]{fileAction(3);});button(wavOut,"WAV",[this]{fileAction(4);});button(more,"MORE",[this]{advanced();});button(copy,"COPY",[this]{if(showingClip){midiSteps->copyNote();return;}clipboard=p.pattern(int(p.get("pattern")));hasClipboard=true;p.status="Pattern copied";});button(paste,"PASTE",[this]{if(showingClip){midiSteps->pasteNote();return;}if(hasClipboard){p.snapshot();p.putPattern(int(p.get("pattern")),clipboard);}});
 button(lockSound,"LOCK SOUND",[this]{p.lockSound=!p.lockSound;lockSound.setToggleState(p.lockSound,dontSendNotification);});button(lockPattern,"LOCK PATTERN",[this]{p.lockPattern=!p.lockPattern;lockPattern.setToggleState(p.lockPattern,dontSendNotification);});
 button(waveMode,"SAW",[this]{p.snapshot();p.set("wave",p.get("wave")<.5f?1.f:0.f);});button(filterMode,"DIODE",[this]{p.snapshot();p.set("model",p.get("model")<.5f?1.f:0.f);});button(retroMode,"RETRO",[this]{p.snapshot();p.set("retro",p.get("retro")>.01f?0.f:.35f);});button(distGenerate,"GENERATE DISTORTION",[this]{p.randomiseDist();});for(auto id:{"rate","swing","gate","root","direction","slide"}){auto d=std::make_unique<Dial>(p,id);addAndMakeVisible(*d);seqDials.push_back(std::move(d));}
 scaleRoot.setName("scaleRoot");for(int i=0;i<12;++i)scaleRoot.addItem(MidiMessage::getMidiNoteName(60+i,true,false,3),i+1);lastSyncedScaleRoot=int(p.get("genRoot"));scaleRoot.setSelectedId(lastSyncedScaleRoot+1,dontSendNotification);scaleRoot.onChange=[this]{p.snapshot();p.set("genRoot",float(scaleRoot.getSelectedId()-1));lastSyncedScaleRoot=int(p.get("genRoot"));};addAndMakeVisible(scaleRoot);
 button(scaleSelect,"SCALE",[this]{scaleMenu();});button(scaleLock,"SCALE ON",[this]{p.snapshot();p.set("scaleEnabled",p.get("scaleEnabled")>.5f?0.f:1.f);});button(drawNotes,"PEN",[this]{sequence->toggleDraw();});scaleSelect.setName("scaleSelect");scaleLock.setName("scaleLock");
 button(audition,"AUDITION",[this]{p.auditionEnabled=!p.auditionEnabled.load();audition.setToggleState(p.auditionEnabled.load(),dontSendNotification);});
 audition.setName("noteAudition");audition.setTooltip("Hear notes as you draw or change their pitch.");
 const char*types[]={"bandTypeLow","bandTypeMid","bandTypeHigh"};for(int j=0;j<3;++j){bandTypes[j].addItemList({"CLASSIC","ASYMMETRIC","WAVEFOLD","HARD CLIP","DIODE","CRUSH"},1);bandTypes[j].setSelectedId(int(p.get(types[j]))+1,dontSendNotification);bandTypes[j].onChange=[this,j]{const char*ids[]={"bandTypeLow","bandTypeMid","bandTypeHigh"};p.snapshot();p.set(ids[j],float(bandTypes[j].getSelectedId()-1));};addAndMakeVisible(bandTypes[j]);}
 for(auto id:{"bandBiasLow","bandShapeLow","bandBiasMid","bandShapeMid","bandBiasHigh","bandShapeHigh"}){auto d=std::make_unique<Dial>(p,id);addAndMakeVisible(*d);bandDials.push_back(std::move(d));}
 button(distCompare,"B / FX",[this]{p.set("distBypass",p.get("distBypass")>.5f?0.f:1.f);});
 info.setFont(font(11));info.setColour(Label::textColourId,muted);addAndMakeVisible(info);showTab(0);startTimerHz(60);timerCallback();
}
PeerkEditor::~PeerkEditor(){if(scaleWindow)delete scaleWindow.getComponent();if(settingsWindow)delete settingsWindow.getComponent();stopTimer();setLookAndFeel(nullptr);}
void PeerkEditor::acidLibraryMenu(){
 PopupMenu menu,original,adapted;menu.addSectionHeader("ACID LIBRARY / FM1");
 for(int i=0;i<p.fm1PresetCount();++i){
  const int id=i+1;String label=p.getProgramName(i)+" / "+String(p.factoryStepCount(i))+" steps";
  original.addItem(id,label);adapted.addItem(100+id,label);
 }
 menu.addSubMenu("ORIGINAL NOTES",original);menu.addSubMenu("ADAPT TO CURRENT SCALE",adapted);
 menu.showMenuAsync(PopupMenu::Options().withTargetComponent(&acidLibraryButton),[safe=Component::SafePointer<PeerkEditor>(this)](int choice){
  if(!safe||choice==0)return;bool adapt=choice>100;safe->p.loadAcidSequence(choice-(adapt?101:1),adapt);
  safe->sequence->setPage(0);safe->pages.setSelectedId(1,dontSendNotification);
 });
}
void PeerkEditor::showTab(int n){tab=n;for(int i=0;i<6;++i)tabs[i].setToggleState(i==n,dontSendNotification);dials.clear();static const char*ids[6][12]={
 {"drive","cutoff","resonance","env","decay","accent","body","detune","oscB","attack","accDecay","accSweep"},
 {"lowDrive","midDrive","highDrive","character","distMix","autoGain","loCross","hiCross","lowGain","midGain","highGain","solo"},
 {"lfo1rate","lfo1depth","lfo1shape","lfo1dest","lfo1phase","lfo1sync","lfo2rate","lfo2depth","lfo2shape","lfo2dest","lfo2phase","lfo2sync"},
 {"delayMix","delayTime","delayFeedback","delayLow","delayHigh","delayWidth","duck","delayMode","delayMod","delayColour","delaySync","quality"},
 {"reverbMix","reverbDecay","reverbSize","reverbPredelay","reverbDamping","reverbDiffusion","reverbLow","reverbHigh","reverbWidth","reverbDuck","reverbMod","reverbEarly"},
 {"engineMode","preDrive","postDrive","feedback","envCurve","slideCurve","envMemory","morphAmount","accentLength","slideLength","timbreLength","morphEnabled"}};
 for(auto id:ids[n]){auto d=std::make_unique<Dial>(p,id);addAndMakeVisible(*d);dials.push_back(std::move(d));}resized();repaint();}
static void distortionCell(Graphics&g,Rectangle<float>r,float heat,int type,float drive,float bias,float shape){
 g.setColour(Colour(0xff19232c));g.fillRect(r);g.setColour(Colour(0xff596b78));g.drawRect(r,2);g.setColour(acid);g.setFont(font(14));g.drawText("SHAPER / TRANSFER",r.toNearestInt().withHeight(27),Justification::centred);
 auto graph=r.withTrimmedTop(206).reduced(10,7);g.setColour(Colour(0xff364956));for(int i=1;i<4;++i){g.drawHorizontalLine(int(graph.getY()+graph.getHeight()*i/4),graph.getX(),graph.getRight());g.drawVerticalLine(int(graph.getX()+graph.getWidth()*i/4),graph.getY(),graph.getBottom());}
 Path curve;for(int i=0;i<160;++i){float x=i/159.f,v=pae::shapeSample(x*2-1,type,1+drive*15,bias,shape);float y=graph.getCentreY()-pae::clamp(v,-1.5f,1.5f)*graph.getHeight()*.31f;if(i==0)curve.startNewSubPath(graph.getX()+x*graph.getWidth(),y);else curve.lineTo(graph.getX()+x*graph.getWidth(),y);}g.setColour(acid.withAlpha(.9f));g.strokePath(curve,PathStrokeType(1.5f));
 for(int i=0;i<20;++i){g.setColour(i/20.f<heat?acid:Colour(0xff33424e));g.fillRect(r.getX()+9+i*(r.getWidth()-18)/20,r.getBottom()-8,(r.getWidth()-18)/20-3,3.f);}
}
void PeerkEditor::paint(Graphics&g){float sc=getWidth()/1280.f;g.addTransform(AffineTransform::scale(sc));g.drawImageAt(metal,0,0);
 g.setColour(paper);g.setFont(font(45,true));g.drawText("Peerk",50,32,185,48,Justification::left);g.setFont(font(24,true));g.drawText("Acid Engine",50,76,192,30,Justification::left);
 g.setColour(acid);g.setFont(font(10));g.drawText("SYNTHESIZER  /  0.4.9",51,108,201,13,Justification::left);
 g.setColour(Colour(0xff252e37));g.fillRect(351,33,406,84);g.setColour(Colour(0xff697681));g.drawRect(351,33,406,84,1);
 g.setColour(muted);g.setFont(font(12));g.drawText("PRESET / MEMORY",367,39,350,17,Justification::left);
 g.setColour(acid);g.drawText("106 PRESETS    /    31 FM1 + 75 MIDI",367,93,350,16,Justification::left);
 g.setColour(Colour(0xff75828c));for(auto pt:{Point<float>(16,16),Point<float>(1264,16),Point<float>(16,998),Point<float>(1264,998)}){g.drawLine(pt.x-4,pt.y,pt.x+4,pt.y,1);g.drawLine(pt.x,pt.y-4,pt.x,pt.y+4,1);}
 if(tab==1){
  g.setColour(Colours::black.withAlpha(.24f));g.fillRect(42,145,1196,752);g.setColour(paper);g.setFont(font(32));g.drawText("DISTORTION",64,166,270,44,Justification::left);g.setFont(font(14));g.drawText("THREE-BAND SATURATION",65,212,275,24,Justification::left);
  static const char*names[]={"LOW","MID","HIGH"};for(int j=0;j<3;++j){int x=65+j*390;g.setFont(font(25));g.setColour(paper);g.drawText(names[j],x,298,125,35,Justification::centred);g.setColour(acid.withAlpha(.7f));g.setFont(font(12));String range=j==0?"20 Hz - "+valueText("loCross",p.get("loCross")):j==1?valueText("loCross",p.get("loCross"))+" - "+valueText("hiCross",p.get("hiCross")):valueText("hiCross",p.get("hiCross"))+" - 20 kHz";g.drawFittedText(range, x-7,333,140,24,Justification::centred,1);float drive=p.get(j==0?"lowDrive":j==1?"midDrive":"highDrive");auto params=p.parameters();distortionCell(g,Rectangle<float>(float(x+139),294,210,292),pae::clamp(p.bands[j].load()*2,0.f,1.f),params.bandType[j],drive,params.bandBias[j],params.bandShape[j]);}
  g.setColour(Colour(0xff4e606d));g.drawHorizontalLine(630,66,1214);g.setFont(font(16));g.setColour(paper);g.drawText("CROSSOVERS / BAND LEVELS",65,644,600,28,Justification::left);for(int j=0;j<3;++j){g.setColour(acid.withAlpha(.8f));float lev=pae::clamp(p.bands[j].load()*2,0.f,1.f);for(int n=0;n<25;++n){g.setColour(n/25.f<lev?acid:Colour(0xff34434d));g.fillRect(73+j*390+n*13,828,8,4);}}g.setFont(font(12));g.setColour(muted);g.drawText("INTENSITY CONTROLS DRIVE / RESONANCE / ENVELOPE / CHARACTER",65,862,1100,20,Justification::left);
 }else{
  g.setColour(muted);g.setFont(font(14));const char*titles[]={"SYNTHESIS","DISTORTION","MODULATION","STEREO ECHO","FDN REVERB","EVOLUTION"};g.drawText(titles[tab],62,143,150,22,Justification::left);
  g.setColour(Colours::black.withAlpha(.65f));g.fillRect(43,414,1194,578);g.setColour(paper);g.setFont(font(20));g.drawText("SEQUENCER",62,425,150,31,Justification::left);g.setColour(Colour(0xff1b2630));g.fillRect(215,425,266,31);g.setColour(Colour(0xff485b6a));g.drawRect(215,425,266,31,1);g.setColour(acid.withAlpha(.82f));g.setFont(font(13));g.drawText(String(p.get("bpm"),1)+" BPM    "+(p.preview.load()?"RUNNING":"HOST / MIDI")+"    P"+String(int(p.get("pattern"))+1).paddedLeft('0',2),227,425,247,31,Justification::left);
 }
 g.setColour(muted);g.setFont(font(10));g.drawText("PEERK / ACID ENGINE   /   0.4.9",53,1001,450,16,Justification::left);g.drawText("SYNTHESIS + PATTERN SYSTEM",860,1001,250,16,Justification::right);
}
void PeerkEditor::resized(){if(!face||!sequence||!intensity||!output)return;float s=getWidth()/1280.f;auto place=[s](Component&c,int x,int y,int w,int h){c.setBounds(int(x*s),int(y*s),int(w*s),int(h*s));};place(previousPreset,347,55,28,37);place(presets,378,55,357,37);place(nextPreset,738,55,28,37);place(save,256,37,77,37);place(load,256,80,77,37);for(int i=0;i<6;++i)place(tabs[i],777+i*64,38,61,40);place(lockSound,777,85,117,30);place(lockPattern,899,85,123,30);place(more,1028,85,131,30);place(*output,1167,12,96,114);
 for(Component*c:std::initializer_list<Component*>{&captureA,&captureB,&recallA,&recallB,&bake})c->setVisible(tab==5);
 place(captureA,220,140,115,28);place(captureB,342,140,115,28);place(recallA,464,140,40,28);place(recallB,510,140,40,28);place(bake,557,140,170,28);
 bool dist=tab==1;acidLibraryButton.setVisible(!dist);place(acidLibraryButton,220,425,260,32);for(Component*c:std::initializer_list<Component*>{&preview,&generate,&mutate,&copy,&paste,&undo,&redo,&midiIn,&midiOut,&wavOut,&patterns,&length,&mode,&pages,&scaleRoot,&scaleSelect,&scaleLock,&drawNotes,&audition})c->setVisible(!dist);sequence->setVisible(!dist);face->setVisible(!dist);for(auto&d:seqDials)d->setVisible(!dist);waveMode.setVisible(tab==0);filterMode.setVisible(tab==0);retroMode.setVisible(tab==0);globalRandom.setVisible(tab==0);distGenerate.setVisible(dist);distCompare.setVisible(dist);for(auto&c:bandTypes)c.setVisible(dist);for(auto&c:bandDials)c->setVisible(dist);
 if(dist){place(distGenerate,353,171,271,43);undo.setVisible(true);redo.setVisible(true);preview.setVisible(true);place(undo,355,222,80,32);place(redo,441,222,80,32);place(preview,527,222,96,32);place(distCompare,627,222,65,32);place(*intensity,353,260,270,30);place(*dials[3],697,162,139,121);place(*dials[4],861,162,139,121);place(*dials[5],1025,162,139,121);for(int j=0;j<3;++j){place(*dials[j],64+j*390,380,126,128);place(bandTypes[j],214+j*390,327,190,32);place(*bandDials[j*2],211+j*390,370,96,118);place(*bandDials[j*2+1],309+j*390,370,96,118);}for(int j=6;j<12;++j)place(*dials[j],67+(j-6)*192,685,170,126);place(info,62,957,1150,20);
 }else{place(*face,27,164,167,217);place(*intensity,53,378,132,30);place(waveMode,220,140,117,28);place(filterMode,345,140,150,28);place(retroMode,503,140,117,28);place(globalRandom,628,140,104,28);
  for(int i=0;i<int(dials.size());++i)place(*dials[i],220+(i%6)*168,174+(i/6)*120,157,114);
  place(generate,492,425,104,32);place(mutate,603,425,91,32);place(copy,701,425,67,32);place(paste,774,425,67,32);place(undo,847,425,68,32);place(redo,921,425,68,32);place(midiIn,996,425,78,32);place(midiOut,1080,425,81,32);place(wavOut,1167,425,56,32);place(preview,62,477,68,40);place(mode,136,477,77,40);place(patterns,220,477,62,40);place(length,288,477,84,40);place(pages,378,477,77,40);for(int i=0;i<int(seqDials.size());++i)place(*seqDials[i],466+i*126,463,119,110);
  place(scaleLock,62,538,82,32);place(scaleRoot,150,538,53,32);place(scaleSelect,209,538,123,32);place(drawNotes,338,538,42,32);place(audition,386,538,69,32);place(*sequence,60,588,1160,390);place(info,62,983,1150,14);
 }
 trance.setVisible(tab==0);trancePrev.setVisible(tab==0);tranceNext.setVisible(tab==0);
 place(trancePrev,742,140,28,28);place(trance,773,140,416,28);place(tranceNext,1192,140,31,28);
 clipDetails.setVisible(!dist&&showingClip);place(clipDetails,740,477,478,40);
 closeClip.setVisible(!dist&&showingClip);place(closeClip,139,477,108,40);
 if(!dist&&showingClip){
  for(Component* c:std::initializer_list<Component*>{&patterns,&length,&mode,&pages})c->setVisible(false);
  for(auto& d:seqDials)d->setVisible(false);
  place(scaleLock,266,477,86,40);place(scaleRoot,358,477,55,40);place(scaleSelect,419,477,153,40);
  place(drawNotes,583,477,54,40);place(audition,644,477,88,40);place(*sequence,60,526,1160,450);
 }
 if(midiSteps){midiSteps->setVisible(showingClip);midiSteps->setBounds(sequence->getLocalBounds());}
}
void PeerkEditor::selectFactoryPreset(int index){
 p.snapshot();p.loadPreset(index);
 sequence->setPage(0);pages.setSelectedId(1,dontSendNotification);
 syncClip(true);syncFactorySelector();
}
void PeerkEditor::rebuildPresetMenu(){
 presets.clear(dontSendNotification);
 for(int i=0;i<p.getNumPrograms();++i){
  if(i==0)presets.addSectionHeading("FM1");
  if(i==p.fm1PresetCount())presets.addSectionHeading("TRANCE MIDI");
  presets.addItem(p.getProgramName(i),i+1);
 }
}
void PeerkEditor::syncFactorySelector(){
 const int program=p.visibleProgram();
 const int importId=p.getNumPrograms()+1;
 auto clip=program<0?p.currentClip():nullptr;
 const auto name=clip?clip->name:String{};
 if(listedImportName!=name){
  rebuildPresetMenu();
  if(clip)presets.addItem(clip->name,importId);
  listedImportName=name;displayedPresetId=-1;
 }
 const int id=clip?importId:(p.legacySelection&&program<p.fm1PresetCount()?0:program+1);
 if(id==displayedPresetId)return;
 displayedPresetId=id;
 presets.setSelectedId(id,dontSendNotification);
 presets.resized();
 presets.setTooltip(clip?clip->name:id>0?p.getProgramName(id-1):String("Restored session from the previous bank"));
}
bool PeerkEditor::isInterestedInFileDrag(const StringArray& files){
 return files.size()==1&&File(files[0]).hasFileExtension("mid;midi");
}
void PeerkEditor::filesDropped(const StringArray& files,int,int){
 if(isInterestedInFileDrag(files)){p.importMidi(File(files[0]));syncClip(true);}
}
void PeerkEditor::syncClip(bool openEditor){
 if(!midiSteps)return;
 auto clip=p.currentClip();bool show=bool(clip);
 if(show&&tab==1&&(openEditor||!showingClip))showTab(0);
 if(showingClip!=show){showingClip=show;resized();repaint();}
 int bankId=clip?clip->bankIndex+1:0;
 if(!trance.isPopupActive()&&trance.getSelectedId()!=bankId)trance.setSelectedId(bankId,dontSendNotification);
 if(clip&&clip!=describedClip.lock()){
  describedClip=clip;auto voices=clip->polyphony>1?"POLY "+String(clip->polyphony):String("MONO");
  clipDetails.setText(voices+"  /  "+String(clip->notes.size())+" NOTES  /  "+String(clip->ppq)+" PPQ",dontSendNotification);
 }
 midiSteps->update(clip);
}
void PeerkEditor::timerCallback(){
 syncClip();
 captureA.setToggleState(p.sceneValid[0],dontSendNotification);captureB.setToggleState(p.sceneValid[1],dontSendNotification);
 syncFactorySelector();
 lockSound.setToggleState(p.lockSound,dontSendNotification);lockPattern.setToggleState(p.lockPattern,dontSendNotification);
 distCompare.setButtonText(p.get("distBypass")>.5f?"A / DRY":"B / FX");waveMode.setButtonText(p.get("wave")>.5f?"PULSE":"SAW");filterMode.setButtonText(p.get("model")>.5f?"TRANSISTOR":"DIODE");retroMode.setToggleState(p.get("retro")>.01f,dontSendNotification);preview.setButtonText(p.preview?"STOP":"PLAY");preview.setToggleState(p.preview,dontSendNotification);patterns.setSelectedId(int(p.get("pattern"))+1,dontSendNotification);if(!length.isPopupActive()&&!length.hasKeyboardFocus(true))length.setSelectedId(int(p.get("length")),dontSendNotification);mode.setSelectedId(int(p.get("mode"))+1,dontSendNotification);
 int mask=pae::resolvedScaleMask(int(p.get("scaleMask")),int(p.get("genScale")));String scale="CUSTOM / "+String::toHexString(mask).toUpperCase();for(auto&entry:pae::scaleNames())if(entry.mask==mask){scale=entry.name;break;}scaleSelect.setButtonText(scale);// Do not overwrite a pending asynchronous ComboBox selection on every timer tick.
 audition.setToggleState(p.auditionEnabled.load(),dontSendNotification);
 drawNotes.setToggleState(sequence->isDrawing(),dontSendNotification);int currentRoot=int(p.get("genRoot"));if(currentRoot!=lastSyncedScaleRoot){lastSyncedScaleRoot=currentRoot;scaleRoot.setSelectedId(currentRoot+1,dontSendNotification);}bool locked=p.get("scaleEnabled")>.5f;scaleLock.setButtonText(locked?"SCALE ON":"SCALE OFF");scaleLock.setToggleState(locked,dontSendNotification);scaleSelect.setAlpha(locked?1.f:.6f);const char*types[]={"bandTypeLow","bandTypeMid","bandTypeHigh"};for(int j=0;j<3;++j)bandTypes[j].setSelectedId(int(p.get(types[j]))+1,dontSendNotification);
 for(int i=1;i<=4;++i)pages.setItemEnabled(i,(i-1)*16<int(p.get("length")));if((pages.getSelectedId()-1)*16>=p.get("length")){pages.setSelectedId(1,dontSendNotification);sequence->setPage(0);}info.setText(String(1<<p.actualQuality.load())+"x DSP / "+p.status+" / Double-click to add/remove / B: pen / drag edge: length / Shift + arrows: octave",dontSendNotification);if(showingClip)info.setText(p.status+" / Double-click to write or erase / drag edge to resize / Shift-drag for ticks",dontSendNotification);
 if(tab==1)repaint();else{face->repaint();if(!showingClip)sequence->repaint();}
}
static String intervals(int mask){String text;for(int i=0;i<12;++i)if(mask&(1<<i)){if(text.isNotEmpty())text+=" ";text+=String(i);}return text;}
void PeerkEditor::scaleMenu(){PopupMenu menu;menu.addItem(9000,"EDIT NOTES / CUSTOM");menu.addSeparator();String group;PopupMenu section;for(auto&entry:pae::scaleNames()){if(group!=entry.group){if(group.isNotEmpty())menu.addSubMenu(group,section);section=PopupMenu();group=entry.group;}section.addItem(entry.mask,entry.name);}menu.addSubMenu(group,section);
 PopupMenu all;for(int count=1;count<=12;++count){std::vector<int> masks;for(int mask=1;mask<4096;mask+=2){int bits=0;for(int bit=0;bit<12;++bit)bits+=(mask>>bit)&1;if(bits==count)masks.push_back(mask);}PopupMenu cardinal;for(int start=0;start<int(masks.size());start+=24){PopupMenu block;for(int j=start;j<std::min(start+24,int(masks.size()));++j)block.addItem(masks[j],intervals(masks[j]));if(masks.size()>24)cardinal.addSubMenu(String(start+1)+" - "+String(std::min(start+24,int(masks.size()))),block);else cardinal=block;}all.addSubMenu(String(count)+" notes",cardinal);}menu.addSubMenu("ALL 2048 / 12-TONE COMBINATIONS",all);Component::SafePointer<PeerkEditor>safe(this);menu.showMenuAsync(PopupMenu::Options().withTargetComponent(&scaleSelect),[safe](int result){if(!safe||!result)return;if(result==9000){safe->editScale();return;}safe->p.snapshot();safe->p.set("scaleMask",float(result));safe->repaint();});}
void PeerkEditor::editScale(){if(scaleWindow){scaleWindow->toFront(true);return;}p.snapshot();struct ScaleEditor:public Component{PeerkProcessor&p;TextButton keys[12];Label title;ScaleEditor(PeerkProcessor&pr):p(pr){title.setText("Select intervals from the root / 12-tone equal temperament",dontSendNotification);addAndMakeVisible(title);for(int i=0;i<12;++i){keys[i].setButtonText(String(i));keys[i].setClickingTogglesState(true);keys[i].setToggleState((pae::resolvedScaleMask(int(p.get("scaleMask")),int(p.get("genScale")))&(1<<i))!=0,dontSendNotification);keys[i].setEnabled(i!=0);keys[i].onClick=[this]{int mask=1;for(int j=1;j<12;++j)if(keys[j].getToggleState())mask|=1<<j;p.set("scaleMask",float(mask));};addAndMakeVisible(keys[i]);}setSize(640,130);}void resized()override{title.setBounds(14,8,getWidth()-28,28);for(int i=0;i<12;++i)keys[i].setBounds(14+i*51,49,46,52);}void paint(Graphics&g)override{g.fillAll(Colour(0xff161c17));}};DialogWindow::LaunchOptions o;o.dialogTitle="Peerk / Custom scale";o.dialogBackgroundColour=Colour(0xff161c17);o.content.setOwned(new ScaleEditor(p));o.componentToCentreAround=this;o.useNativeTitleBar=true;o.resizable=false;scaleWindow=o.launchAsync();}
void PeerkEditor::fileAction(int action){String ext=action<2?"*.pae":action==2?"*.mid;*.midi":action==3?"*.mid":"*.wav";bool saving=action==0||action==3||action==4;chooser=std::make_unique<FileChooser>(saving?"Guardar":"Abrir",File::getSpecialLocation(File::userDocumentsDirectory).getChildFile(action==4?"Peerk Acid Engine.wav":action<2?"Peerk Acid Engine.pae":"Peerk Acid Engine.mid"),ext);Component::SafePointer<PeerkEditor>safe(this);chooser->launchAsync((saving?FileBrowserComponent::saveMode|FileBrowserComponent::warnAboutOverwriting:FileBrowserComponent::openMode)|FileBrowserComponent::canSelectFiles,[safe,action](const FileChooser&fc){if(!safe)return;auto f=fc.getResult();if(f==File())return;auto&p=safe->p;if(action==0)p.status=p.savePreset(f)?"Preset saved":"Save failed";if(action==1)p.status=p.readPreset(f)?"Preset loaded":"Invalid preset";if(action==2){p.status=p.importMidi(f);safe->syncClip(true);}if(action==3)p.status=p.exportMidi(f);if(action==4)p.status=p.exportWav(f);});}
void PeerkEditor::advanced(){if(settingsWindow){settingsWindow->toFront(true);return;}struct Settings:public Component{PeerkProcessor&p;Viewport view;Component content;std::vector<std::unique_ptr<Dial>>ds;Settings(PeerkProcessor&pr):p(pr){addAndMakeVisible(view);view.setViewedComponent(&content,false);for(int pass=0;pass<2;++pass)for(auto&s:specs()){String id(s.id);bool fresh=id=="engineMode"||id=="preDrive"||id=="postDrive"||id=="feedback"||id=="envCurve"||id=="slideCurve"||id=="envMemory"||id.endsWith("Length")||id.startsWith("morph");if(fresh!=(pass==0))continue;auto d=std::make_unique<Dial>(p,s.id);content.addAndMakeVisible(*d);ds.push_back(std::move(d));}content.setSize(720,int((ds.size()+4)/5)*130);setSize(740,560);}void resized()override{view.setBounds(getLocalBounds());for(int i=0;i<int(ds.size());++i)ds[i]->setBounds((i%5)*143,(i/5)*130,137,126);}void paint(Graphics&g)override{g.fillAll(Colour(0xff1d2731));}};DialogWindow::LaunchOptions o;o.dialogTitle="Peerk Acid Engine / All controls";o.dialogBackgroundColour=Colour(0xff1d2731);o.content.setOwned(new Settings(p));o.componentToCentreAround=this;o.useNativeTitleBar=true;o.resizable=true;settingsWindow=o.launchAsync();}
