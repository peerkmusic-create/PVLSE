#pragma once
#include "../NativeDevices.h"
#include <array>
namespace pmidi {
using namespace juce;
enum Kind {Arp,CC,Chord,Env,Expression,Rack,Monitor,MPE,Echo,Length,Pitch,Randomize,Scale,Shape,Velocity,Count};
constexpr int maxParams=24;
using Values=std::array<int,maxParams>;
struct Control {
    String name; int lo,hi,init;
    String choices,unit;
    String text(int v)const;
    int bounded(int v) const {return jlimit(lo,hi,v);}
};
struct Preset{String name;Values values;};
struct Spec{Kind kind;const char *id,*title;std::vector<Control> controls;std::vector<Preset> patches;};
const std::array<Spec,Count>& bank();
const Spec* find(const String&);
const Spec& spec(Kind);
Values defaults(Kind);
String note(int n);
double beats(int division);
int mapPitch(Kind k,const Values& v,int n);
float velocity(const Values&,int);
int arpIndex(int step,int count,int style);
float shapeAt(const Values&,float);
struct Record {int key=-1,code=0,value=0,channel=1; double time=0;};
struct Scope {
    std::atomic<int> in{-1},out{-1},vel{0},vout{0},wheel{8192},slide{0},pressure{0},active{0},step{-1},controllers[128]{};
    std::atomic<float> phase{0},level{0};
    std::atomic<int> events{0},dropped{0};
    std::array<Record,512> log{};AbstractFifo fifo{512};
    std::atomic<bool> panic{false};
    void record(const MidiMessage&,double);
};
class Core;
struct Runtime;
class Device final:public NativeBase {
public:
    const Spec& def;
    std::unique_ptr<Runtime> rt;
    Scope scope;
    std::array<Scope,4> lanes;
    explicit Device(te::PluginCreationInfo,const Spec&);
    ~Device()override;
    String getName()const override{return def.title;}
    String getPluginType()override{return def.id;}
    bool takesMidiInput()override{return true;}
    bool takesAudioInput()override{return false;}
    bool isSynth()override{return false;}
    bool noTail()override{return false;}
    double getTailLength()const override;
    void initialise(const te::PluginInitialisationInfo&)override;
    void deinitialise()override;
    void applyToBuffer(const te::PluginRenderContext&)override;
    void reset();
    Values read(int lane=-1)const;
    void patch(int index,int lane=-1);
    void slot(int i,Kind);
    void set(int index,int value);
    static int base(int i){return 6+i*(maxParams+1);}
    Kind laneKind(int i)const{return Kind(jlimit(0,int(Count),roundToInt(val(base(i)))));}
    void process(te::MidiMessageArray&,int samples,double bpm,double time=0);
};
void registerTypes(te::PluginManager&);
std::unique_ptr<Component> makePanel(te::Plugin::Ptr,std::function<void(te::AutomatableParameter::Ptr)>);
}
