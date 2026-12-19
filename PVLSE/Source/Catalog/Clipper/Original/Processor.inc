class Processor : public juce::AudioProcessor {
public:
 juce::AudioProcessorValueTreeState state;ignite::Engine engine;
 juce::SmoothedValue<float> drive,knee,output,active,comp,delta;
 std::atomic<float> reduction{0},peak{0};
 Processor():AudioProcessor(BusesProperties().withInput("Entrada",juce::AudioChannelSet::stereo(),true).withOutput("Salida",juce::AudioChannelSet::stereo(),true)),state(*this,nullptr,"MYCLIPPER",{
 std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"fire",1},"Encendido",false),
 std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"drive",1},"Intensidad",juce::NormalisableRange<float>(0,24,.01f),6),
 std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"knee",1},"Suavidad",juce::NormalisableRange<float>(0,100,.1f),0),
 std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"output",1},"Salida",juce::NormalisableRange<float>(-24,6,.01f),-1),
 std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"comp",1},"Compensar drive",true),
 std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"delta",1},"Escuchar delta",false)}){setLatencySamples(ignite::latency);}
 float value(const char* id)const{return state.getRawParameterValue(id)->load();}
 const juce::String getName()const override{return "My Clipper";}
 bool acceptsMidi()const override{return false;}bool producesMidi()const override{return false;}
 double getTailLengthSeconds()const override{return getSampleRate()>0?128./getSampleRate():.003;}
 int getNumPrograms()override{return 1;}int getCurrentProgram()override{return 0;}void setCurrentProgram(int)override{}
 const juce::String getProgramName(int)override{return {}; }void changeProgramName(int,const juce::String&)override{}
 bool isBusesLayoutSupported(const BusesLayout& l)const override{return (l.getMainInputChannelSet()==juce::AudioChannelSet::mono()||l.getMainInputChannelSet()==juce::AudioChannelSet::stereo())&&l.getMainInputChannelSet()==l.getMainOutputChannelSet();}
 void prepareToPlay(double sr,int)override{
  engine.reset();for(auto* s:{&drive,&knee,&output,&active,&comp,&delta})s->reset(sr,.03);
  drive.setCurrentAndTargetValue(juce::Decibels::decibelsToGain(value("drive")));knee.setCurrentAndTargetValue(value("knee")/100);
  output.setCurrentAndTargetValue(juce::Decibels::decibelsToGain(value("output")));active.setCurrentAndTargetValue(value("fire"));comp.setCurrentAndTargetValue(value("comp"));delta.setCurrentAndTargetValue(value("delta"));
  reduction.store(0);peak.store(0);setLatencySamples(ignite::latency);
 }
 void releaseResources()override{}
 void process(juce::AudioBuffer<float>& b,bool bypass){
  juce::ScopedNoDenormals noDenormals;
  drive.setTargetValue(juce::Decibels::decibelsToGain(value("drive")));knee.setTargetValue(value("knee")/100);output.setTargetValue(juce::Decibels::decibelsToGain(value("output")));
  active.setTargetValue(bypass?0:value("fire"));comp.setTargetValue(value("comp"));delta.setTargetValue(value("delta"));
  float gr=0,pk=0;
  for(int n=0;n<b.getNumSamples();++n){float d=drive.getNextValue(),k=knee.getNextValue(),o=output.getNextValue(),on=active.getNextValue(),c=comp.getNextValue(),de=delta.getNextValue();float gain=(1-c)+c/d;
   for(int ch=0;ch<b.getNumChannels();++ch){auto r=engine.tick(ch,b.getSample(ch,n),d,k);float wet=(r.wet*(1-de)+r.delta*de)*gain*o;float y=r.dry*(1-on)+wet*on;b.setSample(ch,n,y);gr=std::max(gr,r.reduction*on);pk=std::max(pk,std::abs(y));}
  }
  float old=reduction.load();while(old<gr&&!reduction.compare_exchange_weak(old,gr)){}
  old=peak.load();while(old<pk&&!peak.compare_exchange_weak(old,pk)){}
 }
 void processBlock(juce::AudioBuffer<float>& b,juce::MidiBuffer&)override{process(b,false);}
 void processBlockBypassed(juce::AudioBuffer<float>& b,juce::MidiBuffer&)override{process(b,true);}
 bool hasEditor()const override{return true;}juce::AudioProcessorEditor* createEditor()override{return new Editor(*this);}
 void getStateInformation(juce::MemoryBlock& dest)override{auto x=state.copyState().createXml();copyXmlToBinary(*x,dest);}
 void setStateInformation(const void* data,int size)override{if(auto x=getXmlFromBinary(data,size))if(x->hasTagName("MYCLIPPER"))state.replaceState(juce::ValueTree::fromXml(*x));}
};
