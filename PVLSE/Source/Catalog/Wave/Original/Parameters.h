#pragma once
#include <array>
#include <cmath>
#include <string>
namespace wave {
constexpr int oscStride=8, oscCount=4;
enum { On, Bank, Position, Level, Octave, Unison, Detune, Pan };
enum Param { GlideOn=32, GlideTime, DriftRange, DriftRate,
    FlightA,FlightD,FlightS,FlightR,AmpA,AmpD,AmpS,AmpR,
    Cutoff,Resonance,Drive,FilterEnv,Output,LfoRate,LfoDepth,LfoTarget,LfoShape,LfoSync,
    Chorus,DelayMix,DelayFeedback,DelayDivision,ReverbMix,ReverbSize,BendRange,Hue,Gradient,
    Tune1,Tune2,Tune3,Tune4,FilterMix,UseTable1,UseTable2,UseTable3,UseTable4,HybridOn,MacroBase,NoiseEnable=MacroBase+8,NoiseLevel,NoisePan,NoiseTune,VoiceMode,FullBend,ModWheel,Pressure,
    OscExtraBase,EnvExtraBase=OscExtraBase+4*12,LfoExtraBase=EnvExtraBase+4*8,FilterExtraBase=LfoExtraBase+10*4,
    SeqEnable=FilterExtraBase+2*6,SeqRate,SeqGate,SeqMode,SeqOctaves,SeqSwing,SeqStepsBase,ClipEnable=SeqStepsBase+16*3,ClipBankMode,ClipSlot,ClipTranspose,ClipSpeed,ClipPoly,Count };
struct Spec { std::string id,name,unit; float lo,hi,def,step,skew; };
inline const std::array<Spec,Count>& specs() {
    static const auto s=[] {
        std::array<Spec,Count> a{};
        for(int o=0;o<4;++o){
            auto n=std::to_string(o+1), p="osc"+n+"_", t="OSC "+n+" "; int b=o*8;
            a[b+On]={p+"on",t+"On","",0,1,o<2?1.f:0.f,1,1};
            a[b+Bank]={p+"bank",t+"Wavetable","",0,11,o==0?0.f:1.f,1,1};
            a[b+Position]={p+"position",t+"Position","%",0,1,.28f,0,1};
            a[b+Level]={p+"level",t+"Level","%",0,1,o==0?.7f:.35f,0,1};
            a[b+Octave]={p+"octave",t+"Octave","oct",-3,3,0,1,1};
            a[b+Unison]={p+"unison",t+"Unison","",1,4,1,1,1};
            a[b+Detune]={p+"detune",t+"Detune","ct",0,50,10,0,1};
            a[b+Pan]={p+"pan",t+"Pan","",-1,1,0,0,1};
        }
        auto set=[&](int i,const char* id,const char* name,const char* u,float l,float h,float d,float step=0,float sk=1){a[i]={id,name,u,l,h,d,step,sk};};
        set(GlideOn,"glide_on","Portamento","",0,1,1,1);
        set(GlideTime,"glide_time","Glide time","s",.001f,2,.18f,0,.4f);
        set(DriftRange,"drift_range","Random pitch range","ct",0,100,12);
        set(DriftRate,"drift_rate","Sample and hold rate","Hz",.1f,30,6,0,.45f);
        set(FlightA,"flight_a","Flight attack","s",.001f,8,.12f,0,.3f);
        set(FlightD,"flight_d","Flight decay","s",.005f,8,.5f,0,.3f);
        set(FlightS,"flight_s","Flight sustain","%",0,1,.6f);
        set(FlightR,"flight_r","Flight release","s",.005f,10,.45f,0,.3f);
        set(AmpA,"amp_a","Amplitude attack","s",.001f,8,.008f,0,.3f);
        set(AmpD,"amp_d","Amplitude decay","s",.005f,8,.4f,0,.3f);
        set(AmpS,"amp_s","Amplitude sustain","%",0,1,.75f);
        set(AmpR,"amp_r","Amplitude release","s",.005f,10,.4f,0,.3f);
        set(Cutoff,"cutoff","Filter cutoff","Hz",25,20000,6200,0,.23f);
        set(Resonance,"resonance","Filter resonance","%",0,.96f,.18f);
        set(Drive,"drive","Filter drive","dB",0,18,3);
        set(FilterEnv,"filter_env","Filter envelope","oct",-5,5,0);
        set(Output,"output","Output","dB",-48,0,-6);
        set(LfoRate,"lfo_rate","LFO rate","Hz",.05f,20,.35f,0,.35f);
        set(LfoDepth,"lfo_depth","LFO depth","%",0,1,.2f);
        set(LfoTarget,"lfo_target","LFO target","",0,3,0,1);
        set(LfoShape,"lfo_shape","LFO shape","",0,3,0,1);
        set(LfoSync,"lfo_sync","LFO tempo sync","",0,1,0,1);
        set(Chorus,"chorus","Chorus mix","%",0,1,0);
        set(DelayMix,"delay_mix","Delay mix","%",0,1,0);
        set(DelayFeedback,"delay_feedback","Delay feedback","%",0,.85f,.3f);
        set(DelayDivision,"delay_division","Delay division","",0,4,2,1);
        set(ReverbMix,"reverb_mix","Reverb mix","%",0,1,0);
        set(ReverbSize,"reverb_size","Reverb size","%",0,1,.6f);
        set(BendRange,"bend_range","Pitch bend range","st",1,24,2,1);
        set(Hue,"hue","Display colour","",0,1,.19f);
        set(Gradient,"gradient","Display gradient","",0,1,.23f);
        for(int o=0;o<4;o++)a[Tune1+o]={"osc"+std::to_string(o+1)+"_tune","OSC "+std::to_string(o+1)+" Tune","st",-36,36,0,0,1};
        set(FilterMix,"filter_mix","Filter mix","%",0,1,1);
        for(int o=0;o<4;o++)a[UseTable1+o]={"osc"+std::to_string(o+1)+"_imported","OSC "+std::to_string(o+1)+" Imported","",0,1,0,1,1};
        set(HybridOn,"hybrid_on","Extended engine","",0,1,0,1);
        for(int i=0;i<8;i++)a[MacroBase+i]={"macro"+std::to_string(i+1),"Macro "+std::to_string(i+1),"%",0,1,0,0,1};
        set(NoiseEnable,"noise_on","Noise / sample on","",0,1,0,1);set(NoiseLevel,"noise_level","Noise level","%",0,1,0);set(NoisePan,"noise_pan","Noise pan","",-1,1,0);set(NoiseTune,"noise_tune","Noise tune","st",-48,48,0);
        set(VoiceMode,"voice_mode","Voice mode","",0,2,0,1);set(FullBend,"full_bend","Extended pitch bend","st",1,96,2,1);set(ModWheel,"modwheel","Mod wheel","%",0,1,0);set(Pressure,"pressure","Aftertouch","%",0,1,0);
        const char* on[]={"Unison","Detune","Phase","Random phase","Stereo width","Warp 1 mode","Warp 1","Warp 2 mode","Warp 2","Warp source","Engine","Scan rate"};
        float olo[]={1,0,0,0,0,0,0,0,0,0,0,-4},ohi[]={16,200,1,1,1,14,1,14,1,3,4,4},odef[]={1,40,.5f,1,1,0,0,0,0,1,0,1};
        for(int o=0;o<4;o++)for(int k=0;k<12;k++){auto id="extended_osc"+std::to_string(o+1)+"_"+std::to_string(k);a[OscExtraBase+o*12+k]={id,"OSC "+std::to_string(o+1)+" "+on[k],k==1?"ct":"",olo[k],ohi[k],odef[k],(k==0||k==5||k==7||k==9||k==10)?1.f:0.f,1};}
        const char* en[]={"Attack","Hold","Decay","Sustain","Release","Attack curve","Decay curve","Release curve"};
        float elo[]={0,0,0,0,0,0,0,0},ehi[]={32,32,32,1,32,1,1,1},edef[]={.005f,0,2,1,.075f,.5f,.666f,.666f};
        for(int e=0;e<4;e++)for(int k=0;k<8;k++)a[EnvExtraBase+e*8+k]={"env"+std::to_string(e+1)+"_extended_"+std::to_string(k),"ENV "+std::to_string(e+1)+" "+en[k],k==0||k==1||k==2||k==4?"s":"%",elo[k],ehi[k],edef[k],0,k==0||k==1||k==2||k==4?.25f:1.f};
        for(int l=0;l<10;l++){auto id="lfo"+std::to_string(l+1)+"_extended_";auto nm="LFO "+std::to_string(l+1)+" ";a[LfoExtraBase+l*4]={id+"rate",nm+"Rate","Hz",.01f,100,1,0,.3f};a[LfoExtraBase+l*4+1]={id+"sync",nm+"Sync","",0,1,1,1,1};a[LfoExtraBase+l*4+2]={id+"mode",nm+"Mode","",0,2,1,1,1};a[LfoExtraBase+l*4+3]={id+"beats",nm+"Beats/cycle","",.015625f,128,1,0,.3f};}
        const char* fn[]={"Type","Cutoff","Resonance","Drive","Mix","Keytrack"};float flo[]={0,8,0,0,0,0},fhi[]={11,22050,.98f,24,1,1},fdef[]={0,22050,.1f,0,0,0};
        for(int f=0;f<2;f++)for(int k=0;k<6;k++)a[FilterExtraBase+f*6+k]={"filter"+std::to_string(f+1)+"_extended_"+std::to_string(k),"FILTER "+std::to_string(f+1)+" "+fn[k],k==1?"Hz":k==3?"dB":"",flo[k],fhi[k],fdef[k],k==0?1.f:0.f,k==1?.2f:1.f};
        set(SeqEnable,"seq_on","Arp / sequencer","",0,1,0,1);set(SeqRate,"seq_rate","Step length","beats",.0625f,4,.25f,0,.4f);set(SeqGate,"seq_gate","Step gate","%",.05f,.95f,.6f);set(SeqMode,"seq_mode","Sequence mode","",0,4,0,1);set(SeqOctaves,"seq_octaves","Arp octaves","",1,4,1,1);set(SeqSwing,"seq_swing","Swing","%",0,.45f,0);
        for(int i=0;i<16;i++){auto id="seq"+std::to_string(i+1),nm="Step "+std::to_string(i+1);a[SeqStepsBase+i*3]={id+"_note",nm+" Note","st",-24,24,0,1,1};a[SeqStepsBase+i*3+1]={id+"_velocity",nm+" Velocity","%",0,1,.8f,0,1};a[SeqStepsBase+i*3+2]={id+"_on",nm+" Active","",0,1,1,1,1};}
        set(ClipEnable,"clip_on","Clip player","",0,1,0,1);set(ClipBankMode,"clip_type","Clip type","",0,1,0,1);set(ClipSlot,"clip_slot","Clip slot","",0,11,0,1);set(ClipTranspose,"clip_transpose","Clip transpose","st",-48,48,0,1);set(ClipSpeed,"clip_speed","Clip speed","x",.0625f,4,1);set(ClipPoly,"clip_poly","Polyphonic clips","",0,1,0,1);
        return a;
    }(); return s;
}
using Values=std::array<float,Count>;
inline Values defaults(){ Values v{};for(int i=0;i<Count;++i)v[i]=specs()[i].def;return v; }
inline constexpr const char* banks[]={"01 / ANALOG SAW","02 / SINE PRISM","03 / PULSE WIDTH","04 / TRIANGLE FOLD","05 / HOLLOW","06 / METAL","07 / FORMANT","08 / ORGAN","09 / GLASS","10 / SYNC","11 / REED","12 / RAVE","13 / IMPORTED"};
inline constexpr const char* presetNames[]={"INIT / WAVE","01 / CONCRETE CHORD","02 / DRIFT POLY","03 / RAW SUB","04 / RAVE SIGNAL","05 / GLASS FIELD","06 / FOLDED LEAD","07 / DUB CHORD","08 / METAL MOTION","09 / ORGAN GRID","10 / SLOW FLIGHT","11 / WIDE SAW"};
inline Values preset(int n){
    auto v=defaults(); auto osc=[&](int o,int b,float p,float l,int oct,int u,float dt,float pan){int i=o*8;v[i+On]=1;v[i+Bank]=(float)b;v[i+Position]=p;v[i+Level]=l;v[i+Octave]=(float)oct;v[i+Unison]=(float)u;v[i+Detune]=dt;v[i+Pan]=pan;};
    switch(n){
    case 1:osc(0,0,.18f,.65f,0,2,8,-.2f);osc(1,4,.4f,.4f,0,2,5,.2f);v[Cutoff]=2300;v[FilterEnv]=2;v[AmpS]=.3f;v[AmpR]=.23f;v[DelayMix]=.17f;break;
    case 2:osc(0,1,.5f,.7f,0,2,5,-.2f);osc(1,8,.3f,.3f,1,1,0,.3f);v[DriftRange]=38;v[DriftRate]=4;v[GlideTime]=.4f;v[AmpA]=.2f;v[Chorus]=.25f;v[ReverbMix]=.18f;break;
    case 3:v[8+On]=0;osc(0,1,.03f,.9f,-1,1,0,0);v[Cutoff]=400;v[Drive]=7;v[GlideOn]=0;v[AmpS]=.7f;v[AmpR]=.08f;break;
    case 4:osc(0,11,.5f,.65f,0,2,12,-.2f);osc(1,2,.35f,.35f,1,2,8,.2f);v[Cutoff]=7000;v[Drive]=5;v[AmpS]=.3f;v[AmpR]=.18f;v[DriftRange]=4;v[DelayMix]=.14f;break;
    case 5:osc(0,8,.6f,.7f,0,2,6,-.3f);osc(1,1,.2f,.3f,1,1,0,.3f);v[AmpA]=.4f;v[AmpR]=2;v[ReverbMix]=.35f;v[Chorus]=.2f;v[DriftRange]=8;break;
    case 6:osc(0,3,.65f,.7f,0,2,5,0);v[8+On]=0;v[Resonance]=.5f;v[Cutoff]=2600;v[FilterEnv]=2.5f;v[GlideTime]=.12f;v[Drive]=6;break;
    case 7:osc(0,0,.25f,.6f,0,2,7,-.2f);osc(1,4,.5f,.35f,0,1,0,.2f);v[Cutoff]=900;v[FilterEnv]=2;v[AmpS]=0;v[AmpD]=.35f;v[AmpR]=.3f;v[DelayMix]=.32f;v[DelayFeedback]=.55f;v[ReverbMix]=.15f;v[DriftRange]=5;break;
    case 8:osc(0,5,.55f,.65f,0,2,9,0);osc(1,6,.25f,.3f,0,1,0,.3f);v[LfoTarget]=1;v[LfoDepth]=.35f;v[LfoRate]=.7f;v[Cutoff]=4000;v[Resonance]=.3f;v[DelayMix]=.2f;break;
    case 9:osc(0,7,.5f,.65f,0,1,0,0);osc(1,1,0,.25f,-1,1,0,0);v[GlideOn]=0;v[Cutoff]=9000;v[AmpR]=.12f;v[Drive]=2;v[Chorus]=.25f;break;
    case 10:osc(0,6,.5f,.5f,0,2,8,-.3f);osc(1,4,.4f,.35f,0,2,6,.3f);v[AmpA]=2;v[AmpR]=3;v[FlightA]=3;v[DriftRange]=65;v[DriftRate]=2;v[GlideTime]=1;v[Cutoff]=3000;v[ReverbMix]=.3f;break;
    case 11:osc(0,0,.5f,.6f,0,4,16,-.15f);osc(1,0,.65f,.4f,0,4,12,.15f);v[Cutoff]=10000;v[DriftRange]=3;v[Chorus]=.18f;v[AmpA]=.03f;v[AmpR]=.5f;break;
    default:break;
    }return v;
}
}
