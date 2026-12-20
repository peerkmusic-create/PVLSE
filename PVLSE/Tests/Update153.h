newProject(false,false);
project=dir.getChildFile("Prueba153.pvlse");
const auto sr=editSampleRate();
arrangementGrid.snap=true;
leftBeat=8.;pxBeat=arrangementMaxZoom;
const auto sample=selectionBeat(221.6f,true);
check(std::abs(seconds(sample)*sr-std::round(seconds(sample)*sr))<1.e-6,"Alt selecciona a muestra");
check(std::abs(selectionBeat(221.6f,false)-8.)<1.e-8,"Seleccion con rejilla");
auto* lane=tracksList()[0];
auto interval=[](double a,double b){return te::TimeRange(TP(a),TP(b));};
lane->insertMIDIClip("Original",interval(0.,2.),nullptr);
selectTimeRange(beats(TP(2./sr)),beats(TP(.5)),0,0);
erase();
bool head=false,tail=false;
for(auto* c:lane->getClips()){
    auto pos=c->getPosition();
    head|=std::abs(pos.getEnd().inSeconds()-2./sr)<1.e-8;
    tail|=std::abs(pos.getStart().inSeconds()-.5)<1.e-8;
}
check(lane->getClips().size()==2&&head&&tail,"Supr conserva dos muestras y el extremo derecho");
auto* row=tracksList()[1];
auto src=row->insertMIDIClip("Origen",interval(0,1),nullptr);
row->insertMIDIClip("Destino",interval(1,2+0.1/sr),nullptr);
selectTrack(1);selectClip(src.get());focus=arrangement;selectionIsRange=false;
duplicate();
check(row->getClips().size()==2,"Duplicar sustituye el destino sin restos");
selectTimeRange(beats(TP(.25)),beats(TP(.5)),1,1);
duplicate();
int active=0;
for(auto* c:row->getClips()) if(c->getPosition().time.contains(TP(.6)))++active;
check(active==1,"Duplicar tramo no mezcla dos clips");
src=nullptr;
const int rate=48000;
const int n=int(std::round(4.*60.*rate/143.));
AudioBuffer<float> kicks(2,n);kicks.clear();
sampletempo::Analysis info;info.rate=rate;info.frames=n;info.bpm=4.*60.*rate/n;info.beats=4;
for(int beat=0;beat<4;++beat){
    const int pos=int(std::round(beat*60.*rate/143.));
    info.hits.push_back({double(pos)/rate,1.f});
    for(int i=0;i<7200;++i){
        auto v=float(.78*std::cos(i*.013)*std::exp(-i/3000.));
        kicks.setSample(0,pos+i,v);kicks.setSample(1,pos+i,-v);
    }
}
auto file=dir.getChildFile("loop143.wav"),out=dir.getChildFile("loop140.wav");
file.deleteFile();
WavAudioFormat wav;
{
    auto stream=file.createOutputStream();
    std::unique_ptr<AudioFormatWriter> wr(wav.createWriterFor(stream.release(),rate,2,24,{},0));
    if(!wr||!wr->writeFromAudioSampleBuffer(kicks,0,n)){check(false,"WAV de prueba");return 1;}
}
check(sampletempo::render(file,out,info,.25,140.,[]{return false;}),"Render 143 a 140 BPM");
std::unique_ptr<AudioFormatReader> reader(format.createReaderFor(out));
bool timing=reader&&std::abs(double(reader->lengthInSamples)-4.*60*rate/140.)<=1;
check(timing,"Cuatro negras a 140 BPM");
if(timing){
    for(int b=0;b<4;++b){
        AudioBuffer<float> block(2,1440);
        const int in=int(std::round(b*60.*rate/143.));
        double err=1.;
        if(reader->read(&block,0,1440,std::llround(in*info.bpm/140.),true,true)){
            err=0.;
            for(int c=0;c<2;++c)for(int i=0;i<1440;++i)
                err=std::max(err,std::abs(double(kicks.getSample(c,in+i)-block.getSample(c,i))));
        }
        check(err<.00001,"Ataque y fase de los primeros 30 ms del golpe "+String(b+1));
    }
}
