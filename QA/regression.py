from pathlib import Path
import tempfile,subprocess
root=Path(__file__).resolve().parents[1]/'PVLSE'
h=(root/'third_party/JUCE/modules/juce_audio_processors/format_types/juce_VST3Common.h').read_text()
m=h[h.index('class StoredMidiMapping'):]; m=m[:m.index('\n};')+3]
g=(root/'Source/PianoGridDrawing.h').read_text()
g=g[g.index('static void bands('):g.index('static void draw(')]
a=(root/'Source/ArrangementGuides.h').read_text()
g='namespace arrangementGuides {'+a[a.index('struct Scale {'):a.index('inline juce::String position')]+'}\n'+g
p=(root/'Source/Harmony.cpp.h').read_text()
p=p[p.index('int Piano::pitchAt'):p.index('Piano::Piano(')]
s=r'''
#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <limits>
#include <random>
#include <vector>
using namespace std;
using int16=short;using int64=long long;
namespace Steinberg{using int16=short;constexpr int kResultTrue=0;
namespace Vst{using ParamID=unsigned;using CtrlNumber=short;
constexpr int kCountCtrlNumber=130;constexpr ParamID kNoParamId=~0u;
struct IMidiMapping{int getMidiControllerAssignment(int,int ch,int cc,unsigned& id){id=0;return ch==0&&cc==74?0:1;}};}}
'''+m+r'''
#define jmin std::min
#define jmax std::max
int jlimit(int lo,int hi,int x){return clamp(x,lo,hi);}
int roundToInt(double v){return lround(v);}
using Colour=unsigned;
template<class T> struct Rectangle{int x,y,w,h;
Rectangle getIntersection(Rectangle r){int a=max(x,r.x),b=max(y,r.y);return {a,b,min(x+w,r.x+r.w)-a,min(y+h,r.y+r.h)-b};}
int getX()const{return x;}int getRight()const{return x+w;}int getY()const{return y;}int getHeight()const{return h;}bool isEmpty()const{return w<1||h<1;}};
struct Graphics{Rectangle<int> r{0,0,1800,300};unsigned c;unsigned data[300][1800]={};
auto getClipBounds(){return r;}void setColour(unsigned v){c=v;}
void fillRect(int x,int y,int w,int h){for(int j=y;j<y+h&&j<300;++j)fill_n(data[j]+x,w,c);}};
struct Sig{int numerator=4,denominator=4;Sig getTimeSigAt(int){return *this;}};
struct Edit{Sig tempoSequence;};
struct App{Edit storage;Edit* edit=&storage;vector<int> selected;};
struct State{double phase=0;double operator[](const char*)const{return phase;}int getProperty(const char*,int d)const{return d;}};
namespace te{struct MidiClip{State state;int getStart()const{return 0;}MidiClip getPosition()const{return *this;}};}
struct MidiMessage{static bool isMidiNoteBlack(int n){return (0x54a>>(n%12))&1;}};
struct Notes:vector<int>{int size()const{return int(vector<int>::size());}bool isEmpty()const{return empty();}int indexOf(int n)const{auto it=find(begin(),end(),n);return it==end()?-1:it-begin();}};
struct Piano{App app;double viewStart=0,px=418;float height=24;Notes pitches;int getWidth(){return 1728;}float noteHeight()const{return height;}double pixels(){return px;}int pitchAt(float)const;int pitchRow(int)const;};
namespace pianoLayers{double activeOrigin(Piano&,const te::MidiClip&){return 0;}}
'''+p+g+r'''
int main(){
 StoredMidiMapping map;float donk=.79f;
 for(int ch=0;ch<16;ch++)for(int cc=0;cc<130;cc++)assert(map.getMapping(ch,cc)==~0u);
 for(int loop=0;loop<512;loop++)for(int cc:{120,121,123})if(map.getMapping(0,cc)==0)donk=0;
 assert(donk==.79f);Steinberg::Vst::IMidiMapping cc;map.storeMappings(cc);
 assert(map.getMapping(0,74)==0&&map.getMapping(1,74)==~0u&&map.getMapping(0,123)==~0u);
 cout<<"512 simulated resets, 2080 unassigned slots and intentional CC74 -> parameter 0 OK\n";
 Graphics a;Piano q;te::MidiClip c;q.pitches.push_back(60);q.pitches.push_back(61);
 for(float height:{6.f,12.f,24.f,36.f}){
  q.height=height;
  for(double px:{5.,19.99,20.,41.,79.99,80.,101.5,118.75,227.5,319.99,320.,418.,570.,1279.99,1280.,2300.})for(double start:{0.,.5,2.25,12.}){
   q.px=px;q.viewStart=start;
   bands(a,q,c,51,170,true);bands(a,q,c,180,244,false);
   for(int x=56;x<1728;x++){
    double w=px<20?16:px<80?4:px<320?1:px<1280?.25:.0625;double pos=(start+(x-56)/px)/w;
    if(abs(pos-round(pos))*w*px<1)continue;
    int odd=int(floor(pos))%2;
    assert(a.data[52][x]==(odd?0xff3e2b60:0xff372757));
    assert(a.data[52+int(height)][x]==(odd?0xff49336f:0xff412e65));
    assert(a.data[181][x]==a.data[52+int(height)][x]);
   }
   for(int i=60;i<=61;i++)assert(q.pitchAt(51+(q.pitchRow(i)+.5)*height)==i);
  }
 }
 Graphics tile;
 mt19937 gen(14);
 q.height=12;
 for(int k=0;k<500;k++){
  q.px=exp2(uniform_real_distribution<double>(-1,15)(gen));
  q.viewStart=uniform_real_distribution<double>(0,128)(gen);
  c.state.phase=uniform_real_distribution<double>(-2,2)(gen);
  int left=56+gen()%1500;
  tile.r={left,51,11,24};
  bands(a,q,c,51,75,true);
  bands(tile,q,c,51,75,true);
  for(int x=left;x<left+11;x++){
   assert(a.data[52][x]==tile.data[52][x]);
   assert(a.data[65][x]==tile.data[65][x]);
   auto band=arrangementGuides::Scale(q.px).band;
   double v=(q.viewStart-c.state.phase+(x-56)/q.px)/band;
   if(abs(round(v)-v)*q.px*band>1){
    bool odd=static_cast<int64>(floor(v))%2!=0;
    assert(a.data[65][x]==(odd?0xff49336f:0xff412e65));
   }
  }
 }
 cout<<"500 partial redraws with displaced bar origin and Arrangement reference OK\n";
 cout<<"256 zoom/scroll combinations, 4 colors, velocity and pitch hit testing OK\n";
}'''
with tempfile.TemporaryDirectory() as d:
 a=Path(d)/'check.cpp';a.write_text(s)
 subprocess.run(['g++','-std=c++20',str(a),'-o',d+'/test'],check=True)
 subprocess.run([d+'/test'],check=True)
