#include "Processor.h"
#include "Editor.h"
#include <cmath>

using namespace juce;
using namespace extract;
ExtractProcessor::ExtractProcessor() :
    AudioProcessor(BusesProperties().withInput("Input",AudioChannelSet::stereo(),true)
                                    .withOutput("Output",AudioChannelSet::stereo(),true)),
    Thread("Peerk MIDI Extract - analysis") { startThread(); }
ExtractProcessor::~ExtractProcessor() {
    signalThreadShouldExit(); ++generation; notify(); waitForThreadToExit(-1); cancelPendingUpdate();
}
bool ExtractProcessor::isBusesLayoutSupported(const BusesLayout& x) const {
    const auto out=x.getMainOutputChannelSet();
    return (out==AudioChannelSet::mono() || out==AudioChannelSet::stereo()) && out==x.getMainInputChannelSet();
}
void ExtractProcessor::processBlock(AudioBuffer<float>&,MidiBuffer&) {
    if(auto* ph=getPlayHead()) if(auto pos=ph->getPosition()) if(auto b=pos->getBpm())
        if(std::isfinite(*b) && *b>=20 && *b<=400) hostTempo.store(*b);
}
double ExtractProcessor::bpm() const {const double h=hostTempo.load();return follow.load() && h>0?h:manual.load();}
String ExtractProcessor::status() const {std::lock_guard<std::mutex> l(guard);return message;}
MidiExtractSession ExtractProcessor::snapshot(uint64_t& v) const {std::lock_guard<std::mutex> l(guard); v=version;return doc;}
void ExtractProcessor::changed() {updateHostDisplay(ChangeDetails().withNonParameterStateChanged(true));}
bool ExtractProcessor::edit(uint64_t expected,const Notes& notes,uint64_t& v) {
    {std::lock_guard<std::mutex> l(guard);
     if(expected!=version || done.load()>=0) return false;
     doc.edited=notes;v=++version;}
    changed();return true;
}
void ExtractProcessor::analyse(File f,Mode m,float s,double sourceStart,double sourceLength) {
    {std::lock_guard<std::mutex> l(guard);
     next=Request{f,m,s,++generation,sourceStart,sourceLength};done=0;message=String::fromUTF8("Analizando  ·  ")+f.getFileName();}
    notify();
}
void ExtractProcessor::run() {
    while(!threadShouldExit()) {
        std::optional<Request> req;
        {std::lock_guard<std::mutex> l(guard);req=std::move(next);next.reset();}
        if(req) {
            try {processFile(*req);} catch(...) {
                std::lock_guard<std::mutex> l(guard);
                if(req->id==generation) {done=-1;message=String::fromUTF8("No se pudo completar el análisis.");}
            }
        } else wait(-1);
    }
}
namespace {
std::vector<float> decode(AudioFormatReader& rd,const std::function<bool(float)>& progress) {
    const double ratio=rd.sampleRate/rate;
    const int count=int(std::ceil(rd.lengthInSamples/ratio));
    const double cutoff=std::min(1.,1./ratio)*.96;
    const int radius=std::min(200,int(std::ceil(12/cutoff)));
    constexpr int phases=128, block=2048;
    const int taps=2*radius;
    std::vector<float> table(phases*taps);
    for(int p=0;p<phases;++p) {
        double sum=0;
        for(int k=0;k<taps;++k) {
            double pos=k-radius+1-double(p)/phases;
            double v=std::abs(pos)<1e-10?cutoff:std::sin(MathConstants<double>::pi*pos*cutoff)/(MathConstants<double>::pi*pos);
            v*=.5+.5*std::cos(MathConstants<double>::pi*pos/radius);
            table[p*taps+k]=float(v);sum+=v;
        }
        for(int k=0;k<taps;++k) table[p*taps+k]/=float(sum);
    }
    const int chans=int(rd.numChannels);
    AudioBuffer<float> tmp(chans,int(std::ceil(block*ratio))+2*radius+3);
    std::vector<float> mixed(tmp.getNumSamples()),out(count);
    for(int base=0;base<count;base+=block) {
        if(!progress(float(base)/count)) return {};
        const int n=std::min(block,count-base);
        const int64 left=int64(std::floor(base*ratio))-radius+1;
        const int need=int(std::floor((base+n-1)*ratio))-int(left)+radius+1;
        const int pad=int(std::max<int64>(0,-left));
        tmp.clear();
        const int available=int(std::min<int64>(need-pad,rd.lengthInSamples-std::max<int64>(0,left)));
        if(available>0 && !rd.read(&tmp,pad,available,std::max<int64>(0,left),true,true))
            throw std::runtime_error("audio read");
        const auto* a=tmp.getReadPointer(0);
        const auto* b=tmp.getReadPointer(chans>1?1:0);
        double cross=0,ea=0,eb=0;
        for(int i=0;i<need;++i) {cross+=a[i]*b[i];ea+=a[i]*a[i];eb+=b[i]*b[i];}
        // Protect anti-phase stereo files from complete cancellation during mono analysis.
        const float sign=cross<-.75*std::sqrt(ea*eb)?-1.f:1.f;
        for(int i=0;i<need;++i) mixed[i]=.5f*(a[i]+sign*b[i]);
        for(int j=0;j<n;++j) {
            const double src=(base+j)*ratio;
            int ix=int(std::floor(src));
            int phase=int((src-ix)*phases);
            const auto* weights=table.data()+std::min(phases-1,phase)*taps;
            const auto* data=mixed.data()+(int64(ix)-radius+1-left);
            float value=0; for(int k=0;k<taps;++k) value+=data[k]*weights[k];
            out[base+j]=std::isfinite(value)?value:0.f;
        }
    }
    return out;
}
}
void ExtractProcessor::processFile(const Request& req) {
    auto err=[&](const String& s){std::lock_guard<std::mutex> l(guard);
        if(req.id==generation){done=-1;message=s;}};
    AudioFormatManager fm;fm.registerBasicFormats();
    std::unique_ptr<AudioFormatReader> rd(fm.createReaderFor(req.file));
    if(!rd){err(String::fromUTF8("No se puede leer el archivo. Abre un WAV, AIFF, FLAC o MP3 válido."));return;}
    if(rd->sampleRate<1000 || rd->sampleRate>384000 || rd->lengthInSamples<=0 || rd->numChannels<1 || rd->numChannels>2) {
        err(String::fromUTF8("Se necesita un archivo de audio mono o estéreo válido."));return;
    }
    MidiExtractSession result;
    result.sourceStart=req.start;result.sourceLength=req.length;
    if(req.start>0.0 || req.length>0.0){
        const auto first=juce::jlimit<juce::int64>(0,rd->lengthInSamples,juce::int64(std::llround(req.start*rd->sampleRate)));
        auto count=rd->lengthInSamples-first;
        if(req.length>0.0)count=std::min(count,juce::int64(std::llround(req.length*rd->sampleRate)));
        if(count<=0){err("El tramo de la capa está vacío.");return;}
        rd=std::make_unique<juce::AudioSubsectionReader>(rd.release(),first,count,true);
    }
    result.path=req.file.getFullPathName();result.seconds=rd->lengthInSamples/rd->sampleRate;
    if(result.seconds>600.00001){err(String::fromUTF8("El archivo supera el límite de diez minutos."));return;}
    result.mode=req.mode; result.sensitivity=req.sensitivity;
    auto advance=[&](float v){std::lock_guard<std::mutex> l(guard);
        if(req.id!=generation || threadShouldExit()) return false;
        done.store(v);return true;};
    auto audio=decode(*rd,[&](float v){return advance(v*.12f);});
    if(audio.empty() || !advance(.12f)) return;
    result.peaks.assign(1100,0);
    float maxAmp=0;
    for(size_t i=0;i<audio.size();++i) {
        const float a=std::abs(audio[i]);maxAmp=std::max(maxAmp,a);
        auto& pk=result.peaks[i*result.peaks.size()/audio.size()];pk=std::max(pk,a);
    }
    if(maxAmp>1e-7f) {
        for(auto& p:result.peaks)p/=maxAmp;
        for(auto& a:audio)a*=.9f/maxAmp;
    }
    result.raw=transcribe(audio,req.mode,req.sensitivity,[&](float v){return advance(.12f+.87f*v);});
    for(auto& n:result.raw)n.end=std::min(n.end,result.seconds);
    result.raw.erase(std::remove_if(result.raw.begin(),result.raw.end(),[](auto n){return n.start>=n.end;}),result.raw.end());
    result.edited=result.raw;
    {std::lock_guard<std::mutex> l(guard);if(req.id!=generation)return;
     message=result.raw.empty()?String::fromUTF8("Sin notas detectadas. Prueba otro modo o ajusta la sensibilidad."):String();
     doc=std::move(result);++version;done=-1;}
    triggerAsyncUpdate();
}
void ExtractProcessor::getStateInformation(MemoryBlock& blob) {
    std::lock_guard<std::mutex> l(guard);
    MemoryOutputStream out(blob,false);
    out.writeInt(0x504d5831);out.writeBool(follow);out.writeDouble(manual);out.writeInt(grid);
    out.writeString(doc.path);out.writeDouble(doc.seconds);out.writeInt(int(doc.mode));out.writeFloat(doc.sensitivity);
    out.writeInt(int(doc.peaks.size()));for(auto v:doc.peaks)out.writeFloat(v);
    for(auto* notes:{&doc.raw,&doc.edited}) {
        out.writeInt(int(notes->size()));
        for(auto n:*notes){out.writeDouble(n.start);out.writeDouble(n.end);out.writeByte(char(n.key));out.writeByte(char(n.velocity));}
    }
    out.writeDouble(doc.sourceStart);out.writeDouble(doc.sourceLength);
}
void ExtractProcessor::setStateInformation(const void* bytes,int size) {
    if(bytes==nullptr || size<35 || size>10000000) return;
    MemoryInputStream in(bytes,size,false);if(in.readInt()!=0x504d5831)return;
    const bool follows=in.readBool();const double bpmValue=in.readDouble();int g=in.readInt();
    MidiExtractSession d;
    d.path=in.readString();d.seconds=in.readDouble();int mode=in.readInt();d.sensitivity=in.readFloat();
    if(!std::isfinite(bpmValue)||bpmValue<20||bpmValue>400 || !std::isfinite(d.seconds)|| d.seconds<0||d.seconds>600.001 ||
       mode<1||mode>3||!std::isfinite(d.sensitivity)||d.sensitivity<0||d.sensitivity>1 || (g!=8&&g!=16&&g!=32&&g!=0))return;
    d.mode=Mode(mode);
    auto count=in.readInt();if(count<0||count>4096||in.getNumBytesRemaining()<count*4+8)return;
    for(int i=0;i<count;++i){auto v=in.readFloat();if(!std::isfinite(v))return;d.peaks.push_back(std::clamp(v,0.f,1.f));}
    for(auto* seq:{&d.raw,&d.edited}) {
        if(in.getNumBytesRemaining()<4)return;
        count=in.readInt();if(count<0||count>200000||in.getNumBytesRemaining()<int64(count)*18)return;
        seq->reserve(size_t(count));
        for(int i=0;i<count;++i){
            Note n{in.readDouble(),in.readDouble(),int(uint8_t(in.readByte())),int(uint8_t(in.readByte()))};
            if(!std::isfinite(n.start)||!std::isfinite(n.end)||n.start<0||n.end<=n.start||n.end>d.seconds+.002||n.key>127||n.velocity<1||n.velocity>127)return;
            seq->push_back(n);
        }
    }
    if(in.getNumBytesRemaining()>=16){d.sourceStart=in.readDouble();d.sourceLength=in.readDouble();if(!std::isfinite(d.sourceStart)||!std::isfinite(d.sourceLength)||d.sourceStart<0||d.sourceLength<0)return;}
    std::lock_guard<std::mutex> l(guard);++generation;next.reset();done=-1;doc=std::move(d);
    follow=follows;manual=bpmValue;grid=g;message.clear();++version;
}
AudioProcessorEditor* ExtractProcessor::createEditor(){return new ExtractEditor(*this);}
std::unique_ptr<AudioProcessor> makeMidiExtract(){return std::make_unique<ExtractProcessor>();}
