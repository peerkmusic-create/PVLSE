#pragma once
namespace audioExport {
inline String musicalTime(int bars,double beats,bool position) {
    const double ticks=std::round(beats*4.e8)/1.e8;
    const int whole=int(std::floor(ticks));const double fraction=ticks-whole;
    const int origin=position?1:0;
    auto result=String(bars+origin)+"."+String(whole/4+origin)+"."+String(whole%4+origin);
    if(fraction>.00000001)result+="+"+String(fraction,8).trimCharactersAtEnd("0");
    return result;
}
inline bool readMusicalTime(const String& text,bool position,int& bars,double& beats) {
    const auto parts=StringArray::fromTokens(text.trim().upToFirstOccurrenceOf("+",false,false),".","");
    if(parts.size()!=3)return false;
    const int origin=position?1:0;
    for(auto& part:parts)if(part.isEmpty()||part.length()>7||!part.containsOnly("0123456789")||part.getIntValue()<origin)return false;
    const int tick=parts[2].getIntValue()-origin;if(tick>3)return false;
    double fraction=0;
    if(text.contains("+")){
        auto f=text.fromFirstOccurrenceOf("+",false,false).replaceCharacter(',','.');
        if(f.isEmpty()||!f.containsOnly("0123456789.")||f.indexOfChar('.')!=f.lastIndexOfChar('.')||f.getDoubleValue()>=1)return false;
        fraction=f.getDoubleValue();
    }
    bars=parts[0].getIntValue()-origin;beats=parts[1].getIntValue()-origin+(tick+fraction)/4.;
    return true;
}
class Panel final:public Component {
public:
    Settings options;
    ComboBox source,range,rate,format,depth,dither;
    TextEditor start,length;
    ToggleButton wet{String::fromUTF8("Incluir efectos de retorno y máster")},loop{"Renderizar como loop"},
        mono{"Convertir a mono"},normalise{"Normalizar a 0 dBFS"},realtime{"Renderizar en tiempo real"},
        pcm{"Codificar PCM"},mp3{"Codificar MP3 a 320 kb/s"};
    TextButton accept{String::fromUTF8("Exportar…")},cancel{"Cancelar"};
    Label error;
    std::array<Label,8> labels;
    struct Region { String name;double start,length; };
    std::vector<Region> regions;
    double from=0,count=0;
    te::TempoSequence& tempo;
    double beatAtBarOffset(double a,int bars)const{
        if(bars==0)return a;
        auto stamp=tempo.toBarsAndBeats(tempo.toTime(BP(a)));stamp.bars+=bars;
        return tempo.toBeats(stamp).inBeats();
    }
    void showRegion(const Region& region){
        const auto first=tempo.toBarsAndBeats(tempo.toTime(BP(region.start)));
        const auto last=tempo.toBarsAndBeats(tempo.toTime(BP(region.start+region.length)));
        int bars=std::max(0,last.bars-first.bars);
        if(bars>0&&beatAtBarOffset(region.start,bars)>region.start+region.length+1e-8)--bars;
        start.setText(musicalTime(first.bars,first.beats.inBeats(),true),false);
        length.setText(musicalTime(bars,std::max(0.,region.start+region.length-beatAtBarOffset(region.start,bars)),false),false);
    }
    Panel(const Array<te::AudioTrack*>& tracks,bool hasSelection,std::vector<Region> r,int defaultRange,const File& prefs,te::TempoSequence& sequence)
        :regions(std::move(r)),tempo(sequence) {
        const StringArray names{"Pista renderizada","Intervalo",String::fromUTF8("Inicio · compás.tiempo.16ª"),String::fromUTF8("Longitud · compás.tiempo.16ª"),"Frecuencia de muestreo","Formato PCM","Profundidad","Dither"};
        for(int i=0;i<8;++i){auto& l=labels[size_t(i)];l.setText(names[i],dontSendNotification);addAndMakeVisible(l);}
        for(Component* c:std::initializer_list<Component*>{&source,&range,&rate,&format,&depth,&dither,&start,&length,&wet,&loop,&mono,&normalise,&realtime,&pcm,&mp3,&accept,&cancel,&error})addAndMakeVisible(*c);
        source.addItem(String::fromUTF8("Máster"),1);source.addItem("Todas las pistas individuales",2);
        source.addItem("Solo pistas seleccionadas",3);source.setItemEnabled(3,hasSelection);
        for(int i=0;i<tracks.size();++i)if(eligible(*tracks[i]))source.addItem(String(i+1)+"   "+tracks[i]->getName(),10+i);
        source.setSelectedId(1,dontSendNotification);
        for(size_t i=0;i<regions.size();++i)range.addItem(regions[i].name,int(i)+1);
        range.addItem("Personalizado",99);
        for(int n:{32000,44100,48000,88200,96000,176400,192000})rate.addItem(String(n)+" Hz",n);
        format.addItem("WAV",1);format.addItem("AIFF",2);format.addItem("FLAC",3);
        for(int n:{16,24,32})depth.addItem(String(n)+" bits",n);
        dither.addItem("Sin dither",1);dither.addItem("Rectangular",2);dither.addItem("Triangular",3);
        auto x=parseXML(prefs);
        auto value=[&](const String& key,int def){return x?x->getIntAttribute(key,def):def;};
        rate.setSelectedId(value("rate",48000),dontSendNotification);if(!rate.getSelectedId())rate.setSelectedId(48000);
        format.setSelectedId(jlimit(1,3,value("format",1)),dontSendNotification);
        depth.setSelectedId(value("bits",24),dontSendNotification);if(!depth.getSelectedId())depth.setSelectedId(24);
        dither.setSelectedId(jlimit(1,3,value("dither",3)),dontSendNotification);
        pcm.setToggleState(value("pcm",1),dontSendNotification);
        mp3.setToggleState(encoder().existsAsFile()&&value("mp3",0),dontSendNotification);
        mp3.setEnabled(encoder().existsAsFile());
        if(!mp3.getToggleState()&&!pcm.getToggleState())pcm.setToggleState(true,dontSendNotification);
        wet.setToggleState(value("wet",0),dontSendNotification);loop.setToggleState(value("loop",0),dontSendNotification);
        mono.setToggleState(value("mono",0),dontSendNotification);normalise.setToggleState(value("normalise",0),dontSendNotification);
        realtime.setToggleState(value("realtime",0),dontSendNotification);
        auto sync=[this]{
            bool write=pcm.getToggleState();
            format.setEnabled(write);depth.setEnabled(write);
            depth.changeItemText(32,format.getSelectedId()==1?"32 bits flotantes":"32 bits");
            depth.setItemEnabled(32,format.getSelectedId()!=3);
            if(format.getSelectedId()==3&&depth.getSelectedId()==32)depth.setSelectedId(24,dontSendNotification);
            dither.setEnabled(write&&depth.getSelectedId()<32);wet.setEnabled(source.getSelectedId()!=1);
            accept.setEnabled(write||mp3.getToggleState());
        };
        format.onChange=depth.onChange=source.onChange=sync;pcm.onClick=mp3.onClick=sync;sync();
        range.onChange=[this]{
            int i=range.getSelectedId()-1;if(!isPositiveAndBelow(i,int(regions.size())))return;
            showRegion(regions[size_t(i)]);
        };
        range.setSelectedId(defaultRange,sendNotificationSync);
        for(auto* e:{&start,&length}){
            e->setInputRestrictions(32,"0123456789.,+");
            e->onTextChange=[this]{range.setSelectedId(99,dontSendNotification);};
        }
        accept.onClick=[this]{
            int bar=0,bars=0;double beat=0,extra=0;
            if(!readMusicalTime(start.getText(),true,bar,beat)||!readMusicalTime(length.getText(),false,bars,extra)){
                error.setText(String::fromUTF8("Usa compás.tiempo.semicorchea. Por ejemplo, 1.1.1 y 4.0.0."),dontSendNotification);return;
            }
            from=tempo.toBeats(te::tempo::BarsAndBeats{bar,BD(beat),0}).inBeats();
            count=beatAtBarOffset(from,bars)+extra-from;
            if(count<=0||!std::isfinite(from+count)){error.setText("La longitud debe ser mayor que cero.",dontSendNotification);return;}
            options={PCM(format.getSelectedId()),Dither(dither.getSelectedId()),rate.getSelectedId(),depth.getSelectedId(),
                pcm.getToggleState(),mp3.getToggleState(),mono.getToggleState(),normalise.getToggleState(),loop.getToggleState(),wet.getToggleState(),realtime.getToggleState()};
            if(auto* window=findParentComponentOfClass<DialogWindow>())window->exitModalState(1);
        };
        cancel.onClick=[this]{if(auto* w=findParentComponentOfClass<DialogWindow>())w->exitModalState(0);};
        setSize(550,500);
    }
    void savePrefs(const File& file)const {
        XmlElement x("EXPORT");x.setAttribute("rate",options.rate);x.setAttribute("bits",options.bits);
        x.setAttribute("format",int(options.format));x.setAttribute("dither",int(options.dither));
        x.setAttribute("pcm",options.pcm);x.setAttribute("mp3",options.mp3);x.setAttribute("mono",options.mono);
        x.setAttribute("normalise",options.normalise);x.setAttribute("loop",options.loop);x.setAttribute("wet",options.wet);
        x.setAttribute("realtime",options.realtime);
        file.getParentDirectory().createDirectory();file.replaceWithText(x.toString());
    }
    void paint(Graphics& g)override{g.fillAll(palette::bg);}
    void resized()override{
        auto box=getLocalBounds().reduced(16,10);
        auto row=[&](int i,Component& c){auto line=box.removeFromTop(32);labels[size_t(i)].setBounds(line.removeFromLeft(209));c.setBounds(line.reduced(0,2));};
        row(0,source);row(1,range);row(2,start);row(3,length);
        wet.setBounds(box.removeFromTop(28));auto line=box.removeFromTop(28);loop.setBounds(line.removeFromLeft(259));mono.setBounds(line);
        line=box.removeFromTop(28);normalise.setBounds(line.removeFromLeft(259));realtime.setBounds(line);
        row(4,rate);pcm.setBounds(box.removeFromTop(28));row(5,format);row(6,depth);row(7,dither);mp3.setBounds(box.removeFromTop(32));
        line=box.removeFromBottom(33);accept.setBounds(line.removeFromRight(130));line.removeFromRight(8);cancel.setBounds(line.removeFromRight(108));error.setBounds(box);
    }
};
}
