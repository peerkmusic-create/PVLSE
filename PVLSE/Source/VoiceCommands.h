#pragma once
#include "VoiceNumbers.h"
#include "VoiceTargets.h"
#include "VoiceCatalog.h"

namespace pvlseVoice {
enum class Action { tempo, insertSelected, bass, lowPass, highPass, play, stop, record, undo, catalog, target };
struct Command { Action action; double value = 0; std::string text{}; };
namespace words {
inline Text polite(Text input,Language lang) {
    if(lang==Language::spanish) {
        stripStart(input,{"por favor","oye pvlse","pvlse"});
        stripEnd(input,{"por favor"});
    } else {
        stripStart(input,{"could you please","can you please","would you please","please","could you","can you","pvlse"});
        stripEnd(input,{"please"});
    }
    return input;
}

inline std::optional<int> pitch(Tokens t,Language lang) {
    if(t.empty())return {};
    const std::map<Text,int> names{{"do",0},{"re",2},{"mi",4},{"fa",5},{"sol",7},{"la",9},{"si",11},{"c",0},{"d",2},{"e",4},{"f",5},{"g",7},{"a",9},{"b",11}};
    Text note=t.front();
    int accidental=0;
    if(note.size()>1&&(note.back()=='#'||note.back()=='b')){accidental=note.back()=='#'?1:-1;note.pop_back();}
    auto it=names.find(note);if(it==names.end())return {};
    size_t i=1;
    if(i<t.size() && oneOf(t[i],{"sharp","flat","sostenido","bemol"})) {
        if(accidental!=0)return {};
        accidental=oneOf(t[i],{"sharp","sostenido"})?1:-1;++i;
    }
    int octave=1;
    if(i<t.size()){
        if(t[i]=="octave"||t[i]=="octava")++i;
        const bool negative=i<t.size()&&oneOf(t[i],{"minus","menos","-"});
        if(negative)++i;
        if(i+1!=t.size())return {};
        octave=small(t[i],lang);if(octave<0)return {};
        if(negative)octave=-octave;
    }
    const int midi=(octave+2)*12+it->second+accidental;
    return midi<0||midi>127?std::optional<int>{}:midi;
}
inline bool bassTarget(Text prefix,bool es) {
    if(es) {
        if(!stripStart(prefix,{"anadele","anade","agregale","agrega","creame","crea","ponme","pon","mete"}))return false;
        if(!stripStart(prefix,{"una linea de bajo","un bajo","una pista de bajo","bajo"}))return false;
        return oneOf(prefix,{"","en","en la nota","en nota","en el tono","en tono"});
    }
    if(!stripStart(prefix,{"add","create","insert","put","make"}))return false;
    if(!stripStart(prefix,{"a bass line","a bassline","a bass track","a bass","bass line","bassline","bass"}))return false;
    return oneOf(prefix,{"","in","on","at","in the key of","on the note","playing","in the note"});
}
inline bool insertTarget(Text s,bool es) {
    if(es) {
        if(!stripStart(s,{"anade","inserta","mete","carga","ponme","pon","coloca","importa","agrega"}))return false;
        stripEnd(s,{"en una pista nueva","en el proyecto","al proyecto","a una pista nueva"});
        stripEnd(s,{"en el explorador","de la biblioteca","en la biblioteca","de la libreria","en la libreria","del navegador","en el navegador"});
        return oneOf(s,{"la seleccion","que tengo seleccionado","el que tengo seleccionado","lo que he seleccionado","el seleccionado","lo seleccionado","lo que tengo seleccionado","eso que tengo seleccionado","lo que esta seleccionado","el elemento seleccionado","el sample seleccionado","la muestra seleccionada","el archivo seleccionado","el plugin seleccionado","la seleccion de la libreria"});
    }
    if(!stripStart(s,{"insert","add","load","import","place","put"}))return false;
    stripEnd(s,{"on a new track","into the project","in the project"});
    stripEnd(s,{"from the library","in the library","from the browser","in the browser"});
    return oneOf(s,{"the selection","the selected item","the selected library item","the selected sample","the selected file","the selected plugin","what i selected","what i have selected","what is selected","the selected sound"});
}
inline bool tempoTarget(Text s,bool es) {
    if(es){
        stripStart(s,{"ponme","pon","ponlo","ponmelo","cambia","ajusta","establece","fija","sube","baja"});
        stripEnd(s,{"hasta","a","en"});
        return oneOf(s,{"","a","en","tempo","el tempo","el proyecto","el tempo del proyecto","la velocidad del proyecto","bpm"});
    }
    stripStart(s,{"set","change","adjust","make","put"});
    stripEnd(s,{"to","at"});
    return oneOf(s,{"","to","the tempo","tempo","the project tempo","the project","project tempo","bpm"});
}
inline std::optional<Action> filterTarget(Text s,bool es) {
    if(es) {
        stripStart(s,{"hazle","haz","cortale","recortale","aplicale","aplica","anadele","anade","mete","ponle","pon","ajusta","corta","recorta","filtra"});
        stripEnd(s,{"por encima de","por debajo de","a partir de","hasta","en","a"});
        stripStart(s,{"un recorte de","un recorte en","un recorte","un filtro","el filtro","filtro","el corte de","un corte en","un corte de","corte en","corte de"});
        if(oneOf(s,{"los agudos","agudos","de agudos","de paso bajo","paso bajo","pasabajos","pasa bajos"}))return Action::lowPass;
        if(oneOf(s,{"los graves","graves","de graves","de paso alto","paso alto","pasaaltos","pasa altos"}))return Action::highPass;
    } else {
        stripStart(s,{"apply","add","set","make","put","cut","roll off","filter"});
        stripEnd(s,{"above","below","at","to","from"});
        stripStart(s,{"a","the"});
        if(oneOf(s,{"low pass filter","low pass","lowpass filter","lowpass","high cut filter","high cut","highs","high frequencies","top end","treble"}))return Action::lowPass;
        if(oneOf(s,{"high pass filter","high pass","highpass filter","highpass","low cut filter","low cut","lows","low frequencies","low end","bass frequencies"}))return Action::highPass;
    }
    return {};
}
inline std::optional<Command> single(const Tokens& tokens,size_t first,size_t end,Language lang) {
    const bool es=lang==Language::spanish;
    Text s=polite(join(tokens,first,end),lang);
    if(es) {
        if(oneOf(s,{"reproduce","reproducir","dale al play","inicia la reproduccion"}))return Command{Action::play};
        if(oneOf(s,{"para","deten","detente","para la reproduccion","deten la reproduccion"}))return Command{Action::stop};
        if(oneOf(s,{"graba","grabar","empieza a grabar","inicia la grabacion"}))return Command{Action::record};
        if(oneOf(s,{"deshaz","deshacer","deshazlo","deshaz lo ultimo"}))return Command{Action::undo};
    } else {
        if(oneOf(s,{"play","start playback","play the project"}))return Command{Action::play};
        if(oneOf(s,{"stop","stop playback","stop recording"}))return Command{Action::stop};
        if(oneOf(s,{"record","start recording"}))return Command{Action::record};
        if(oneOf(s,{"undo","undo that","undo the last change"}))return Command{Action::undo};
    }
    if(insertTarget(s,es))return Command{Action::insertSelected};
    Tokens t=tokenize(s);
    size_t b=t.size();
    if(b==0)return {};
    for(size_t a=1;a<b;++a) {
        if(bassTarget(join(t,0,a),es)) {
            if(auto n=pitch(Tokens(t.begin()+a,t.end()),lang))return Command{Action::bass,double(*n)};
        }
    }
    const bool bpm=stripEnd(s,{"beats per minute","pulsaciones por minuto","pulsos por minuto","bpm","bpms"});
    bool khz=false,hz=false;
    if(!bpm) {
        khz=stripEnd(s,{"kilohertz","kilohertzios","kilohercios","kiloherzios","kilohertzios","khz","k"});
        if(!khz)hz=stripEnd(s,{"hertz","hercios","hertzios","hz"});
    }
    t=tokenize(s); b=t.size();
    for(size_t a=0;a<b;++a) {
        const auto v=number(t,a,b,lang);
        if(!v)continue;
        const auto prefix=join(t,0,a);
        if(!khz&&!hz && (bpm || !prefix.empty()) && tempoTarget(prefix,es) &&
           (bpm || prefix.find("tempo")!=Text::npos || prefix.find("proyecto")!=Text::npos || prefix.find("project")!=Text::npos || prefix.find("bpm")!=Text::npos)) {
            if(*v>=20 && *v<=300)return Command{Action::tempo,*v};
        }
        if(!bpm) if(auto action=filterTarget(prefix,es)) {
            const double frequency=*v*(khz?1000.:1.);
            if(frequency>=20&&frequency<=20000)return Command{*action,frequency};
        }
    }
    const int id=catalog::lookup(s,!es);
    if(id>=0)return Command{Action::catalog,static_cast<double>(id)};
    return {};
}
} // namespace words

// A phrase is accepted only if every clause parses. Prefer the longest clause
// so "one hundred and forty" and "treinta y dos" stay together.
inline std::vector<Command> parse(const std::string& transcript,Language lang) {
    if(transcript.size()>1500)return {};
    const auto t=words::tokenize(transcript);
    if(t.empty()||t.size()>96)return {};
    const auto boundary=[&](const std::string& w){
        return w=="|"||(lang==Language::spanish?words::oneOf(w,{"y","luego","despues"}):words::oneOf(w,{"and","then"}));
    };
    std::vector<std::optional<std::vector<Command>>> tails(t.size()+1);
    tails.back()=std::vector<Command>{};
    for(size_t a=t.size();a-->0;){
        if(boundary(t[a])||(a>0&&!boundary(t[a-1])))continue;
        std::optional<std::vector<Command>> compoundTarget;
        for(size_t b=t.size();b>a;--b){
            if(b<t.size()&&!boundary(t[b]))continue;
            size_t next=b;
            while(next<t.size()&&boundary(t[next]))++next;
            if((next==t.size()&&b<t.size())||!tails[next])continue;
            auto cmd=words::single(t,a,b,lang);
            bool namedTarget=false;
            if(!cmd){
                const auto phrase=words::polite(words::join(t,a,b),lang);
                const bool explicitBreak=std::any_of(t.begin()+a,t.begin()+b,[](const auto& word){
                    return words::oneOf(word,{"|","luego","despues","then"});
                });
                if(!explicitBreak&&voiceTargets::parse(phrase,lang==Language::english)){
                    namedTarget=true;
                    cmd=Command{Action::target,0,phrase};
                }
            }
            if(cmd) {
                std::vector<Command> result{*cmd};
                result.insert(result.end(),tails[next]->begin(),tails[next]->end());
                bool containsConjunction=std::any_of(t.begin()+a,t.begin()+b,boundary);
                if(namedTarget&&containsConjunction) {
                    if(!compoundTarget)compoundTarget=std::move(result);
                    continue;
                }
                tails[a]=std::move(result);break;
            }
        }
        if(!tails[a])tails[a]=std::move(compoundTarget);
    }
    return tails[0].value_or(std::vector<Command>{});
}
}
