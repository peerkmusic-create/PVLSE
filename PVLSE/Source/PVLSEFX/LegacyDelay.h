// Retain IDs, automation and the original equal-power mix for saved sessions.
class ExtendedDelay final : public te::DelayPlugin {
    std::array<CachedValue<float>,5> stored;
    std::array<te::AutomatableParameter::Ptr,5> controls;
    AudioBuffer<float> ring;
    int pos=0;
    float low[2]{};
    double sr=48000;
public:
    explicit ExtendedDelay(te::PluginCreationInfo info):te::DelayPlugin(info) {
        const char* names[]={"Time L (ms)","R ratio","Sync","Ping Pong","Low pass (Hz)"};
        float lo[]={1,.25f,0,0,40}, hi[]={4000,2,6,1,22000};
        float defaults[]={float(lengthMs.get()),1,0,0,22000};
        for(int i=0;i<5;i++){
            String key="pvDelay"+String(i);
            stored[i].referTo(state,Identifier(key),getUndoManager(),defaults[i]);
            controls[i]=addParam(key,names[i],NormalisableRange<float>(lo[i],hi[i],i==1?.01f:1.f,i==4?.3f:1.f));
            controls[i]->attachToCurrentValue(stored[i]);
        }
        controls[2]->valueToStringFunction=[](float v){return StringArray{"Free","1/16","1/8T","1/8","1/8D","1/4","1/2"}[jlimit(0,6,roundToInt(v))];};
        controls[3]->valueToStringFunction=[](float v){return String(v>=.5f?"On":"Off");};
    }
    ~ExtendedDelay() override {for(auto& p:controls)p->detachFromCurrentValue();}
    void restorePluginStateFromValueTree(const ValueTree& t) override {
        te::DelayPlugin::restorePluginStateFromValueTree(t);
        for(int i=0;i<5;i++){
            Identifier key("pvDelay"+String(i));
            if(t.hasProperty(key))stored[i]=float(t[key]);
            else if(!i)stored[i]=float(lengthMs.get());
            controls[i]->updateFromAttachedValue();
        }
    }
    void initialise(const te::PluginInitialisationInfo& setup)override{
        sr=setup.sampleRate;
        ring.setSize(2,int(8*sr)+1);
        reset();
    }
    void reset()override{pos=0;low[0]=low[1]=0;ring.clear();}
    void deinitialise()override{ring.setSize(0,0);}
    double getTailLength()const override{return 12;}
    void applyToBuffer(const te::PluginRenderContext& ctx)override {
        if(!ctx.destBuffer||!ring.getNumSamples()||!ctx.destBuffer->getNumChannels())return;
        ScopedNoDenormals denormals;
        auto val=[&](int i){return controls[i]->getCurrentValue();};
        const int sync=jlimit(0,6,roundToInt(val(2)));
        constexpr double beats[]={0,.25,1./3,.5,.75,1,2};
        double seconds=sync?60*beats[sync]/jmax(1.,double(edit.tempoSequence.getBpmAt(ctx.editTime.getStart()))):val(0)*.001;
        const int n=ring.getNumSamples();
        int delay[]={jlimit(1,n-1,int(seconds*sr)),jlimit(1,n-1,int(seconds*sr*val(1)))};
        float db=feedbackDb->getCurrentValue();
        float gain=db>getMinDelayFeedbackDb()?Decibels::decibelsToGain(db):0.f;
        const te::AudioFadeCurve::CrossfadeLevels mix(mixProportion->getCurrentValue());
        float a=val(4)>=21999?1.f:1.f-std::exp(-6.2831853f*val(4)/float(sr));
        bool stereo=ctx.destBuffer->getNumChannels()>1, ping=stereo&&val(3)>=.5f;
        auto* l=ctx.destBuffer->getWritePointer(0,ctx.bufferStartSample);
        auto* r=stereo?ctx.destBuffer->getWritePointer(1,ctx.bufferStartSample):l;
        auto* x=ring.getWritePointer(0);auto* y=ring.getWritePointer(1);
        for(int i=0;i<ctx.bufferNumSamples;i++){
            float u=x[(pos+n-delay[0])%n],v=y[(pos+n-delay[1])%n];
            low[0]=a==1?u:low[0]+a*(u-low[0]);
            low[1]=a==1?v:low[1]+a*(v-low[1]);
            x[pos]=(ping?.5f*(l[i]+r[i]):l[i])+gain*low[ping?1:0];
            y[pos]=(ping?0.f:r[i])+gain*low[ping?0:1];
            l[i]=mix.gain2*l[i]+mix.gain1*low[0];
            if(stereo)r[i]=mix.gain2*r[i]+mix.gain1*low[1];
            if(++pos==n)pos=0;
        }
    }
};
