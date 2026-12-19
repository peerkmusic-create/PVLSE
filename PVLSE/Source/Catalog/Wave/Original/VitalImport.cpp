#include "HybridIO.h"
#include <map>
using namespace juce;
namespace wave {
namespace {
var field(const var& x,const String& key){auto* o=x.getDynamicObject();return o?o->getProperty(Identifier(key)):var();}
float number(const var& x,const String& key,float fallback=0){auto v=field(x,key);if(!v.isDouble()&&!v.isInt()&&!v.isInt64()&&!v.isBool())return fallback;float f=(float)v;if(!std::isfinite(f))throw std::runtime_error("Parametro Vital no finito");return f;}
void assign(ImportResult& r,int id,float value){auto& s=specs()[id];r.values[id]=clamp(value,s.lo,s.hi);}
float hz(float note){return 440*std::pow(2.f,(note-69)/12);}
std::vector<float> decodeAudio(const var& encoded,bool pcm){
  auto text=encoded.toString();if(text.length()>32000000)throw std::runtime_error("Audio Vital demasiado grande");
  MemoryOutputStream out;if(!Base64::convertFromBase64(out,text))throw std::runtime_error("Audio Vital base64 invalido");
  auto bytes=out.getDataSize();int unit=pcm?2:4;if(bytes%unit)throw std::runtime_error("Audio Vital truncado");
  std::vector<float> audio(bytes/unit);const auto* p=(const uint8_t*)out.getData();
  for(size_t i=0;i<audio.size();i++){
    if(pcm)audio[i]=(int16_t)ByteOrder::littleEndianShort(p+i*2)/32768.f;
    else{uint32_t bits=ByteOrder::littleEndianInt(p+i*4);std::memcpy(&audio[i],&bits,4);}
    if(!std::isfinite(audio[i])||std::abs(audio[i])>16)throw std::runtime_error("Muestra Vital fuera de rango");
  }return audio;
}
std::shared_ptr<UserTable> table(const var& data,ImportResult& r){
  struct Frame{float at;std::vector<float> data;};std::vector<Frame> frames;
  auto groups=field(data,"groups");if(!groups.isArray())return {};
  for(auto& group:*groups.getArray()){
    auto components=field(group,"components");if(!components.isArray())continue;
    for(auto& component:*components.getArray()){
      String kind=field(component,"type").toString();auto keys=field(component,"keyframes");
      if(!keys.isArray())continue;
      if(kind!="Wave Source"&&kind!="Audio File Source"){
        r.notes.addIfNotAlreadyThere("Componente wavetable Vital no aplicado: "+kind);continue;
      }
      if(!frames.empty()){r.notes.addIfNotAlreadyThere("Wavetable Vital con varias fuentes: se utiliza la primera fuente.");continue;}
      std::vector<float> pcm;if(kind=="Audio File Source")pcm=decodeAudio(field(component,"audio_file"),true);
      if(keys.size()>256)throw std::runtime_error("Demasiados frames Vital");
      for(auto& key:*keys.getArray()){
        Frame frame;frame.at=clamp(number(key,"position"),0,255);
        if(kind=="Wave Source")frame.data=decodeAudio(field(key,"wave_data"),false);
        else {
          float start=number(key,"start_position"),size=number(key,"window_size",number(component,"window_size",2048));
          if(size<1||size>6000000)throw std::runtime_error("Ventana Vital invalida");
          frame.data.resize(2048);
          for(int i=0;i<2048;i++){double at=start+i*size/2048;int k=(int)std::floor(at);float t=(float)(at-k);
            auto get=[&](int n){return n>=0&&n<(int)pcm.size()?pcm[n]:0.f;};frame.data[i]=get(k)*(1-t)+get(k+1)*t;}
          r.notes.addIfNotAlreadyThere("Audio File Source Vital: ventanas temporales; alineacion de fase y fades aproximados.");
        }
        if(frame.data.size()!=2048)throw std::runtime_error("Frame Vital distinto de 2048 muestras");
        frames.push_back(std::move(frame));
      }
      if(number(component,"interpolation",0)!=0)r.notes.addIfNotAlreadyThere("Interpolacion espectral Vital aproximada mediante interpolacion temporal.");
    }
  }
  if(frames.empty())return {};
  std::stable_sort(frames.begin(),frames.end(),[](auto& a,auto& b){return a.at<b.at;});
  int count=frames.size()==1?1:256;std::vector<float> audio(count*2048);size_t lo=0;
  for(int f=0;f<count;f++){
    while(lo+1<frames.size()&&frames[lo+1].at<=f)++lo;
    size_t hi=std::min(lo+1,frames.size()-1);float t=hi==lo?0:clamp((f-frames[lo].at)/std::max(.0001f,frames[hi].at-frames[lo].at),0,1);
    for(int i=0;i<2048;i++)audio[f*2048+i]=frames[lo].data[i]*(1-t)+frames[hi].data[i]*t;
    if((bool)field(data,"remove_all_dc")){double mean=0;for(int i=0;i<2048;i++)mean+=audio[f*2048+i]/2048;for(int i=0;i<2048;i++)audio[f*2048+i]-=(float)mean;}
  }
  if((bool)field(data,"full_normalize")){float peak=0;for(float v:audio)peak=std::max(peak,std::abs(v));if(peak>0)for(auto& v:audio)v/=peak;}
  return std::make_shared<UserTable>(field(data,"name").toString().toStdString(),audio,2048);
}
int sourceId(String name){
  if(name.startsWith("env_")){int n=name.substring(4).getIntValue();return n>=1&&n<=4?n+1:n==5?60:n==6?61:-1;}
  if(name.startsWith("lfo_")){int n=name.substring(4).getIntValue();return n>=1&&n<=8?n+5:-1;}
  if(name.startsWith("macro_control_")){int n=name.substring(14).getIntValue();return n>=1&&n<=4?n+24:-1;}
  if(name=="velocity")return 16;if(name=="note")return 17;if(name=="aftertouch")return 18;
  if(name=="slide")return 35;if(name=="lift")return 37;if(name=="mod_wheel")return 1;
  if(name=="pitch_wheel")return 33;if(name=="random_1")return 21;if(name=="random_2")return 22;
  return -1;
}
}
void readVital(const var& document,ImportResult& r){
  auto s=field(document,"settings");if(!s.isObject())throw std::runtime_error("Preset Vital sin settings");
  r.format=3;r.values[HybridOn]=1;r.values[NoiseEnable]=0;
  auto h=std::make_shared<HybridPatch>();h->sourceFormat=3;
  r.assets->hybrid=h;r.assets->name=field(document,"preset_name").toString().toStdString();
  auto n=[&](String key,float fallback=0){return number(s,key,fallback);};
  assign(r,Output,std::sqrt(std::max(0.f,n("volume",5473.0404f)))-80);
  assign(r,FullBend,n("pitch_bend_range",2));assign(r,VoiceMode,n("polyphony",16)<=1?1:0);
  auto tables=field(s,"wavetables");
  for(int o=0;o<3;o++){
    String prefix="osc_"+String(o+1)+"_";int b=o*8,q=OscExtraBase+o*12;
    r.values[b+On]=n(prefix+"on",o==0?1:0);if(r.values[b+On]<.5f)continue;
    auto t=tables.isArray()&&o<tables.size()?table(tables[o],r):nullptr;
    if(!t){r.values[b+On]=0;r.missing.add("VITAL OSC "+String(o+1)+": fuente de wavetable ausente o no admitida");continue;}
    r.assets->tables[o]=t;r.values[UseTable1+o]=1;++r.oscillators;
    assign(r,b+Level,std::pow(n(prefix+"level",.70710678f),2));assign(r,b+Pan,n(prefix+"pan"));
    float tune=n(prefix+"transpose")+n(prefix+"tune");float oct=std::floor(tune/12);
    assign(r,b+Octave,oct);assign(r,Tune1+o,tune-r.values[b+Octave]*12);
    assign(r,b+Position,n(prefix+"wave_frame")/256);assign(r,q,n(prefix+"unison_voices",1));
    assign(r,q+1,n(prefix+"detune_range",2)*std::pow(n(prefix+"unison_detune",4.4721f),2));
    assign(r,q+2,std::fmod(n(prefix+"phase",.5f)+.5f,1.f));assign(r,q+3,n(prefix+"random_phase",1));
    assign(r,q+4,n(prefix+"stereo_spread",1));
    int dest=(int)n(prefix+"destination");h->osc[o].route=dest==0?1:dest==1?2:dest==2?0:dest==4?5:3;
    if(dest==2)h->osc[o].balance=.5f;
    int warp=(int)n(prefix+"distortion_type");int mode=warp==1?1:warp==2?5:warp==3?4:warp==4?2:warp==5?3:warp==6?13:warp==7?10:warp==8?9:warp>=9?7:0;
    assign(r,q+5,(float)mode);assign(r,q+6,n(prefix+"distortion_amount"));
    if(warp)r.notes.addIfNotAlreadyThere("Warp Vital: familia de algoritmo aproximada.");
    if(n(prefix+"spectral_morph_type")!=0)r.notes.add("OSC "+String(o+1)+": spectral morph Vital no trasladado.");
    if(n(prefix+"stack_style")!=0)r.notes.add("OSC "+String(o+1)+": unison stack Vital aproximado.");
  }
  for(int e=0;e<6;e++){
    String prefix="env_"+String(e+1)+"_";int q=EnvExtraBase+e*8;
    auto set=[&](int k,float v){if(e<4)assign(r,q+k,v);else h->extraEnv[e-4][k]=clamp(v,0,k<5?32.f:1.f);};
    set(0,std::pow(n(prefix+"attack",.1495f),4));set(1,std::pow(n(prefix+"hold"),4));
    set(2,std::pow(n(prefix+"decay",1),4));set(3,n(prefix+"sustain",1));set(4,std::pow(n(prefix+"release",.5476f),4));
    set(5,.5f-n(prefix+"attack_power")/12);set(6,.5f-n(prefix+"decay_power",-2)/12);set(7,.5f-n(prefix+"release_power",-2)/12);
    h->envDelay[e]=clamp(std::pow(n(prefix+"delay"),4),0,4);

  }
  auto lfos=field(s,"lfos");
  for(int l=0;l<8;l++){
    String prefix="lfo_"+String(l+1)+"_";int q=LfoExtraBase+l*4;int sync=(int)n(prefix+"sync",1);
    h->lfoTiming[l]={clamp(n(prefix+"phase"),0,1),clamp(n(prefix+"delay_time"),0,32),clamp(n(prefix+"fade_time"),0,32)};
    assign(r,q,std::pow(2.f,n(prefix+"frequency",1)));assign(r,q+1,sync?1:0);
    int mode=(int)n(prefix+"sync_type");if(mode>2)r.notes.add("LFO "+String(l+1)+": modo avanzado de disparo aproximado como trigger");if(n(prefix+"stereo")!=0||n(prefix+"smooth_mode")>.5f)r.notes.addIfNotAlreadyThere("LFO Vital: estereo y suavizado no equivalentes al motor original");assign(r,q+2,mode==1?0:mode==2?2:1);
    float beats=std::pow(2.f,8-n(prefix+"tempo",7));if(sync==2)beats*=1.5f;if(sync==3)beats*=2.f/3;assign(r,q+3,beats);
    if(lfos.isArray()&&l<lfos.size()){
      auto points=field(lfos[l],"points"),powers=field(lfos[l],"powers");int count=(int)number(lfos[l],"num_points");
      if(count>=2&&count<=1024&&points.isArray()&&points.size()>=count*2){auto& c=h->lfo[l];c.x.clear();c.y.clear();c.power.clear();
        for(int i=0;i<count;i++){float x=(float)points[2*i],y=(float)points[2*i+1];if(!std::isfinite(x)||!std::isfinite(y))throw std::runtime_error("LFO Vital invalido");c.x.push_back(clamp(x,0,1));c.y.push_back(1-clamp(y,0,1));c.power.push_back(powers.isArray()&&i<powers.size()?(.5f+(float)powers[i]/12):.5f);}
        if(!std::is_sorted(c.x.begin(),c.x.end()))throw std::runtime_error("LFO Vital desordenado");
      }
    }
  }
  for(int f=0;f<2;f++){String prefix="filter_"+String(f+1)+"_";int q=FilterExtraBase+f*6;
    float blend=n(prefix+"blend");assign(r,q,blend>1.5f?2:blend>.5f?4:0);assign(r,q+1,hz(n(prefix+"cutoff",60)));
    assign(r,q+2,n(prefix+"resonance",.5f));assign(r,q+3,n(prefix+"drive"));assign(r,q+4,n(prefix+"on")>.5f?n(prefix+"mix",1):0);assign(r,q+5,n(prefix+"keytrack"));
    if(n(prefix+"on")>.5f)r.notes.addIfNotAlreadyThere("Filtros Vital: respuesta aproximada con filtros WAVE.");
  }
  for(int i=0;i<4;i++){assign(r,MacroBase+i,n("macro_control_"+String(i+1)));h->macroNames[i]=field(document,"macro"+String(i+1)).toString().toStdString();}
  if(n("sample_on")>.5f){auto data=field(s,"sample");auto sample=std::make_shared<SampleData>();sample->left=decodeAudio(field(data,"samples"),true);sample->rate=number(data,"sample_rate",44100);
    if(field(data,"samples_stereo").isString())sample->right=decodeAudio(field(data,"samples_stereo"),true);
    if(sample->rate<8000||sample->rate>384000||sample->left.empty()||(!sample->right.empty()&&sample->right.size()!=sample->left.size()))throw std::runtime_error("Sample Vital invalido");
    h->osc[4].sample=sample;{int d=(int)n("sample_destination",3);h->osc[4].route=d==0?1:d==1?2:d==2?0:d==4?5:3;}h->osc[4].keytrack=n("sample_keytrack")>.5f;h->osc[4].loop=n("sample_loop",1)>.5f;h->osc[4].oneshot=!h->osc[4].loop;
    assign(r,NoiseEnable,1);assign(r,NoiseLevel,std::pow(n("sample_level",.70710678f),2));assign(r,NoisePan,n("sample_pan"));assign(r,NoiseTune,n("sample_transpose")+n("sample_tune"));++r.oscillators;
  }
  auto mods=field(s,"modulations");if(mods.isArray())for(int i=0;i<std::min(64,mods.size());i++){
    String prefix="modulation_"+String(i+1)+"_",src=field(mods[i],"source").toString(),dest=field(mods[i],"destination").toString();
    if(src.isEmpty()||dest.isEmpty()||n(prefix+"bypass")>.5f)continue;
    ModRoute route;route.source=sourceId(src);route.amount=n(prefix+"amount");route.bipolar=n(prefix+"bipolar")>.5f;route.label=dest.toStdString();
    for(int o=0;o<3;o++){String op="osc_"+String(o+1)+"_";if(!dest.startsWith(op))continue;String key=dest.substring(op.length());int base=o*12;
      if(key=="level")route.dest=base;if(key=="pan")route.dest=base+1;
      if(key=="transpose"){route.dest=base+2;route.scale=96;}if(key=="tune"){route.dest=base+2;route.scale=2;}
      if(key=="wave_frame")route.dest=base+3;if(key=="unison_detune")route.dest=base+4;if(key=="stereo_spread")route.dest=base+5;if(key=="distortion_amount")route.dest=base+6;
    }
    for(int f=0;f<2;f++){String fp="filter_"+String(f+1)+"_";if(dest==fp+"cutoff"){route.dest=HMFilter+f*6+1;route.scale=128.f/(12*11.43f);}if(dest==fp+"resonance")route.dest=HMFilter+f*6+2;}
    for(int e=0;e<6;e++){String ep="env_"+String(e+1)+"_";StringArray keys{"attack","hold","decay","sustain","release"};for(int k=0;k<keys.size();k++)if(dest==ep+keys[k]){route.dest=(e<4?HMEnv+e*8:HMExtraEnv+(e-4)*8)+k;route.scale=k==3?1.f:k==1?1.4142135624f:2.37842f;}}
    for(int l=0;l<8;l++)if(dest=="lfo_"+String(l+1)+"_frequency"){route.dest=HMLfo+l;route.scale=16;}
    if(dest=="sample_level")route.dest=48;if(dest=="sample_pan")route.dest=49;if(dest=="sample_transpose"){route.dest=50;route.scale=96;}if(dest=="sample_tune"){route.dest=50;route.scale=2;}
    if(route.dest<0||route.source<0)r.notes.add("Modulacion Vital no trasladada: "+src+" > "+dest);else h->routes.push_back(route);
    if(n(prefix+"power")!=0||n(prefix+"stereo")!=0)r.notes.addIfNotAlreadyThere("Curvatura/estereo de modulacion Vital aproximados.");
  }
  // Vital effect order is a factorial permutation (Vital utils.cpp / GPLv3).
  const char* names[]={"chorus","compressor","delay","distortion","eq","filter_fx","flanger","phaser","reverb"};
  int order[]={0,1,2,3,4,5,6,7,8};int code=jlimit(0,362879,(int)n("effect_chain_order"));
  for(int i=0;i<9;i++){int remaining=9-i,index=remaining-1,inversions=code%remaining;code/=remaining;int placement=order[index-inversions];for(int j=index-inversions;j<index;j++)order[j]=order[j+1];order[index]=placement;}
  for(int index:order){String key=names[index];if(n(key+"_on")<.5f)continue;
    FxSpec f;f.name=key.toStdString();f.p[0]=n(key+"_dry_wet",1);f.p[3]=1000;f.p[4]=.5f;f.p[9]=.25f;f.p[11]=.01f;
    if(key=="chorus"||key=="flanger"||key=="phaser"){
      f.type=key=="chorus"?"FXChorus":key=="flanger"?"FXFlanger":"FXPhaser";
      int sync=(int)n(key+"_sync");f.p[9]=std::pow(2.f,n(key+"_frequency",-2));
      if(sync){f.tempoSync=true;f.p[9]=std::pow(2.f,8-n(key+"_tempo",8));if(sync==2)f.p[9]*=1.5f;if(sync==3)f.p[9]*=2.f/3;}

      f.p[10]=n(key+"_feedback");f.p[11]=n(key+"_mod_depth",.3f)*.012f;
    }else if(key=="delay"){
      f.type="FXDelay";f.p[10]=n("delay_feedback",.3f);f.p[2]=n("delay_style")>0?1:0;
      auto time=[&](String suffix){int sync=(int)n("delay"+suffix+"_sync");if(!sync)return 1/std::pow(2.f,n("delay"+suffix+"_frequency",2));float beats=std::pow(2.f,8-n("delay"+suffix+"_tempo",8));return beats*(sync==2?1.5f:sync==3?2.f/3:1);};
      f.tempoSync=n("delay_sync")>0;f.p[12]=time("");f.p[11]=time("_aux");
      f.auxSync=n("delay_aux_sync")>0?1:0;
    }else if(key=="distortion"){
      f.type="FXDistortion";f.p[1]=n("distortion_drive");int type=(int)n("distortion_type");f.p[2]=type==1?1:type==2?3:type==3?2:type==4?4:0;
    }else if(key=="reverb"){
      f.type="FXReverb";f.p[11]=n("reverb_size",.5f);f.p[4]=.4f;f.p[9]=1;
    }else if(key=="compressor"){
      f.type="FXComp";f.p[0]=n("compressor_mix",1);f.p[2]=n("compressor_multiband");
      f.p[11]=.0014f*std::exp(8*n("compressor_attack",.5f)-4);f.p[12]=.028f*std::exp(8*n("compressor_release",.5f)-4);
      f.p[13]=n("compressor_band_upper_threshold",-18);f.p[14]=1/std::max(.001f,1-n("compressor_band_upper_ratio",.75f));f.p[15]=n("compressor_gain");
    }else if(key=="filter_fx"){
      f.type="FXFilter";f.p[1]=n("filter_fx_drive");float blend=n("filter_fx_blend");f.p[2]=blend>1.5f?2:blend>.5f?4:0;f.p[3]=hz(n("filter_fx_cutoff",60));f.p[4]=n("filter_fx_resonance",.5f);
    }else if(key=="eq"){
      f.type="FXEQ";f.p[0]=1;f.p[1]=n("eq_low_mode")>.5f?2:0;f.p[2]=n("eq_high_mode")>.5f?4:3;
      f.p[3]=hz(n("eq_low_cutoff",40));f.p[4]=.5f+15.5f*std::pow(n("eq_low_resonance"),3);f.p[5]=n("eq_low_gain");
      f.p[6]=hz(n("eq_high_cutoff",100));f.p[7]=.5f+15.5f*std::pow(n("eq_high_resonance"),3);f.p[8]=n("eq_high_gain");
      h->fx.push_back(f);f.p[1]=f.p[2]=1;f.p[3]=hz(n("eq_band_cutoff",70));f.p[4]=.5f+15.5f*std::pow(n("eq_band_resonance"),3);f.p[5]=n("eq_band_gain");f.p[8]=0;
    }
    f.equalPowerMix=key=="chorus"||key=="delay"||key=="reverb";
    if(!f.type.empty())h->fx.push_back(f);
    r.notes.add("FX Vital "+key+": cargado en orden original con algoritmo WAVE aproximado.");
  }
  if(n("sample_bounce")>.5f)r.notes.add("Rebote de sample Vital no aplicado.");
  r.notes.add("Importacion nativa Vital: tablas, samples, envolventes, LFO, macros y modulaciones compatibles. Motor WAVE; no equivalencia total con Vital.");
}
}
