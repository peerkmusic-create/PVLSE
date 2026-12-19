#include "../Source/VoiceCommands.h"
#include <iostream>

int main() {
    using namespace pvlseVoice;
    const auto es=Language::spanish,en=Language::english;
    int count=0,errors=0;
    auto expect=[&](Language locale,const std::string& phrase,std::vector<Command> expected) {
        const auto actual=parse(phrase,locale);
        bool match=actual.size()==expected.size();
        for(size_t i=0;match&&i<actual.size();++i)
            match=actual[i].action==expected[i].action && std::abs(actual[i].value-expected[i].value)<1.e-6;
        ++count;
        if(!match){++errors;std::cerr<<"FAIL "<<phrase<<":";
            for(const auto& item:actual)std::cerr<<' '<<static_cast<int>(item.action)<<'='<<item.value;
            std::cerr<<'\n';}
    };
    expect(es,"pon el proyecto a ciento cuarenta BPM",{{Action::tempo,140}});
    expect(en,"set the project tempo to one hundred and forty BPM",{{Action::tempo,140}});
    expect(es,"pon el tempo a ciento veintiséis coma cinco",{{Action::tempo,126.5}});
    expect(en,"please set the tempo to one hundred and thirty-two point five",{{Action::tempo,132.5}});
    expect(en,"150 BPM",{{Action::tempo,150}});
    expect(es,"ajusta el tempo a 140,25",{{Action::tempo,140.25}});
    expect(es,"mete lo que tengo seleccionado en la librería",{{Action::insertSelected}});
    expect(en,"insert the selected sample from the browser",{{Action::insertSelected}});
    expect(es,"añádele un bajo en do sostenido dos",{{Action::bass,49}});
    expect(es,"añade una línea de bajo en re bemol",{{Action::bass,37}});
    expect(en,"add a bass in F#1",{{Action::bass,42}});
    expect(en,"add a bass in B flat minus one",{{Action::bass,22}});
    expect(es,"pon un bajo en la nota la uno",{{Action::bass,45}});
    expect(en,"add a bass on C3",{{Action::bass,60}});
    expect(es,"hazle un recorte en los agudos en cinco mil hercios",{{Action::lowPass,5000}});
    expect(es,"recorta los graves a treinta y dos hercios",{{Action::highPass,32}});
    expect(en,"cut the highs at two thousand four hundred and forty hertz",{{Action::lowPass,2440}});
    expect(en,"add a high-pass filter at 60Hz",{{Action::highPass,60}});
    expect(es,"pon un filtro de paso bajo a 1.200 Hz",{{Action::lowPass,1200}});
    expect(en,"low pass at 1,200 Hz",{{Action::lowPass,1200}});
    expect(es,"corta los agudos a dos coma cinco kilohercios",{{Action::lowPass,2500}});
    expect(en,"cut the highs at 2.5 kHz",{{Action::lowPass,2500}});
    expect(es,"Pon el proyecto a ciento cuarenta BPM, añade un bajo en do y hazle un recorte en los agudos a ocho mil hercios.",{{Action::tempo,140},{Action::bass,36},{Action::lowPass,8000}});
    expect(en,"set the tempo to one hundred and forty and add a bass on F sharp one and then cut the highs at four kHz",{{Action::tempo,140},{Action::bass,42},{Action::lowPass,4000}});
    expect(es,"reproduce y después para",{{Action::play},{Action::stop}});
    expect(en,"record and stop recording then undo",{{Action::record},{Action::stop},{Action::undo}});
    expect(es,"pon el tempo a 19 BPM",{});
    expect(en,"set the tempo to three hundred and one",{});
    expect(es,"recorta los agudos a 20001 Hz",{});
    expect(es,"hazme un bocadillo",{});
    expect(en,"do not record",{});
    expect(es,"no grabes",{});
    expect(en,"add a bass on F sharp eleven",{});
    expect(es,"reproduce y hazme un bocadillo",{});
    expect(es,"pon el proyecto a 140 BPM y",{});
    expect(es,"set the project tempo to one hundred BPM",{});
    expect(en,"play and cut the highs at minus thirty hertz",{});
    expect(en,"set the tempo to 10,04 BPM",{});
    expect(en,"set tempo to 100.4.3",{});
    expect(es,"pon el tempo a cien y cincuenta",{});
    expect(en,"and stop",{});
    expect(en,"change tempo to a million bpm",{});
    expect(es,"pon en do",{});
    expect(en,"",{});
    expect(es,"selecciona pista bajo y añade un bajo en re dos",{{Action::target},{Action::bass,50}});
    expect(en,"open plugin T-RackS and set the tempo to 136 bpm",{{Action::target},{Action::tempo,136}});
    expect(es,"pon el volumen a menos seis decibelios y reproduce",{{Action::target},{Action::play}});
    expect(en,"set pan to 25% left then set send A to 50%",{{Action::target},{Action::target}});
    expect(es,"ajusta el parámetro cutoff de Omnisphere a 2 kHz y para",{{Action::target},{Action::stop}});
    expect(es,"pon el proyecto a 130 BPM luego pon el volumen a menos ochenta decibelios",{});
    expect(en,"please play and cut the highs at -30 Hz",{});
    expect(es,"abre plugin Omnisphere, hazme un café",{});
    auto mixed=parse("select track bass and set volume to -6 dB",en);
    ++count;
    if(mixed.size()!=2 || mixed[0].text!="select track bass" || mixed[1].text!="set volume to - 6 db"){
        ++errors;std::cerr<<"FAIL clause boundaries and numeric signs\n";
    }
    for(const auto& item:catalog::entries)for(bool english:{false,true}){
        const std::string phrase=english?item.en:item.es;
        expect(english?en:es,phrase,{{Action::catalog,static_cast<double>(catalog::lookup(phrase,english))}});
    }
    const auto index=catalog::lookup("duplicate track",true);
    expect(en,"open plugin Omnisphere and duplicate track and set the tempo to 140 BPM",
        {{Action::target},{Action::catalog,static_cast<double>(index)},{Action::tempo,140}});
    std::cout<<count<<" parser checks, "<<errors<<" failures\n";
    return errors?1:0;
}
