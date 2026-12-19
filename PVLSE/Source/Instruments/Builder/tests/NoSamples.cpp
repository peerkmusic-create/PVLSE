#include "../src/Studio.h"
#include <iostream>
using namespace pk;
int main(int argc,char** argv){
    ScopedJuceInitialiser_GUI gui;
    Studio p;
    bool produce=argc==3 && String(argv[2])=="full";
    if(bool(factoryStream("Hardgroove/Kick 1.wav"))!=produce || p.profiles.size()!=1546 || p.sounds.size()!=1546)return 2;
    p.prepareToPlay(48000,128);
    Wave generated;double sr;int ch;
    for(auto g:{"Hardgroove","Industrial","Rumble","Schranz","Rawstyle","Zaag"}){
        p.generate(g,1423);auto a=p.exportAudio(sr,ch);
        p.generate(g,2864);auto b=p.exportAudio(sr,ch);
        for(auto* s:{&a,&a,&b,&b})for(int i=0;i<roundToInt(sr*60./140);i++)generated.push_back(i<(int)s->size()?(*s)[i]:Stereo{});
    }
    if(produce)return writeWave(File(String::fromUTF8(argv[1])),generated,48000)?0:6;
    AudioFormatManager fm;fm.registerBasicFormats();
    if(argc != 2)return 3;
    auto reader = std::unique_ptr<AudioFormatReader>(fm.createReaderFor(File(String::fromUTF8(argv[1]))));
    if(!reader || reader->lengthInSamples != (int64)generated.size() || reader->numChannels != 2 || reader->sampleRate != 48000)return 3;
    AudioBuffer<float> comparison(2, (int)generated.size());
    if(!reader->read(&comparison,0,comparison.getNumSamples(),0,true,true))return 4;
    for(int channel=0; channel<2; ++channel)
        for(int frame=0; frame<comparison.getNumSamples(); ++frame)
            if(comparison.getSample(channel,frame) != generated[frame][channel])return 5;
    std::cout<<"0 factory WAV files present; 1546 profiles. 12 generated patches / 6 styles / 24 beats: both channels equal to the full-bank demo."<<std::endl;
}
