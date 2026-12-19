#include "Native.h"
#include "../Theme.h"
#include "../DeviceEditorHost.h"
#include <algorithm>
#include <array>
namespace pvfx {
using namespace juce;
using namespace palette;
using R=Rectangle<float>;
using Pt=Point<float>;
namespace {
constexpr float tau=6.28318530718f;
float clamp01(float x){return jlimit(0.f,1.f,x);}
float logLevel(float x){return Decibels::gainToDecibels(x,-135.f);}
float hzAxis(float f){return clamp01(std::log(jmax(f,20.f)/20)/std::log(1000.f));}
float axisHz(float a){return 20*std::pow(1000.f,clamp01(a));}
void label(Graphics& g,String text,R box,Colour col,float size=13,int just=Justification::centredLeft,bool bold=false){
 g.setColour(col);g.setFont(Font(size,bold?Font::bold:Font::plain));g.drawFittedText(text,box.toNearestInt(),Justification(just),1,.73f);
}
void bar(Graphics& g,R r,Colour c){g.setColour(c);g.fillRect(r);}
void lineTo(Graphics& g,Pt a,Pt b,Colour colour,float w=1){g.setColour(colour);g.drawLine(Line<float>(a,b),w);}
void node(Graphics& g,Pt p,Colour c,float size=8){bar(g,R(size+4,size+4).withCentre(p),ink);bar(g,R(size,size).withCentre(p),c);}
void stroke(Graphics& g,Path& p,Colour c,float width=1.8f){g.setColour(c);g.strokePath(p,PathStrokeType(width,PathStrokeType::curved));}
const Colour tile(0xff291b42),black(0xff180f2b),grid(0xff43345d),cold(0xffa5dafd);
R field(R r,float x,float y,float w,float h){return {r.getX()+x*r.getWidth(),r.getY()+y*r.getHeight(),w*r.getWidth(),h*r.getHeight()};}
Pt pt(R r,float x,float y){return {r.getX()+r.getWidth()*x,r.getBottom()-r.getHeight()*y};}
void graticule(Graphics& g,R a,int n=8,int m=4){
 bar(g,a,black);
 for(int j=0;j<=n;++j)lineTo(g,pt(a,float(j)/n,0),pt(a,float(j)/n,1),grid);
 for(int j=0;j<=m;++j)lineTo(g,pt(a,0,float(j)/m),pt(a,1,float(j)/m),grid);
}
template<typename F>void plot(Graphics& g,R a,F f,Colour col,float thickness=2.f){
 Graphics::ScopedSaveState save(g);g.reduceClipRegion(a.expanded(1).toNearestInt());
 Path path;for(int j=0;j<=360;++j){float x=float(j)/360;Pt point=pt(a,x,jlimit(-3.f,4.f,float(f(x))));if(j==0)path.startNewSubPath(point);else path.lineTo(point);}
 stroke(g,path,col,thickness);
}
void meter(Graphics& g,R area,float peak,Colour color){
 bar(g,area,grid);float norm=clamp01((logLevel(peak)+60)/66);
 bar(g,area.withWidth(area.getWidth()*norm),peak>1?orange:color);
 for(int j=0;j<20;++j)bar(g,field(area,j/20.f,0,.006f,1),ink);
}
struct InsertPanel final:Component,private Timer{
 te::Plugin::Ptr keep;te::InsertPlugin& dev;
 ComboBox send,ret;StringArray outs,ins;Slider offset;TextButton refresh{"ACTUALIZAR"},enable{"ACTIVAR"};
 explicit InsertPanel(te::InsertPlugin& insert):keep(&insert),dev(insert){
  getProperties().set("fitHeight",true);
  for(auto* c:std::initializer_list<Component*>{&send,&ret,&offset,&enable,&refresh})addAndMakeVisible(c);
  offset.setSliderStyle(Slider::LinearHorizontal);offset.setTextBoxStyle(Slider::TextBoxRight,false,100,24);
  offset.setRange(-200,1000,.01);offset.setTextValueSuffix(" ms");offset.setValue(dev.manualAdjustMs.get(),dontSendNotification);
  offset.setChangeNotificationOnlyOnRelease(true);
  offset.onValueChange=[this]{dev.manualAdjustMs=offset.getValue();dev.changed();};
  refresh.onClick=[this]{populate();};
  enable.onClick=[this]{dev.setEnabled(!dev.isEnabled());timerCallback();};
  send.onChange=[this]{dev.setEnabled(false);dev.outputDevice=outs[send.getSelectedId()-2];dev.updateDeviceTypes();timerCallback();};
  ret.onChange=[this]{dev.setEnabled(false);dev.inputDevice=ins[ret.getSelectedId()-2];dev.updateDeviceTypes();timerCallback();};
  populate();setSize(820,292);startTimerHz(3);timerCallback();
 }
 void populate(){
  auto build=[&](ComboBox& box,StringArray& values,bool in,String selected){
   StringArray names,aliases;BigInteger audio,midi;
   te::InsertPlugin::getPossibleDeviceNames(dev.engine,names,aliases,audio,midi,in);
   box.clear(dontSendNotification);values.clear();box.addItem("Sin asignar",1);
   for(int i=0;i<names.size();++i)if(audio[i]){values.add(names[i]);box.addItem(aliases[i].isNotEmpty()?aliases[i]:names[i],values.size()+1);}
   box.setSelectedId(values.indexOf(selected)+2,dontSendNotification);
  };build(send,outs,false,dev.outputDevice.get());build(ret,ins,true,dev.inputDevice.get());dev.updateDeviceTypes();
 }
 void resized()override{
  float width=getWidth();send.setBounds(20,88,int(width*.43f),36);ret.setBounds(int(width*.57f)-20,88,int(width*.43f),36);
  offset.setBounds(15,183,getWidth()-326,34);refresh.setBounds(getWidth()-296,183,130,34);enable.setBounds(getWidth()-155,183,135,34);
 }
 void timerCallback()override{enable.setEnabled(send.getSelectedId()>1&&ret.getSelectedId()>1);enable.setButtonText(dev.isEnabled()?"BYPASS":"ACTIVAR");repaint();}
 void paint(Graphics& g)override{
  g.fillAll(ink);float w=getWidth();bar(g,{0,0,w,4},aqua);
  label(g,"EXTERNAL AUDIO EFFECT",{20,10,w-40,32},text,22,Justification::centredLeft,true);
  label(g,"01    SALIDA AL EQUIPO",{20,57,w*.43f,22},aqua,14);
  label(g,"02    RETORNO A PVLSE",{w*.57f-20,57,w*.43f,22},blue,14);
  label(g,">>>",{w*.45f,85,w*.1f,38},accent,21,Justification::centred,true);
  label(g,"COMPENSACIÓN MANUAL     /     "+String(dev.getLatencyNumSamples())+" samples",{20,147,w-40,26},dim,14);
  label(g,enable.isEnabled()?"Usa una salida independiente del máster. Graba el retorno en tiempo real.":"Selecciona una salida y una entrada de audio disponibles.",{20,236,w-40,32},enable.isEnabled()?aqua:orange,15);
 }
};
#include "MapPanel.h"
struct Panel final:Component,private Timer{
 te::Plugin::Ptr keep;Effect& fx;const Def& defn;Kind k;Display& d;OnParameter onParam;
 Values v{};std::array<float,2049> spectrum{},peaks{};unsigned lastFFT=0;float mouseHz=0,mouseDb=0;
 int active=-1,yparam=-1,hover=-1,multi=-1;float atStart=0;bool graphDrag=false;
 std::vector<DeviceParameterAction::Change> changes;TextEditor entry;int editIndex=-1;
 String subLabel;
 std::unique_ptr<MapPanel> maps;
 R mapButton()const{return {wide()-(side(k)?270.f:111.f),8,98,26};}
 void layoutMap(){maps->setBounds(18,44,393,maps->expanded?229:24);maps->repaint();repaint();}
 explicit Panel(Effect& processor,OnParameter callback):keep(&processor),fx(processor),defn(fx.spec),k(defn.kind),d(fx.dsp.display),onParam(std::move(callback)){
  getProperties().set("fitHeight",true);v=fx.read();setSize(828,296);
  if(fx.routes){maps=std::make_unique<MapPanel>(fx);addAndMakeVisible(*maps);layoutMap();}
  spectrum.fill(-140);peaks.fill(-140);addChildComponent(entry);
  entry.onReturnKey=[this]{auto j=editIndex;if(j<0)return;auto val=fx.params[j]->parameter->stringToValueFunction(entry.getText());closeEntry();start(j);change(j,val);finish();};
  entry.onEscapeKey=[this]{closeEntry();};entry.onFocusLost=[this]{closeEntry();};
  startTimerHz(25);timerCallback();
 }
 ~Panel()override{stopTimer();entry.onFocusLost=nullptr;finish();}
 void closeEntry(){editIndex=-1;entry.setVisible(false);}
 float wide()const{return jmax(285.f,float(getWidth())*.508f);}
 R graph()const{return {18,maps?79.f:53.f,wide()-28,float(getHeight())-(maps?135:109)};}
 R sideRect()const{return {wide()-162,9,154,26};}
 R cell(int j)const{int rows=jmax(4,(int(defn.controls.size())+1)/2);float w=(getWidth()-wide()-22)/2,h=(getHeight()-58.f)/rows;
  return {wide()+9+(j%2)*w,44+(j/2)*h,w-5,h-4};}
 R loopButton(int i)const{return field(graph(),i*.2f,.77f,.19f,.205f);}
 void start(int j,int y=-1){
  finish();if(j<0)return;active=j;yparam=y;atStart=defn.controls[j].pos(fx.val(j));fx.edit.getUndoManager().beginNewTransaction(fx.getName());
  for(int z:{active,yparam})if(z>=0){auto p=fx.params[z]->parameter;changes.push_back({fx.itemID,p->paramID,p->getCurrentValue(),p->getCurrentValue()});p->parameterChangeGestureBegin();}
  if(onParam)onParam(fx.params[j]->parameter);
 }
 void change(int j,float a){if(j<0)return;auto& c=defn.controls[j];auto p=fx.params[j]->parameter;p->setParameter(c.at(c.pos(a)),sendNotification);v[j]=p->getCurrentValue();repaint();}
 void finish(){if(active<0)return;bool changed=false;
  for(int j:{active,yparam})if(j>=0){auto p=fx.params[j]->parameter;p->parameterChangeGestureEnd();for(auto& it:changes)if(it.id==p->paramID){it.after=p->getCurrentValue();changed|=it.before!=it.after;}}
  if(changed)fx.edit.getUndoManager().perform(new DeviceParameterAction(fx.edit,changes));
  active=yparam=-1;changes.clear();graphDrag=false;
 }
 void analyse(){
  unsigned wp=d.wp.load(std::memory_order_acquire);if(!wp||wp==lastFFT)return;lastFFT=wp;
  std::array<float,4096> re{},im{};for(int i=0;i<4096;i++)re[i]=d.wave[(wp+i)&4095]*(.5f-.5f*std::cos(i*tau/4096));
  transform(re.data(),im.data(),4096,false);for(int i=0;i<=2048;++i){
   float db=logLevel(std::hypot(re[i],im[i])/1024.f);
   float smoothing=k==Spectrum?v[2]*.0096f:.52f;
   spectrum[i]=spectrum[i]<-138?db:smoothing*spectrum[i]+(1-smoothing)*db;
   peaks[i]=jmax(spectrum[i],peaks[i]-(k==Spectrum&&v[3]?0:.92f));}
 }
 void timerCallback()override{
  if(!isShowing()&&getPeer()!=nullptr)return;
  v=fx.read();
  if(k==Spectrum||k==Channel||k==AutoFilter||k==Cabinet||k==Three||k==Multiband||k==SpectralRes||k==SpectralTime||k==Erosion||k==Vocoder)analyse();
  repaint();
 }
 void fftView(Graphics& g,R r,bool full=false){
  float lo=full?v[0]:-84,hi=full?v[1]:0;Path p,peak;bool linear=full&&v[5];
  for(int i=0;i<=320;++i){float u=i/320.f,f=linear?20000*u:axisHz(u);
   int j=jlimit(1,2048,roundToInt(f*4096/d.sr.load()));
   float tilt=full?v[6]*std::log2(jmax(f,20.f)/1000):0;
   float amp=spectrum[j];int last=jlimit(j,2048,roundToInt((linear?20000*(u+.003125f):axisHz(u+.003125f))*4096/d.sr.load()));
   for(int t=j+1;t<=last;++t)amp=jmax(amp,spectrum[t]);
   Pt a=pt(r,u,clamp01((amp+tilt-lo)/(hi-lo))),b=pt(r,u,clamp01((peaks[j]+tilt-lo)/(hi-lo)));
   if(!i){p.startNewSubPath(a);peak.startNewSubPath(b);}else{p.lineTo(a);peak.lineTo(b);}
  }
  stroke(g,p,full?aqua:blue.withAlpha(.6f),1.2f);p.lineTo(pt(r,1,0));p.lineTo(pt(r,0,0));p.closeSubPath();g.setColour(blue.withAlpha(full?.24f:.12f));g.fillPath(p);if(full)stroke(g,peak,accent,1);
 }
 void scope(Graphics& g,R a,float alpha=1){
  unsigned wp=d.wp.load();plot(g,a,[&](float x){return .5f+.45f*d.wave[(wp-1024+unsigned(x*1023))&4095].load();},aqua.withAlpha(alpha),1.3f);
 }
 void drawGraph(Graphics& g,R r);
 void drawField(Graphics& g,int j){
  auto& c=defn.controls[j];auto box=cell(j);bool choice=*c.choices;
  bool lit=active==j||yparam==j||hover==j;
  bar(g,box,lit?line:tile);
  auto color=(k==Multiband&&j>=2&&j<=10)?(j<5?accent:j<8?aqua:blue):choice?blue:accent;
  String key=fx.params[j]->parameter->getParameterName(),value=textOf(c,v[j]);
  const auto left=box.getX()+8,right=box.getRight()-7;
  if(mod(k)&&key=="Next param"){
   if(maps&&int(v[mapping::targetIndex(fx)])==4){
    key="MAP";value=String();
    if(auto par=mapping::destination(fx,maps->chosen)){
     value=par->getCurrentValueAsString();auto r=box.withTop(box.getBottom()-4);
     bar(g,r.withWidth(r.getWidth()*par->getCurrentNormalisedValue()),aqua);
    }else value="---";
    label(g,"MAP   /   "+String(maps->chosen+1),{left,box.getY()+3,box.getWidth()-18,17},blue,12);
    label(g,value,{left,box.getY()+18,box.getWidth()-15,box.getHeight()-20},text,16);
    return;
   }
   int dst=int(v[j])-1;key="Next FX";value=String(dst+1);
   if(auto* chain=fx.getOwnerList()){int i=chain->indexOf(&fx);if(i>=0&&i+1<chain->size())if(auto* other=dynamic_cast<Effect*>((*chain)[i+1]))value=dst<int(other->params.size())?other->params[dst]->parameter->getParameterName():"—";}
  }
  bool large=box.getHeight()>=44;
  if(large){
   label(g,key.toUpperCase(),{left,box.getY()+2,box.getWidth()-18,17},dim,12,Justification::centredLeft,true);
   label(g,value,{left,box.getY()+17,box.getWidth()-25,box.getHeight()-20},text,18,Justification::centredLeft,true);
  }else{
   label(g,key,{left,box.getY(),box.getWidth()*.48f,box.getHeight()-3},dim,13,Justification::centredLeft,true);
   label(g,value,{box.getCentreX(),box.getY(),box.getWidth()*.5f-(choice?20:7),box.getHeight()-3},text,14,Justification::centredRight,true);
  }
  if(choice){Path arrow;arrow.addTriangle(right-10,box.getCentreY()-2,right,box.getCentreY()-2,right-5,box.getCentreY()+4);g.setColour(color);g.fillPath(arrow);}
  else{auto strip=box.withTop(box.getBottom()-3);bar(g,strip,grid);float t=c.pos(v[j]),z=c.pos(0.f);bar(g,field(strip,jmin(t,z),0,std::abs(t-z),1),color);bar(g,{strip.getX()+t*(strip.getWidth()-2),strip.getBottom()-7,2,7},text);}
 }
 void paint(Graphics& g)override{
  v=fx.read();g.fillAll(ink);float w=getWidth(),h=getHeight();bar(g,{0,0,w,3},accent);
  label(g,fx.getName().toUpperCase(),{15,4,wide()-(side(k)?(maps?292:178):24),35},text,21,Justification::centredLeft,true);
  label(g,defn.group,{wide()+10,5,w-wide()-120,32},blue,14,Justification::centredLeft,true);
  label(g,String(d.bpm.load(),1)+" BPM",{w-125,4,108,34},dim,13,Justification::centredRight);
  if(side(k)){auto b=sideRect();bar(g,b,grid);String s=fx.getSidechainSourceName();
    label(g,"SC   "+(s.isEmpty()?String(k==Vocoder?"SIN ENTRADA":"INTERNO"):s)+"   +",b.reduced(5,0),aqua,13);}
  if(maps){auto r=mapButton();bar(g,r,maps->expanded?accent:tile);label(g,maps->expanded?"-   MAP":"+   MAP   /   8",r,maps->expanded?ink:accent,13,Justification::centred,true);}
  auto a=graph();if(!maps||!maps->expanded){graticule(g,a);
  {Graphics::ScopedSaveState save(g);g.reduceClipRegion(a.expanded(3).toNearestInt());drawGraph(g,a);}}
  if(maps){
   auto n=mapping::route(fx,maps->chosen);
   if(mapping::learn.waiting(fx,maps->chosen))subLabel=String::fromUTF8("Pulsa un parámetro o mueve un control del VST    /    Esc");
   else if(n.isValid())subLabel=n["device"].toString()+"   /   "+n["name"].toString()+(mapping::destination(fx,maps->chosen)?String():String("   /   OFFLINE"));
  }
  if(!maps||!maps->expanded)label(g,subLabel,{a.getX(),a.getBottom()+5,a.getWidth(),19},dim,12);
  for(int j=0;j<int(defn.controls.size());++j)drawField(g,j);
  float ww=a.getWidth()*.5f;
  for(int j:{0,1}){float x=a.getX()+j*ww,pk=j?d.out.load():d.in.load();
   label(g,j?"OUT":"IN",{x,h-27,35,22},dim,12,Justification::centredLeft,true);
   meter(g,{x+34,h-19,ww-94,7},pk,j?accent:blue);
   label(g,pk>.00001f?String(logLevel(pk),1):String("-inf"),{x+ww-58,h-28,48,24},pk>1?orange:text,12,Justification::centredRight);}
 }
 void popup(int j){
  auto items=StringArray::fromTokens(String::fromUTF8(defn.controls[j].choices),"|","");PopupMenu menu;
  for(int i=0;i<items.size();++i)menu.addItem(i+1,items[i],true,i==int(v[j]));
  menu.showMenuAsync(PopupMenu::Options().withTargetComponent(this),[safe=Component::SafePointer<Panel>(this),j](int id){if(safe&&id){safe->start(j);safe->change(j,float(id-1));safe->finish();}});
 }
 void mouseMove(const MouseEvent& e)override{hover=-1;for(int j=0;j<int(defn.controls.size());++j)if(cell(j).contains(e.position))hover=j;
  float x=clamp01((e.position.x-graph().getX())/graph().getWidth());mouseHz=graph().contains(e.position)?(k==Spectrum&&v[5]?20000*x:axisHz(x)):0;
  if(mouseHz>0)mouseDb=spectrum[jlimit(1,2048,roundToInt(mouseHz*4096/d.sr.load()))];
  setMouseCursor(graph().contains(e.position)?MouseCursor::CrosshairCursor:hover>=0?MouseCursor::PointingHandCursor:MouseCursor::NormalCursor);repaint();
 }
 void mouseExit(const MouseEvent&)override{hover=-1;mouseHz=0;}
 void mouseDoubleClick(const MouseEvent& e)override{
  for(int j=0;j<int(defn.controls.size());++j)if(cell(j).contains(e.position)&&!*defn.controls[j].choices){
   editIndex=j;entry.setBounds(cell(j).toNearestInt());entry.setText(textOf(defn.controls[j],v[j],false),false);entry.setVisible(true);entry.grabKeyboardFocus();entry.selectAll();return;}
 }
 void mouseDown(const MouseEvent& e)override;
 void mouseDrag(const MouseEvent& e)override;
 void mouseUp(const MouseEvent&)override{finish();}
 void mouseWheelMove(const MouseEvent& e,const MouseWheelDetails& wh)override{
  for(int j=0;j<int(defn.controls.size());++j)if(cell(j).contains(e.position)){
   auto& c=defn.controls[j];start(j);change(j,c.step?v[j]+(wh.deltaY>0?1:-1)*c.step:c.at(c.pos(v[j])+wh.deltaY*(e.mods.isShiftDown()?.02f:.23f)));finish();return;}
  Component::mouseWheelMove(e,wh);
 }
};
void Panel::mouseDown(const MouseEvent& e){
 closeEntry();
 if(maps&&mapButton().contains(e.position)){maps->expanded=!maps->expanded;layoutMap();return;}
 if(maps&&int(v[mapping::targetIndex(fx)])==4&&cell(mapping::targetIndex(fx)+1).contains(e.position)){maps->browse(maps->chosen);return;}
 if(side(k)&&sideRect().contains(e.position)){
  auto names=fx.getSidechainSourceNames(true);PopupMenu m;
  for(int j=0;j<names.size();++j)m.addItem(j+1,j?names[j]:String("Sin entrada externa"));
  m.showMenuAsync(PopupMenu::Options().withTargetComponent(this),[safe=Component::SafePointer<Panel>(this),names](int id){
   if(safe&&id){auto& fx=safe->fx;fx.edit.getUndoManager().beginNewTransaction("Sidechain");fx.setSidechainSourceByName(names[id-1]);fx.changed();safe->repaint();}
  });return;
 }
 for(int j=0;j<int(defn.controls.size());j++)if(cell(j).contains(e.position)){
  if(mapping::learn.edit==&fx.edit&&mapping::learn.source!=fx.itemID){mapping::learn.take(fx.params[j]->parameter);return;}
  auto& c=defn.controls[j];if(e.mods.isPopupMenu()||e.mods.isAltDown()){start(j);change(j,c.initial);finish();return;}
  if(*c.choices){popup(j);return;}start(j);return;
 }
 auto r=graph();if(!r.contains(e.position))return;
 float x=(e.position.x-r.getX())/r.getWidth(),y=(r.getBottom()-e.position.y)/r.getHeight();multi=-1;
 int a=defn.x,b=defn.y;
 switch(k){
 case Looper:for(int j=0;j<5;++j)if(loopButton(j).contains(e.position)){fx.command(j+1);return;}break;
 case Rack:{int j=(y<.5f?2:0)+(x>.5f);popup(j*2);return;}
 case Shaper:a=5+jlimit(0,7,roundToInt(x*8));b=-1;break;
 case Three:case Multiband:{int off=k==Three?3:0;int band=x<hzAxis(v[off])?0:x<hzAxis(v[off+1])?1:2;
  for(int j:{0,1})if(std::abs(x-hzAxis(v[off+j]))<.038f){a=off+j;b=-1;multi=3;}
  if(multi<0){a=k==Three?band:2+3*band;b=-1;multi=band;}break;}
 case FilterDelay:multi=jlimit(0,2,int(3*(1-y)));a=multi*3;b=multi*3+2;break;
 case Delay:a=y>.5f?0:1;if(v[3])a=a?6:3;b=2;break;
 case Grain:if(v[6])a=6;break;
 case Echo:if(v[2])a=2;break;
 case Channel:if(x<.24f){a=0;b=-1;}else if(x>.8f){a=2;b=-1;}break;
 case Tuner:a=0;b=-1;break;
 case Spectrum:if(e.getNumberOfClicks()>1)peaks.fill(-140);return;
 case Repeat:a=1;b=2;break;
 default:break;}
 start(a,b);graphDrag=true;mouseDrag(e);
}
void Panel::mouseDrag(const MouseEvent& e){
 if(active<0)return;auto where=graph();auto& c=defn.controls[active];
 if(!graphDrag){
  float t=atStart+float(e.getDistanceFromDragStartX()-e.getDistanceFromDragStartY())/(e.mods.isShiftDown()?1600.f:180.f);
  change(active,c.at(t));return;
 }
 float x=clamp01((e.position.x-where.getX())/where.getWidth()),y=clamp01((where.getBottom()-e.position.y)/where.getHeight());
 if(k==Shaper){int next=5+jlimit(0,7,roundToInt(x*8));if(next!=active){start(next);graphDrag=true;}change(next,100*y);return;}
 if(k==Three||k==Multiband){change(active,multi==3?axisHz(x):k==Three?(y<.03f?-72.f:48*y-36):72*y-72);return;}
 if(k==Channel){if(yparam>=0){change(active,axisHz(x));change(yparam,48*y-24);}else change(active,48*y-24);return;}
 if(k==FilterDelay){change(active,c.at(clamp01((x-.04f)/.47f)));change(yparam,-60+66*clamp01(3*y-2+multi));return;}
 if(k==AutoFilter||k==Erosion){change(active,axisHz(x));change(yparam,defn.controls[yparam].at(y));return;}
 if(k==Limiter){change(0,c.at(x));change(1,-24+24*y);return;}
 if(k==Glue||k==Compressor){change(active,c.at(x));change(1,1+39*(1-y)*(1-y));return;}
 if(k==Tuner){change(active,c.at(x));return;}
 if(k==Delay)y=clamp01(y>.5f?2*y-1:2*y);
 if(k==Reverb||k==Hybrid){change(0,defn.controls[0].at(clamp01((x-.32f*defn.controls[1].pos(v[1]))/.68f)));change(1,defn.controls[1].at(1-y));return;}
 if(k==Delay||k==FilterDelay||k==Echo||k==Grain)x=clamp01((x-.04f)/.47f);
 change(active,c.at(x));if(yparam>=0)change(yparam,defn.controls[yparam].at(y));
}
void Panel::drawGraph(Graphics& g,R a){
 float w=a.getWidth(),h=a.getHeight(),bpm=jmax(1.f,d.bpm.load()),ph=d.phase.load();
 auto& cs=defn.controls;
 auto norm=[&](int i){return cs[i].pos(v[i]);};
 auto marker=[&](float x,float y){node(g,pt(a,x,y),accent);};
 auto tag=[&](String s){label(g,s,a.reduced(9,6).withHeight(21),text,14,Justification::centredLeft,true);};
 auto caption=[&](int x,int y){return String::fromUTF8(cs[x].title)+"   "+textOf(cs[x],v[x])+"     /     "+String::fromUTF8(cs[y].title)+"   "+textOf(cs[y],v[y]);};
 subLabel=caption(defn.x,defn.y);
 auto linear=[&](float p){lineTo(g,pt(a,p,0),pt(a,p,1),aqua,1.3f);};
 auto ticks=[&]{for(float hz:{50,100,250,500,1000,2500,5000,10000})label(g,hz>=1000?String(hz/1000,1)+"k":String(int(hz)),field(a,hzAxis(hz)-.039f,.87f,.078f,.11f),dim,11,Justification::centred);};
 switch(k){
 case Compressor:case Gate:case Glue:case Limiter:{
  bool lim=k==Limiter;float t=lim?v[1]-v[0]:v[0],ra=lim?100000:v[1],bend=lim?(v[5]?5:0):k==Glue?9:v[4],makeup=lim?v[0]:k==Gate?0:v[5];
  auto response=[&](float x){float db=x*72-72;
   float gr=k==Gate?((db<t)!=(v[6]>.5f)?-v[1]:0):knee(db,t,ra,bend);if(k==Glue)gr=jmin(v[4],gr);return (db-gr+makeup+72)/72;};
  float x=clamp01(1+t/72);lineTo(g,pt(a,0,0),pt(a,1,1),line);
  unsigned cursor=d.gp.load();plot(g,a,[&](float f){return 1.f-d.reduction[(cursor+int(f*255))&255].load()/32;},orange,1.5f);
  plot(g,a,response,accent,2.4f);linear(x);marker(x,clamp01(response(x)));
  float input=clamp01(1+logLevel(d.in.load())/72);node(g,pt(a,input,clamp01(response(input))),aqua,6);
  tag("GR   "+String(d.gr.load(),1)+" dB");subLabel="IN   -72 / 0 dB     "+String::fromUTF8("·")+"     "+caption(0,1);break;}
 case Spectrum:case AutoFilter:case Channel:case Three:case Multiband:case Cabinet:case Erosion:{
  fftView(g,a,k==Spectrum);ticks();
  if(k==Spectrum){
   if(mouseHz>0){linear(v[5]?mouseHz/20000:hzAxis(mouseHz));tag(String(mouseHz,1)+" Hz      "+String(mouseDb,1)+" dB");}
   else tag("4096    /    "+String(int(d.sr.load()))+" Hz");
   subLabel=caption(0,1)+"      "+textOf(cs[4],v[4]);break;
  }
  if(k==Three||k==Multiband){
   int off=k==Three?3:0;float edges[]={0,hzAxis(v[off]),hzAxis(v[off+1]),1};
   for(int j=0;j<3;++j){
    auto colour=j==0?accent:j==1?aqua:blue;float lo=edges[j],width=edges[j+1]-lo;
    float t=k==Three?(v[5+j]?0:clamp01((v[j]+36)/48)):clamp01(1+v[2+3*j]/72);
    float db=clamp01((logLevel(d.bands[j])+72)/72);bar(g,field(a,lo+.004f,1-db,width-.008f,db),colour.withAlpha(.2f));
    lineTo(g,pt(a,lo,t),pt(a,lo+width,t),colour,2.3f);
    label(g,j==0?"LOW":j==1?"MID":"HIGH",field(a,lo,.06f,width,.11f),colour,13,Justification::centred,true);
    if(j){linear(lo);node(g,pt(a,lo,.5f),text,6);}
   }break;
  }
  if(k==Channel){
   auto res=[&](int type,float f,float db,float q){return pvlseEq::design({type,true,f,db,q},d.sr.load()).stage[0];};
   auto c0=res(pvlseEq::lowShelf,135,v[0],.7),c1=res(pvlseEq::bell,v[3],v[1],v[4]),c2=res(pvlseEq::highShelf,5300,v[2],.7),hp=res(pvlseEq::highPass12,v[5],0,.707f);
   plot(g,a,[&](float t){auto z=std::polar(1.,-double(tau)*axisHz(t)/d.sr.load());return .5+20*std::log10(jmax(1.e-7,c0.magnitude(z)*c1.magnitude(z)*c2.magnitude(z)*hp.magnitude(z)))/48;},accent);
   for(int j=0;j<3;j++)marker(j==0?.17f:j==1?hzAxis(v[3]):.88f,.5f+v[j]/48);
  }else if(k==AutoFilter){
   float hz=v[0];plot(g,a,[&](float t){float f=axisHz(t)/hz,r=f/v[1],diff=1-f*f;
    float num=v[2]==0?1:v[2]==1?f*f:v[2]==2?r:std::abs(diff);
    return .58f+logLevel(num/std::sqrt(diff*diff+r*r))/62;},accent);
   if(d.motion>0)linear(hzAxis(d.motion));marker(hzAxis(hz),norm(1));
  }else if(k==Cabinet){
   float l=v[4]+(3-v[0])*7,hz=v[5]*(1.1f-.004f*v[2])*(v[3]==1?1.27f:v[3]==2?.72f:1);
   plot(g,a,[&](float t){float f=axisHz(t);return .7f-.35f*std::log10(1+std::pow(l/f,4)+std::pow(f/hz,4))+.09f*std::cos(tau*f*(.00033f+v[1]*.000055f))*v[1]*.01f;},accent);
   tag(textOf(cs[0],v[0])+"    /    "+textOf(cs[3],v[3]));marker(norm(1),norm(2));
  }else{
   plot(g,a,[&](float t){float x=(t-hzAxis(v[0]))*(3+v[2]*.22f);return .09f+.008f*v[1]*std::exp(-x*x);},accent);
   marker(hzAxis(v[0]),norm(1));}break;}
 case Amp:case Tube:case Pedal:case Redux:case Saturator:case Overdrive:case Roar:case Drum:{
  scope(g,a,.24f);lineTo(g,pt(a,0,.5f),pt(a,1,.5f),line);lineTo(g,pt(a,.5f,0),pt(a,.5f,1),line);
  if(k==Roar)for(int j=0;j<3;++j){auto q=field(a,float(j)/3,.06f,.325f,.86f);bar(g,q,tile.withAlpha(.7f));
   plot(g,q,[&](float x){float t=(x*2-1)*Decibels::decibelsToGain(v[j]);return .5f+.38f*(v[j+3]==0?std::tanh(t):v[j+3]==1?jlimit(-1.f,1.f,t):1-4*std::abs((t+1)*.25f-std::floor((t+1)*.25f)-.5f));},j==0?accent:j==1?aqua:orange);
   label(g,String(j+1)+"    "+textOf(cs[3+j],v[3+j]),q.reduced(5).withHeight(18),text,13);}
  else if(k==Drum){
   plot(g,a,[&](float t){return .5f+.0045f*v[5]*std::sin(v[3]*t*tau*.15f)*std::exp(-t*1000/v[4]);},aqua);
   plot(g,a,[&](float t){return .5f+.43f*transfer(k,t*2-1,v);},accent);
  }else{
   plot(g,a,[](float t){return .05f+.9f*t;},line,1);
   plot(g,a,[&](float t){return .5f+.45f*transfer(k,t*2-1,v);},accent,2.3f);
   float p=clamp01(.5f+.5f*d.in.load());marker(p,clamp01(.5f+.45f*transfer(k,p*2-1,v)));
   if(k==Amp||k==Pedal)tag(textOf(cs[0],v[0]).toUpperCase());if(k==Redux)tag(String(int(v[0]))+" BIT   /   "+String(int(v[1]))+" Hz");
   if(k==Saturator)tag(textOf(cs[2],v[2]).toUpperCase());
  }break;}
 case AutoPan:case Lfo:case Shaper:case Phaser:case Chorus:case Follower:case Shifter:case Vinyl:{
  if(k==Follower){scope(g,a,.42f);
   plot(g,a,[&](float x){return .91f*clamp01(d.reduction[(d.gp.load()+int(255*x))&255].load());},accent,2);
   bar(g,field(a,.025f,1-clamp01(d.motion),.034f,clamp01(d.motion)),accent);tag("ENV   "+String(d.motion.load()*100,1)+" %");
  }else if(k==Shaper){
   plot(g,a,[&](float x){return shape(x,v);},accent,2.4f);for(int i=0;i<8;i++)marker(i*.125f,v[5+i]*.01f);
  }else if(k==Vinyl){scope(g,a,.6f);plot(g,a,[&](float t){return .5f+.0035f*v[3]*std::sin(t*tau)+.0015f*v[4]*std::sin(t*tau*9.59f);},accent);
   for(int i=0;i<jmin(40,int(v[2]*.4f));++i)bar(g,field(a,std::fmod(.1618f*i+.05f,1.f),.13f,.004f,.13f+.2f*std::sin(i*.28f)),orange);
  }else{
   int count=k==Chorus&&v[4]==1?3:k==AutoPan||k==Chorus||k==Phaser?2:1;
   for(int j=0;j<count;j++){
    float offset=k==AutoPan?(v[5]+j*v[2])/360:k==Lfo?v[4]/360:k==Chorus?(j*v[5])/360:k==Phaser?j*v[6]/360:0.f;
    float depth=k==Phaser?v[2]:k==Shifter?jmax(12.f,v[5]):v[1];
    plot(g,a,[&](float x){return .5f+.0045f*depth*oscillator(x+offset,k==Lfo?int(v[2]):k==AutoPan?int(v[3]):0,std::sin(738.f*std::floor(8*x)));},j==0?accent:j==1?blue:orange);
   }
   if(k==Shifter){scope(g,a,.45f);tag(textOf(cs[2],v[2]).toUpperCase());}
  }
  if(k!=Follower)linear(ph);
  if(mod(k))subLabel=caption(k==Follower?4:k==Lfo?5:3,k==Follower?3:1);break;}
 case Reverb:case Hybrid:{
  auto pre=norm(1)*.32f,amp=norm(0);int count=k==Hybrid?32:8;
  for(int j=0;j<count;j++){float x=pre+(j+1)*.26f/count,height=(.35f+.5f*std::abs(std::cos((j+v[2])*7.3f)))*std::exp(-.04f*j);
   lineTo(g,pt(a,x,0),pt(a,x,height),blue,2);}
  for(int j=0;j<120;++j){float t=j/120.f,x=pre+(1-pre)*t,hgt=.91f*std::exp(-t*3/(.12f+amp))*(.2f+.8f*std::abs(std::cos(6.7f*j)));
   lineTo(g,pt(a,x,0),pt(a,x,hgt),aqua.withAlpha(.49f));}
  plot(g,a,[&](float x){return x<pre?0:.91f*std::exp(-(x-pre)*3/(.12f+amp));},accent);
  label(g,String(v[0],2)+" s",field(a,.5f,.05f,.46f,.23f),text,30,Justification::centredRight,true);
  subLabel=caption(1,0);break;}
 case Repeat:case Delay:case Echo:case FilterDelay:case Grain:{
  if(k==Repeat){int slots=1<<(4-int(v[1]));for(int j=0;j<16;++j){
    float p=(j+.5f)/16;bool on=j<v[2]*.16f;bar(g,field(a,j/16.f+.004f,.27f,.054f,.58f),on?accent.withAlpha(.85f-.035f*j):line);
    if(j%slots==0)lineTo(g,pt(a,p,.08f),pt(a,p,.95f),aqua,1);}
    tag(textOf(cs[1],v[1])+"   /   "+textOf(cs[0],v[0]));break;}
  int lanes=k==FilterDelay?3:k==Grain?1:2;
  for(int j=0;j<lanes;j++){
   auto area=field(a,0,float(j)/lanes,1,1.f/lanes);
   auto c=j==0?accent:j==1?blue:orange;int id=k==FilterDelay?j*3:k==Delay?j:0;
   float f=k==FilterDelay?norm(9):k==Delay?norm(2):k==Echo?norm(1):norm(5);
   float t=norm(id),lvl=k==FilterDelay?norm(id+2):k==Grain?norm(1):f;
   int grid=k==Delay?int(v[3]):k==Echo?int(v[2]):k==Grain?int(v[6]):0;
   if(grid)t=grid/12.f*(k==Echo&&j==1?1.25f:k==Delay&&j==1?v[6]:1.f);
   float dt=jlimit(.035f,.9f,.04f+t*.47f);
   for(int z=1;z*dt<1;++z){float y=(.2f+.72f*lvl)*std::pow(f,z-1);
    lineTo(g,pt(area,z*dt,0),pt(area,z*dt,y),c,3);
    if(k==Grain)for(int ii=1;ii<=8;ii++)lineTo(g,pt(area,z*dt+.001f*v[2]*std::sin(ii*4.f),0),pt(area,z*dt+.001f*v[2]*std::sin(ii*4.f),y*(.2f+ii*.08f)),aqua,1);}
   auto txt=grid?textOf(cs[k==Delay?3:k==Echo?2:6],grid):textOf(cs[id],v[id]);
   if(grid&&j==1)txt+=" x"+String(k==Echo?1.25f:v[6],2);
   label(g,(lanes==1?String("GRAIN  "):String(lanes==3&&j==1?"C   ":j?"R   ":"L   "))+txt,area.reduced(8,3).withHeight(19),text,13,Justification::centredLeft,true);
  }if(k==Echo&&v[2])subLabel=caption(2,1);if(k==Delay&&v[3])subLabel=caption(3,2);break;}
 case Resonators:case Corpus:case SpectralRes:case SpectralTime:case Vocoder:{
  if(k==SpectralRes||k==SpectralTime||k==Vocoder)fftView(g,a);
  if(k==Vocoder){int nb=8+8*int(v[6]);for(int i=0;i<nb;++i){
   float t=clamp01(1+logLevel(d.bands[i])/72);
   bar(g,field(a,i/float(nb)+.004f,1-t,.93f/nb,t),i%2?aqua:accent);
  }tag(textOf(cs[0],v[0])+"    /    "+String(nb)+" BANDS");break;}
  if(k==SpectralTime){for(int j=0;j<52;j++){float x=j/52.f;
    float t=.05f+.87f*norm(0)*(1-.0098f*v[2]*(v[5]==0?x:v[5]==1?1-x:std::fmod(j*.61803f,1.f)));
    bar(g,field(a,x,1-t,.015f,.024f),v[3]?orange:accent);}
    tag(v[3]?"FREEZE":"FFT   /   1024");break;}
  int count=k==SpectralRes?int(v[3]):5;
  float ratios[4][5]={{1,2.76f,5.4f,8.94f,13.3f},{1,1.52f,2.13f,2.88f,3.54f},{1,2,3,4,5},{1,3,5,7,9}};
  for(int j=0;j<count;++j){
   float f=v[0]*(k==Resonators?std::exp2((j?v[1+j]:0)/12):k==Corpus?ratios[int(v[2])][j]*(1+j*v[3]*.00039f):(j+1)*(1+.00001f*v[4]*(j+1)));
   if(f>=20000)continue;
   float x=hzAxis(f);float height=.88f*std::exp(-float(j)/count);
   bar(g,field(a,x-.006f,1-height,.012f,height),j?blue:accent);
   if(j<5)node(g,pt(a,x,height),j?aqua:accent,6);
  }ticks();break;}
 case Tuner:case AutoShift:{
  float f=d.pitch.load(),ref=k==Tuner?v[0]:440;float note=f>0?69+12*std::log2(f/ref):0;
  float cents=(note-std::round(note))*100;
  for(int j=0;j<=40;++j){float x=.05f+.9f*j/40;lineTo(g,pt(a,x,.2f),pt(a,x,j%5?.28f:.35f),j==20?accent:dim,j%5?1:2);}
  float x=.5f+.009f*cents;
  if(f>0){if(k==Tuner&&v[3]){for(int j=0;j<12;++j)bar(g,field(a,std::fmod((j+ph)/12,1.f),.63f,.035f,.09f),aqua);}
   lineTo(g,pt(a,x,.14f),pt(a,x,.44f),std::abs(cents)<4?accent:orange,4);
  }
  label(g,f>0?MidiMessage::getMidiNoteName(roundToInt(note),true,true,4):String("—"),field(a,.05f,.06f,.4f,.42f),accent,54,Justification::centredLeft,true);
  label(g,String(f,2)+" Hz",field(a,.46f,.09f,.48f,.23f),text,23,Justification::centredRight,true);
  label(g,String(cents,1)+" ct",field(a,.5f,.34f,.44f,.14f),aqua,18,Justification::centredRight);
  subLabel=k==Tuner?"-50 ct                        0 ct                        +50 ct":caption(0,1);break;}
 case Rack:{
  for(int j=0;j<4;++j){int chain=j/2;auto z=field(a,.025f+(j%2)*.49f,.065f+chain*.48f,.46f,.38f);
   auto color=chain==0?accent:aqua;bar(g,z,tile);bar(g,z.withWidth(3),color);
   label(g,String(chain?"B":"A")+String(j%2+1)+"   /   "+String(v[j*2+1],0)+" %",z.reduced(10,6).withHeight(17),color,13);
   label(g,textOf(cs[2*j],v[2*j]),z.reduced(10,4).withTrimmedTop(16),text,18,Justification::centredLeft,true);
   bar(g,z.withTop(z.getBottom()-3).withWidth(norm(2*j+1)*z.getWidth()),color);}
  subLabel="A   "+String(100-v[8],1)+" %           B   "+String(v[8],1)+" %";break;}
 case Utility:{
  auto mid=pt(a,.5f,.31f);lineTo(g,pt(a,.5f,.06f),pt(a,.5f,.96f),dim);
  for(int j=0;j<4;++j){Path p;p.addCentredArc(mid.x,mid.y,44.f+34*j,22.f+29*j,0,-1.55f,1.55f,true);stroke(g,p,grid,1);}
  auto omega=v[1]*.0157f,spread=v[0]*.0074f;
  for(int j:{-1,1}){float t=omega+j*spread;lineTo(g,mid,mid+Pt(std::sin(t)*135,-std::cos(t)*100),j<0?aqua:accent,3);}
  float corr=clamp01(.5f+.5f*d.corr.load());bar(g,field(a,.05f,.87f,.9f,.044f),grid);node(g,pt(a,.05f+.9f*corr,.11f),corr>.5f?accent:orange,8);
  subLabel="CORR   "+String(d.corr.load(),2)+"     /     "+caption(0,1);break;}
 case Looper:{
  auto rr=field(a,.015f,.18f,.97f,.51f);
  for(int j=0;j<256;++j){float x=j/256.f,height=clamp01(d.loop[j])*.5f;lineTo(g,pt(rr,x,.5f-height),pt(rr,x,.5f+height),d.run==1?orange:aqua);}
  lineTo(g,pt(rr,d.loopPos,0),pt(rr,d.loopPos,1),accent,2);
  tag(String(d.duration.load(),2)+" s    /    "+textOf(cs[0],v[0]));
  const char* names[]={"REC","PLAY","DUB","STOP","CLEAR"};
  for(int j=0;j<5;++j){auto b=loopButton(j);bool on=d.run==j+1;bar(g,b,on?(j==0?orange:accent):grid);label(g,names[j],b,on?ink:text,13,Justification::centred,true);}
  subLabel=caption(3,4);break;}
 default:break;
 }
}
// Alternate input for the original engines retained for older sessions.
// Parameters with a discrete range get their own switch row. Values stay attached to the original DSP.
struct StripPanel:Component,private Timer {
 te::Plugin::Ptr p;OnParameter touch;int active=-1;float start=0;
 int total()const{return p->getNumAutomatableParameters();}
 StripPanel(te::Plugin::Ptr plugin,OnParameter cb):p(plugin),touch(std::move(cb)){
  getProperties().set("fitHeight",true);setSize(820,jmax(287,68+38*((total()+2)/3)));startTimerHz(16);}
 void timerCallback()override{if(isShowing())repaint();}
 R fieldAt(int j){int rows=jmax(4,(total()+2)/3);float w=(getWidth()-22)/3.f,h=(getHeight()-60)/float(rows);
  return {12+(j%3)*w,51+(j/3)*h,w-5,h-5};}
 void paint(Graphics& g)override{
  g.fillAll(ink);float w=getWidth();bar(g,{0,0,w,3},blue);
  label(g,p->getName().toUpperCase(),{14,6,w*.6f,37},text,20,Justification::centredLeft,true);
  for(int j=0;j<total();++j){auto a=p->getAutomatableParameter(j);auto b=fieldAt(j);bar(g,b,active==j?line:tile);
   bar(g,b.withWidth(a->getCurrentNormalisedValue()*b.getWidth()),selection);
   bar(g,b.withTop(b.getBottom()-3).withWidth(a->getCurrentNormalisedValue()*b.getWidth()),aqua);
   label(g,a->getParameterName(),field(b,.03f,0,.54f,.94f),text,14);
   label(g,a->getCurrentValueAsString(),field(b,.58f,0,.39f,.94f),accent,14,Justification::centredRight,true);}
 }
 void mouseDown(const MouseEvent& e)override{for(int j=0;j<total();j++)if(fieldAt(j).contains(e.position)){
  active=j;auto a=p->getAutomatableParameter(j);touch(a);a->parameterChangeGestureBegin();start=a->getCurrentNormalisedValue();p->edit.getUndoManager().beginNewTransaction(p->getName());
  if(!e.mods.isShiftDown())a->setParameter(a->valueRange.snapToLegalValue(a->valueRange.convertFrom0to1(clamp01((e.position.x-fieldAt(j).getX())/fieldAt(j).getWidth()))),sendNotification);
  break;}}
 void mouseDrag(const MouseEvent& e)override{if(active>=0){auto a=p->getAutomatableParameter(active);float x=e.mods.isShiftDown()?start+e.getDistanceFromDragStartX()/1900.f:(e.position.x-fieldAt(active).getX())/fieldAt(active).getWidth();a->setParameter(a->valueRange.snapToLegalValue(a->valueRange.convertFrom0to1(clamp01(x))),sendNotification);}}
 void mouseUp(const MouseEvent&)override{if(active>=0)p->getAutomatableParameter(active)->parameterChangeGestureEnd();active=-1;}
 ~StripPanel()override{if(active>=0)p->getAutomatableParameter(active)->parameterChangeGestureEnd();}
};
}
std::unique_ptr<Component> makePanel(te::Plugin::Ptr p,OnParameter cb){
 if(auto* fx=dynamic_cast<Effect*>(p.get()))return std::make_unique<Panel>(*fx,std::move(cb));
 if(auto* ins=dynamic_cast<te::InsertPlugin*>(p.get()))return std::make_unique<InsertPanel>(*ins);
 if(dynamic_cast<te::LowPassPlugin*>(p.get())||dynamic_cast<te::ReverbPlugin*>(p.get())||dynamic_cast<te::DelayPlugin*>(p.get())||dynamic_cast<te::CompressorPlugin*>(p.get())||dynamic_cast<::Utility*>(p.get())||dynamic_cast<PeakLimiter*>(p.get()))return std::make_unique<StripPanel>(p,std::move(cb));
 return {};
}
}
