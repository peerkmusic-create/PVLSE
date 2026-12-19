#pragma once
// The dock is PVLSE's input preview. The full editor is the real Voxengo VST3.
class SpanDock final:public juce::Component,private juce::Timer {
    static constexpr int order=13,N=1<<order;
    voxSpan::Tap& tap;
    std::function<String()> state;
    dsp::FFT fft{order};
    std::array<float,N> l{},r{},window{};
    std::array<float,2*N> work{};
    std::array<float,N/2+1> power{},hold{};
    int pos=0,mode=0;
    float level[2]{-96,-96},corr=0,rate=44100;
    TextButton channels{"L + R"},freeze{"FREEZE"},peaks{"MAX"},open{"VOXENGO SPAN"};
    Rectangle<float> plot{36,40,434,145};
    float cursor=-1;
    String status;
    double last=0;
    float hz(float fraction)const{
        return 20.f*std::pow(jmin(20000.f,rate*.5f)/20.f,fraction);
    }
    float bin(float f)const{return jlimit(0.f,float(N/2),N*f/rate);}
    float y(float db)const{return plot.getBottom()-plot.getHeight()*jlimit(0.f,1.f,(db+96.f)/96.f);}
    void update(){
        const auto now=Time::getMillisecondCounterHiRes();
        status=state();
        const int ready=tap.fifo.getNumReady();
        if(ready){
            auto block=tap.fifo.read(ready);
            block.forEach([&](int i){
                l[pos]=tap.l[i];r[pos]=tap.r[i];pos=(pos+1)&(N-1);
            });
            last=now;
        }
        if(freeze.getToggleState())return;
        if(!ready && now-last>220){l.fill(0);r.fill(0);}
        rate=float(jmax(8000.,tap.rate.load()));
        double a=0,b=0,c=0;float pk[2]={0,0};
        for(int i=0;i<N;++i){
            a+=l[i]*l[i];b+=r[i]*r[i];c+=l[i]*r[i];
            pk[0]=jmax(pk[0],std::abs(l[i]));pk[1]=jmax(pk[1],std::abs(r[i]));
        }
        for(int ch=0;ch<2;++ch)level[ch]=jmax(level[ch]-2.0f,Decibels::gainToDecibels(pk[ch],-96.f));
        corr=a*b>1e-18?jlimit(-1.f,1.f,float(c/std::sqrt(a*b))):0.f;
        for(int ch=0;ch<(mode==0?2:1);++ch){
            for(int i=0;i<N;++i){
                int j=(i+pos)&(N-1);
                float v=mode==3?.5f*(l[j]+r[j]):mode==4?.5f*(l[j]-r[j]):(mode==2||ch==1?r[j]:l[j]);
                work[i]=v*window[i];
            }
            fft.performFrequencyOnlyForwardTransform(work.data(),true);
            for(int i=0;i<=N/2;++i){
                const float amplitude=work[i]*(4.f/N);
                if(ch==0)power[i]=0;
                power[i]+=amplitude*amplitude*(mode==0?.5f:1.f);
            }
        }
        for(int i=0;i<=N/2;++i){
            power[i]=Decibels::gainToDecibels(std::sqrt(power[i]),-96.f);
            if(peaks.getToggleState())hold[i]=jmax(hold[i],power[i]);
        }
    }
    void timerCallback()override{
        if(!isShowing()){tap.fifo.finishedRead(tap.fifo.getNumReady());return;}
        update();repaint();
    }
public:
    SpanDock(voxSpan::Tap& source,std::function<void()> launch,std::function<String()> error)
      :tap(source),state(std::move(error)){
        for(int i=0;i<N;++i)window[i]=.5f-.5f*std::cos(MathConstants<float>::twoPi*i/N);
        power.fill(-96);hold.fill(-96);
        setSize(531,230);setComponentID("pvlse-span-dock");
        for(auto* button:{&channels,&freeze,&peaks,&open})addAndMakeVisible(button);
        channels.setBounds(154,6,67,23);freeze.setBounds(225,6,64,23);peaks.setBounds(293,6,50,23);open.setBounds(383,6,141,23);
        open.onClick=std::move(launch);
        channels.onClick=[this]{
            const char* names[]={"L + R","L","R","MID","SIDE"};
            mode=(mode+1)%5;channels.setButtonText(names[mode]);hold.fill(-96);freeze.setToggleState(false,dontSendNotification);
        };
        peaks.setClickingTogglesState(true);freeze.setClickingTogglesState(true);
        peaks.onClick=[this]{hold.fill(-96);};
        tap.readers.fetch_add(1);startTimerHz(25);
    }
    ~SpanDock()override{stopTimer();tap.readers.fetch_sub(1);}
    void mouseMove(const MouseEvent& e)override{cursor=plot.contains(e.position)?(e.position.x-plot.getX())/plot.getWidth():-1.f;repaint();}
    void mouseExit(const MouseEvent&)override{cursor=-1;repaint();}
    void mouseDoubleClick(const MouseEvent&)override{hold.fill(-96);}
    float analyseForTest(int k){update();return power.at(size_t(k));}
    void paint(Graphics& g)override{
        g.fillAll(palette::panel);
        g.setColour(palette::text);g.setFont(Font(12,Font::bold));g.drawText("PVLSE   /   FFT 8192",10,5,140,24,Justification::centredLeft);
        g.setColour(palette::ink);g.fillRect(plot);
        g.setFont(10);
        for(int db=0;db>=-96;db-=16){
            float val=y(float(db));g.setColour(palette::line.withAlpha(.6f));g.drawHorizontalLine(roundToInt(val),plot.getX(),plot.getRight());
            g.setColour(palette::dim);g.drawText(String(db),4,roundToInt(val)-6,26,12,Justification::centredRight);
        }
        for(int f:{20,30,40,50,60,70,80,90,100,200,300,400,500,600,700,800,900,1000,2000,3000,4000,5000,6000,7000,8000,9000,10000,20000}){
            if(f>hz(1)+.1f)continue;
            int x=roundToInt(plot.getX()+plot.getWidth()*std::log(f/20.f)/std::log(hz(1)/20.f));
            bool major=String("125").containsChar(String(f)[0]);
            g.setColour(palette::line.withAlpha(major?.7f:.24f));g.drawVerticalLine(x,plot.getY(),plot.getBottom());
            if(major){g.setColour(palette::dim);g.drawText(f>=1000?String(f/1000)+"k":String(f),x-14,187,28,15,Justification::centred);}
        }
        auto trace=[&](auto& values,bool max){
            Path line;
            for(int i=0;i<=434;++i){
                float k=bin(hz(i/434.f));
                int first=int(k),end=int(bin(hz(jmin(434,i+1)/434.f)));
                float db=jmap(k-first,values[first],values[jmin(N/2,first+1)]);
                if(end>first)for(int j=first;j<end;++j)db=jmax(db,values[j]);
                if(i==0)line.startNewSubPath(plot.getX(),y(db));else line.lineTo(plot.getX()+i,y(db));
            }
            if(!max){
                auto fill=line;fill.lineTo(plot.getBottomRight());fill.lineTo(plot.getBottomLeft());fill.closeSubPath();
                g.setColour(palette::accent.withAlpha(.13f));g.fillPath(fill);
            }
            g.setColour(max?palette::blue:palette::accent);g.strokePath(line,PathStrokeType(max?1.f:1.55f));
        };
        if(peaks.getToggleState())trace(hold,true);trace(power,false);
        for(int ch=0;ch<2;++ch){
            int x=487+ch*20;
            g.setColour(palette::ink);g.fillRect(x,40,12,145);
            g.setColour(level[ch]>=0?palette::orange:palette::accent);g.fillRect(float(x),y(level[ch]),12.f,plot.getBottom()-y(level[ch]));
            g.setColour(palette::text);g.drawText(ch?"R":"L",x,188,12,13,Justification::centred);
        }
        g.setColour(palette::ink);g.fillRect(0,204,getWidth(),26);g.setColour(palette::text);g.setFont(11);
        if(status.isNotEmpty()){g.drawFittedText(status,8,207,515,20,Justification::centredLeft,1);return;}
        String readout="IN   "+String(rate/1000.f,1)+" kHz";
        if(cursor>=0){
            float f=hz(cursor),db=power[roundToInt(bin(f))];
            g.setColour(palette::text.withAlpha(.8f));g.drawVerticalLine(roundToInt(plot.getX()+plot.getWidth()*cursor),plot.getY(),plot.getBottom());
            readout=String(f,1)+" Hz    "+String(db,1)+" dBFS";
        }
        g.setColour(palette::text);g.drawText(readout,10,205,177,23,Justification::centredLeft);
        g.drawText("CORR   "+String(corr,2),195,205,100,23,Justification::centredLeft);
        g.drawText("L   "+String(level[0],1)+"    R   "+String(level[1],1)+"  dBFS",310,205,209,23,Justification::centredRight);
    }
};
