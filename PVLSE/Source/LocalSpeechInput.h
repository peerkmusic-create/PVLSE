#pragma once
#include <juce_audio_formats/juce_audio_formats.h>
#include "VoiceTranscription.h"

// Included in VoiceInput.cpp, where the Windows waveform API is available.
namespace localSpeech {
class DefaultMic {
    struct Slot { WAVEHDR header{}; std::array<int16_t,320> samples{}; bool prepared=false; };
    HWAVEIN input=nullptr;
    std::array<Slot,12> buffers;
    size_t next=0;
public:
    bool open(){
        WAVEFORMATEX fmt{};fmt.wFormatTag=WAVE_FORMAT_PCM;fmt.nChannels=1;
        fmt.nSamplesPerSec=16000;fmt.wBitsPerSample=16;fmt.nBlockAlign=2;fmt.nAvgBytesPerSec=32000;
        if(waveInOpen(&input,WAVE_MAPPER,&fmt,0,0,CALLBACK_NULL)!=MMSYSERR_NOERROR)return false;
        for(auto& slot:buffers){
            auto& h=slot.header;h.lpData=reinterpret_cast<char*>(slot.samples.data());h.dwBufferLength=sizeof(slot.samples);
            if(waveInPrepareHeader(input,&h,sizeof(h))!=MMSYSERR_NOERROR)return false;
            slot.prepared=true;
            if(waveInAddBuffer(input,&h,sizeof(h))!=MMSYSERR_NOERROR)return false;
        }
        return waveInStart(input)==MMSYSERR_NOERROR;
    }
    int read(int16_t* out){
        auto& slot=buffers[next];auto& h=slot.header;
        if(!(h.dwFlags&WHDR_DONE))return 0;
        auto count=static_cast<int>(h.dwBytesRecorded/2);
        std::copy_n(slot.samples.data(),count,out);
        if(waveInAddBuffer(input,&h,sizeof(h))!=MMSYSERR_NOERROR)return -1;
        next=(next+1)%buffers.size();return count;
    }
    ~DefaultMic(){if(input){waveInReset(input);for(auto& b:buffers)if(b.prepared)waveInUnprepareHeader(input,&b.header,sizeof(WAVEHDR));waveInClose(input);}}
};
class Phrase {
public:
    std::vector<int16_t> audio,lead;
    int quiet=0,voiced=0;
    bool push(const int16_t* block,int n){
        double power=0;for(int i=0;i<n;++i)power+=double(block[i])*block[i];
        const bool active=power>n*92.*92.;
        if(audio.empty()&&!active){lead.insert(lead.end(),block,block+n);if(lead.size()>4480)lead.erase(lead.begin(),lead.end()-4480);return false;}
        if(audio.empty())audio.swap(lead);
        audio.insert(audio.end(),block,block+n);
        if(active){quiet=0;voiced+=n;}else quiet+=n;
        return quiet>=12000 || audio.size()>=320000;
    }
    void clear(){audio.clear();lead.clear();quiet=voiced=0;}
};
static bool writeWav(const juce::File& wav,const std::vector<int16_t>& data){
    juce::WavAudioFormat fmt;auto stream=wav.createOutputStream();
    if(!stream)return false;
    std::unique_ptr<juce::AudioFormatWriter> writer(fmt.createWriterFor(stream.release(),16000,1,16,{},0));
    if(!writer)return false;
    juce::AudioBuffer<float> buffer(1,int(data.size()));
    for(size_t i=0;i<data.size();++i)buffer.setSample(0,int(i),data[i]/32768.f);
    return writer->writeFromAudioSampleBuffer(buffer,0,buffer.getNumSamples());
}
}
