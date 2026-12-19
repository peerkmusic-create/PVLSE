#include "ML.h"
#include "../NativeDevices.h"
#include "Rhythm.hpp"
#include "Import.hpp"
namespace mltools {
using namespace juce;
namespace fr=flreader;
namespace fs=std::filesystem;
static fs::path localPath(const File& f){return fs::u8path(f.getFullPathName().toStdString());}
struct ProjectImport final:ThreadWithProgressWindow{
 File f,result;
 String summary,error;
 explicit ProjectImport(File in):ThreadWithProgressWindow("F Loops   /   Importar proyecto",true,false),f(in){}
 void run()override{
  try {
   setStatusMessage("Leyendo patrones y Playlist");setProgress(-1);
   auto file=localPath(f);
   auto helper=File::getSpecialLocation(File::currentExecutableFile).getSiblingFile("PVLSE-FLP.exe");
   ChildProcess proc;
   if(!helper.existsAsFile()||!proc.start(StringArray{helper.getFullPathName(),f.getFullPathName()},ChildProcess::wantStdOut))
     throw std::runtime_error("No se pudo iniciar PVLSE-FLP.exe. Reinstala la actualización.");
   std::string bin;std::array<char,32768> chunk{};
   while(int n=proc.readProcessOutput(chunk.data(),int(chunk.size()))){
       if(n<0||bin.size()+n>33554432){proc.kill();throw std::runtime_error("Proyecto demasiado grande.");}
       bin.append(chunk.data(),size_t(n));
   }
   if(!proc.waitForProcessToFinish(3000)||proc.getExitCode()!=0)throw std::runtime_error("ML Studio no pudo leer este proyecto FLP o MLS.");
   auto data=fr::parse(bin);
   int missing=0;for(auto& it:data.ch)if(it.second.path.size()&&fr::findSample(file.parent_path(),it.second.path).empty())++missing;
   File extra;
   if(missing){
    std::pair<int,File*> request{missing,&extra};
    MessageManager::getInstance()->callFunctionOnMessageThread([](void* opaque)->void*{
     auto& b=*static_cast<std::pair<int,File*>*>(opaque);
     FileChooser dialog(String(b.first)+" muestras sin localizar. Elige su carpeta o cancela para conservar el MIDI.");
     if(dialog.browseForDirectory())*b.second=dialog.getResult();
     return nullptr;
    },&request);
   }
   setStatusMessage("Convirtiendo clips y copiando muestras");setProgress(.5);
   auto parent=f.getParentDirectory();
   if(!parent.hasWriteAccess())parent=File::getSpecialLocation(File::userDocumentsDirectory);
   auto dir=parent.getNonexistentChildFile(f.getFileNameWithoutExtension()+"_FLoops","",false);
   if(dir.createDirectory().failed())throw std::runtime_error("No se pudo crear una carpeta de destino.");
   auto target=dir.getChildFile(f.getFileNameWithoutExtension()+".pvlse");
   auto msg=fr::convert(std::move(data),file,localPath(target),extra==File()?fs::path{}:localPath(extra));
   summary=String::fromUTF8(msg.c_str());result=target;setProgress(1.);
  }catch(const std::exception& e){error=String::fromUTF8(e.what());if(error.isEmpty())error="No se pudo leer el proyecto.";}
 }
};
File importFile(File f,String& status){
 if(f==File()){
  FileChooser c("F Loops   /   Importar FL Studio o ML Studio",File::getSpecialLocation(File::userDocumentsDirectory),"*.flp;*.mls");
  if(!c.browseForFileToOpen())return {};f=c.getResult();
 }
 ProjectImport work(f);work.runThread();
 if(work.result==File()){status=work.error;AlertWindow::showMessageBox(AlertWindow::WarningIcon,"Importación",work.error);return {};}
 auto report=work.result.withFileExtension("txt");
 status="Importado   /   "+work.result.getFileName();
 auto msg=work.summary+"\n\n"+work.result.getFullPathName()+"\n\nLa primera Playlist se abre en una copia. Los instrumentos externos, las automatizaciones, los efectos y la mezcla no se transfieren. El audio se dispara con Sampler.";
 if(AlertWindow::showOkCancelBox(AlertWindow::InfoIcon,"F Loops   /   Importación",msg,"Abrir proyecto","Ver informe"))return work.result;
 report.startAsProcess();return {};
}
int link(te::AudioTrack* src,te::AudioTrack* dst,const Array<te::AudioTrack*>& tracks,String& message){
 if(!src||!dst||src==dst||!tracks.contains(src)||!tracks.contains(dst))return -1;
 std::set<te::AudioTrack*> seen;
 std::function<bool(te::AudioTrack*)> route=[&](auto* t){
  if(!t||!seen.insert(t).second)return false;
  if(t==src)return true;
  if(route(t->getOutput().getDestinationTrack()))return true;
  for(auto* u:tracks){
   for(auto* p:u->pluginList)if(p->getSidechainSourceID()==t->itemID&&route(u))return true;
   if(u->state.hasProperty("pvlseReturn"))for(auto* p:t->pluginList)if(auto* send=dynamic_cast<te::AuxSendPlugin*>(p))
     if(send->getBusNumber()==int(u->state["pvlseReturn"])&&route(u))return true;
  }return false;
 };
 if(route(dst)){message="La ruta crearía realimentación.";return -1;}
 auto& list=dst->pluginList;
 for(int i=0;i<list.size();++i)if(list[i]->getPluginType()=="pv37_comp"&&list[i]->getSidechainSourceID()==src->itemID){message="Sidechain ya conectado";return i;}
 auto& ed=dst->edit;ed.getUndoManager().beginNewTransaction("Sidechain de "+src->getName()+" a "+dst->getName());
 auto fx=ed.getPluginCache().createNewPlugin("pv37_comp",{});
 auto* comp=dynamic_cast<NativeBase*>(fx.get());if(!comp||comp->params.size()<6){message="No se pudo insertar Compressor";return -1;}
 int index=list.size();for(int i=0;i<list.size();i++)if(dynamic_cast<te::VolumeAndPanPlugin*>(list[i])||dynamic_cast<te::AuxSendPlugin*>(list[i])){index=i;break;}
 list.insertPlugin(fx,index,nullptr);index=list.indexOf(fx.get());if(index<0){message="Canal no disponible";return -1;}
 comp->params[2]->parameter->setParameter(1,sendNotification);comp->params[3]->parameter->setParameter(110,sendNotification);comp->params[5]->parameter->setParameter(0,sendNotification);
 fx->setSidechainSourceID(src->itemID);fx->guessSidechainRouting();fx->changed();
 message="Sidechain   /   "+src->getName()+"  >  "+dst->getName();return index;
}
class Rhythm final:public NativeBase {
public:
 static constexpr const char* xmlTypeName=type;
 static const char* getPluginName(){return title;}
 String getName()const override{return title;}
 String getPluginType()override{return type;}
 pulse::Engine engine;
 std::atomic<bool> listen{false},match{true};
 std::unique_ptr<pulse::Track> ref;
 std::atomic<pulse::Track*> current{},reading{};
 std::atomic<int> column{-1};
 std::atomic<float> bpm{120},gain{0},level{0};
 std::array<std::atomic<float>,160> meters{};
 String refName;
 bool ready=false,played=false;double next=0;
 explicit Rhythm(te::PluginCreationInfo i):NativeBase(i){
  auto def=pulse::preset(0);
  for(int j=0;j<pulse::Count;j++){
   String label=j<pulse::First?String::fromUTF8(pulse::names[j]):String(pulse::rows[(j-pulse::First)/16])+" "+String((j-pulse::First)%16+1);
   add("ml"+String(j),label,0,1,(float)def[j],1,j==pulse::Bypass?1.f:j==pulse::Grid||j>=pulse::First?.5f:0.f);
  }
 }
 void initialise(const te::PluginInitialisationInfo& setup)override{ready=engine.prepare(setup.sampleRate);played=false;}
 void deinitialise()override{ready=false;listen=false;}
 double getTailLength()const override{return 1.1;}
 void setReference(std::unique_ptr<pulse::Track> t,String file){
  listen=false;auto* old=current.exchange(t.get());while(old&&reading.load()==old)Thread::yield();
  ref=std::move(t);refName=file;
 }
 pulse::Params snapshot()const{pulse::Params s{};for(int j=0;j<pulse::Count;j++)s[j]=val(j);return s;}
 void set(int j,double value){params[(size_t)j]->parameter->setParameter((float)value,sendNotification);}
 void applyToBuffer(const te::PluginRenderContext& ctx)override{
  if(!ready||!ctx.destBuffer||!isEnabled()||ctx.bufferNumSamples<1||!ctx.destBuffer->getNumChannels())return;
  ScopedNoDenormals dn;
  auto t=ctx.editTime.getStart();auto time=t.inSeconds();
  auto beats=edit.tempoSequence.toBeats(t).inBeats();auto tempo=jlimit(20.,400.,edit.tempoSequence.getBpmAt(t));
  if(!std::isfinite(beats)||!std::isfinite(time)||!std::isfinite(tempo))return;
  auto s=snapshot();bpm=float(tempo);bool running=ctx.isPlaying||ctx.isRendering;
  if(running&&(!played||std::abs(next-time)>.005))engine.reset();
  played=running;next=time+ctx.bufferNumSamples/engine.sr;
  auto* l=ctx.destBuffer->getWritePointer(0,ctx.bufferStartSample);
  auto* r=ctx.destBuffer->getNumChannels()>1?ctx.destBuffer->getWritePointer(1,ctx.bufferStartSample):nullptr;
  pulse::Track* wav=nullptr;
  if(!ctx.isRendering&&ctx.isPlaying&&s[pulse::Bypass]<.5){wav=current.load();reading.store(wav);if(wav!=current.load())wav=nullptr;}
  bool refOn=listen.load(),norm=match.load();double peak=0;
  if(!wav)engine.fade=0;
  for(int i=0;i<ctx.bufferNumSamples;i++){
   double y[2]={l[i],r?r[i]:l[i]};engine.fx(s,beats+i*tempo/(60.*engine.sr),tempo,y);
   if(wav)engine.compare(y,wav,time*engine.sr+i,refOn,norm);
   l[i]=float(r?y[0]:.5*(y[0]+y[1]));if(r)r[i]=float(y[1]);
   auto v=std::max(std::abs(y[0]),std::abs(y[1]));peak=std::max(peak,v);
   if(!(i%8)){auto& bin=meters[(size_t)jlimit(0,159,int(engine.phase*160))];bin.store(jmax(.93f*bin.load(),float(jmin(1.,v))));}
  }
  reading.store(nullptr);column=running?engine.last:-1;level=float(peak);gain=float(20*std::log10(std::max(.0001,engine.trim)));
 }
};
class Panel final:public Component,private Timer {
 te::Plugin::Ptr hold;
 Rhythm& fx;
 pulse::Params old{};bool undo=false;
 int drag=-1,previous=-1;double target=0;
 static constexpr int slider[4]={pulse::Mix,pulse::Swing,pulse::Depth,pulse::Output};
 const Colour bg{0xff232a30},fg{0xffe6eff1},line{0xff343f47},muted{0xff9fadb5},gold{0xffffbb65},ice{0xff8ccdea},green{0xff87debe};
 void timerCallback()override{if(isShowing())repaint();else fx.listen=false;}
 void checkpoint(){old=fx.snapshot();undo=true;fx.edit.getUndoManager().beginNewTransaction("ML Rhythm");}
 void apply(pulse::Params v){for(int i=1;i<pulse::Count;i++)if(v[i]!=fx.val(i))fx.set(i,v[i]);}
 void reference(){
  FileChooser c("Referencia WAV",File::getSpecialLocation(File::userMusicDirectory),"*.wav");
  if(!c.browseForFileToOpen())return;
  auto source=c.getResult();
  try{auto t=std::make_unique<pulse::Track>();if(t->load(localPath(source))){fx.setReference(std::move(t),source.getFileName());return;}}catch(...){}
  AlertWindow::showMessageBoxAsync(AlertWindow::WarningIcon,"ML Rhythm","Elige un WAV mono o estéreo PCM de 16, 24 o 32 bits o float de 32 bits. Máximo 256 MiB y 35 millones de fotogramas.");
 }
 Point<int> pos(const MouseEvent& e)const{return {e.x*900/jmax(1,getWidth()),e.y*472/jmax(1,getHeight())};}
 int cell(Point<int> v)const{
  int x=v.x-120,y=v.y-132;
  return x<0||y<0||x>=16*48||y>=8*30||x%48>=45||y%30>=27?-1:pulse::First+(y/30)*16+x/48;
 }
 void mouseDown(const MouseEvent& e)override{
  auto v=pos(e);int x=v.x,y=v.y;drag=-1;previous=-1;
  int i=cell(v);
  if(i>=0){checkpoint();target=e.mods.isRightButtonDown()?0:e.mods.isShiftDown()?.5:fx.val(i)>0?0:1;drag=4;mouseDrag(e);return;}
  if(y>=378&&y<409&&x>=16&&x<884){checkpoint();drag=(x-16)/218;if(e.mods.isRightButtonDown()){fx.set(slider[drag],pulse::preset(0)[slider[drag]]);drag=-1;}else mouseDrag(e);return;}
  if(y>=14&&y<43){
   if(x>=184&&x<634){checkpoint();apply(pulse::preset((x-184)/90));}
   else if(x>=641&&x<757&&undo){fx.edit.getUndoManager().beginNewTransaction("ML Rhythm");apply(old);undo=false;}
   else if(x>=770&&x<885){fx.listen=false;fx.set(pulse::Bypass,1-fx.val(pulse::Bypass));}
  }
  if(y>=62&&y<94&&x>=16&&x<110){checkpoint();fx.set(pulse::Grid,std::fmod(fx.val(pulse::Grid)+.5,1.5));}
  if(y>=421&&y<456){
   if(x>=16&&x<146)reference();
   if(x>=152&&x<270)fx.listen=false;
   if(x>=276&&x<394){if(!fx.current.load())reference();if(fx.current.load()){fx.set(pulse::Bypass,0);fx.listen=true;}}
   if(x>=400&&x<518)fx.match=!fx.match.load();
  }repaint();
 }
 void mouseDrag(const MouseEvent& e)override{
  auto v=pos(e);
  if(drag==4){int idx=cell(v);if(idx>=0&&idx!=previous){fx.set(idx,target);previous=idx;}}
  else if(drag>=0&&drag<4)fx.set(slider[drag],jlimit(0.,1.,(v.x-16-218*drag)/210.));
  repaint();
 }
 void mouseUp(const MouseEvent&)override{drag=-1;}
public:
 explicit Panel(Rhythm& r):hold(&r),fx(r){setSize(900,472);startTimerHz(24);}
 ~Panel()override{fx.listen=false;}
 void paint(Graphics& g)override{
  g.fillAll(bg);g.addTransform(AffineTransform::scale(getWidth()/900.f,getHeight()/472.f));
  auto box=[&](int x,int y,int w,int h,Colour c){g.setColour(c);g.fillRect(x,y,w,h);};
  auto txt=[&](String s,int x,int y,int w,int h,Colour c,float size=13){g.setColour(c);g.setFont(Font(size,Font::bold));g.drawFittedText(s,x,y,w,h,Justification::centred,1);};
  auto btn=[&](String s,int x,int y,int w,bool on,Colour c){box(x,y,w,29,on?c:line);txt(s,x,y,w,29,on?bg:fg);};
  box(0,0,900,4,Colour(0xffff3732));txt("ML RHYTHM",10,10,165,36,fg,22);
  auto state=fx.snapshot();
  const char* bank[]={"LIMPIO","GROOVE","CORTES","DUB","FILL"};
  for(int j=0;j<5;j++){auto patch=pulse::preset(j);btn(bank[j],184+j*90,14,85,std::equal(state.begin()+pulse::First,state.end(),patch.begin()+pulse::First),ice);}
  btn("DESHACER",641,14,116,undo,muted);btn("BYPASS",770,14,115,fx.val(0)>.5,Colour(0xffff605b));
  btn("PASO   1/"+String(32>>pulse::step(fx.val(pulse::Grid))),16,62,94,true,gold);
  txt(String(fx.bpm.load(),1)+" BPM",16,98,94,28,muted);
  box(120,58,765,42,Colour(0xff172025));for(int j=0;j<160;j++){int h=int(fx.meters[j].load()*19);box(120+int(j*4.8),79-h,3,1+2*h,j/10==fx.column?gold:ice);}
  for(int j=0;j<16;j++)txt(String(j+1),120+j*48,103,45,24,j==fx.column?gold:j%4?muted:fg);
  for(int i=0;i<8;i++){
   auto accent=i<2?gold:i<5?green:ice;int y=132+i*30;box(16,y,3,27,accent);txt(pulse::rows[i],20,y,93,27,fg);
   for(int j=0;j<16;j++){
    int x=120+j*48;box(x,y,45,27,j/4%2?line:Colour(0xff43515a));int h=roundToInt(state[pulse::First+i*16+j]*27);
    if(h)box(x,y+27-h,45,h,accent);if(j==fx.column){g.setColour(fg);g.drawRect(x,y,45,27);}
   }
  }
  for(int j=0;j<4;j++){int x=16+j*218,k=slider[j];double v=state[k];box(x,378,211,31,line);
   txt(String::fromUTF8(pulse::names[k]).toUpperCase()+"    "+(j==3?String(v*30-24,1)+" dB":String(v*100,0)+" %"),x,378,211,28,fg);
   box(x,406,int(v*211),3,j==3?gold:green);}
  btn("CARGAR WAV",16,422,130,false,ice);btn("A   MEZCLA",152,422,118,!fx.listen,green);btn("B   REF",276,422,118,fx.listen,gold);
  btn("NIVEL RMS",400,422,118,fx.match,ice);
  txt(fx.current.load()?fx.refName+"   "+String(fx.gain.load(),1)+" dB":"Mayús   50 %      /      Botón derecho   Borrar",524,422,360,29,muted);
 }
};
void install(te::PluginManager& pm){pm.createBuiltInType<Rhythm>();}
std::unique_ptr<Component> makePanel(te::Plugin::Ptr p){if(auto* r=dynamic_cast<Rhythm*>(p.get()))return std::make_unique<Panel>(*r);return {};}
}
