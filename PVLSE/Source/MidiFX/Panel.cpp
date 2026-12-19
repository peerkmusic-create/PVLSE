#include "Devices.h"
#include "Receiver.h"
#include "../Theme.h"
#include "../DeviceEditorHost.h"
#include <deque>
namespace pmidi {
using namespace palette;
using R=Rectangle<float>;
using PointF=Point<float>;
namespace {
const Colour black(0xff180f2b),grid(0xff49385e),slab(0xff32214e),sky(0xff87d3ff),paper(0xfff1ebff);
constexpr float W=860,H=310;
String indexText(int n){return String(n).paddedLeft('0',2);}
void rect(Graphics& g,R r,Colour c){g.setColour(c);g.fillRect(r);}
void label(Graphics& g,String s,R r,Colour c,float size=13,int align=Justification::centredLeft,bool bold=false){
 g.setColour(c);g.setFont(Font(size,bold?Font::bold:Font::plain));g.drawFittedText(s,r.toNearestInt(),Justification(align),1,.76f);
}
void write(Graphics& g,String s,float x,float y,float w,Colour c,float size=13,bool bold=false){
 label(g,s,{x,y,w,19},c,size,Justification::centredLeft,bold);
}
void line(Graphics& g,float x,float y,float xx,float yy,Colour c,float width=1.f){
 g.setColour(c);g.drawLine(x,y,xx,yy,width);
}
float norm(float v){return jlimit(0.f,1.f,v);}
R sub(R r,float x,float y,float w,float h){return {r.getX()+x*r.getWidth(),r.getY()+y*r.getHeight(),w*r.getWidth(),h*r.getHeight()};}
void pad(Graphics& g,R r,Colour c,int nx=8,int ny=4){
 rect(g,r,c);
 for(int i=1;i<nx;i++)rect(g,sub(r,float(i)/nx,0,0,1).withWidth(1),grid.withAlpha(.66f));
 for(int i=1;i<ny;i++)rect(g,sub(r,0,float(i)/ny,1,0).withHeight(1),grid.withAlpha(.66f));
}
void dot(Graphics& g,float x,float y,Colour c){
 rect(g,{x-6,y-6,12,12},black);rect(g,{x-4,y-4,8,8},c);
}
template<class F> void curve(Graphics& g,R r,F f,Colour col){
 Path p;
 for(int n=0;n<=200;++n){float u=n/200.f;auto x=r.getX()+r.getWidth()*u,y=r.getBottom()-r.getHeight()*norm(f(u));if(!n)p.startNewSubPath(x,y);else p.lineTo(x,y);}
 g.setColour(col);g.strokePath(p,PathStrokeType(2.f));
}
struct Hit{R box;int control,mode;}; // 0 field, 1 vertical, 2 horizontal, 3 toggle, 4 values
struct Panel final:Component,private Timer{
 te::Plugin::Ptr keep;Device& fx;
 std::function<void(te::AutomatableParameter::Ptr)> touch;
 int lane=-1,selected=-1,drag=-1,action=0,base=0,hover=-1,lastTotal=0,scroll=0;
 bool rack=false,editing=false;
 Kind k=Count;Values v{};R zone,dragRect;
 Scope* meter=nullptr;
 std::vector<Hit> hits;
 std::vector<DeviceParameterAction::Change> changes;
 std::deque<Record> rows;
 TextEditor editor;
 int editId=-1;
 float flash=0;
 const R prev{252,8,29,30},preset{284,8,282,30},next{569,8,29,30},panic{778,8,72,30};
 explicit Panel(Device& dev,std::function<void(te::AutomatableParameter::Ptr)> cb):keep(&dev),fx(dev),touch(std::move(cb)){
  rack=fx.def.kind==Rack;if(rack)lane=0;sync();
  setComponentID("midi-"+String(fx.def.id));getProperties().set("fitHeight",true);
  setSize(int(W),int(height()));hits.reserve(64);
  addChildComponent(editor);editor.setJustification(Justification::centred);editor.setSelectAllWhenFocused(true);
  editor.onReturnKey=[this]{int i=editId;if(i>=0){auto str=editor.getText();close();begin(i);apply(i,str.getIntValue());end();}};
  editor.onFocusLost=[this]{close();};editor.onEscapeKey=[this]{close();};
  startTimerHz(24);
 }
 ~Panel()override{stopTimer();editor.onFocusLost=nullptr;end();}
 float height()const{return H+(rack?55.f:0.f);}
 PointF point(PointF p)const{return {p.x*W/getWidth(),p.y*height()/getHeight()};}
 R fieldToActual(R r)const{return {r.getX()*getWidth()/W,r.getY()*getHeight()/height(),r.getWidth()*getWidth()/W,r.getHeight()*getHeight()/height()};}
 void sync(){
  auto nextKind=rack?fx.laneKind(lane):fx.def.kind;
  if(nextKind==Rack)nextKind=Count;
  Scope* m=lane<0?&fx.scope:&fx.lanes[lane];
  if(meter!=m||k!=nextKind){end();rows.clear();scroll=0;hits.clear();close();}
  k=nextKind;meter=m;v=fx.read(lane);
  selected=-1;
  if(k<Count){
   int i=0;auto saved=fx.state.getProperty("pmidiPreset"+String(lane+1)).toString();
   for(auto& p:spec(k).patches){if(p.values==v){if(selected==-1)selected=i;if(p.name==saved){selected=i;break;}}++i;}
   if(saved=="Init"&&v==defaults(k))selected=-1;
  }
 }
 void timerCallback()override{
  sync();int ticks=meter->events.load();if(ticks!=lastTotal)flash=1;else flash*=.78f;lastTotal=ticks;
  if(k==Monitor){
   auto r=meter->fifo.read(meter->fifo.getNumReady());
   r.forEach([&](int i){rows.push_front(meter->log[size_t(i)]);if(rows.size()>256)rows.pop_back();});
  }
  if(isShowing())repaint();
 }
 int param(int id)const{return (lane<0?0:Device::base(lane)+1)+id;}
 void close(){editId=-1;editor.setVisible(false);}
 void begin(int id){
  if(k==Count||id<0||id>=int(spec(k).controls.size()))return;
  if(!editing){fx.edit.getUndoManager().beginNewTransaction(fx.getName());editing=true;}
  auto a=fx.params[param(id)]->parameter;
  for(auto& q:changes)if(q.id==a->paramID)return;
  changes.push_back({fx.itemID,a->paramID,a->getCurrentValue(),a->getCurrentValue()});
  a->parameterChangeGestureBegin();if(touch)touch(a);
 }
 void apply(int id,int value){
  if(k>=Count||!isPositiveAndBelow(id,int(spec(k).controls.size())))return;
  begin(id);v[id]=spec(k).controls[id].bounded(value);fx.set(param(id),v[id]);repaint();
 }
 void end(){
  if(editing){
   bool diff=false;
   for(auto& c:changes)if(auto p=fx.getAutomatableParameterByID(c.id)){
    p->parameterChangeGestureEnd();c.after=p->getCurrentValue();diff|=c.after!=c.before;
   }
   if(diff)fx.edit.getUndoManager().perform(new DeviceParameterAction(fx.edit,changes));
  }
  editing=false;changes.clear();drag=-1;
 }
 void load(int i){end();fx.patch(i,lane);sync();repaint();}
 void popup(StringArray menu,int checked,std::function<void(int)> cb){
  PopupMenu m;int n=0;
  for(auto& s:menu){m.addItem(n+1,s,true,n==checked);++n;}
  m.showMenuAsync(PopupMenu::Options().withMaximumNumColumns(3),[safe=Component::SafePointer<Panel>(this),cb=std::move(cb)](int id){if(safe&&id)cb(id-1);});
 }
 bool mapControl()const{return k==CC||k==Env||k==Shape||k==Expression;}
 te::Plugin* receiver()const{
  if(auto* list=fx.getOwnerList())for(int i=list->indexOf(&fx)+1;i<list->size();++i){
    auto* p=(*list)[i];if(p->isSynth())return dynamic_cast<Receiver*>(p)?p:nullptr;
  }
  return nullptr;
 }
 std::vector<std::pair<int,String>> sources()const{
  std::vector<std::pair<int,String>> menu;
  if(k==Env||k==Shape)menu.emplace_back(k==Env?v[6]:v[2],String(spec(k).title));
  if(k==CC)for(int j=0;j<8;++j)if(v[3+2*j]>=0)menu.emplace_back(v[3+2*j],"Fader "+String(j+1));
  if(k==Expression)for(int j=0;j<6;++j)if(v[j]>=0)menu.emplace_back(v[j],spec(k).controls[j].name);
  return menu;
 }
 void mapCC(){
  auto* p=receiver();auto* r=dynamic_cast<Receiver*>(p);
  if(!p||!r||!r->numAssignable()){
   AlertWindow::showMessageBoxAsync(MessageBoxIconType::InfoIcon,"MIDI MAP",String::fromUTF8("Añade un instrumento nativo compatible o Sampler después del efecto. Los instrumentos externos reciben los mensajes CC directamente."));return;
  }
  PopupMenu menu;menu.addSectionHeader(p->getName());
  auto inputs=sources();
  std::vector<std::pair<int,int>> choices;
  if(inputs.empty()){menu.addItem(1,"Activa un destino CC",false);menu.showMenuAsync(PopupMenu::Options());return;}
  for(auto& input:inputs){
   auto cc=input.first;
   PopupMenu group;
   bool any=false;
   for(int i=r->firstAssignable();i<r->numAssignable();++i){
    auto param=p->getAutomatableParameter(i);if(!param)continue;
    int linked=r->assignedCC(i);any|=linked==cc;
    choices.emplace_back(i,cc);
    auto title=param->getParameterName();
    if(linked>=0)title+="   /   CC "+String(linked);
    group.addItem(int(choices.size()),title,true,linked==cc);
   }
   menu.addSubMenu(input.second+"   /   CC "+String(cc),group,true,Image(),any);
  }
  menu.showMenuAsync(PopupMenu::Options(),[safe=Component::SafePointer<Panel>(this),target=te::Plugin::Ptr(p),choices](int id){
   if(!safe||!id||id>int(choices.size())||safe->receiver()!=target.get())return;
   auto* recv=dynamic_cast<Receiver*>(target.get());if(!recv)return;
   auto [index,cc]=choices[id-1];
   auto& undo=safe->fx.edit.getUndoManager();undo.beginNewTransaction("MIDI MAP");
   recv->assignCC(index,recv->assignedCC(index)==cc?-1:cc,&undo);safe->repaint();
  });
 }
 void top(Graphics& g){
  rect(g,{0,0,W,46},black);rect(g,{10,9,38,28},accent);
  label(g,indexText(int(fx.def.kind)+1),{10,9,38,28},black,16,Justification::centred,true);
  label(g,fx.getName(),{58,3,187,39},paper,19,Justification::centredLeft,true);
  if(k<Count&&!spec(k).patches.empty()){
   for(auto box:{prev,preset,next})rect(g,box,slab);
   label(g,"<",prev,sky,21,Justification::centred,true);
   label(g,">",next,sky,21,Justification::centred,true);
   auto s=selected>=0?spec(k).patches[selected].name.upToLastOccurrenceOf(".adv",false,false):v==defaults(k)?String("Init"):String("Custom");
   label(g,s,preset.reduced(10,0),paper,14,Justification::centredLeft,true);
   label(g,"v",preset.withTrimmedLeft(preset.getWidth()-25),sky,12,Justification::centred);
  }else if(k<Count){
   String cat=k==CC?"CONTROL CHANGE   /   08":k==Monitor?"EVENT LOG   /   256":k==Shape?"CC CURVE   /   16":k==Expression?"MIDI ROUTING   /   06":"MIDI";
   label(g,cat,{253,9,340,28},sky,13,Justification::centredLeft,true);
  }
  rect(g,{618,16,6,14},accent.withAlpha(.24f+.75f*flash));
  if(mapControl()){
   auto* r=dynamic_cast<Receiver*>(receiver());int assigned=0;
   if(r){auto src=sources();for(int i=r->firstAssignable();i<r->numAssignable();++i)
     for(auto& pair:src)if(r->assignedCC(i)==pair.first){++assigned;break;}}
   rect(g,{632,8,137,30},assigned?accent:slab);
   label(g,assigned?"MAP   /   "+String(assigned):String("MAP   /   CC"),{632,8,137,30},assigned?black:sky,13,Justification::centred,true);
  }else{
  write(g,"IN   "+note(meter->in.load()),634,13,66,dim,12);
  write(g,"OUT   "+note(meter->out.load()),700,13,77,accent,12,true);
  }
  rect(g,panic,slab);label(g,k==Monitor?"CLEAR":"PANIC",panic,orange,12,Justification::centred,true);
 }
 R routeBox()const{return {10,53,112,36};}
 R splitBox()const{return {126,53,88,36};}
 R slotBox(int j)const{return {220+j*158.f,53,155,36};}
 void rackRow(Graphics& g){
  auto r=fx.read();rect(g,routeBox(),ink);rect(g,splitBox(),ink);
  label(g,fx.def.controls[0].text(r[0]),routeBox(),aqua,14,Justification::centred,true);
  label(g,r[0]>1?"Split "+String(r[1]):r[0]?"AB / CD":"A > D",splitBox(),r[0]>1?paper:dim,12,Justification::centred);
  for(int j=0;j<4;++j){
   auto b=slotBox(j);auto type=fx.laneKind(j);rect(g,b,j==lane?lineColour():ink);
   auto dotBox=b.removeFromLeft(25);rect(g,dotBox.reduced(3,6),r[2+j]?accent:grid);
   label(g,String::charToString(char('A'+j)),dotBox,r[2+j]?black:dim,13,Justification::centred,true);
   auto arrow=b.removeFromRight(21);label(g,"v",arrow,sky,14,Justification::centred,true);
   label(g,type==Count||type==Rack?String("Off"):String(spec(type).title),b,whiteText(j),13,Justification::centred,true);
  }
 }
 Colour lineColour()const{return Colour(0xff534474);}
 Colour whiteText(int j)const{return lane==j?paper:dim;}
 int fields()const{
  switch(k){case Chord:return 4;case CC:return 3;case Scale:return 5;case Shape:return 8;case Expression:return 5;default:return int(spec(k).controls.size());}
 }
 void field(Graphics& g,int id,R b){
  auto& c=spec(k).controls[id];
  float val=norm(float(v[id]-c.lo)/jmax(1,c.hi-c.lo));
  rect(g,b,id==drag?lineColour():id==hover?selectedLane:slab);
  rect(g,b.withTop(b.getBottom()-3),grid);
  rect(g,b.withTop(b.getBottom()-3).withWidth(b.getWidth()*val),c.choices.isNotEmpty()?sky:accent);
  auto a=b.reduced(8,3);
  if(b.getHeight()>41){
   label(g,c.name,a.removeFromTop(17),dim,12);
   label(g,c.text(v[id]),a,paper,17,Justification::centredLeft,true);
  }else{
   auto left=a.removeFromLeft(a.getWidth()*.54f);
   label(g,c.name,left,dim,12);label(g,c.text(v[id]),a,paper,13,Justification::centredRight,true);
  }
  hits.push_back({b,id,0});
 }
 void paint(Graphics& g)override{
  sync();hits.clear();g.fillAll(panel);g.addTransform(AffineTransform::scale(getWidth()/W,getHeight()/height()));
  top(g);if(rack)rackRow(g);
  float topY=rack?99:54;
  if(k==Count){label(g,"Elige un efecto desde el selector de la ranura",{12,topY,835,210},dim,17,Justification::centred);return;}
  int count=fields();int columns=count<=5?1:2;int nrows=(count+columns-1)/columns;
  float width=columns==1?215:321,cellWidth=width/columns,cellHeight=222.f/nrows;
  for(int j=0;j<count;++j)field(g,j+(k==Expression?6:0),{W-width-6+(j%columns)*cellWidth,topY+(j/columns)*cellHeight,cellWidth-5,cellHeight-5});
  zone={10,topY,W-width-26,217};rect(g,zone,black);
  switch(k){
   case Arp:arp(g);break;case Chord:chords(g);break;case CC:cc(g);break;
   case Scale:scale(g);break;case Pitch:pitch(g);break;case Velocity:vel(g);break;
   case Monitor:monitor(g);break;case Env:envelope(g);break;case Expression:expression(g);break;
   case Shape:shape(g);break;case Randomize:random(g);break;case Echo:echo(g);break;
   case Length:length(g);break;case MPE:mpe(g);break;default:break;
  }
  rect(g,{10,topY+225,W-20,1},lineColour());
  static const char* hints[]={"Arrastra en la rejilla para cambiar Gate. Hold mantiene el acorde.","Arrastra una barra para enviar su valor. Pulsa el CC para reasignarlo.","Arrastra las barras de intervalo y de ganancia. Un intervalo de 0 desactiva la voz.",
    "Arrastra los nodos de ataque, caída, sostenimiento y salida.","Pulsa el destino de cada fuente para cambiar su CC.","","Rueda para revisar el registro. Freeze detiene la vista sin cortar el MIDI.",
    "Pitch bend, presión y CC 74 por canal. Valores negativos invierten la respuesta.","Arrastra en la gráfica para cambiar Feedback.","Arrastra el extremo derecho para cambiar Gate.","Arrastra en la línea para transponer por semitonos.",
    "Arrastra en la rejilla para cambiar la probabilidad.","Pulsa las notas para activar o desactivar grados de la escala.","Dibuja los 16 pasos arrastrando. Smooth controla la interpolación.","Arrastra en la curva para cambiar Drive. Doble clic en un valor para editarlo."};
  write(g,String::fromUTF8(hints[k]),12,topY+230,703,dim,12);
  label(g,"MIDI   /   "+String(lastTotal),{717,topY+228,130,22},sky,12,Justification::centredRight,true);
 }
 R head(Graphics& g,String title,String right){
  auto a=zone.reduced(12,9);auto h=a.removeFromTop(23);
  label(g,title,h.withWidth(h.getWidth()*.62f),sky,13,Justification::centredLeft,true);
  label(g,right,h.withTrimmedLeft(h.getWidth()*.59f),paper,13,Justification::centredRight,true);
  a.removeFromTop(8);return a;
 }
 void arp(Graphics& g){
  auto a=head(g,"STEP   /   "+spec(k).controls[0].text(v[0]).toUpperCase(),String(v[3])+" OCT    "+spec(k).controls[1].text(v[1]));
  auto h=a.removeFromBottom(21);pad(g,a,ink,16,8);
  for(int j=0;j<16;++j){
   int n=j/v[10],pos=arpIndex(n,3*v[3],v[0]);if(v[0]==5)pos=(n*31+n*n*7+3)%(3*v[3]);
   bool current=meter->step==j;
   if(current)rect(g,sub(a,j/16.f,0,1.f/16,1),sky.withAlpha(.25f));
   float width=(1+(j%2?-1:1)*v[4]*.01f);
   for(int z=0;z<(v[0]==6?3:1);++z){
    float u=(v[0]==6?z:pos)/float(jmax(2,v[3]*3-1));
    float xx=(j+(j%2?v[4]*.01f:0))/16.f;
    rect(g,sub(a,xx,.89f-u*.83f,width*v[2]*.000625f,.062f).withTrimmedLeft(.4f),current?orange:j%v[8]==0?accent:sky);
   }
   label(g,indexText(j+1),sub(h,j/16.f,0,1.f/16,1),current?accent:dim,11,Justification::centred);
  }
  hits.push_back({a,2,1});
 }
 void chords(Graphics& g){
  int rootKey=meter->in<0?60:meter->in.load();
  auto a=head(g,"INTERVALS   /   "+note(rootKey),String(v[1])+" ms   "+(v[2]?"<":" >"));
  auto bottom=a.removeFromBottom(39);auto top=a.removeFromTop(20);pad(g,a,ink,6,4);
  line(g,a.getX(),a.getCentreY(),a.getRight(),a.getCentreY(),dim);
  for(int j=0;j<6;++j){
   auto b=sub(a,j/6.f,0,1/6.f,1).reduced(3,0);
   auto x=v[4+j];float y=b.getCentreY()-x*b.getHeight()/96.f;
   auto fg=x?accent:dim;
   auto value=x?(x>0?"+":String())+String(x)+"   "+note(rootKey+x+(j%2?12*v[3]:0)):String("OFF");
   label(g,value,sub(top,j/6.f,0,1/6.f,1),fg,13,Justification::centred,true);
   rect(g,{b.getX()+6,jmin(y,b.getCentreY()),b.getWidth()-12,std::abs(y-b.getCentreY())},fg.withAlpha(.6f));
   rect(g,{b.getX()+6,y-2,b.getWidth()-12,4},fg);
   auto pct=sub(bottom,j/6.f,0,1/6.f,1).reduced(3,3);
   rect(g,pct,slab);rect(g,sub(pct,0,.86f,v[10+j]/200.f,.14f),sky);
   label(g,String(v[10+j])+" %",pct,paper,12,Justification::centred,true);
   hits.push_back({b,4+j,1});hits.push_back({pct,10+j,2});
  }
 }
 void cc(Graphics& g){
  auto a=head(g,"CONTROLLERS   /   8",v[0]?"CH "+String(v[0]):String("INPUT CH"));
  for(int j=0;j<8;++j){
   auto b=sub(a,j/8.f,0,.125f,1).reduced(3,0);
   auto dest=b.removeFromTop(26),val=b.removeFromBottom(24);
   int id=v[3+2*j],value=v[4+2*j];
   rect(g,dest,slab);label(g,id<0?"OFF":"CC "+String(id),dest,sky,12,Justification::centred,true);
   b.reduce(5,4);pad(g,b,ink,1,8);
   rect(g,b.withTop(b.getBottom()-b.getHeight()*value/127.f),id<0?grid:accent.withAlpha(.7f));
   if(id>=0){float y=b.getBottom()-b.getHeight()*meter->controllers[id]/127.f;line(g,b.getX(),y,b.getRight(),y,paper,2);}
   label(g,String(value),val,paper,15,Justification::centred,true);
   hits.push_back({dest,3+j*2,4});hits.push_back({b,4+j*2,1});hits.push_back({val,4+j*2,0});
  }
 }
 void scale(Graphics& g){
  int tones=0;for(int j=0;j<12;++j)tones+=v[5+j];
  auto a=head(g,"KEY MAP   /   "+spec(k).controls[0].text(v[0]),String(tones)+" NOTES");
  auto bottom=a.removeFromBottom(61);pad(g,a,ink,12,12);
  for(int j=0;j<12;++j){
   int n=48+v[0]+j,m=mapPitch(k,v,n);
   if(m>=0){int row=(m-v[2]-v[0]+120)%12;
    rect(g,sub(a,j/12.f,(11-row)/12.f,1.f/12,1.f/12).reduced(1),v[j+5]?accent:sky);}
   bool live=meter->in>=0&&(meter->in.load()+12-v[0])%12==j;
   auto key=sub(bottom,j/12.f,0,1/12.f,1).reduced(1,3);
   rect(g,key,v[5+j]?accent:slab);
   if(live)rect(g,key.withHeight(6),orange);
   label(g,StringArray::fromTokens("C|C#|D|D#|E|F|F#|G|G#|A|A#|B","|","")[(v[0]+j)%12],key.withHeight(34),v[5+j]?ink:dim,15,Justification::centred,true);
   label(g,spec(k).controls[5+j].name,key.withTrimmedTop(24),v[5+j]?ink:dim,11,Justification::centred);
   hits.push_back({sub(zone.withX(a.getX()).withWidth(a.getWidth()).withTop(a.getY()),j/12.f,0,1.f/12,1),5+j,3});
  }
 }
 void pitch(Graphics& g){
  int n=meter->in<0?60:meter->in.load(),out=mapPitch(k,v,n);
  auto a=head(g,"KEY RANGE   /   "+note(v[1])+"   -   "+note(v[2]),note(n)+"   >   "+(out<0?"BLOCK":note(out)));
  auto keyboard=[&](R b,int value,Colour color){
   for(int j=0;j<48;++j){int key=j+36;bool shaded=MidiMessage::isMidiNoteBlack(key);
    auto cell=sub(b,j/48.f,0,1/48.f,shaded?.7f:1.f).reduced(.6f,0);rect(g,cell,key==value?color:shaded?grid:dim.withAlpha(.66f));
    if(key%12==0)label(g,note(key),cell.withWidth(26).withTrimmedTop(cell.getHeight()-20),ink,10,Justification::centredLeft,true);
   }
  };
  keyboard(a.removeFromTop(49),n,sky);keyboard(a.removeFromBottom(49),out,accent);a.reduce(0,7);pad(g,a,ink,24,1);
  int total=v[0]+12*v[4];
  float x=a.getCentreX()+a.getWidth()*v[0]/96.f;
  line(g,a.getCentreX(),a.getCentreY(),x,a.getCentreY(),accent,5);dot(g,x,a.getCentreY(),paper);
  write(g,(total>=0?"+":String())+String(total)+" st",a.getX()+7,a.getY()+4,90,accent,16,true);
  hits.push_back({a,0,2});
 }
 void vel(Graphics& g){
  auto a=head(g,"TRANSFER   /   VELOCITY",String(meter->vel.load())+"   >   "+String(meter->vout.load()));
  auto b=a.removeFromBottom(20);pad(g,a,ink,8,4);
  line(g,a.getX(),a.getBottom(),a.getRight(),a.getY(),grid,1.5f);
  for(int j=1;j<=127;++j){
   float y=velocity(v,j)/127.f;
   if(v[4])rect(g,sub(a,(j-1)/127.f,1-norm(y+v[4]/127.f),1/127.f,norm(y+v[4]/127.f)-norm(y-v[4]/127.f)),sky.withAlpha(.23f));
  }
  curve(g,a,[&](float t){return velocity(v,1+roundToInt(t*126))/127.f;},accent);
  float x=a.getX()+a.getWidth()*meter->vel/127.f,y=a.getBottom()-a.getHeight()*meter->vout/127.f;
  line(g,x,a.getY(),x,a.getBottom(),sky);line(g,a.getX(),y,x,y,sky);dot(g,x,y,sky);
  for(int j=0;j<5;++j)label(g,String(jmin(127,j*32)),sub(b,j*.23f,0,.08f,1),dim,11,Justification::centred);
  hits.push_back({a,2,1});
 }
 void envelope(Graphics& g){
  auto a=head(g,"A  /  D  /  S  /  R","CC "+String(v[6])+"   "+String(roundToInt(meter->level*127)));
  a.removeFromBottom(12);a.reduce(7,4);pad(g,a,ink,8,4);
  float x=a.getX(),y=a.getY(),b=a.getBottom(),right=a.getRight();
  float ax=x+a.getWidth()*(.04f+.23f*std::sqrt(v[0]/5000.f)),dx=ax+a.getWidth()*(.04f+.23f*std::sqrt(v[1]/5000.f));
  float rx=right-a.getWidth()*(.04f+.32f*std::sqrt(v[3]/10000.f)),sy=b-a.getHeight()*v[2]/100.f;
  Path p;p.startNewSubPath(x,b);p.lineTo(ax,y);p.quadraticTo(ax+(dx-ax)*.15f,sy,dx,sy);p.lineTo(rx,sy);p.quadraticTo(rx+(right-rx)*.25f,b,right,b);
  g.setColour(accent);g.strokePath(p,PathStrokeType(2));p.closeSubPath();g.setColour(accent.withAlpha(.12f));g.fillPath(p);
  float live=b-a.getHeight()*meter->level;line(g,x,live,right,live,sky,1.f);
  auto handle=[&](float xx,float yy,int j){dot(g,xx,yy,j==2?sky:accent);hits.push_back({{xx-13,yy-13,26,26},j,5});};
  handle(ax,y,0);handle(dx,sy,1);handle((rx+dx)*.5f,sy,2);handle(rx,sy,3);
 }
 void expression(Graphics& g){
  auto a=head(g,"SOURCE    /    ROUTING","MIDI CC");
  for(int j=0;j<6;++j){
   auto row=sub(a,0,j/6.f,1,1/6.f).reduced(0,1);
   auto text=row.removeFromLeft(108),ccbox=row.removeFromRight(76),value=row.removeFromRight(45);
   rect(g,text,slab);label(g,spec(k).controls[j].name,text.reduced(8,0),paper,12,Justification::centredLeft,true);
   int n=v[j]<0?0:meter->controllers[v[j]].load();row.reduce(8,5);rect(g,row,ink);
   rect(g,row.withWidth(row.getWidth()*n/127.f),j%2?sky:accent);
   label(g,String(n),value,sky,13,Justification::centred);
   rect(g,ccbox,slab);label(g,v[j]<0?String("OFF"):"CC "+String(v[j]),ccbox,paper,12,Justification::centred,true);
   hits.push_back({ccbox,j,4});
  }
 }
 void shape(Graphics& g){
  auto a=head(g,"DRAW   /   CC "+String(v[2]),spec(k).controls[0].text(v[0])+"   "+String(roundToInt(meter->level*127)));
  auto b=a.removeFromBottom(22);pad(g,a,ink,16,4);
  for(int j=0;j<16;++j){
   const auto u=v[j+8]/127.f;
   rect(g,sub(a,j/16.f,1-u,.061f,u),meter->step==j?sky.withAlpha(.48f):accent.withAlpha(.15f));
   dot(g,a.getX()+j*a.getWidth()/16,a.getBottom()-a.getHeight()*u,accent);
   label(g,indexText(j+1),sub(b,j/16.f,0,1/16.f,1),dim,11,Justification::centred);
  }
  curve(g,a,[&](float x){return shapeAt(v,x);},accent);
  auto x=a.getX()+a.getWidth()*meter->phase;line(g,x,a.getY(),x,a.getBottom(),paper,2);
  hits.push_back({a,8,6});
 }
 void random(Graphics& g){
  int n=meter->in<0?60:meter->in.load();
  auto a=head(g,"PROBABILITY   /   "+String(v[0])+" %",note(n)+"   >   "+note(meter->out));
  auto strip=a.removeFromBottom(24);pad(g,a,ink,12,5);
  int steps=v[1],extent=2*steps+1;
  for(int j=-steps;j<=steps;++j){
   bool live=(j>0&&v[3]!=1)||(j<0&&v[3]!=0);
   float p=!j?1-v[0]/100.f:live?v[0]*.01f:0;
   float x=(j+steps)/float(extent),width=1.f/extent;
   int target=jlimit(0,127,n+j*v[2]);
   if(p>0)rect(g,sub(a,x,1-p,width,p).reduced(1,0),target==meter->out?accent:j?sky:orange);
   if(steps<=9||j%4==0)label(g,String(j*v[2]),sub(strip,x,0,width,1),dim,11,Justification::centred);
  }
  hits.push_back({a,0,1});
 }
 void echo(Graphics& g){
  auto a=head(g,"REPEATS   /   "+String(v[2]),spec(k).controls[0].text(v[0])+"    "+String(v[3])+" %");
  auto strip=a.removeFromBottom(24);pad(g,a,ink,8,5);
  double sum=0,d=1;for(int j=1;j<=v[2];++j){sum+=d;d*=1+v[6]*.01;}
  d=1;double t=0;
  for(int j=0;j<=v[2];++j){
   float x=.045f+.91f*float(t/sum),amp=norm(float(std::pow(.01*v[3],j)))*.92f;
   auto c=((j==0&&v[5]==1)||(j>0&&v[5]==2))?grid:!j?accent:sky;
   auto r=sub(a,x-.015f,1-amp,.03f,amp);rect(g,r,c.withAlpha(.5f));rect(g,r.withHeight(3),c);
   if(j<v[2])line(g,r.getCentreX(),r.getY(),a.getX()+a.getWidth()*(.045f+.91f*float((t+d)/sum)),a.getBottom()-a.getHeight()*.92f*norm(float(std::pow(.01*v[3],j+1))),c);
   int key=(meter->in<0?60:meter->in.load())+v[4]*j;
   if(v[2]<=9||j%2==0)label(g,key>=0&&key<128?note(key):String("-"),sub(strip,x-.04f,0,.08f,1),dim,11,Justification::centred);
   t+=d;d*=1+v[6]*.01;
  }
  hits.push_back({a,3,1});
 }
 void length(Graphics& g){
  auto a=head(g,"TRIGGER   /   "+spec(k).controls[0].text(v[0]),v[1]==13?String(v[2])+" ms":spec(k).controls[1].text(v[1]));
  pad(g,a,ink,16,4);float start=v[0]?.385f:.09f;
  rect(g,sub(a,.09f,.17f,.295f,.25f),sky);rect(g,sub(a,start,.62f,.295f*v[3]/100,.25f),accent);
  label(g,"IN",sub(a,.016f,.17f,.07f,.25f),sky,12,Justification::centred,true);
  label(g,"OUT",sub(a,.016f,.62f,.07f,.25f),accent,12,Justification::centred,true);
  float pos=a.getX()+start*a.getWidth();line(g,pos,a.getY(),pos,a.getBottom(),paper);
  hits.push_back({sub(a,start,.5f,.59f,.5f),3,2});
 }
 void mpe(Graphics& g){
  auto a=head(g,"PER NOTE   /   MPE",spec(k).controls[4].text(v[4]));
  for(int j=0;j<3;++j){
   auto r=sub(a,j/3.f,0,1/3.f,1).reduced(4,0);auto b=r.removeFromBottom(26);
   float current=j==0?meter->wheel/16383.f:j==1?meter->pressure/127.f:meter->slide/127.f;
   pad(g,r,ink,4,4);
   auto f=[&](float x){if(j==0)return .5f+(x-.5f)*v[0]/100.f;
    float y=norm(float(std::pow(x,std::exp2(-v[5+j]/50.f)))*std::abs(v[j])*.01f);
    return v[j]<0?1-y:y;};
   curve(g,r,f,j==0?sky:accent);
   dot(g,r.getX()+r.getWidth()*current,r.getBottom()-r.getHeight()*norm(f(current)),paper);
   label(g,spec(k).controls[j].name+"   "+String(roundToInt(current*127)),b,dim,12,Justification::centred,true);
   hits.push_back({r,j,1});
  }
 }
 void monitor(Graphics& g){
  auto a=head(g,"MIDI   /   EVENT LOG",String(rows.size())+" MSG");
  auto header=a.removeFromTop(19);
  for(auto info:{std::pair{.01f,"TIME"},std::pair{.18f,"CH"},std::pair{.28f,"EVENT"},std::pair{.54f,"DATA"},std::pair{.70f,"VALUE"}})
    label(g,info.second,sub(header,info.first,0,.15f,1),dim,11,Justification::centredLeft,true);
  for(int i=0;i<8;++i){
   auto b=sub(a,0,i/8.f,1,1/8.f);if(i%2==0)rect(g,b,ink);
   if(int(rows.size())<=scroll+i)break;
   auto& m=rows[size_t(i+scroll)];int code=m.code>>4;
   auto type=code==8?"NOTE OFF":code==9?"NOTE ON":code==10?"POLY AT":code==11?"CC":code==12?"PROGRAM":code==13?"PRESSURE":code==14?"BEND":"SYSTEM";
   auto color=code==9?accent:code==8?dim:sky;
   auto fmt=[&](int n){return v[3]==2?String::toHexString(n).toUpperCase().paddedLeft('0',2):String(n);};
   auto field=[&](float x,float w,String t,Colour col){label(g,t,sub(b,x,0,w,1),col,13);};
   field(.01f,.16f,String(m.time,3),dim);field(.18f,.08f,indexText(m.channel),paper);
   field(.28f,.24f,type,color);
   field(.54f,.17f,m.key<0?"":(code==8||code==9)&&v[3]==0?note(m.key):fmt(m.key),paper);
   field(.7f,.11f,fmt(m.value),color);
   rect(g,sub(b,.8f,.34f,.19f*norm(float(m.value)/(code==14?16383:127)),.32f),color);
  }
 }
 void chooseValue(int id){
  auto& c=spec(k).controls[id];StringArray menu;
  if(c.choices.isNotEmpty())menu=StringArray::fromTokens(c.choices,"|","");
  else for(int i=c.lo;i<=c.hi;i++)menu.add(c.text(i));
  popup(menu,v[id]-c.lo,[this,id,low=c.lo](int i){apply(id,i+low);end();});
 }
 void drawValue(PointF p,const MouseEvent& e){
  if(drag<0||k==Count)return;
  auto& c=spec(k).controls[drag];
  float x=norm((p.x-dragRect.getX())/dragRect.getWidth()),y=norm(1-(p.y-dragRect.getY())/dragRect.getHeight());
  if(action==6){
   int i=jlimit(0,15,int(16*x)),value=roundToInt(y*127);
   int from=drag-8;
   if(editing&&i!=from){
     int old=v[drag];for(int j=1;j<std::abs(i-from);++j)apply(8+from+(i>from?j:-j),old+(value-old)*j/std::abs(i-from));
   }
   drag=8+i;apply(drag,value);return;
  }
  if(action==5){
    float delta=drag==2?-float(e.getDistanceFromDragStartY())/140:e.getDistanceFromDragStartX()/190.f;
    if(drag==3)delta=-delta;
    apply(drag,base+roundToInt((c.hi-c.lo)*delta*(e.mods.isShiftDown()?.1f:1.f)));return;
  }
  if(e.mods.isShiftDown()){apply(drag,base+roundToInt(e.getDistanceFromDragStartX()/jmax(2.f,1400.f/(c.hi-c.lo))));return;}
  apply(drag,c.lo+roundToInt((action==1?y:x)*(c.hi-c.lo)));
 }
 void mouseDown(const MouseEvent& e)override{
  auto p=point(e.position);end();sync();close();
  if(mapControl()&&R(632,8,137,30).contains(p)){mapCC();return;}
  if(panic.contains(p)){if(k==Monitor){rows.clear();scroll=0;meter->fifo.finishedRead(meter->fifo.getNumReady());}else fx.scope.panic=true;repaint();return;}
  if(rack){
   if(routeBox().contains(p)){popup(StringArray::fromTokens(fx.def.controls[0].choices,"|",""),roundToInt(fx.val(0)),[this](int i){fx.set(0,i);});return;}
   if(splitBox().contains(p)){fx.set(1,1+roundToInt((p.x-splitBox().getX())/splitBox().getWidth()*125));return;}
   for(int i=0;i<4;i++)if(slotBox(i).contains(p)){
    lane=i;sync();repaint();
    if(p.x-slotBox(i).getX()<25){fx.set(2+i,fx.val(2+i)>.5f?0:1);return;}
    if(p.x>slotBox(i).getRight()-23||e.mods.isPopupMenu()||k==Count){
     StringArray items;items.add("Off");int sel=0;
     for(auto& d:bank())if(d.kind!=Rack){if(d.kind==k)sel=items.size();items.add(d.title);}
     popup(items,sel,[this,i](int index){auto choice=index==0?Count:Kind(index-1+(index-1>=Rack));fx.slot(i,choice);sync();repaint();});
    }
    return;
   }
  }
  if(k>=Count)return;
  if(!spec(k).patches.empty()){
   int count=int(spec(k).patches.size());
   if(prev.contains(p)||next.contains(p)){load(prev.contains(p)?selected<=0?count-1:selected-1:(selected+1)%count);return;}
   if(preset.contains(p)){
    StringArray items;items.add("Init");
    for(auto& patch:spec(k).patches)items.add(patch.name);
    popup(items,selected+1,[this](int j){load(j-1);});return;
   }
  }
  for(auto it=hits.rbegin();it!=hits.rend();++it)if(it->box.contains(p)){
   int j=it->control;auto& c=spec(k).controls[j];
   if(e.mods.isPopupMenu()||e.getNumberOfClicks()>1){
    if(e.mods.isPopupMenu()){apply(j,c.init);end();return;}
    if(c.choices.isEmpty()){
     editId=j;editor.setBounds(fieldToActual(it->box.withSizeKeepingCentre(jmax(82.f,it->box.getWidth()),29)).toNearestInt().constrainedWithin(getLocalBounds()));
     editor.setText(String(v[j]),false);editor.setVisible(true);editor.grabKeyboardFocus();editor.selectAll();
    }
    return;
   }
   if(it->mode==3||(c.lo==0&&c.hi==1)){apply(j,!v[j]);end();return;}
   if(c.choices.isNotEmpty()||it->mode==4){chooseValue(j);return;}
   drag=j;base=v[j];action=it->mode;dragRect=it->box;
   if(action!=5)drawValue(p,e);
   return;
  }
 }
 void mouseMove(const MouseEvent& e)override{
  int id=-1;for(auto& h:hits)if(h.box.contains(point(e.position)))id=h.control;
  if(id!=hover){hover=id;repaint();}
 }
 void mouseExit(const MouseEvent&)override{hover=-1;repaint();}
 void mouseDrag(const MouseEvent& e)override{
   if(rack&&splitBox().contains(point(e.getMouseDownPosition().toFloat()))){fx.set(1,1+roundToInt(norm((point(e.position).x-splitBox().getX())/splitBox().getWidth())*125));return;}
   drawValue(point(e.position),e);
 }
 void mouseUp(const MouseEvent&)override{end();}
 void mouseWheelMove(const MouseEvent& e,const MouseWheelDetails& wh)override{
  auto p=point(e.position);
  if(k==Monitor&&zone.contains(p)){scroll=jlimit(0,jmax(0,int(rows.size())-8),scroll+(wh.deltaY<0?3:-3));repaint();return;}
  for(auto& h:hits)if(h.box.contains(p)&&k!=Count){apply(h.control,v[h.control]+(wh.deltaY>0?1:-1));end();return;}
  Component::mouseWheelMove(e,wh);
 }
};
}
std::unique_ptr<Component> makePanel(te::Plugin::Ptr p,std::function<void(te::AutomatableParameter::Ptr)> cb){
 if(auto* d=dynamic_cast<Device*>(p.get()))return std::make_unique<Panel>(*d,std::move(cb));
 return {};
}
}
