#include "Devices.h"
namespace pmidi {
String note(int n){return n<0?String("-"):MidiMessage::getMidiNoteName(n,true,true,3);}
String Control::text(int v)const{
 if(choices.isNotEmpty())return StringArray::fromTokens(choices,"|","")[bounded(v)-lo];
 if(unit=="key")return note(v);
 if(unit=="st"&&v==0&&name.startsWith("Voice"))return "OFF";
 if(unit=="CC"&&v<0)return "OFF";
 if(unit=="ch"&&v==0)return "In";
 return String(v)+(unit.isEmpty()?String():" "+unit);
}
static Control choice(String n,String menu,int def=0){
 return {n,0,StringArray::fromTokens(menu,"|","").size()-1,def,menu,{}};
}
static Control num(String name,int lo,int hi,int value,String unit={}){return {name,lo,hi,value,{},unit};}
static Control sw(String n,int v=0){return choice(n,"Off|On",v);}
static Control pct(String n,int v){return num(n,0,100,v,"%");}
static Control ms(String n,int v,int high=5000){return num(n,0,high,v,"ms");}
static Control divs(int i){return choice("Sync","1/64|1/32|1/24|1/16|1/12|1/8|3/16|1/4|3/8|1/2|1 bar|2 bars|4 bars|Free",i);}
double beats(int i){static constexpr double b[]={.0625,.125,1./6,.25,1./3,.5,.75,1,1.5,2,4,8,16,0};return b[jlimit(0,13,i)];}
static Control root(){return choice("Root","C|C#|D|D#|E|F|F#|G|G#|A|A#|B");}
static Values start(const Spec& s){Values v{};int j=0;for(auto& c:s.controls)v[j++]=c.init;return v;}
const std::array<Spec,Count>& bank(){
 static const auto data=[]{
 std::array<Spec,Count> a{};
 auto add=[&](Kind k,const char* id,const char* name,std::initializer_list<Control> controls)->Spec&{
  auto& s=a[k];s={k,id,name,controls,{}};return s;
 };
 auto key=[](String n,int v){return num(n,0,127,v,"key");};
 auto midi=[](String n,int v){return num(n,0,127,v);};
 auto st=[](String n,int v){return num(n,-48,48,v,"st");};
 auto cc=[](String n,int v){return num(n,-1,119,v,"CC");};
 auto patch=[&](Kind k,const char* name,std::initializer_list<int> values){
  auto& s=a[k];auto v=start(s);int i=0;
  for(auto x:values){jassert(i<int(s.controls.size())&&s.controls[i].bounded(x)==x);v[i]=s.controls[i].bounded(x);++i;}
  s.patches.push_back({String::fromUTF8(name)+".adv",v});
 };
 add(Arp,"pvlse_midi_arp","Arpeggiator",{
  choice("Style","Up|Down|Up Down|Down Up|As Played|Random|Chord|Outside In|Inside Out"),divs(3),num("Gate",1,100,72,"%"),
  num("Octaves",1,5,1),num("Swing",0,70,0,"%"),num("Rate",5,2000,110,"ms"),num("Transpose",-24,24,12,"st"),
  pct("Accent",12),num("Cycle",1,32,4),sw("Hold"),num("Repeats",1,8,1),num("Velocity",0,127,0),sw("C Major")});
 patch(Arp,"Bach 16th",{7,3,68,2,0,120,12,24,4});
 patch(Arp,"Bouncy Chords",{6,5,42,1,32,125,12,35,2});
 patch(Arp,"C Major Walk 16th Grooved",{2,3,78,2,23,115,12,18,4,0,1,94,1});
 patch(Arp,"Classic UpDown 8th",{2,5,85,1});
 patch(Arp,"Descending Chords 12th",{1,4,66,2,0,110,-12,28,3});
 patch(Arp,"Housier Than Thou",{4,3,49,1,34,120,12,42,4,0,2});
 patch(Arp,"Ubiquitous",{0,3,89,2,0,110,12,12,4});
 auto& ctrl=add(CC,"pvlse_midi_cc","CC Control",{num("Channel",0,16,0,"ch"),choice("Send","Change|Note On|Both",2),sw("Filter input")});
 const int ccs[]={1,7,10,11,71,74,91,93},vals[]={0,100,64,127,64,64,0,0};
 for(int i=0;i<8;i++){ctrl.controls.push_back(cc("CC "+String(i+1),ccs[i]));ctrl.controls.push_back(midi("Value "+String(i+1),vals[i]));}
 auto& chord=add(Chord,"pvlse_midi_chord","Chord",{sw("Root",1),num("Strum",0,150,0,"ms"),choice("Order","Forward|Reverse"),num("Spread",0,2,0,"oct")});
 for(int j=0;j<6;++j)chord.controls.push_back(st("Voice "+String(j+1),j==0?4:j==1?7:0));
 for(int j=0;j<6;++j)chord.controls.push_back(num("Gain "+String(j+1),1,200,100,"%"));
 auto chordPatch=[&](const char* title,int x,int y=0,int z=0,int u=0,int w=0,int h=0,int delay=0){
  patch(Chord,title,{1,delay,0,0,x,y,z,u,w,h});};
 chordPatch("Add Fifth",7);chordPatch("Add Fourth",5);chordPatch("Chord-1",3,7,10,14);chordPatch("Chord",4,7);
 chordPatch("Debusian",2,7,11,16,21,0,7);chordPatch("Einfach Schoen",7,12,16,19,23,0,4);
 chordPatch("Eternal Sunshine",4,7,11,14,21,0,9);chordPatch("Fifth Chord",7,12);chordPatch("Film Noir",3,7,11,14,0,0,5);
 chordPatch("Fourth Chord",5,12);chordPatch("Grandiosa",-12,7,12,16,19,24,4);chordPatch("Half-dim 7 Chord",3,6,10);
 chordPatch("House for to go",3,7,10,14,17,0,2);chordPatch("Jazz for Dummies",4,10,14,21);chordPatch("Ligetian",1,2,5,6,7,11);
 chordPatch("Major 6 Chord",4,7,9);chordPatch("Major 7 Chord",4,7,11);chordPatch("Major Triad",4,7);
 chordPatch("Minor 7 Chord",3,7,10);chordPatch("Minor Triad",3,7);chordPatch("Stacked Fifths",7,14,21,28);
 chordPatch("Stacked Fourths",5,10,15,20);chordPatch("Zukunft Futur",-12,2,7,10,14,19,3);
 add(Env,"pvlse_midi_env","Envelope MIDI",{ms("Attack",12),ms("Decay",270),pct("Sustain",56),ms("Release",450,10000),
  midi("Min",0),midi("Max",127),num("Target",0,119,74,"CC"),pct("Velocity",50),choice("Trigger","Retrig|Legato|One Shot"),num("Channel",0,16,0,"ch")});
 patch(Env,"Fast Attack",{1,145,78,125,0,127,74,70});patch(Env,"Fast Pluck",{0,83,0,65,0,120,74,20,2});
 patch(Env,"Impact Echo",{3,410,12,1250,0,116,91,85});patch(Env,"Slow ADSR",{1100,1900,42,2400});
 patch(Env,"Slow Climb Sweeper",{3450,530,88,2100,10,118,74,0,1});
 add(Expression,"pvlse_midi_expression","Expression Control",{
  cc("Velocity",74),cc("Note",16),cc("Pressure",11),cc("Slide",17),cc("Pitch Bend",18),cc("Mod Wheel",19),
  midi("Min",0),midi("Max",127),num("Curve",-100,100,0,"%"),num("Channel",0,16,0,"ch"),sw("Thru",1)});
 add(Rack,"pvlse_midi_rack","MIDI Effect Rack",{choice("Routing","Serial|Parallel|Key Split|Velocity Split"),
   num("Split",1,126,60),sw("A",1),sw("B",1),sw("C",1),sw("D",1)});
 add(Monitor,"pvlse_midi_monitor","MIDI Monitor",{choice("View","All|Notes|CC|Expression|System"),num("Channel",0,16,0,"ch"),sw("Freeze"),choice("Format","Notes|Numbers|Hex")});
 add(MPE,"pvlse_midi_mpe","MPE Control",{num("Pitch Bend",-200,200,100,"%"),num("Pressure",-200,200,100,"%"),
  num("Slide",-200,200,100,"%"),choice("Slide Mode","Absolute|Relative"),choice("Output","MPE|MIDI|Notes Only"),num("Channel",1,16,1),
  num("Pressure curve",-100,100,0),num("Slide curve",-100,100,0)});
 patch(MPE,"Force Relative Slide",{100,100,100,1});patch(MPE,"MPE Off",{0,0,0,0,2});patch(MPE,"MPE to MIDI",{100,100,100,0,1});
 patch(MPE,"Note PB 25",{25});patch(MPE,"Note PB 50",{50});patch(MPE,"Note PB Off",{0});patch(MPE,"Pressure and Slide Invert",{100,-100,-100});
 add(Echo,"pvlse_midi_echo","Note Echo",{divs(6),num("Time",2,3000,180,"ms"),num("Repeats",1,16,4),num("Feedback",1,110,72,"%"),
    st("Shift",0),choice("Output","Dry + Echo|Echo Only|Dry Only"),num("Drift",-40,40,0,"%"),pct("Chance",100)});
 patch(Echo,"Arcade Repeat",{3,100,6,80,12});patch(Echo,"Downwards Flutter",{1,80,10,89,-1,0,-12});
 patch(Echo,"Drift and Fall",{6,200,6,87,-2,0,12});patch(Echo,"Fifth Stage",{5,120,4,88,7});
 patch(Echo,"Karplus Shimmer",{13,14,16,90,0,0,1});patch(Echo,"Keep It Major",{5,150,3,80,4});
 patch(Echo,"Keys Mute",{3,150,3,52,0,1});patch(Echo,"Pad Spiral",{8,145,8,89,5,0,2});
 patch(Echo,"Rapid Response",{0,30,7,86,0});patch(Echo,"Thirds Stacked",{4,175,4,83,3});
 add(Length,"pvlse_midi_length","Note Length",{choice("Trigger","Note On|Note Off"),divs(3),num("Time",1,10000,160,"ms"),num("Gate",1,200,100,"%"),
    pct("Release velocity",0),num("Velocity",1,200,100,"%")});
 patch(Length,"16th Notes",{0,3,160,100});patch(Length,"Note Off",{1,5,160,76,45});patch(Length,"Ten Milliseconds",{0,13,10});patch(Length,"Ten Seconds",{0,13,10000});
 add(Pitch,"pvlse_midi_pitch","Pitch",{st("Pitch",0),key("Lowest",0),key("Highest",127),choice("Outside","Pass|Block|Fold"),num("Octave",-4,4,0)});
 patch(Pitch,"+ 12",{12});patch(Pitch,"+ 24",{24});patch(Pitch,"- 12",{-12});
 add(Randomize,"pvlse_midi_random","Random",{pct("Chance",50),num("Choices",1,24,6),num("Step",1,24,1,"st"),choice("Sign","Add|Subtract|Both",2),
  choice("Mode","Random|Alternate|Cycle"),num("Seed",1,9999,37)});
 patch(Randomize,"Blue",{56,4,3,1,0,45});patch(Randomize,"Chaos",{100,24,2,2,0,614});patch(Randomize,"Drama",{81,3,7,2,1,90});
 patch(Randomize,"Fifth",{50,1,7,0});patch(Randomize,"Forced Jazz",{100,5,3,2,2,17});patch(Randomize,"Jazz Again",{67,4,3,2,0,947});
 patch(Randomize,"Low Oct",{38,1,12,1});patch(Randomize,"Orange",{64,6,2,0,0,14});
 auto& scale=add(Scale,"pvlse_midi_scale","Scale",{root(),choice("Mode","Nearest|Up|Down|Filter"),st("Transpose",0),key("Lowest",0),key("Highest",127)});
 for(int i=0;i<12;i++)scale.controls.push_back(sw(StringArray::fromTokens("1|b2|2|b3|3|4|#4|5|b6|6|b7|7","|","")[i],(0xab5>>i)&1));
 auto sc=[&](const char* name,const char* notes){
  auto v=start(scale);for(int i=0;i<12;++i)v[i+5]=std::strchr(notes,"0123456789ab"[i])!=nullptr;
  scale.patches.push_back({String(name)+".adv",v});
 };
 sc("8-Tone Spanish","0134568a");sc("Bhairav","014578b");sc("Dorian #4","023679a");sc("Dorian","023579a");
 sc("Half-Whole Diminished","0134679a");sc("Harmonic Major","024578b");sc("Harmonic Minor","023578b");
 sc("Hirajoshi","02378");sc("Hungarian Minor","023678b");sc("In-Sen","0157a");sc("Iwato","0156a");sc("Kumoi","02379");
 sc("Locrian","013568a");sc("Lydian Augmented","024689b");sc("Lydian Dominant","024679a");sc("Lydian","024679b");
 sc("Major Pentatonic","02479");sc("Major","024579b");sc("Melodic Minor Ascending","023579b");sc("Melodic Minor Descending","023578a");
 sc("Messiaen 3","0234678ab");sc("Messiaen 4","0125678b");sc("Messiaen 5","01567b");sc("Messiaen 6","024568ab");sc("Messiaen 7","012346789a");
 sc("Minor Blues","03567a");sc("Minor Pentatonic","0357a");sc("Minor","023578a");sc("Mixolydian","024579a");
 sc("Pelog Selisir","01378");sc("Pelog Tembung","01578");sc("Phrygian Dominant","014578a");sc("Phrygian","013578a");
 sc("Super Locrian","013468a");sc("Whole Tone","02468a");sc("Whole-Half Diminished","0235689b");
 auto& sh=add(Shape,"pvlse_midi_shaper","Shaper MIDI",{divs(10),num("Time",10,10000,1000,"ms"),num("Target",0,119,1,"CC"),
    choice("Trigger","Loop|Retrig|One Shot|Free Run"),pct("Smooth",100),midi("Min",0),midi("Max",127),num("Channel",0,16,0,"ch")});
 int form[]={0,64,127,122,105,82,70,61,53,46,39,32,25,18,10,3};for(int i=0;i<16;++i)sh.controls.push_back(midi("Step "+String(i+1),form[i]));
 add(Velocity,"pvlse_midi_velocity","Velocity",{num("Out Low",1,127,1),num("Out High",1,127,127),num("Drive",-100,100,0,"%"),num("Compand",-100,100,0,"%"),
    midi("Random",0),num("In Low",1,127,1),num("In High",1,127,127),choice("Outside","Clip|Pass|Block"),choice("Target","Attack|Release|Both")});
 patch(Velocity,"Add some Random",{1,127,0,0,14});patch(Velocity,"Compression I",{45,117,15});patch(Velocity,"Compression II",{68,110,25,-25});
 patch(Velocity,"Cut Above 64",{1,64,0,0,0,1,64,2});patch(Velocity,"Dynamic I",{1,127,-15,24});patch(Velocity,"Dynamic II",{1,127,-22,58});
 for(int v:{1,32,64,96,127})patch(Velocity,("Fix "+String(v)).toRawUTF8(),{v,v});
 patch(Velocity,"Forte",{75,127,37});patch(Velocity,"Invert",{127,1});patch(Velocity,"Piano",{1,67,-14});patch(Velocity,"Total Random",{64,64,0,0,127});
 return a;}();
 return data;
}
const Spec* find(const String& id){for(auto& s:bank())if(id==s.id)return &s;return nullptr;}
const Spec& spec(Kind k){return bank()[size_t(k)];}
Values defaults(Kind k){return start(spec(k));}
}
