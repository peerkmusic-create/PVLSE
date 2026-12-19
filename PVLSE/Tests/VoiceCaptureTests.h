#pragma once
inline void runVoiceCaptureTests(std::function<void(bool,juce::String)> check) {
    for (double rate : {44100.0,48000.0,96000.0}) {
        auto source=std::make_shared<VoiceCapture>(1,rate,"SSL / Entrada 2");
        juce::BigInteger active;active.setBit(0);active.setBit(1);
        source->configure(active,rate);source->armed=true;
        VoicePcmReader reader(source);
        check(reader.valid(),juce::String::fromUTF8("Conversión mono de entrada a 16 kHz a ")+juce::String(rate,0)+" Hz");
        if (!reader.valid()) continue;
        std::array<float,256> left{},right{},output{};
        const float* inputs[]={left.data(),right.data()}; float* outputs[]={output.data()};
        std::vector<uint8_t> bytes; bool silent=true;
        for (int position=0;position<static_cast<int>(rate);position+=256) {
            const int count=std::min(256,static_cast<int>(rate)-position);
            for (int i=0;i<count;++i) {
                left[i]=0.8f*std::sin((position+i)*2*juce::MathConstants<double>::pi*127/rate);
                right[i]=0.25f*std::sin((position+i)*2*juce::MathConstants<double>::pi*600/rate);
            }
            output.fill(1);
            source->audioDeviceIOCallbackWithContext(inputs,2,outputs,1,count,{});
            silent &= std::all_of(output.begin(),output.begin()+count,[](float s){return s==0;});
            uint8_t tmp[121];
            while (auto n=reader.read(tmp,sizeof(tmp))) bytes.insert(bytes.end(),tmp,tmp+n);
        }
        // Check the channel and sample clock at the same PCM boundary used by SAPI.
        int crossings=0;int16_t last=0,maxAmp=0;
        for(size_t i=0;i+1<bytes.size();i+=2) {
            int16_t sample;std::memcpy(&sample,bytes.data()+i,2);
            if(last<=0&&sample>0)++crossings;
            last=sample;maxAmp=std::max(maxAmp,sample);
        }
        const double seconds=bytes.size()/32000.0;
        check(seconds>.85 && seconds<=1.01 && std::abs(crossings/seconds-600)<4 && maxAmp>7900 && maxAmp<8650,
              "Entrada 2 conserva tono y ganancia a "+juce::String(rate,0)+" Hz hasta la entrada del reconocedor");
        check(silent && source->frames==static_cast<uint64_t>(rate) && source->peak.load()>.24f && source->peak.load()<.26f,
              juce::String::fromUTF8("El medidor sigue el canal del micro y su contribución a la salida es silencio"));
        source->audioDeviceStopped();uint8_t v[10];
        check(source->closed && reader.read(v,sizeof(v))==0,"Al detener el dispositivo se cierra la lectura PCM");
    }
    juce::BigInteger onlySecond;onlySecond.setBit(1);
    auto source=std::make_shared<VoiceCapture>(1,48000,"Entrada 2");
    source->configure(onlySecond,48000);source->armed=true;
    std::array<float,8> signal{};signal.fill(.5f);
    const float* inputs[]={signal.data()};
    source->audioDeviceIOCallbackWithContext(inputs,1,nullptr,0,8,{});
    std::array<float,8> recovered{};
    check(source->read(recovered.data(),8)==8&&recovered==signal,
          "Con solo la segunda entrada activa se lee su canal ASIO compacto");
    auto absent=std::make_shared<VoiceCapture>(0,48000,"Entrada 1");
    absent->configure(onlySecond,48000);
    check(absent->closed,juce::String::fromUTF8("Una entrada deshabilitada no se sustituye por otro micrófono"));
}
