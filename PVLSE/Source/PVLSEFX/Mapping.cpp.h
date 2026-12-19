// The message thread owns route creation and the Edit tree. The audio graph
// retains only atomics, never pointers to a neighbouring processor or editor.
#include <map>
namespace pvfx::mapping {
using namespace juce;
static std::shared_ptr<Bus> sharedBus(te::Edit& edit,te::EditItemID id){
 using Key=std::pair<te::Edit*,uint64_t>;
 static std::mutex guard;std::lock_guard<std::mutex> lock(guard);
 static std::map<Key,std::weak_ptr<Bus>> live;
 for(auto i=live.begin();i!=live.end();)if(i->second.expired())i=live.erase(i);else ++i;
 auto& ref=live[{&edit,id.getRawID()}];
 if(auto p=ref.lock())return p;
 auto p=std::make_shared<Bus>();ref=p;return p;
}
int targetIndex(const Effect& src){return src.spec.kind==Lfo?5:src.spec.kind==Follower?4:3;}
ValueTree route(Effect& src,int slot){
 for(auto n:src.state)if(n.hasType("PVOUT")&&int(n["slot"])==slot)return n;
 return {};
}
static te::Plugin::Ptr target(Effect& src,ValueTree n){
 if(!n.isValid())return {};
 auto p=src.edit.getPluginCache().getPluginFor(te::EditItemID::fromProperty(n,te::IDs::pluginID));
 if(p&&p->state.isAChildOf(src.edit.state))return p;
 return {};
}
Param destination(Effect& src,int slot){
 auto n=route(src,slot);
 if(auto p=target(src,n))return p->getAutomatableParameterByID(n[te::IDs::paramID].toString());
 return {};
}
Routes::Routes(Effect& f):src(f),bus(sharedBus(f.edit,f.itemID)),tree(f.state){
 tree.addListener(this);refresh();
}
Routes::~Routes(){tree.removeListener(this);bus->active=false;}
void Routes::valueTreePropertyChanged(ValueTree& v,const Identifier& key){
 if(v.hasType("PVOUT")||key==te::IDs::enabled)refresh();
}
void Routes::refresh(){
 if(!src.isEnabled()||!tree.isAChildOf(src.edit.state))bus->active=false;
 for(int i=0;i<8;++i){
  auto n=route(src,i);auto& r=bus->lanes[i];
  if(!n.isValid()){r.owner=0;continue;}
  r.remote=bool(n["remote"]);r.amount=jlimit(-100,100,int(n.getProperty("amount",50)));
  r.low=jlimit(0,100,int(n["low"]));r.high=jlimit(0,100,int(n.getProperty("high",100)));
  r.polarity=jlimit(0,2,int(n["polarity"]));
  r.param=n[te::IDs::paramID].toString().hashCode64();
  r.owner=te::EditItemID::fromProperty(n,te::IDs::pluginID).getRawID();
 }
}
static void detach(Effect& src,int slot){
 auto n=route(src,slot);if(!n.isValid())return;
 auto* undo=src.getUndoManager();
 if(auto p=target(src,n)){
  auto list=p->state.getChildWithName(te::IDs::MODIFIERASSIGNMENTS);
  for(int j=list.getNumChildren();--j>=0;){
   auto v=list.getChild(j);
   if(v.hasType("PVLSEMAP")&&int(v["slot"])==slot&&te::EditItemID::fromProperty(v,te::IDs::source)==src.itemID)
    list.removeChild(j,undo);
  }
  if(auto par=p->getAutomatableParameterByID(n[te::IDs::paramID].toString()))par->updateStream();
 }
 src.state.removeChild(n,undo);
}
void clear(Effect& src,int slot){
 auto& u=src.edit.getUndoManager();u.beginNewTransaction("Quitar MAP");detach(src,slot);u.beginNewTransaction();
}
bool assign(Effect& src,int slot,Param p){
 if(!p||!src.routes||!isPositiveAndBelow(slot,8)||&src.edit!=&p->getEdit())return false;
 auto* plug=p->getPlugin();
 if(!plug||plug==&src||p->paramID.isEmpty()||!plug->state.isAChildOf(src.edit.state))return false;
 auto& u=src.edit.getUndoManager();
 u.beginNewTransaction("MAP "+p->getParameterName());
 ValueTree n("PVOUT");
 if(auto prev=route(src,slot);prev.isValid())n=prev.createCopy();
 for(int i=0;i<8;++i)if(i!=slot&&destination(src,i)==p)detach(src,i);
 detach(src,slot);
 n.setProperty("slot",slot,nullptr).setProperty(te::IDs::pluginID,plug->itemID.toString(),nullptr)
  .setProperty(te::IDs::paramID,p->paramID,nullptr).setProperty("name",p->getParameterName(),nullptr)
  .setProperty("device",plug->getName(),nullptr);
 src.state.addChild(n,-1,&u);
 ValueTree v("PVLSEMAP");
 v.setProperty("slot",slot,nullptr).setProperty(te::IDs::source,src.itemID.toString(),nullptr).setProperty(te::IDs::paramID,p->paramID,nullptr);
 plug->state.getOrCreateChildWithName(te::IDs::MODIFIERASSIGNMENTS,&u).addChild(v,-1,&u);
 src.params[targetIndex(src)]->parameter->setParameter(4,sendNotification);
 p->updateStream();u.beginNewTransaction();
 return true;
}
void Learn::cancel(){edit.store(nullptr);source={};slot=-1;if(resetTouches)resetTouches();}
bool Learn::waiting(Effect& f,int i)const{return edit==&f.edit&&source==f.itemID&&slot==i;}
void Learn::arm(Effect& f,int i){
 bool stop=waiting(f,i);cancel();
 if(stop){if(status)status("MAP cancelado");return;}
 source=f.itemID;slot=i;edit.store(&f.edit);
 if(status)status(String::fromUTF8("MAP   /   Pulsa un parámetro o mueve un control del VST. Esc para cancelar."));
}
bool Learn::take(Param p){
 if(!p||edit!=&p->getEdit())return false;
 auto owner=te::findPluginForID(p->getEdit(),source);
 auto* f=dynamic_cast<Effect*>(owner.get());
 if(!f){cancel();return false;}
 if(p->getPlugin()==f)return true;
 int i=slot;cancel();
 bool ok=assign(*f,i,p);
 if(status)status(ok?"MAP  "+String(i+1)+"   /   "+p->getPlugin()->getName()+"   /   "+p->getParameterName():String::fromUTF8("Parámetro no disponible"));
 return true;
}
}
namespace tracktion { inline namespace engine {
std::function<float(float)> makePvlseMapReader(Edit& ed,const juce::ValueTree& v,const AutomatableParameter& p){
 int slot=v["slot"];if(!juce::isPositiveAndBelow(slot,8))return {};
 auto bus=pvfx::mapping::sharedBus(ed,EditItemID::fromProperty(v,IDs::source));
 return [bus,slot,id=p.getOwnerID().getRawID(),key=p.paramID.hashCode64()](float base){
  auto& r=bus->lanes[slot];
  if(!bus->active.load()||r.owner!=id||r.param!=key)return 0.f;
  float x=juce::jlimit(0.f,1.f,bus->motion.load()),depth=bus->depth;
  if(r.remote){
   float t=.5f+(x-.5f)*depth;
   return (r.low.load()*(1-t)+r.high.load()*t)*.01f-base;
  }
  float m=r.polarity==1?x:r.polarity==2?x-1.f:2*x-1.f;
  return depth*m*r.amount.load()*.01f;
 };
}
}}
