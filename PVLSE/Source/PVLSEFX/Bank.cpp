#include "Bank.h"
namespace pvfx {
namespace {
using C=Control;
C pick(const char* label,const char* data,float init=0){int count=0;for(auto p=data;*p;++p)count+=*p=='|';return {label,0,float(count),init,"",1,data};}
C hz(const char* label,float a,float b,float v){return {label,a,b,v,"Hz",0,"",true};}
C ms(const char* label,float a,float b,float v){return {label,a,b,v,"ms",0,"",a>0};}
C db(const char* label,float a,float b,float v){return {label,a,b,v,"dB"};}
C pc(const char* label,float v){return {label,0,100,v,"%"};}
C wet(float v){return pc("Dry / Wet",v);}
C rate(float v){return hz("Rate",.03f,20,v);}
C freq(float v){return hz("Frequency",25,19000,v);}
C depth(float v){return pc("Depth",v);}
C tune(float v){return {"Transpose",-24,24,v,"st",1};}
C res(float v){return {"Resonance",.35f,14,v,"Q",0,"",true};}
C drive(float v){return db("Drive",0,36,v);}
C fb(float v){return {"Feedback",0,96,v,"%"};}
C trim(float v=0){return db("Output",-48,18,v);}
C gain(float v=0){return db("Input",-24,30,v);}
C timeGrid(int i){return pick("Sync","Free|1/32|1/16T|1/16|1/8T|1/16D|1/8|1/4T|1/8D|1/4|1/2|1 bar|2 bars",float(i));}
C attack(float v){return ms("Attack",.05f,250,v);}
C release(float v){return ms("Release",5,3000,v);}
C threshold(float v){return db("Threshold",-72,0,v);}
C ratio(float v){return {"Ratio",1,40,v,":1",0,"",true};}
C wave(){return pick("Shape","Sine|Triangle|Ramp|Square|Hold");}
C phase(float v){return {"Phase",0,360,v,"deg"};}
C mode(){return pick("Target","Level|Pan|Cutoff|Next FX|Map");}
C param(){return {"Next param",1,20,1,"",1};}
C stereo(float v){return {"Width",0,200,v,"%"};}
C decay(float v){return {"Decay",.12f,15,v,"s",0,"",true};}
C band(const char* label,float v){return db(label,-24,24,v);}
C style(const char* label,int i){return pick(label,"Bypass|Drive|LP Filter|HP Filter|Fold|Chorus|Delay|Crush|Compressor|Ring Mod",float(i));}
C colour(){return pc("Tone",55);}
}
const std::vector<Def>& list(){
 static const std::vector<Def> b{
 {Amp,"pv37_amp","Amp","AMPLIFIER",1,3,{pick("Model","Clean|Crunch|Stack|Bass",1),drive(14),band("Bass",2),band("Mid",0),band("Treble",1),pc("Presence",45),trim(-6),wet(100)}},
 {Rack,"pv37_rack","Audio Effect Rack","PARALLEL",0,4,{style("A / FX 1",1),pc("Macro A1",34),style("A / FX 2",2),pc("Macro A2",76),style("B / FX 1",5),pc("Macro B1",33),style("B / FX 2",6),pc("Macro B2",46),pc("Chain A / B",45),db("A level",-60,6,0),db("B level",-60,6,0),wet(100)}},
 {AutoFilter,"pv37_filter","Auto Filter","FILTER",0,1,{freq(1800),res(1.3),pick("Type","Low pass|High pass|Band pass|Notch"),drive(0),rate(.38),depth(20),timeGrid(0),{"Envelope",-100,100,0,"%"},attack(12),release(180),wave(),wet(100)}},
 {AutoPan,"pv37_pan","Auto Pan-Tremolo","STEREO",0,1,{rate(2),depth(75),phase(180),wave(),timeGrid(0),{"Offset",0,360,0,"deg"},pc("Smooth",18),wet(100)}},
 {AutoShift,"pv37_autoshift","Auto Shift","PITCH CORRECTION",0,1,{tune(0),pc("Correction",100),pick("Scale","Chromatic|Major|Minor|Pentatonic"),pick("Root","C|C#|D|Eb|E|F|F#|G|Ab|A|Bb|B"),ms("Glide",1,500,24),{"Fine",-100,100,0,"ct"},pc("Vibrato",0),wet(100)}},
 {Repeat,"pv37_repeat","Beat Repeat","SLICES",1,2,{pick("Interval","1/4|1/2|1 bar|2 bars",2),pick("Grid","1/64|1/32|1/16|1/8|1/4",2),pc("Gate",50),{"Offset",0,15,0,"/16",1},pc("Chance",100),pc("Decay",30),tune(0),pick("Repeat","Auto|Hold|Off"),wet(100)}},
 {Cabinet,"pv37_cab","Cabinet","SPEAKER",1,2,{pick("Cabinet","1x8|1x12|2x12|4x12|Bass",2),pc("Distance",27),pc("Axis",32),pick("Mic","Dynamic|Condenser|Ribbon"),hz("Low cut",25,350,68),hz("High cut",1500,16500,6400),trim(),wet(100)}},
 {Channel,"pv37_channel","Channel EQ","EQUALISER",3,1,{band("Low",0),band("Mid",0),band("High",0),freq(950),res(.8),hz("HP",20,900,30),trim(),wet(100)}},
 {Chorus,"pv37_chorus","Chorus-Ensemble","VOICES",0,1,{rate(.6),depth(53),ms("Delay",2,32,12),fb(12),pick("Mode","Classic|Ensemble|Vibrato",1),phase(120),stereo(110),wet(42)}},
 {Compressor,"pv37_comp","Compressor","DYNAMICS",0,1,{threshold(-22),ratio(4),attack(7),release(120),db("Knee",0,24,6),db("Make-up",-18,24,2),pick("Detector","Peak|RMS"),hz("SC HP",20,1600,25),wet(100)}},
 {Corpus,"pv37_corpus","Corpus","MODAL BODY",0,1,{hz("Tune",35,2000,110),decay(.85),pick("Body","Beam|Plate|String|Tube"),pc("Material",38),pc("Brightness",65),pc("Strike",38),stereo(90),wet(38)}},
 {Delay,"pv37_delay","Delay","STEREO TAPS",0,2,{ms("Time L",1,2000,320),ms("Time R",1,2000,475),fb(39),timeGrid(0),pick("Route","Stereo|Ping Pong|Mono",1),freq(9500),{"R ratio",.25,2,1.5,"x"},wet(32)}},
 {Drum,"pv37_drum","Drum Buss","TRANSIENTS",0,5,{drive(8),pc("Crunch",18),{"Transients",-100,100,14,"%"},hz("Boom Hz",32,135,55),ms("Decay",35,1600,230),pc("Boom",20),freq(15500),trim(-3),wet(86)}},
 {Tube,"pv37_tube","Dynamic Tube","VALVE",0,1,{drive(10),{"Bias",-1,1,.18f},pc("Dynamics",45),attack(8),release(180),colour(),trim(-5),wet(90)}},
 {Echo,"pv37_echo","Echo","TAPE HEADS",0,1,{ms("Time",2,2400,370),fb(55),timeGrid(8),hz("Low cut",20,2800,140),freq(5400),pc("Wow",18),drive(3),pc("Duck",20),stereo(100),wet(38)}},
 {Follower,"pv37_follower","Envelope Follower","MODULATION",0,1,{attack(4),release(170),gain(10),depth(74),mode(),param(),pick("Polarity","Normal|Invert"),pc("Floor",4)}},
 {Three,"pv37_three","EQ Three","ISOLATOR",3,4,{db("Low",-72,12,0),db("Mid",-72,12,0),db("High",-72,12,0),hz("Low / Mid",50,1200,240),hz("Mid / High",1300,15000,2600),pick("Low","On|Kill"),pick("Mid","On|Kill"),pick("High","On|Kill")}},
 {Erosion,"pv37_erosion","Erosion","MODULATED NOISE",0,1,{freq(5600),depth(37),pc("Width",30),pick("Mode","Noise|Wide|Sine"),wet(68)}},
 {FilterDelay,"pv37_fd","Filter Delay","THREE TAPS",1,2,{ms("Time L",1,1600,190),freq(950),db("Level L",-60,6,-3),ms("Time C",1,1600,343),freq(2100),db("Level C",-60,6,-8),ms("Time R",1,1600,447),freq(4300),db("Level R",-60,6,-3),fb(44),res(.95),wet(40)}},
 {Gate,"pv37_gate","Gate","DYNAMICS",0,1,{threshold(-33),db("Range",-96,0,-70),attack(.35),release(85),ms("Hold",0,500,20),db("Hysteresis",0,18,4),pick("Mode","Gate|Duck"),hz("SC HP",20,2400,35),wet(100)}},
 {Glue,"pv37_glue","Glue Compressor","BUS DYNAMICS",0,1,{threshold(-18),ratio(2),attack(24),release(330),db("Range",0,48,12),db("Make-up",-12,24,1),pick("Soft clip","Off|On",1),hz("SC HP",20,1300,80),wet(100)}},
 {Grain,"pv37_grain","Grain Delay","GRAINS",0,1,{ms("Time",2,1500,255),ms("Grain",8,260,52),pc("Spray",23),tune(7),{"Random",0,12,2,"st"},fb(39),timeGrid(0),wet(42)}},
 {Hybrid,"pv37_hybrid","Hybrid Reverb","IR + NETWORK",0,3,{decay(3),ms("Pre-delay",0,260,24),pick("IR","Chamber|Plate|Concrete|Tunnel"),pc("IR / Algo",56),pc("Damping",38),pc("Size",67),stereo(115),wet(35)}},
 {Lfo,"pv37_lfo","LFO","MODULATION",0,1,{rate(1.6f),depth(67),wave(),timeGrid(0),phase(0),mode(),param(),pc("Smooth",14)}},
 {Limiter,"pv37_limiter","Limiter","PEAK CONTROL",0,1,{gain(6),db("Ceiling",-24,0,-1),release(95),ms("Lookahead",0,5,3),pc("Link",100),pick("Knee","Hard|Soft")}},
 {Looper,"pv37_looper","Looper","LOOP MEMORY",1,2,{pick("Length","Manual|1/4|1/2|1 bar|2 bars|4 bars|8 bars",3),pc("Overdub",94),pc("Loop",100),pick("Direction","Forward|Reverse"),pick("Speed","Half|Normal|Double",1),pc("Monitor",75),trim(-4)}},
 {Multiband,"pv37_multi","Multiband Dynamics","CROSSOVER",0,1,{hz("Low / Mid",50,1200,180),hz("Mid / High",1300,13000,2800),threshold(-22),ratio(2.2),band("Low",0),threshold(-18),ratio(2),band("Mid",0),threshold(-24),ratio(2),band("High",0),attack(9),release(150),wet(100)}},
 {Overdrive,"pv37_od","Overdrive","DIODE",0,1,{drive(14),colour(),freq(900),res(.95),pc("Dynamics",30),trim(-4),wet(64)}},
 {Pedal,"pv37_pedal","Pedal","STOMP",1,3,{pick("Circuit","OD|Distort|Fuzz",1),drive(18),band("Bass",0),band("Mid",0),band("Treble",0),pc("Sub",8),trim(-6),wet(75)}},
 {Phaser,"pv37_phaser","Phaser-Flanger","PHASE",1,2,{pick("Mode","Phaser|Flanger|Doubler"),rate(.36),depth(60),fb(48),freq(750),ms("Delay",.1,14,2),phase(135),timeGrid(0),wet(54)}},
 {Redux,"pv37_redux","Redux","QUANTISATION",0,1,{{"Bits",2,24,9,"bit",1},hz("Rate",80,96000,12000),pc("Jitter",5),pc("Dither",4),freq(15000),wet(80)}},
 {Resonators,"pv37_res","Resonators","TUNED BANK",0,1,{hz("Root",35,1400,130.81),decay(1.35),tune(7),tune(12),tune(16),tune(19),pc("Brightness",76),stereo(90),trim(-1),wet(50)}},
 {Reverb,"pv37_verb","Reverb","SPACE",0,1,{decay(2.2),ms("Pre-delay",0,250,15),pc("Size",68),pc("Damping",43),pc("Diffusion",78),hz("Low cut",20,2200,140),hz("High cut",1000,19000,9400),stereo(108),wet(30)}},
 {Roar,"pv37_roar","Roar","MULTISTAGE",0,1,{drive(15),drive(7),drive(4),pick("Stage I","Soft|Hard|Fold"),pick("Stage II","Soft|Hard|Fold",2),pick("Stage III","Soft|Hard|Fold",1),pick("Routing","Serial|Parallel|3 bands"),colour(),fb(15),trim(-8),wet(58)}},
 {Saturator,"pv37_sat","Saturator","TRANSFER",0,1,{drive(6),{"Bias",-1,1,0},pick("Curve","Soft|Hard|Fold|Sine|Tube"),pc("Compensate",60),trim(-2),wet(100)}},
 {Shaper,"pv37_shape","Shaper","BREAKPOINTS",0,1,{rate(1),depth(100),timeGrid(9),mode(),param(),pc("P1",0),pc("P2",18),pc("P3",70),pc("P4",92),pc("P5",100),pc("P6",100),pc("P7",100),pc("P8",88),pc("Smooth",7)}},
 {Shifter,"pv37_shift","Shifter","FREQUENCY",0,1,{{"Shift",-2000,2000,120,"Hz"},tune(7),pick("Mode","Pitch|Frequency|Ring"),{"Fine",-100,100,0,"ct"},rate(.8),depth(0),fb(0),wet(63)}},
 {SpectralRes,"pv37_specres","Spectral Resonator","HARMONICS",0,1,{hz("Root",40,1900,220),decay(1.1),pc("Focus",73),{"Harmonics",1,48,16,"",1},pc("Stretch",0),wet(62)}},
 {SpectralTime,"pv37_spectime","Spectral Time","FFT MEMORY",0,1,{ms("Delay",10,1500,345),fb(53),pc("Spread",55),pick("Freeze","Off|On"),pc("Smear",15),pick("Slope","Up|Down|Random"),wet(54)}},
 {Spectrum,"pv37_spectrum","Spectrum","FFT",0,1,{db("Floor",-120,-36,-96),db("Top",-24,24,0),pc("Average",52),pick("Hold","Off|On"),pick("Channel","Mid|Left|Right|Side"),pick("Scale","Log|Linear"),{"Tilt",-6,6,0,"dB/oct"}}},
 {Tuner,"pv37_tuner","Tuner","INTONATION",0,1,{{"A4",410,470,440,"Hz"},db("Gate",-90,-20,-64),pc("Stability",46),pick("Display","Cents|Strobe"),pick("Source","Mid|Left|Right")}},
 {Utility,"pv37_util","Utility","MID / SIDE",0,1,{stereo(100),{"Balance",-100,100,0,"%"},gain(0),pick("Source","Stereo|Left|Right|Swap|Mid|Side"),pick("Phase","Normal|Invert L|Invert R|Both"),pick("Bass mono","Off|On"),hz("Bass Hz",40,500,120),pick("Mute","Off|On")}},
 {Vinyl,"pv37_vinyl","Vinyl Distortion","GROOVE",0,1,{drive(7),pc("Pinch",25),pc("Crackle",17),pc("Wow",16),pc("Flutter",9),freq(12500),trim(-2),wet(80)}},
 {Vocoder,"pv37_vocoder","Vocoder","CARRIER",1,2,{pick("Carrier","Saw|Noise|External|Pulse"),hz("Pitch",38,900,110),pc("Formant",50),attack(6),release(95),pc("Unvoiced",12),pick("Bands","8|16|24",1),trim(2),wet(100)}}
 };
 return b;
}
}
