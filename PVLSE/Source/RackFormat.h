#pragma once
#include <juce_core/juce_core.h>
#include <map>
#include <optional>

// Portable, versioned instrument/effect rack. Device parameters are named
// paths. A binding stores a macro slot and the point at which it was measured.
namespace pvlseRack {
using namespace juce;
inline const XmlElement* child(const XmlElement* n,const String& path){
    for(auto key:StringArray::fromTokens(path,"/","")){if(!n)return nullptr;n=n->getChildByName(key);}return n;
}
inline String value(const XmlElement* n,const String& path,const String& fallback={}){
    auto* p=child(n,path);return p?p->getStringAttribute("Value",fallback):fallback;
}
inline XmlElement* makePath(XmlElement& n,const String& path){
    auto* out=&n;for(auto key:StringArray::fromTokens(path,"/","")){auto* next=out->getChildByName(key);out=next?next:out->createNewChildElement(key);}return out;
}
inline void put(XmlElement& n,const String& path,const String& v){makePath(n,path)->setAttribute("Value",v);}
inline const StringArray devices {"PeerkKick","PeerkAcid","MidiChord","MidiArpeggiator","Operator","Amp","PhaserNew","Shifter","MultibandDynamics","Delay","Reverb","DrumBuss","StereoGain","Eq8","Saturator","Compressor2","Limiter","MidiPitch","MidiVelocity"};
inline const StringArray bankDevices {"Redux2","Drift","InstrumentVector","InstrumentMeld","StringStudio","Overdrive","Vocoder","Echo","Hybrid","Roar","Transmute","AutoFilter","Chorus2","GlueCompressor","MidiRandom","ChannelEq","Corpus","Pedal","Spectral","FilterEQ3","MidiPitcher","MxDeviceAudioEffect","MxDeviceMidiEffect"};
inline bool compatible(const String& tag){return devices.contains(tag)||bankDevices.contains(tag);}
inline File bankDirectory(){return File::getSpecialLocation(File::currentExecutableFile).getSiblingFile("Presets").getChildFile("Racks");}
inline std::optional<float> bankTrim(const String& xml){
    static const std::map<String,float> levels=[]{
        std::map<String,float> r;
        if(auto doc=parseXML(bankDirectory().getChildFile("Levels.xml")))for(auto* p:doc->getChildWithTagNameIterator("Preset"))
            r.emplace(p->getStringAttribute("hash"),float(p->getDoubleAttribute("gainDb")));
        return r;
    }();
    const auto found=levels.find(String::toHexString(xml.hashCode64()));if(found!=levels.end())return found->second;return {};
}
inline void extractParams(const XmlElement& n,XmlElement& out,const String& prefix,int depth=0){
    if(depth>32)return;
    for(auto* c:n.getChildIterator()){
        auto tag=c->getTagName(),key=prefix+tag;
        if(auto* manual=c->getChildByName("Manual")){
            auto* p=out.createNewChildElement("Param");p->setAttribute("key",key);p->setAttribute("value",manual->getStringAttribute("Value"));
            auto* bind=c->getChildByName("KeyMidi");
            if(value(bind,"Channel")=="16"&&value(bind,"IsNote")!="true"){
                p->setAttribute("macro",value(bind,"NoteOrController").getIntValue()+1);
                for(auto pair:{std::pair{"min","MidiControllerRange/Min"}, {"max","MidiControllerRange/Max"},{"threshold","MidiCCOnOffThresholds/Min"}}){
                    auto v=value(c,pair.second);if(v.isNotEmpty())p->setAttribute(pair.first,v);
                }
            }
        }else if(!c->hasAttribute("Value")&&!StringArray{"LastPresetRef","SourceContext","ParametersListWrapper","SideChain","MidiSideChain","LockedScripts","Branches","ReturnBranches","MacroVariations","UserHarmonics"}.contains(tag))extractParams(*c,out,key+"/",depth+1);
    }
}
inline std::unique_ptr<XmlElement> convertGroup(const XmlElement* preset,int depth){
    if(depth>16)return {};auto* box=child(preset,"Device");
    auto* root=box?box->getFirstChildElement():nullptr;
    if(!root||!(root->hasTagName("InstrumentGroupDevice")||root->hasTagName("AudioEffectGroupDevice")||root->hasTagName("MidiEffectGroupDevice")))return {};
    if(auto ret=child(preset,"ReturnBranchPresets");ret&&ret->getNumChildElements())return {};
    auto result=std::make_unique<XmlElement>("PVLSERack");result->setAttribute("version",1);result->setAttribute("name",value(root,"UserName","Rack"));result->setAttribute("kind",root->getTagName());result->setAttribute("selector",value(root,"ChainSelector/Manual","0"));
    auto* macros=result->createNewChildElement("Macros");
    for(int i=0;i<16;++i){
        auto slot=String(i);auto* m=macros->createNewChildElement("Macro");m->setAttribute("slot",i+1);
        m->setAttribute("name",value(root,"MacroDisplayNames."+slot,"Macro "+String(i+1)));
        m->setAttribute("value",value(root,"MacroControls."+slot+"/Manual","0"));
        m->setAttribute("default",value(root,"MacroDefaults."+slot,"0"));
        m->setAttribute("color",value(root,"MacroColor."+slot,"0"));
    }
    auto* variation=result->createNewChildElement("Variations");
    if(auto* snaps=child(root,"MacroVariations/MacroSnapshots"))for(auto* s:snaps->getChildIterator()){
        auto* v=variation->createNewChildElement("Variation");v->setAttribute("name",value(s,"SnapshotName"));
        for(int i=0;i<16;++i)v->setAttribute("m"+String(i+1),value(s,"MacroValues."+String(i),"-1"));
    }
    auto* chains=child(preset,"BranchPresets");if(!chains)return {};
    for(auto* b:chains->getChildIterator()){
        auto* c=result->createNewChildElement("Chain");c->setAttribute("name",value(b,"Name"));c->setAttribute("solo",value(b,"IsSoloed","false"));
        for(auto pair:{std::pair{"key","ZoneSettings/KeyRange"},{"vel","ZoneSettings/VelocityRange"},{"sel","BranchSelectorRange"}})
            for(auto attr:{"Min","Max","CrossfadeMin","CrossfadeMax"}){
                auto v=value(b,String(pair.second)+"/"+attr);if(v.isNotEmpty())c->setAttribute(String(pair.first)+attr,v);
            }
        auto* list=child(b,"DevicePresets");if(!list)return {};
        for(auto* item:list->getChildIterator()){
            auto holder=child(item,"Device");auto* d=holder?holder->getFirstChildElement():nullptr;
            if(!d)return {};bool group=d->getTagName().endsWith("GroupDevice");if(!group&&!compatible(d->getTagName()))return {};
            auto* node=c->createNewChildElement("Device");node->setAttribute("type",d->getTagName());node->setAttribute("name",value(d,"UserName"));
            if(group){auto sub=convertGroup(item,depth+1);if(!sub)return {};node->addChildElement(sub.release());}
            if(d->hasTagName("InstrumentVector"))for(auto key:{"SpriteName1","SpriteName2"})node->setAttribute(key,value(d,key));
            if(d->hasTagName("InstrumentVector"))if(auto* matrix=d->getChildByName("ModulationConnections"))node->addChildElement(new XmlElement(*matrix));
            extractParams(*d,*node,"");
        }
        auto mixer=child(b,"MixerPreset");auto* def=mixer?mixer->getFirstChildElement():nullptr;auto* md=child(def,"Device");if(md&&md->getFirstChildElement())extractParams(*md->getFirstChildElement(),*c->createNewChildElement("Mixer"),"");
    }
    for(auto* c:result->getChildWithTagNameIterator("Chain"))for(auto* d:c->getChildIterator())for(auto* p:d->getChildWithTagNameIterator("Param"))if(p->hasAttribute("macro")){
        int i=p->getIntAttribute("macro")-1;if(!isPositiveAndBelow(i,16))return {};
        p->setAttribute("anchor",macros->getChildElement(i)->getStringAttribute("value"));
    }
    return result;
}
inline std::unique_ptr<XmlElement> convert(const XmlElement& doc){return convertGroup(doc.getChildByName("GroupDevicePreset"),0);}
inline bool validPath(const String& key){
    if(key.isEmpty()||key.length()>180)return false;
    auto parts=StringArray::fromTokens(key,"/","");if(parts.size()>15)return false;
    for(auto s:parts)if(s.isEmpty()||!s.containsOnly("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789._")||CharacterFunctions::isDigit(s[0]))return false;
    return true;
}
inline bool writeParams(const XmlElement& src,XmlElement& dest){
    int count=0;
    for(auto* p:src.getChildWithTagNameIterator("Param")){
        auto key=p->getStringAttribute("key");if(++count>1500||!validPath(key))return false;
        auto& param=*makePath(dest,key);put(param,"Manual",p->getStringAttribute("value","0"));
        if(!p->hasAttribute("macro"))continue;
        int m=p->getIntAttribute("macro");if(m<1||m>16)return false;
        put(param,"KeyMidi/Channel","16");put(param,"KeyMidi/IsNote","false");put(param,"KeyMidi/NoteOrController",String(m-1));
        for(auto pair:{std::pair{"min","MidiControllerRange/Min"},{"max","MidiControllerRange/Max"},{"threshold","MidiCCOnOffThresholds/Min"}})
            if(p->hasAttribute(pair.first))put(param,pair.second,p->getStringAttribute(pair.first));
        if(p->hasAttribute("anchor"))param.setAttribute("pvlseAnchor",p->getDoubleAttribute("anchor"));
    }
    return true;
}
inline std::unique_ptr<XmlElement> expand(const XmlElement& native,int depth=0){
    if(depth>16)return {};
    if(!native.hasTagName("PVLSERack")||native.getIntAttribute("version")!=1)return {};
    auto kind=native.getStringAttribute("kind");if(!StringArray{"InstrumentGroupDevice","AudioEffectGroupDevice","MidiEffectGroupDevice"}.contains(kind))return {};
    auto doc=std::make_unique<XmlElement>("Ableton");auto& preset=*doc->createNewChildElement("GroupDevicePreset");
    auto& rack=*preset.createNewChildElement("Device")->createNewChildElement(kind);put(rack,"UserName",native.getStringAttribute("name"));put(rack,"ChainSelector/Manual",native.getStringAttribute("selector","0"));
    if(auto* ms=native.getChildByName("Macros"))for(auto* m:ms->getChildWithTagNameIterator("Macro")){
        const int i=m->getIntAttribute("slot")-1;if(!isPositiveAndBelow(i,16))return {};
        put(rack,"MacroDisplayNames."+String(i),m->getStringAttribute("name"));put(rack,"MacroControls."+String(i)+"/Manual",m->getStringAttribute("value","0"));
    }
    auto& branches=*preset.createNewChildElement("BranchPresets");int count=0;
    for(auto* c:native.getChildWithTagNameIterator("Chain")){
        if(++count>128)return {};auto& b=*branches.createNewChildElement("InstrumentBranchPreset");put(b,"Name",c->getStringAttribute("name"));put(b,"IsSoloed",c->getStringAttribute("solo","false"));
        for(auto pair:{std::pair{"key","ZoneSettings/KeyRange"},{"vel","ZoneSettings/VelocityRange"},{"sel","BranchSelectorRange"}})
            for(auto attr:{"Min","Max","CrossfadeMin","CrossfadeMax"})if(c->hasAttribute(String(pair.first)+attr))put(b,String(pair.second)+"/"+attr,c->getStringAttribute(String(pair.first)+attr));
        auto& list=*b.createNewChildElement("DevicePresets");
        for(auto* item:c->getChildWithTagNameIterator("Device")){
            auto type=item->getStringAttribute("type");if(++count>480)return {};
            if(auto* nested=item->getChildByName("PVLSERack")){
                if(type!=nested->getStringAttribute("kind"))return {};
                auto next=expand(*nested,depth+1);if(!next)return {};
                auto* group=next->getChildByName("GroupDevicePreset");
                auto* d=group->getChildByName("Device")->getFirstChildElement();
                if(!writeParams(*item,*d))return {};
                list.addChildElement(new XmlElement(*group));continue;
            }
            if(!compatible(type))return {};
            auto& d=*list.createNewChildElement("AbletonDevicePreset")->createNewChildElement("Device")->createNewChildElement(type);
            if(type=="InstrumentVector")for(auto key:{"SpriteName1","SpriteName2"})put(d,key,item->getStringAttribute(key));
            if(type=="InstrumentVector")if(auto* matrix=item->getChildByName("ModulationConnections"))d.addChildElement(new XmlElement(*matrix));
            put(d,"UserName",item->getStringAttribute("name"));if(!writeParams(*item,d))return {};
        }
        if(auto* mix=c->getChildByName("Mixer")){
            auto& m=*b.createNewChildElement("MixerPreset")->createNewChildElement("AbletonDevicePreset")->createNewChildElement("Device")->createNewChildElement("AudioBranchMixerDevice");
            if(!writeParams(*mix,m))return {};
        }
    }
    return doc;
}
}
