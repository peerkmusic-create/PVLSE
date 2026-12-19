#pragma once
#include "VoiceNumbers.h"

namespace voiceTargets {
enum class Action { selectTrack, addDevice, openDevice, volume, pan, send, mute, solo, arm, parameter, bar };
struct Request {
    Action action;
    std::string target, device;
    double value=0;
    int index=0;
    bool enabled=false, percent=false;
    std::string unit;
};

inline std::optional<double> signedNumber(std::string text, bool english) {
    using namespace pvlseVoice::words;
    const bool negative=stripStart(text,{"-","minus","negative","menos","negativo"});
    auto result=pvlseVoice::parseNumberText(text,english);
    if(result&&negative)*result=-*result;
    return result;
}
inline std::optional<Request> parse(const std::string& normalised,bool english) {
    using namespace pvlseVoice::words;
    auto text=normalised;
    auto prefix=[&](Phrases en,Phrases es){return stripStart(text,english?en:es);};
    auto exact=[&](Phrases en,Phrases es){return oneOf(text,english?en:es);};
    auto valueAfter=[&](std::string& name){
        for(const auto& token : english?std::vector<std::string>{" to "," at "}:std::vector<std::string>{" a "," al "}) {
            const auto location=text.rfind(token);
            if(location!=std::string::npos) {
                name=text.substr(0,location);text.erase(0,location+token.size());return !name.empty()&&!text.empty();
            }
        }
        return false;
    };
    if(exact({"select master","select the master","select main","select master track"},{"selecciona master","selecciona el master","selecciona la pista master","selecciona canal master"}))
        return Request{Action::selectTrack,"master"};
    if(prefix({"select the track","select track","select channel"},{"selecciona la pista","selecciona pista","selecciona el canal","selecciona canal"})){
        if(text.empty())return {};
        Request r{Action::selectTrack,text};
        if(auto n=pvlseVoice::parseNumberText(text,english)) {
            if(*n<1||*n>65535||*n!=std::floor(*n))return {};
            r.index=int(*n);
        }
        return r;
    }
    Request r{Action::volume};
    if(prefix({"add the plugin","add plugin","load plugin","insert plugin","add effect","add instrument"},
              {"inserta el plugin","inserta plugin","carga el plugin","carga plugin","anade el plugin","anade plugin","anade el efecto","anade efecto","anade el instrumento","anade instrumento"})){
        if(text.empty())return {};
        return Request{Action::addDevice,text};
    }
    if(prefix({"open the plugin","open plugin","open the instrument","open instrument","open"},
              {"abre el plugin","abre plugin","abre el instrumento","abre instrumento","abre"})){
        if(text.empty())return {};
        return Request{Action::openDevice,text};
    }
    if(prefix({"go to bar","go to measure","jump to bar"},{"ve al compas","ir al compas","situa el cursor en el compas"})){
        auto n=pvlseVoice::parseNumberText(text,english);
        if(!n||*n<1||*n>100000||std::floor(*n)!=*n)return {};
        r.action=Action::bar;r.index=int(*n);return r;
    }
    struct Switch {Action action;bool enabled;const char* en;const char* es;};
    static constexpr Switch switches[]{
        {Action::mute,true,"mute","silencia"},{Action::mute,false,"unmute","quita el mute"},
        {Action::solo,true,"solo","activa solo"},{Action::solo,false,"unsolo","quita el solo"},
        {Action::solo,false,"disable solo","desactiva solo"},
        {Action::arm,true,"arm","arma"},{Action::arm,false,"disarm","desarma"}
    };
    for(const auto& sw:switches){
        auto candidate=text;
        if(!stripStart(candidate,{english?sw.en:sw.es}))continue;
        stripStart(candidate,english?Phrases{"the selected track","the track","track"}:Phrases{"la pista seleccionada","la pista","pista"});
        r.action=sw.action;r.enabled=sw.enabled;r.target=candidate;
        if(auto n=pvlseVoice::parseNumberText(candidate,english)){
            if(*n<1||*n>65535||std::floor(*n)!=*n)return {};
            r.index=int(*n);
        }
        return r;
    }
    if(prefix({"set the volume","set volume","volume"},{"pon el volumen","ajusta el volumen","volumen"}))r.action=Action::volume;
    else if(prefix({"set the pan","set pan","pan"},{"ajusta el panorama","pon el panorama","panorama","pan"}))r.action=Action::pan;
    else if(prefix({"set send","send"},{"pon el envio","ajusta el envio","envio"})){
        r.action=Action::send;
        if(!valueAfter(r.target))return {};
    }else if(prefix({"set the parameter","set parameter","parameter"},{"ajusta el parametro","pon el parametro","parametro"})){
        r.action=Action::parameter;
        if(!valueAfter(r.target))return {};
        const auto token=english?std::string(" of "):std::string(" de ");
        auto pos=r.target.rfind(token);
        if(pos!=std::string::npos){r.device=r.target.substr(pos+token.size());r.target.resize(pos);if(r.target.empty()||r.device.empty())return {};}
    }else return {};
    stripStart(text,english?Phrases{"to","at"}:Phrases{"a","al","en"});
    bool left=false;
    if(r.action==Action::pan){
        left=stripStart(text,english?Phrases{"left"}:Phrases{"a la izquierda","izquierda"});
        if(!left)stripStart(text,english?Phrases{"right"}:Phrases{"a la derecha","derecha"});
        left=stripEnd(text,english?Phrases{"left"}:Phrases{"a la izquierda","izquierda"})||left;
        stripEnd(text,english?Phrases{"right"}:Phrases{"a la derecha","derecha"});
        if(oneOf(text,{"center","centre","centro"})){r.value=0;return r;}
    }
    r.percent=stripEnd(text,{"percent","per cent","por ciento","%"});
    if(r.action==Action::volume){
        if(r.percent)return {};
        stripEnd(text,{"db","decibels","decibelios"});
    }else if(r.action==Action::parameter&&!r.percent){
        for(const auto& unit:{"khz","kilohertz","kilohercios","hz","hertz","hercios","db","decibels","decibelios","ms","milliseconds","milisegundos"})
            if(stripEnd(text,{unit})){r.unit=unit;break;}
    }
    auto number=signedNumber(text,english);
    if(!number)return {};
    r.value=left?-std::abs(*number):*number;
    if((r.action==Action::volume&&(r.value < -60||r.value>6))
        || (r.action==Action::pan&&std::abs(r.value)>100)
        || ((r.action==Action::send||(r.action==Action::parameter&&r.percent))&&(r.value<0||r.value>100)))return {};
    return r;
}
}
