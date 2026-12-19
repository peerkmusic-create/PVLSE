#include "SerumImport.h"
#include "LibraryDiscovery.h"
#include "HybridIO.h"
#include "../zstd/zstd.h"
#include <cstring>
#include <limits>
using namespace juce;
namespace wave {
namespace {
struct Reader {
    const unsigned char* data;size_t size,pos=0;int items=0;
    Reader(const void* d,size_t n):data((const unsigned char*)d),size(n){}
    void need(size_t n){if(n>size-pos)throw std::runtime_error("Archivo truncado");}
    uint64_t uintBE(int n){need(n);uint64_t r=0;while(n--)r=(r<<8)|data[pos++];return r;}
    uint64_t count(int a){if(a<24)return a;if(a<=27)return uintBE(1<<(a-24));throw std::runtime_error("CBOR: longitud no admitida");}
    int64_t ubInt(int type){if(type=='i')return (int8_t)uintBE(1);if(type=='U')return uintBE(1);if(type=='I')return (int16_t)uintBE(2);if(type=='l')return (int32_t)uintBE(4);if(type=='L')return (int64_t)uintBE(8);throw std::runtime_error("UBJSON: entero no admitido");}
    String ubString(){int64_t n=ubInt((int)uintBE(1));if(n<0||n>32*1024*1024)throw std::runtime_error("UBJSON: longitud invalida");need((size_t)n);auto s=String::fromUTF8((const char*)data+pos,(int)n);pos+=(size_t)n;return s;}
    var ubjson(int depth=0,int specified=0){if(depth>32||++items>12000000)throw std::runtime_error("UBJSON demasiado complejo");int t=specified?specified:(int)uintBE(1);if(t=='Z')return {};if(t=='T')return true;if(t=='F')return false;if(t=='S'||t=='H')return ubString();if(t=='C')return String::charToString((juce_wchar)uintBE(1));if(t=='i'||t=='U'||t=='I'||t=='l'||t=='L')return var((int64)ubInt(t));if(t=='d'||t=='D'){double f;if(t=='d'){uint32_t x=(uint32_t)uintBE(4);float v;std::memcpy(&v,&x,4);f=v;}else{uint64_t x=uintBE(8);std::memcpy(&f,&x,8);}if(!std::isfinite(f))throw std::runtime_error("UBJSON no finito");return f;}if(t=='['||t=='{'){int typ=0;int64_t count=-1;need(1);if(data[pos]=='$'){pos++;typ=(int)uintBE(1);}need(1);if(data[pos]=='#'){pos++;count=ubInt((int)uintBE(1));if(count<0||count>6000000)throw std::runtime_error("UBJSON: array demasiado grande");}Array<var> array;var object(new DynamicObject);int64_t i=0;while(count<0||i<count){need(1);if(count<0&&data[pos]==(t=='['?']':'}')){pos++;break;}if(t=='[')array.add(ubjson(depth+1,typ));else{String key=ubString();if(key.isEmpty()||key.length()>512)throw std::runtime_error("UBJSON: clave invalida");auto* d=object.getDynamicObject();if(d->hasProperty(Identifier(key)))throw std::runtime_error("UBJSON: clave duplicada");d->setProperty(Identifier(key),ubjson(depth+1,typ));}i++;}return t=='['?var(array):object;}throw std::runtime_error("UBJSON: tipo no admitido");}
    var cbor(int depth=0){if(depth>32||++items>12000000)throw std::runtime_error("CBOR demasiado complejo");need(1);int head=data[pos++],type=head>>5,a=head&31;
        if(type<=1){uint64_t n=count(a);if(n>(uint64_t)std::numeric_limits<int64_t>::max())throw std::runtime_error("CBOR: entero fuera de rango");return var((int64)(type==0?(int64)n:-1-(int64)n));}
        if(type==2||type==3){size_t n=(size_t)count(a);need(n);if(n>32*1024*1024)throw std::runtime_error("CBOR: bloque demasiado grande");var v=type==2?var(MemoryBlock(data+pos,n)):var(String::fromUTF8((const char*)data+pos,(int)n));pos+=n;return v;}
        if(type==4){auto n=count(a);if(n>6000000)throw std::runtime_error("CBOR: array demasiado grande");Array<var> out;for(uint64_t i=0;i<n;i++)out.add(cbor(depth+1));return var(out);}
        if(type==5){auto n=count(a);if(n>10000)throw std::runtime_error("CBOR: mapa demasiado grande");auto* obj=new DynamicObject;var out(obj);for(uint64_t i=0;i<n;i++){auto key=cbor(depth+1);if(!key.isString()||key.toString().isEmpty()||key.toString().length()>512)throw std::runtime_error("CBOR: clave invalida");Identifier id(key.toString());if(obj->hasProperty(id))throw std::runtime_error("CBOR: clave duplicada");obj->setProperty(id,cbor(depth+1));}return out;}
        if(type==7){if(a==20)return false;if(a==21)return true;if(a==22||a==23)return {};double value=0;
            if(a==25){auto u=(uint16_t)uintBE(2);int sign=u>>15,e=(u>>10)&31,m=u&1023;if(e==31)throw std::runtime_error("CBOR: numero no finito");value=std::ldexp((double)(e?m+1024:m),e?e-25:-24);if(sign)value=-value;}
            else if(a==26){uint32_t u=(uint32_t)uintBE(4);float f;std::memcpy(&f,&u,4);value=f;}
            else if(a==27){uint64_t u=uintBE(8);std::memcpy(&value,&u,8);}else throw std::runtime_error("CBOR: tipo no admitido");
            if(!std::isfinite(value))throw std::runtime_error("CBOR: numero no finito");return value;
        }throw std::runtime_error("CBOR: etiquetas/referencias no admitidas");
    }
};
uint32_t le32(const unsigned char* p){return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);}
uint32_t be32(const unsigned char* p){return ((uint32_t)p[0]<<24)|((uint32_t)p[1]<<16)|((uint32_t)p[2]<<8)|p[3];}
float f32(const unsigned char* p){uint32_t u=le32(p);float f;std::memcpy(&f,&u,4);if(!std::isfinite(f))throw std::runtime_error("Parametro no finito");return f;}
var member(const var& obj,const String& key){if(auto* o=obj.getDynamicObject())return o->getProperty(Identifier(key));return {};}
var params(const var& obj){return member(obj,"plainParams");}
float number(const var& obj,const String& key,float fallback){auto v=member(obj,key);return v.isDouble()||v.isInt()||v.isInt64()||v.isBool()?(float)v:fallback;}
String string(const var& obj,const String& key,String fallback={}){auto v=member(obj,key);return v.isString()?v.toString():fallback;}
void set(ImportResult& r,int id,float value){auto& s=specs()[id];float limited=clamp(value,s.lo,s.hi);if(std::abs(limited-value)>.001f)r.notes.addIfNotAlreadyThere(String(s.name)+": limitado al rango de WAVE.");r.values[id]=limited;}
void pitch(ImportResult& r,int o,float octave,float semitone,float cents){float whole=clamp(std::round(octave),-3,3);r.values[o*8+Octave]=whole;set(r,Tune1+o,(octave-whole)*12+semitone+cents*.01f);}
std::shared_ptr<UserTable> shape(String kind){
    kind=kind.toLowerCase();if(kind.startsWithChar('k'))kind=kind.substring(1);
    if(kind=="sin")kind="sine";if(kind=="tri")kind="triangle";if(kind=="sqr")kind="square";
    if(kind!="sine"&&kind!="saw"&&kind!="square"&&kind!="triangle"&&kind!="pulse"&&kind!="roundrect")return {};
    std::vector<float> x(2048);for(int i=0;i<2048;i++){float p=i/2048.f;float v=0;if(kind=="sine")v=std::sin(2*pi*p);if(kind=="saw")v=2*p-1;if(kind=="square")v=p<.5f?1:-1;if(kind=="triangle")v=4*std::abs(std::fmod(p+.25f,1.f)-.5f)-1;if(kind=="pulse")v=p<.25f?1:-1;if(kind=="roundrect")v=std::tanh(4*std::sin(2*pi*p))/std::tanh(4.f);x[i]=v;}return std::make_shared<UserTable>(kind.toStdString(),x,2048);
}
struct Resolver {
    File preset,root;
    std::shared_ptr<UserTable> resolve(String ref){
        ref=ref.replaceCharacter('\\','/');while(ref.startsWithChar('/'))ref=ref.substring(1);if(ref.isEmpty())return shape("saw");
        auto parts=StringArray::fromTokens(ref,"/","");if(parts.contains("..")||ref.containsChar(':')||ref.startsWithChar('/'))throw std::runtime_error("Ruta de wavetable no relativa; selecciona una carpeta Tables");
        Array<File> roots;if(root!=File())roots.add(root);auto dir=preset.getParentDirectory();for(int i=0;i<6;i++){roots.addIfNotAlreadyThere(dir);if(dir==dir.getParentDirectory())break;dir=dir.getParentDirectory();}
        auto docs=File::getSpecialLocation(File::userDocumentsDirectory);roots.add(docs.getChildFile("Xfer/Serum Presets"));roots.add(docs.getChildFile("Xfer/Serum 2 Presets"));
        for(auto& path:discoveredLibraryRoots(true))roots.addIfNotAlreadyThere(File(path));
        for(auto& r:roots)for(auto suffix:{ref,"Tables/"+ref,"Serum Presets/Tables/"+ref,"Serum 2 Presets/Tables/"+ref}){auto f=r.getChildFile(suffix);if(f.existsAsFile())return loadWavetable(f);}
        auto indexed=discoveredResource(ref);if(indexed!=File())return loadWavetable(indexed);auto basename=File(ref).getFileNameWithoutExtension();return shape(basename);
    }
};
void table(ImportResult& r,Resolver& resolver,int o,const String& ref,float position,bool positionIsFrame){
    try{auto t=resolver.resolve(ref);if(!t){r.missing.addIfNotAlreadyThere(ref);r.values[o*8+On]=0;r.notes.add("OSC "+String(o+1)+": desactivado; falta "+ref);return;}
        r.assets->tables[o]=t;r.values[UseTable1+o]=1;r.values[o*8+Position]=clamp(positionIsFrame?(position-1)/std::max(1,t->frames-1):position,0,1);++r.oscillators;
    }catch(const std::exception& e){r.values[o*8+On]=0;r.notes.add("OSC "+String(o+1)+": "+String(e.what()));r.missing.addIfNotAlreadyThere(ref);}
}
void baseImport(ImportResult& r){r.values=defaults();for(int o=0;o<4;o++){r.values[o*8+On]=0;r.values[o*8+Unison]=1;r.values[o*8+Detune]=0;r.values[o*8+Position]=0;}r.values[GlideOn]=0;r.values[DriftRange]=0;r.values[Drive]=0;r.values[FilterEnv]=0;r.values[FilterMix]=0;r.values[LfoTarget]=0;r.values[Chorus]=r.values[DelayMix]=r.values[ReverbMix]=0;}
void genericNotes(ImportResult& r){r.notes.addIfNotAlreadyThere("Conversion aproximada: el motor, las fases, las curvas ADSR, el unison y los efectos son los de Peerk WAVE.");r.notes.addIfNotAlreadyThere("Las tablas se buscan en archivos WAV externos. Los datos de wavetable incrustados en los presets de Serum no se interpretan.");r.notes.addIfNotAlreadyThere("Las wavetables se conservan hasta 256 frames y se limitan a 2048 muestras por ciclo; no se copian motores de Serum.");}
void readOne(const MemoryBlock& file,ImportResult& r,Resolver& resolver){
    const auto* d=(const unsigned char*)file.getData();size_t n=file.getSize();if(n<62||std::memcmp(d,"CcnK",4)||std::memcmp(d+8,"FPCh",4)||std::memcmp(d+16,"XfsX",4))throw std::runtime_error("El archivo no es un preset FXP de Serum 1");
    auto declared=be32(d+56);if(declared<2||declared>n-60)throw std::runtime_error("Tamano de chunk FXP invalido");
    MemoryInputStream input(d+60,declared,false);GZIPDecompressorInputStream zip(&input,false,GZIPDecompressorInputStream::zlibFormat);MemoryOutputStream out;char chunk[8192];
    while(!zip.isExhausted()){int read=zip.read(chunk,sizeof(chunk));if(read<=0)break;if(out.getDataSize()+read>32*1024*1024)throw std::runtime_error("Estado FXP demasiado grande");out.write(chunk,read);}
    if(out.getDataSize()<0x37f0)throw std::runtime_error("Estado Serum 1 incompleto o comprimido incorrectamente");
    auto* b=(const unsigned char*)out.getData();size_t len=out.getDataSize();
    auto param=[&](int id,float fallback=0.f){size_t off=id<228?0x3460+4*id:0x4ae0+4*(id-228);if(off+4>len)return fallback;float f=f32(b+off);if(f<-.001f||f>1.001f)throw std::runtime_error("Valor FXP fuera de 0..1");return clamp(f,0,1);};
    auto textAt=[&](size_t off,int max){if(off>=len)return String();int count=0;while(count<max&&off+count<len&&b[off+count])++count;return String::fromUTF8((const char*)b+off,count);};
    r.format=1;r.assets->name=String::fromUTF8((const char*)d+28,(int)strnlen((const char*)d+28,28)).toStdString();
    for(int o=0;o<2;o++){if(param(212+o)<.5f)continue;int s=o*13,bp=o*8;r.values[bp+On]=1;float vol=param(s+1);r.values[bp+Level]=vol*vol;set(r,bp+Pan,2*param(s+2)-1);pitch(r,o,std::round(-4+8*param(s+3)),-12+24*param(s+4),-100+200*param(s+5));int unison=std::max(1,(int)std::round(16*param(s+6)));set(r,bp+Unison,(float)unison);set(r,bp+Detune,200*param(s+7)*param(s+7));table(r,resolver,o,textAt(o==0?0x3c08:0x3e08,512),param(s+11),false);
        if(param(168+o)>0&&param(s+9)>0)r.notes.add("OSC "+String(o+1)+": warp/FM/AM no convertido.");if(param(s+10)!=.5f)r.notes.add("OSC "+String(o+1)+": CoarsePit adicional no convertido.");
    }
    if(param(215)>.5f){static const char* names[]={"sine","roundrect","saw","square","pulse"};r.values[24+On]=1;r.values[24+Level]=param(33)*param(33);r.values[24+Pan]=2*param(34)-1;pitch(r,3,std::round(-4+8*param(171)),0,0);table(r,resolver,3,String(names[jlimit(0,4,roundToInt(param(170)*4))])+".wav",0,false);}
    if(param(214)>.5f)r.notes.add("Oscilador de ruido/sample no convertido.");
    for(int e=0;e<2;e++){int dest=e==0?AmpA:FlightA,src=e==0?35:51;set(r,dest,32*std::pow(param(src),5));set(r,dest+1,32*std::pow(param(src+2),5));set(r,dest+2,e==0?std::pow(param(src+3),2):param(src+3));set(r,dest+3,32*std::pow(param(src+4),5));if(param(src+1)>.001f)r.notes.add("ENV "+String(e+1)+": etapa HOLD no convertida.");}
    if(param(216)>.5f){r.values[FilterMix]=param(49);set(r,Cutoff,8*std::pow(22050.f/8,param(45)));set(r,Resonance,param(46));set(r,Drive,20*param(47));r.notes.add("Filtro original sustituido por el ladder de 24 dB de WAVE; enrutamiento por oscilador unificado.");}
    float glide=8*std::pow(param(65),5);set(r,GlideTime,glide);r.values[GlideOn]=glide>.001f?1:0;
    float up=-24+48*param(166),down=-24+48*param(167);set(r,BendRange,std::max(1.f,std::abs(up)));if(std::abs(up+down)>.01f)r.notes.add("Pitch bend asimetrico reducido a un rango simetrico.");
    set(r,Output,-6+60*std::log10(std::max(.0001f,param(0))/.7f));
    if(param(157)>.5f){r.values[Chorus]=param(116);r.notes.add("Chorus: mix convertido, resto de ajustes aproximados.");}
    if(param(158)>.5f){r.values[DelayMix]=param(124);set(r,DelayFeedback,param(132));r.notes.add("Delay: mix y feedback convertidos; tiempo a 1/4 y algoritmo de WAVE.");}
    if(param(160)>.5f){r.values[ReverbMix]=param(81);r.values[ReverbSize]=param(82);r.notes.add("Reverb: mix y size convertidos; algoritmo de WAVE.");}
    for(int id:{154,155,156,159,161,162,163})if(param(id)>.5f)r.notes.add("Efecto Serum 1, parametro "+String(id)+": no convertido.");
    int mods=0;for(size_t off=0;off+40<=len;off++){if(b[off+33]==0x80&&b[off+35]==0xff&&b[off+34]<32&&(b[off+20]||b[off+21])){++mods;off+=39;}}
    if(mods)r.notes.add(String(mods)+" rutas de modulacion originales no convertidas (LFO, macros, envolventes adicionales y expresion).");
    for(size_t off:{size_t(0x4c48),size_t(0x4c44),size_t(0x4b9c)})if(off+0x64<=len){float v,k;std::memcpy(&v,b+off,4);std::memcpy(&k,b+off+0x30,4);if(std::isfinite(v)&&std::isfinite(k)&&std::abs(v-.5f)<.001f&&std::abs(k-1)<.001f){if(f32(b+off+0x10)>.5f||f32(b+off+0x14)>.5f)r.notes.add("Modo mono/legato no convertido; WAVE mantiene 16 voces.");break;}}
    upgradeHybridSerum1(b,len,r,resolver.preset,resolver.root);
}
void readTwo(const MemoryBlock& file,ImportResult& r,Resolver& resolver){var meta;var tree=decodeSerum2(file,meta);readHybridSerum2(tree,meta,r,resolver.preset,resolver.root);}

}
var decodeXferContainer(const MemoryBlock& file,var& meta,const String& expectedType){
    auto* d=(const unsigned char*)file.getData();size_t size=file.getSize();if(size<25||std::memcmp(d,"XferJson\0",9))throw std::runtime_error("No es un archivo SerumPreset valido");
    uint64_t header=(uint64_t)le32(d+9)|((uint64_t)le32(d+13)<<32);if(header>1024*1024||header>size-25)throw std::runtime_error("Cabecera Serum 2 invalida");
    String json=String::fromUTF8((const char*)d+17,(int)header);if(JSON::parse(json,meta).failed()||!meta.isObject()||string(meta,"fileType")!=expectedType)throw std::runtime_error("El contenedor no corresponde al recurso solicitado");
    size_t offset=17+(size_t)header;uint32_t expected=le32(d+offset),encoding=le32(d+offset+4);if(encoding!=0&&encoding!=2)throw std::runtime_error("Compresion Xfer no admitida");if(expected==0||expected>64*1024*1024)throw std::runtime_error("Preset demasiado grande");offset+=8;
    MemoryBlock uncompressed(expected);
    if(encoding==2){auto declared=ZSTD_getFrameContentSize(d+offset,size-offset);if(declared!=ZSTD_CONTENTSIZE_UNKNOWN&&declared!=expected)throw std::runtime_error("Longitud Zstd inconsistente");size_t got=ZSTD_decompress(uncompressed.getData(),expected,d+offset,size-offset);if(ZSTD_isError(got)||got!=expected)throw std::runtime_error("No se puede descomprimir el recurso Xfer");}
    else {MemoryInputStream input(d+offset,size-offset,false);GZIPDecompressorInputStream zlib(&input,false);size_t done=0;while(done<expected){int n=zlib.read((char*)uncompressed.getData()+done,(int)std::min<size_t>(65536,expected-done));if(n<=0)throw std::runtime_error("Recurso zlib truncado");done+=n;}char extra;if(zlib.read(&extra,1)>0)throw std::runtime_error("Recurso zlib demasiado largo");}
    Reader reader(uncompressed.getData(),uncompressed.getSize());auto tree=encoding==2?reader.cbor():reader.ubjson();if(tree.getDynamicObject()==nullptr||reader.pos!=reader.size)throw std::runtime_error("Estado Xfer incompleto");return tree;
}
var decodeSerum2(const MemoryBlock& file,var& meta){return decodeXferContainer(file,meta,"SerumPreset");}
std::shared_ptr<UserTable> loadWavetable(const File& file){
    if(file.getSize()>32*1024*1024)throw std::runtime_error("Wavetable demasiado grande");MemoryBlock bytes;if(!file.loadFileAsData(bytes))throw std::runtime_error("No se puede leer la wavetable");int frame=2048;const auto* d=(const unsigned char*)bytes.getData();size_t length=bytes.getSize();if(length<12||std::memcmp(d,"RIFF",4)||std::memcmp(d+8,"WAVE",4))throw std::runtime_error("La wavetable no es un WAV RIFF");
    for(size_t pos=12;pos+8<=length;){uint32_t n=le32(d+pos+4);if(n>length-pos-8)throw std::runtime_error("WAV truncado");if(!std::memcmp(d+pos,"clm ",4)){auto tag=String::fromUTF8((const char*)d+pos+8,(int)std::min(n,128u));if(tag.startsWith("<!>"))frame=tag.substring(3).getIntValue();}pos+=8+(size_t)n+(n&1);}
    WavAudioFormat format;std::unique_ptr<AudioFormatReader> reader(format.createReaderFor(new MemoryInputStream(bytes,false),true));if(!reader||reader->numChannels<1||reader->numChannels>2)throw std::runtime_error("WAV no admitido");if(reader->lengthInSamples>256*8192||reader->lengthInSamples<=0)throw std::runtime_error("Longitud de wavetable no admitida");
    int total=(int)reader->lengthInSamples;if(total<frame&&total>=32&&(total&(total-1))==0)frame=total;
    AudioBuffer<float> buffer((int)reader->numChannels,total);if(!reader->read(&buffer,0,total,0,true,true))throw std::runtime_error("Error leyendo audio de la wavetable");std::vector<float> values(total);for(int i=0;i<total;i++)values[i]=reader->numChannels==2?(buffer.getSample(0,i)+buffer.getSample(1,i))*.5f:buffer.getSample(0,i);
    return std::make_shared<UserTable>(file.getFileNameWithoutExtension().toStdString(),values,frame);
}
String ImportResult::report()const{
    String out=(format==3?String("VITAL"):"SERUM "+String(format))+" -> PEERK WAVE\n"+String(assets->name)+"\n\n";
    out+="Osciladores cargados: "+String(oscillators)+"\nCompatibilidad parcial. Motor propio de WAVE; consultar diferencias indicadas.\n\n";
    if(error.isNotEmpty())out+="ERROR: "+error+"\n\n";for(auto& n:notes)out+="- "+n+"\n";
    if(missing.size()){out+="\nRECURSOS NO ENCONTRADOS\nSelecciona con TABLES la carpeta Serum Presets / Serum 2 Presets con sus subcarpetas Tables, Noises y Samples y vuelve a importar.\n";for(auto& m:missing)out+="- "+m+"\n";}
    return out;
}
ImportResult readSerumPreset(const File& file,const File& root){ImportResult r;baseImport(r);try{
    if(file.getSize()<0||file.getSize()>64*1024*1024)throw std::runtime_error("Archivo demasiado grande");MemoryBlock data;if(!file.loadFileAsData(data))throw std::runtime_error("No se puede abrir el preset");Resolver resolver{file,root};
    if(file.hasFileExtension("fxp"))readOne(data,r,resolver);else if(file.hasFileExtension("SerumPreset"))readTwo(data,r,resolver);else if(file.hasFileExtension("vital"))readVital(JSON::parse(String::fromUTF8((const char*)data.getData(),(int)data.getSize())),r);else throw std::runtime_error("Selecciona .fxp, .SerumPreset o .vital");
    if(r.assets->name.empty())r.assets->name=file.getFileNameWithoutExtension().toStdString();r.parsed=true;if(r.format==1)genericNotes(r);if(!r.oscillators)r.error="No quedan osciladores reproducibles. El sonido actual no se ha sustituido.";
}catch(const std::exception& e){r.error=e.what();r.parsed=false;}r.assets->report=r.report().toStdString();return r;}
}
