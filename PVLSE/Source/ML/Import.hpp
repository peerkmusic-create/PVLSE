// PVLSE F Loops ML · formato FLhd / FLdt contrastado con os-flp (ML Studio)
#pragma once
#include <algorithm>
#include <array>
#include <map>
#include <set>
#include <vector>
#include <string>
#include <sstream>
#include <fstream>
#include <filesystem>
#include <cmath>
#include <iomanip>
#include <cstdint>
#include <cstring>
#include <random>
#include <limits>
#include <codecvt>
#include <locale>

namespace flreader {
using namespace std;
namespace fs=std::filesystem;

using U=uint32_t;
using B=unsigned char;
using Path=fs::path;
string as8(const fs::path& p){auto t=p.generic_u8string();return string(t.begin(),t.end());}

void check(bool b,const string& msg="Datos incompletos o formato incompatible.") {if(!b)throw runtime_error(msg);}
U get(const B* p,int n=4){U x=0;for(int i=0;i<n;i++)x|=U(p[i])<<(8*i);return x;}
string esc(string s){string t;for(char a:s)switch(a){case '&':t+="&amp;";break;case '<':t+="&lt;";break;case '>':t+="&gt;";break;case '"':t+="&quot;";break;default:if((unsigned char)a>=32)t+=a;}return t;}
string uid(){static mt19937 gen(random_device{}());ostringstream o;o<<hex<<setfill('0');for(int i=0;i<4;i++)o<<setw(8)<<gen();return o.str();}
string colour(U n){ostringstream o;o<<"ff"<<hex<<setfill('0')<<setw(2)<<(n&255)<<setw(2)<<((n>>8)&255)<<setw(2)<<((n>>16)&255);return o.str();}
string lower(string v){for(char& c:v)if(c>='A'&&c<='Z')c+=32;return v;}
string basenameOf(string s){auto k=s.find_last_of("/\\");return k==string::npos?s:s.substr(k+1);}
string read(const Path& f){ifstream in(f,ios::binary|ios::ate);auto n=in.tellg();check(n>0&&n<=134217728,"El archivo no se puede leer o supera 128 MiB.");string b(size_t(n),0);in.seekg(0);in.read(b.data(),n);check(in.good());return b;}
void writeFile(const Path& f,const string& content){
 check(!fs::exists(f),"El destino ya existe. Elige otro nombre.");
 ofstream out(f,ios::binary);out.write(content.data(),content.size());out.close();check(out.good(),"Fallo al escribir el proyecto.");
}
struct Note{U pos,length,key,vel;};
struct Pat{string name,col,id=uid();U len=0;map<int,vector<Note>> notes;};
struct Chan{string name,path,plugin,col,media;int kind=0,root=60,bus=0;bool enabled=true;double pan=0,volume=.78125,extra=0;};
struct Clip{int ref;U pos,len,off;bool mute;};
struct Model{
 double bpm=120;U ppq=96,num=4,den=4;int arrangements=0,skipped=0,automation=0,extra=0;
 map<int,Chan> ch;map<int,Pat> patterns;vector<Clip> clips;vector<string> buses;int nfx=0;
};
Model parse(const string& bin){
 check(bin.size()>=8 && bin.compare(0,8,"PVML0001")==0,"El lector de ML Studio no reconoce el proyecto.");
 size_t offset=8;
 auto word=[&](){check(bin.size()-offset>=4);U n=get((const B*)bin.data()+offset);offset+=4;return n;};
 auto str=[&](){U n=word();check(n<=bin.size()-offset&&n<=32768);string result=bin.substr(offset,n);offset+=n;return result;};
 Model m;
 m.ppq=word();m.bpm=word()/1000.;m.num=word();m.den=word();m.arrangements=int(word());
 check(m.ppq>=1&&m.ppq<=65535&&m.num>0&&m.num<=128&&m.den>0&&m.den<=128&&m.bpm>=10&&m.bpm<=999);
 auto nc=word();check(nc<=512);
 for(U j=0;j<nc;j++){
  auto& c=m.ch[int(word())];c.kind=int(word());c.enabled=word()!=0;c.root=clamp(int(word()),0,127);
  c.col=colour(word());c.bus=int(word());c.pan=clamp(word()/6400.-1.,-1.,1.);c.volume=clamp(word()/12800.,0.,1.5);
  c.name=str();c.path=str();c.plugin=str();
 }
 auto np=word();check(np<=512);
 for(U j=0;j<np;j++){
  auto& p=m.patterns[int(word())];p.col=colour(word());p.len=word();p.name=str();
  auto nn=word();check(nn<=600000);
  for(U i=0;i<nn;i++){
   int c=int(word());auto pos=word();auto len=word();auto pitch=word();auto vel=word();
   if(pitch>127){m.skipped++;continue;}
   p.notes[c].push_back({pos,len>=0x7fffffffu?0:len,pitch,clamp<U>(vel,1,127)});
  }
 }
 auto placements=word();check(placements<=60000);
 for(U j=0;j<placements;j++){
  int item=int(word());auto start=word();auto len=word();auto crop=word();bool mute=word()!=0;
  if(item<0x5000&&crop){m.extra++;crop=0;}
  if(len>0)m.clips.push_back({item,start,len,crop,mute});
 }
 auto tracks=word();check(tracks<=32768);
 for(U j=0;j<tracks;j++){auto name=str();if(!name.empty())m.buses.push_back(name);m.nfx+=int(word());}
 check(offset==bin.size());
 check(!m.ch.empty()||!m.patterns.empty()||!m.buses.empty(),"Sin datos de canales ni patrones compatibles.");
 U bar=max(1u,m.ppq*4*m.num/m.den);
 for(auto& [idx,a]:m.patterns){
  uint64_t e=0;for(auto& [c,ns]:a.notes){m.ch.try_emplace(c);for(auto& n:ns)e=max(e,uint64_t(n.pos)+max(1u,n.length));}
  if(!a.len)a.len=U(min<uint64_t>(0x7fffffff,max<uint64_t>(bar,(e+bar-1)/bar*bar)));
  if(a.name.empty())a.name="Pattern "+to_string(idx);
 }
 if(m.patterns.empty()&&m.clips.empty()&&!m.buses.empty()){m.ch.clear();int i=0;for(auto& name:m.buses){auto& c=m.ch[i++];c.name=name;c.col=colour(0x906151+0x071109*i);}}
 for(auto it=m.ch.begin();it!=m.ch.end();){auto& c=it->second;if(c.kind==5){m.automation++;it=m.ch.erase(it);continue;}
  if(c.name.empty())c.name=!c.path.empty()?basenameOf(c.path):!c.plugin.empty()?c.plugin:"Canal "+to_string(it->first+1);
  if(c.col.empty())c.col="ff526779";
  ++it;}
 check(m.ch.size()&&m.ch.size()<=512&&m.ch.size()*m.patterns.size()<80000,"Tamaño o contenido del proyecto no compatible.");
 return m;
}
struct Info{int sounds=0,missing=0,bare=0,midi=0,audio=0,skipped=0,longpat=0;};
string generate(Model& m,Info& stat,ostream& notes){
 ostringstream x;x<<setprecision(15);
 int id=3000;
 double spb=60/m.bpm,ppq=m.ppq;
 uint64_t end=0;
 map<int,vector<pair<int,const Clip*>>> byTrack;size_t placements=0;
 for(auto& c:m.clips){
  end=max(end,uint64_t(c.pos)+c.len);
  if(c.ref>=0x5000){int pn=c.ref-0x5000;auto it=m.patterns.find(pn);if(it==m.patterns.end()){stat.skipped++;continue;}
   bool ok=false;for(auto& [n,ns]:it->second.notes)if(m.ch.count(n)&&!ns.empty()){check(++placements<=100000,"Demasiados clips para convertir.");byTrack[n].push_back({pn,&c});ok=true;}
   if(!ok)stat.skipped++;
  }else if(m.ch.count(c.ref))byTrack[c.ref].push_back({-1,&c});else stat.skipped++;
 }
 x<<"<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<EDIT appVersion=\"Unknown\" projectID=\"0/"<<uid().substr(0,7)<<"\" liveView=\"0\">\n"
  <<"<TRANSPORT start=\"0\" loopPoint1=\"0\" loopPoint2=\""<<(end?end/ppq:4)*spb<<"\" endToEnd=\"1\" position=\"0\" looping=\"0\"/>"
  <<"<PITCHSEQUENCE><PITCH startBeat=\"0\" pitch=\"60\"/></PITCHSEQUENCE><TEMPOSEQUENCE><TEMPO startBeat=\"0\" bpm=\""<<m.bpm<<"\" curve=\"1\"/><TIMESIG numerator=\""<<m.num<<"\" denominator=\""<<m.den<<"\" startBeat=\"0\"/></TEMPOSEQUENCE>"
  <<"<VIDEO/><CLICKTRACK level=\"0.6\"/><MASTERVOLUME><PLUGIN type=\"volume\" volume=\"0.6376281380653381\" id=\"1001\" enabled=\"1\"><MODIFIERASSIGNMENTS/></PLUGIN></MASTERVOLUME><MASTERPLUGINS/><INPUTDEVICES><INPUTDEVICE deviceID=\"all_midi_in\" name=\"All MIDI Ins\"/></INPUTDEVICES><TRACKCOMPS/><SCENES>\n";
 map<int,bool> linked;
 for(auto& [i,a]:m.patterns){int div=16;double len=a.len/ppq;
  while(len*div/4>364&&div>1)div/=2;
  int steps=clamp(int(round(len*div/4)),1,364);
  linked[i]=abs(steps*4./div-len)<1e-6;
  if(!linked[i])stat.longpat++;
  x<<"<SCENE liveUID=\""<<a.id<<"\" flSteps=\""<<steps<<"\" flDiv=\""<<div<<"\" flSwing=\"0\" name=\""<<esc(a.name)<<"\" colour=\""<<a.col<<"\"/>\n";
 }
 x<<"</SCENES><AUXBUSNAMES/><PVLSE_FLOOPS view=\"1\" active=\""<<(m.patterns.empty()?"":m.patterns.begin()->second.id)<<"\"/>"
 "<ARRANGERTRACK name=\"Arranger\" id=\"1006\"/><CHORDTRACK name=\"Chord\" id=\"1008\"/><MARKERTRACK id=\"1002\" name=\"Marker\"/><TEMPOTRACK id=\"1007\" name=\"Global\"><MODIFIERS/></TEMPOTRACK><MASTERTRACK id=\"1009\" name=\"Master\"><MODIFIERS/></MASTERTRACK>\n";
 size_t written=0;
 for(auto& [i,c]:m.ch){
  auto name=esc(c.name);
  x<<"<TRACK id=\""<<++id<<"\" name=\""<<name<<"\" pvlseMidi=\"1\" colour=\""<<c.col<<"\" flRoot=\""<<c.root<<"\" playSlotClips=\"0\" mute=\""<<(!c.enabled)<<"\"";
  if(!c.media.empty())x<<" flSample=\""<<name<<"\"";
  x<<"><MODIFIERS/><CLIPSLOTS>\n";
  auto emit=[&](Pat* a,const vector<Note>& ns,const Clip* cp,bool link){
   double len=(cp?cp->len:a->len)/ppq,loop=a?a->len/ppq:len;
   check(++written<1300000,"Proyecto demasiado grande.");
   x<<"<MIDICLIP name=\""<<(a?esc(a->name):name)<<"\" start=\""<<(cp?cp->pos/ppq*spb:0)<<"\" length=\""<<len*spb<<"\" offset=\""<<(cp?cp->off/ppq*spb:0)<<"\" id=\""<<++id<<"\" sync=\"0\" colour=\""<<(a?a->col:c.col)<<"\" currentTake=\"0\" speed=\"1\" proxyAllowed=\"0\" originalLength=\""<<loop*spb<<"\" loopStartBeats=\"0\" loopLengthBeats=\""<<loop<<"\" mute=\""<<(cp&&cp->mute)<<"\"";
   if(cp&&a&&link)x<<" flSource=\""<<a->id<<"\" flLength=\""<<loop<<"\"";
   x<<"><QUANTISATION/><GROOVE/><SEQUENCE ver=\"1\" channelNumber=\"1\">";
   for(auto& n:ns){check(++written<1300000,"Demasiadas notas en la Playlist.");x<<"<NOTE p=\""<<n.key<<"\" b=\""<<n.pos/ppq<<"\" l=\""<<(n.length?n.length/ppq:.125)<<"\" v=\""<<n.vel<<"\" c=\"0\"/>";}
   x<<"</SEQUENCE><FOLLOWACTIONS/></MIDICLIP>\n";
  };
  for(auto& [pn,a]:m.patterns){x<<"<CLIPSLOT id=\""<<++id<<"\">";if(a.notes.count(i))emit(&a,a.notes.at(i),nullptr,false);x<<"</CLIPSLOT>";}
  x<<"</CLIPSLOTS>";
  for(auto& [pn,cp]:byTrack[i]){if(pn<0){emit(nullptr,{{0,cp->len,(U)c.root,100}},cp,false);stat.audio++;}else{auto& a=m.patterns.at(pn);emit(&a,a.notes.at(i),cp,linked[pn]);stat.midi++;}}
  if(!c.media.empty()){
   x<<"<PLUGIN type=\"sampler\" windowLocked=\"1\" id=\""<<++id<<"\" enabled=\"1\" flPanInput=\"1\"><MODIFIERASSIGNMENTS/><SOUND source=\""<<esc(c.media)<<"\" name=\""<<name<<"\" startTime=\"0\" length=\"0\" keyNote=\""<<c.root<<"\" minNote=\"0\" maxNote=\"127\" gainDb=\""<<clamp(20*log10(max(.00001,c.volume))+c.extra,-96.,6.)<<"\" pan=\""<<c.pan<<"\" openEnded=\""<<(c.extra==0)<<"\"/></PLUGIN>";stat.sounds++;
  }else {if(c.path.size()){stat.missing++;notes<<"Falta      "<<c.name<<" / "<<c.path<<"\n";}else {stat.bare++;notes<<"Sin audio  "<<c.name<<"  "<<c.plugin<<"\n";}}
  x<<"<PLUGIN type=\"volume\" id=\""<<++id<<"\" enabled=\"1\" remapOnTempoChange=\"1\"><MODIFIERASSIGNMENTS/></PLUGIN>";x<<"<PLUGIN type=\"level\" id=\""<<++id<<"\" enabled=\"1\"><MODIFIERASSIGNMENTS/></PLUGIN><OUTPUTDEVICES><DEVICE name=\"(default audio output)\"/></OUTPUTDEVICES></TRACK>\n";
 }
 x<<"</EDIT>\n";return x.str();
}
bool audio(const string& nm){auto k=nm.rfind('.');if(k==string::npos)return false;static const set<string> ex={".wav",".aif",".aiff",".flac",".ogg",".mp3"};return ex.count(lower(nm.substr(k)));}
Path findSample(const Path& root,const string& name){
 if(name.empty()||!audio(name))return {};
 auto b=basenameOf(name);
 if(b.empty()||b.find_first_of(":*?<>|\"")!=string::npos)return {};
 Path base=fs::canonical(root);error_code ec;
 for(string folder:{"","samples","Samples","Audio","Recorded","Rendered","Media"}){
  Path p=base/folder/fs::u8path(b);if(!fs::is_regular_file(p,ec))continue;
  auto rel=fs::canonical(p,ec).lexically_relative(base);
  if(!ec&&!rel.empty()&&*rel.begin()!="..")return p;
 }
 return {};
}
string convert(Model m,const Path& input,const Path& to,Path more={},bool demo=false){
 auto root=input.parent_path(),out=to.parent_path();auto media=out/fs::u8path(as8(to.stem())+"_Media");auto report=to;report.replace_extension(".txt");
 check(!fs::exists(to)&&!fs::exists(media)&&!fs::exists(report),"Elige un nombre nuevo. Ya existe el informe, el proyecto o su carpeta de medios.");
 ostringstream issues;
 uint64_t copied=0;map<Path,string> cache;int seq=0;
 for(auto& [idx,c]:m.ch){
  Path src=findSample(root,c.path);
  if(src.empty()&&!more.empty())src=findSample(more,c.path);
  if(demo){if(idx>=5&&idx<=10){src=more/("tone"+to_string(idx)+".wav");c.extra=(idx==5?-9:idx==9?-19:-14);c.root=(idx==5?45:idx==7||idx==8?72:60);}else c.extra=0;}
  if(src.empty())continue;
  if(cache.count(src)){c.media=cache[src];continue;}
  copied+=fs::file_size(src);check(copied<=(uint64_t(4)<<30),"Más de 4 GiB de audio. Divide el proyecto.");
  if(!seq)check(fs::create_directory(media),"No se pudo crear la carpeta de medios.");
  auto dst=media/fs::u8path(to_string(++seq)+"_"+as8(src.filename()));
  check(fs::copy_file(src,dst));cache[src]=c.media=as8(dst.lexically_relative(out));
 }
 Info s;string content=generate(m,s,issues);
 ostringstream msg;msg<<m.bpm<<" BPM   /   "<<m.ch.size()<<" canales   /   "<<m.patterns.size()<<" patrones\n"<<s.midi<<" clips MIDI   /   "<<s.audio<<" disparos de audio\n"<<s.sounds<<" muestras   /   "<<s.missing<<" archivos sin localizar   /   "<<s.bare<<" canales sin instrumento";
 ostringstream log;log<<"PVLSE    /    F LOOPS    /    ML    01\n"<<as8(input.filename())<<"\n\n"<<msg.str()<<"\n\n";
 log<<"Se abre en F Loops. Usa SONG para la Playlist y PAT para el patrón seleccionado.\n";
 log<<"Se conservan el tempo inicial, el compás, los canales, las notas admitidas y la primera Playlist.\n";
 log<<"El audio se dispara con Sampler. No se replican el warping, los recortes de audio, las envolventes,\nlos instrumentos externos, los efectos, los envíos ni la mezcla original. Los niveles son aproximados.\n";
 if(demo)log<<"Demo de Lemon Studio incluida en ML Studio. Sub Bass, Chords, Lead, Arp, Pad y Piano usan timbres de sustitución.\n";
 log<<"\nCanales de automatización omitidos    "<<m.automation<<"\nClips omitidos    "<<s.skipped<<"\nPlaylists adicionales    "<<max(0,m.arrangements-1)<<"\nInstrumentos o efectos de mezclador sin recrear    "<<m.nfx<<"\nNotas fuera de rango    "<<m.skipped<<"\nPatrones con longitud adaptada en PAT    "<<s.longpat<<"\nDesplazamientos de audio sin trasladar    "<<m.extra<<"\n\n"<<issues.str();
 if(!m.buses.empty()){log<<"\nNombres de mezclador en el archivo de origen\n";for(auto& b:m.buses)log<<b<<"\n";}
 writeFile(report,"\xef\xbb\xbf"+log.str());writeFile(to,content);return msg.str();
}
}
