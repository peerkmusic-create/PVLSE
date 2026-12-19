#pragma once
#include "Skin.inc"

class RackLook final : public LookAndFeel_V4 {
 Image face=ImageCache::getFromMemory(dialFace,sizeof(dialFace));
public:
 static Colour amber(){return Colour(0xffffb330);}
 static void label(Graphics& g,const String& t,Rectangle<int> box,float size,Colour c){
  g.setColour(c);g.setFont(Font("Arial",size,Font::bold));
  g.drawFittedText(t,box,Justification::centred,1);
 }
 void drawRotarySlider(Graphics& g,int x,int y,int w,int h,float pos,float start,float end,Slider&)override{
  auto c=Rectangle<float>(float(x),float(y),float(w),float(h)).getCentre();
  auto point=[&](float angle,float radius){return c.getPointOnCircumference(radius,angle);};
  for(int i=0;i<=16;++i){float a=start+(end-start)*i/16;
   g.setColour(Colour(0xffd7d6cc));g.drawLine({point(a,43),point(a,i%4==0?49:46)},1.2f);}
  g.setColour(Colours::black.withAlpha(.6f));g.fillEllipse(c.x-38,c.y-33,76,77);
  g.setColour(Colour(0xff111212));g.fillEllipse(c.x-38,c.y-38,76,76);
  {Graphics::ScopedSaveState save(g); Path clip;clip.addEllipse(c.x-34,c.y-34,68,68);g.reduceClipRegion(clip);
   g.drawImage(face,Rectangle<float>(c.x-34,c.y-34,68,68));}
  g.setColour(Colour(0xff666661));g.drawEllipse(c.x-34,c.y-34,68,68,1);
  float a=start+pos*(end-start);g.setColour(amber());g.drawLine({point(a,16),point(a,32)},3);
 }
 void drawButtonBackground(Graphics& g,Button& b,const Colour&,bool over,bool down)override{
  if(b.getComponentID()=="metal"){g.setColour(b.getToggleState()?amber():Colour(0xffb5b2a9));g.fillRoundedRectangle(b.getLocalBounds().toFloat().reduced(1),2);}
  else if(b.getComponentID()=="peakReset"){g.setColour(b.getToggleState()?amber():Colour(0xff292a26));g.fillRect(b.getLocalBounds());}
  else if(b.getToggleState()){g.setColour(amber());g.fillRoundedRectangle(b.getLocalBounds().toFloat().reduced(1),2);}
  if(over||down){g.setColour(Colours::white.withAlpha(down?.16f:.09f));g.fillRect(b.getLocalBounds());}
  if(b.hasKeyboardFocus(true)){g.setColour(amber());g.drawRect(b.getLocalBounds(),1);}
 }
 void drawButtonText(Graphics& g,TextButton& b,bool,bool)override{
  const auto ink=b.getComponentID()=="peakReset"&&!b.getToggleState()?Colour(0xffe3e1d8):Colour(0xff141414);
  label(g,b.getButtonText(),b.getLocalBounds(),b.getHeight()<24?10:16,ink);
 }
};

class Panel final : public AudioProcessorEditor,private Timer {
 using State=AudioProcessorValueTreeState;
 Racks& proc;RackLook look;
 Image frame=ImageCache::getFromMemory(chassis,sizeof(chassis));
 std::array<Slider,Volume+1> knobs;
 Slider master;
 std::array<TextButton,4> tabs,bypasses;
 TextButton reset{"RESET"},compare{"MATCHED BYPASS"},peakReset{"CLEAR PEAK"};
 std::array<std::unique_ptr<State::SliderAttachment>,Volume+1> sliderLinks;
 std::unique_ptr<State::SliderAttachment> masterLink;
 std::array<std::unique_ptr<State::ButtonAttachment>,4> bypassLinks;
 std::unique_ptr<State::ButtonAttachment> compareLink;
 int page=2;
 const std::array<String,4> names{"EQ","COMP","ONE","LIMIT"};
 static int group(int i){if(i<Threshold)return 0;if(i<Drive)return 1;if(i<Air)return 3;return 2;}
 Point<int> centre(int i)const{
  if(i>=Air){int n=i-Air;return {257+159*(n%3),163+135*(n/3)};}
  if(i<Threshold)return {257+159*i,231};
  if(i<Drive){int n=i-Threshold;return {313+205*(n%2),208+152*(n/2)};}
  return {313+205*(i-Drive),231};
 }
 void select(int n){
  page=n;for(int i=0;i<=Volume;++i)knobs[i].setVisible(group(i)==n);
  for(int j=0;j<4;++j){tabs[j].setToggleState(j==n,dontSendNotification);bypasses[j].setVisible(j==n);}
  repaint();
 }
 void timerCallback()override{
  const bool clip=proc.clip.load(std::memory_order_relaxed)&&!proc.clearMeters.load(std::memory_order_relaxed);
  if(clip!=peakReset.getToggleState()){peakReset.setToggleState(clip,dontSendNotification);peakReset.setButtonText(clip?"CLIP / RESET":"CLEAR PEAK");}
  repaint(692,128,137,390);
  if(page==3)repaint(220,344,400,79);
 }
 void graph(Graphics& g){
  Rectangle<int> area(216,335,402,108);g.setColour(Colour(0xff181918));g.fillRect(area);
  g.setColour(Colour(0xff55544e));g.drawHorizontalLine(389,216,618);
  Path curve;double sr=std::max(8000.,proc.getSampleRate());
  for(int i=0;i<area.getWidth();++i){
   double f=20*std::pow(std::min(20000.,sr*.49)/20.,i/401.);
   auto z=std::polar(1.,-MathConstants<double>::twoPi*f/sr);
   auto pole=[&](double h){double k=1-std::exp(-MathConstants<double>::twoPi*h/sr);return k/(1.-(1.-k)*z);};
   const double lo=gain(knobs[Low].getValue()),mi=gain(knobs[Mid].getValue()),hi=gain(knobs[High].getValue());
   float y=389-float(20*std::log10(std::max(.001,std::abs(mi+(lo-mi)*pole(170)+(hi-mi)*(1.-pole(3300))))))*3.6f;
   if(i==0)curve.startNewSubPath(216,y);else curve.lineTo(float(216+i),y);
  }
  g.setColour(RackLook::amber());g.strokePath(curve,PathStrokeType(1.6f));
 }
public:
 Panel(Racks& p):AudioProcessorEditor(p),proc(p){
  setLookAndFeel(&look);
  auto attachSlider=[this](Slider& k,int i){
   k.setSliderStyle(Slider::RotaryHorizontalVerticalDrag);
   k.setRotaryParameters(MathConstants<float>::pi*1.24f,MathConstants<float>::pi*2.76f,true);
   k.setTextBoxStyle(Slider::NoTextBox,false,0,0);k.setName(spec[i].name);
   addAndMakeVisible(k);
   auto link=std::make_unique<State::SliderAttachment>(proc.state,spec[i].id,k);
   k.setDoubleClickReturnValue(true,spec[i].initial);
   k.onValueChange=[this,i]{
    if(i==MasterGain)repaint(12,423,123,20);
    else {
     const auto c=centre(i);repaint(c.x-60,c.y+44,120,18);
     if(i<Threshold&&page==0)repaint(216,335,402,108);
    }
   };
   return link;
  };
  for(int i=0;i<=Volume;++i)sliderLinks[i]=attachSlider(knobs[i],i);
  masterLink=attachSlider(master,MasterGain);
  master.setTooltip("Global gain before the final limiter. Double-click to return to 0 dB.");
  peakReset.setComponentID("peakReset");peakReset.setTooltip("Clear held peaks and the sample clip indicator.");
  peakReset.onClick=[this]{proc.clearMeters.store(true,std::memory_order_relaxed);};addAndMakeVisible(peakReset);
  for(int i=0;i<4;++i){
   auto& t=tabs[i];t.setButtonText("0"+String(i+1)+"  "+names[i]);t.setComponentID("metal");
   t.onClick=[this,i]{select(i);};addAndMakeVisible(t);
   auto& b=bypasses[i];b.setComponentID("metal");b.setButtonText("BYPASS");b.setClickingTogglesState(true);addAndMakeVisible(b);
   bypassLinks[i]=std::make_unique<State::ButtonAttachment>(proc.state,spec[EqOff+i].id,b);
  }
  compare.setComponentID("metal");compare.setClickingTogglesState(true);addAndMakeVisible(compare);
  compareLink=std::make_unique<State::ButtonAttachment>(proc.state,spec[Compare].id,compare);
  reset.setComponentID("metal");addAndMakeVisible(reset); reset.onClick=[this]{for(int i=0;i<=Volume;++i)if(group(i)==page){
   auto* param=proc.state.getParameter(spec[i].id);param->beginChangeGesture();
   param->setValueNotifyingHost(param->getDefaultValue());param->endChangeGesture();}};
  setSize(850,567);select(2);startTimerHz(24);
 }
 ~Panel()override{stopTimer();setLookAndFeel(nullptr);}
 void resized()override{
  for(int i=0;i<4;++i){tabs[i].setBounds(228+i*147,19,147,34);bypasses[i].setBounds(422,508,113,29);}
  for(int i=0;i<=Volume;++i){auto c=centre(i);knobs[i].setBounds(c.x-52,c.y-51,104,102);}
  master.setBounds(22,325,104,102);peakReset.setBounds(699,519,130,24);
  reset.setBounds(285,508,115,29);compare.setBounds(17,254,117,22);
 }
 void paint(Graphics& g)override{
  g.drawImage(frame,getLocalBounds().toFloat());auto white=Colour(0xffe3e1d8);
  RackLook::label(g,"0"+String(page+1),{10,107,127,64},58,Colours::black);
  RackLook::label(g,names[page],{7,162,138,57},page==1||page==3?39:49,Colours::black);
  g.setColour(Colour(0xff252622));g.fillRect(15,296,118,165);
  g.setColour(Colour(0xff111212));g.drawRect(15,296,118,165);
  RackLook::label(g,"MASTER GAIN",{15,301,118,20},12,white);
  const auto dbMaster=master.getValue();
  RackLook::label(g,(dbMaster>0?"+":"")+String(dbMaster,1)+" dB",{15,423,118,20},15,RackLook::amber());
  RackLook::label(g,"PRE-LIMITER",{15,443,118,13},9,white);
  for(int i=0;i<=Volume;++i)if(group(i)==page){
   auto c=centre(i);RackLook::label(g,String(spec[i].name).toUpperCase(),{c.x-78,c.y-78,156,19},16,white);
   auto value=knobs[i].getValue();RackLook::label(g,String(value,1)+" "+spec[i].unit,{c.x-60,c.y+44,120,18},12,white);
  }
  if(page==0)graph(g);
  if(page==3){RackLook::label(g,"GAIN REDUCTION",{226,346,378,24},15,white);
   RackLook::label(g,String(-Decibels::gainToDecibels(proc.reduction.load(),-60.f),1)+" dB",{226,372,378,41},31,RackLook::amber());}
  for(int c=0;c<2;++c){
   float db=Decibels::gainToDecibels(proc.meter[c].load(),-100.f);
   for(int j=0;j<=30;++j){float threshold=-2.f*j;
    g.setColour(db>=threshold?Colour::fromHSV(.32f*std::min(1.f,j/13.f),.92f,.97f,1.f):Colour(0xff292a26));
    g.fillRect(float(700+c*100),135+j*11.5f,24.f,8.f);}
   const float held=proc.clearMeters.load(std::memory_order_relaxed)?0.f:proc.held[c].load(std::memory_order_relaxed);
   const float heldDb=Decibels::gainToDecibels(held,-100.f);
   if(heldDb>=-60.f){g.setColour(heldDb>=0?Colours::orangered:Colour(0xffe3e1d8));
    g.fillRect(float(699+c*100),135.0f+11.5f*std::clamp(-heldDb*.5f,0.f,30.f),26.f,2.f);}
   RackLook::label(g,heldDb<=-100.f?String("--"):(heldDb>0?"+":"")+String(heldDb,1),{690+c*100,494,43,19},11,white);
  }
  for(int j=0;j<=10;++j)RackLook::label(g,String(-6*j),{739,131+int(j*34.5f),48,16},12,white);
 }
};
