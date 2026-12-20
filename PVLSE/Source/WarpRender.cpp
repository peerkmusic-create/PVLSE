#include "WarpRender.h"
#include <rubberband/RubberBandStretcher.h>
namespace pvlse {
bool renderWarpAudio(const juce::File& source,const juce::File& destination,
 const std::map<size_t,size_t>& anchors,int64_t outputFrames,int mode,
 const std::function<bool()>& cancelled,std::atomic<float>& progress){
 using R=RubberBand::RubberBandStretcher;
 auto fail=[](const char* reason){juce::Logger::writeToLog(juce::String("Warp render failed: ")+reason);return false;};
 juce::AudioFormatManager formats;formats.registerBasicFormats();
 std::unique_ptr<juce::AudioFormatReader> reader(formats.createReaderFor(source));
 if(source==destination||!reader||reader->lengthInSamples<=0||reader->numChannels<1||reader->numChannels>8||outputFrames<=0)return fail("invalid source / destination / length");
 auto sourceFrames=reader->lengthInSamples;int channels=int(reader->numChannels);
 if(anchors.empty()||anchors.rbegin()->first!=size_t(sourceFrames)||anchors.rbegin()->second==0)return fail("invalid last anchor");
 size_t previousIn=0,previousOut=0;
 for(auto [in,out]:anchors){if(in==0){if(out!=0)return false;continue;}if(in<=previousIn||out<=previousOut)return false;previousIn=in;previousOut=out;}
 R::Options options=R::OptionProcessOffline|R::OptionThreadingNever|R::OptionChannelsTogether;
 if(mode==2)options|=R::OptionEngineFiner;
 else if(mode==1)options|=R::OptionEngineFaster|R::OptionDetectorSoft|R::OptionTransientsSmooth;
 else options|=R::OptionEngineFaster|R::OptionDetectorPercussive|R::OptionTransientsCrisp|R::OptionWindowShort;
 R stretch(size_t(reader->sampleRate),size_t(channels),options,double(previousOut)/double(sourceFrames),1.0);
 constexpr int block=4096;stretch.setExpectedInputDuration(size_t(sourceFrames));stretch.setMaxProcessSize(block);
 auto map=anchors;map.erase(0);stretch.setKeyFrameMap(map);
 juce::AudioBuffer<float> input(channels,block),output(channels,block);
 struct ProtectedAttack{int64_t at=0;int radius=0;juce::AudioBuffer<float> audio;};
 std::vector<ProtectedAttack> attacks;
 // Percussive mode preserves an un-stretched grain at every interior anchor.
 // Rubber Band handles the surrounding material; cosine edges join the grain.
 if(mode==0){std::vector<std::pair<size_t,size_t>> points{{0,0}};for(auto pair:map)points.push_back(pair);
  // Protect the very first transient too, including the body of a kick.
  if(points.size()>1 && channels<=2){
     int r=int(std::min(reader->sampleRate*.075,.40*double(std::min(points[1].first,points[1].second))));
     if(r>=2){
        ProtectedAttack a;a.at=0;a.radius=r;a.audio.setSize(channels,2*r+1);a.audio.clear();
        if(!reader->read(&a.audio,r,r+1,0,true,true))return false;
        attacks.push_back(std::move(a));
     }
  }
  for(size_t i=1;i+1<points.size();++i){auto [in,out]=points[i];auto before=points[i-1],after=points[i+1];
   int radius=int(std::min(double(reader->sampleRate*.075),.4*double(std::min({in-before.first,after.first-in,out-before.second,after.second-out}))));
   if(radius<2)continue;ProtectedAttack attack;attack.at=int64_t(out);attack.radius=radius;attack.audio.setSize(channels,2*radius+1);
   if(!reader->read(&attack.audio,0,2*radius+1,int64_t(in)-radius,true,true))return false;attacks.push_back(std::move(attack));
  }
 }
 for(int64_t pos=0;pos<sourceFrames;){
  if(cancelled())return false;int n=int(std::min<int64_t>(block,sourceFrames-pos));
  if(!reader->read(&input,0,n,pos,true,true))return false;
  stretch.study(input.getArrayOfReadPointers(),size_t(n),pos+n==sourceFrames);pos+=n;progress=.35f*float(double(pos)/sourceFrames);
 }
 if(destination.getParentDirectory().createDirectory().failed())return fail("cannot create render directory");
 destination.deleteFile();auto stream=destination.createOutputStream();if(!stream)return fail("cannot open render output");
 juce::WavAudioFormat format;std::unique_ptr<juce::AudioFormatWriter> writer(format.createWriterFor(stream.get(),reader->sampleRate,unsigned(channels),32,{},0));
 if(!writer)return fail("cannot create WAV writer");stream.release();int64_t written=0;bool ok=true;
 auto drain=[&]{while(stretch.available()>0){
  if(cancelled()){ok=false;return;}
  int count=int(stretch.retrieve(output.getArrayOfWritePointers(),size_t(std::min(block,stretch.available()))));if(count<=0){ok=false;return;}
  int keep=int(std::min<int64_t>(count,std::max<int64_t>(0,outputFrames-written)));
  for(auto& attack:attacks){if(attack.at+attack.radius<written)continue;if(attack.at-attack.radius>=written+keep)break;
   auto left=std::max<int64_t>(written,attack.at-attack.radius),right=std::min<int64_t>(written+keep,attack.at+attack.radius+1);
   for(auto at=left;at<right;++at){double distance=std::abs(double(at-attack.at))/attack.radius;float weight=distance<=.65?1.f:float(.5+.5*std::cos(juce::MathConstants<double>::pi*(distance-.65)/.35));
    for(int ch=0;ch<channels;++ch){int dst=int(at-written),src=int(at-attack.at)+attack.radius;output.setSample(ch,dst,output.getSample(ch,dst)*(1-weight)+attack.audio.getSample(ch,src)*weight);}
   }
  }
  if(keep&&!writer->writeFromAudioSampleBuffer(output,0,keep)){ok=false;return;}written+=keep;
 }};
 for(int64_t pos=0;pos<sourceFrames&&ok;){
  if(cancelled()){ok=false;break;}int n=int(std::min<int64_t>(block,sourceFrames-pos));
  if(!reader->read(&input,0,n,pos,true,true)){ok=false;break;}
  stretch.process(input.getArrayOfReadPointers(),size_t(n),pos+n==sourceFrames);pos+=n;drain();progress=.35f+.65f*float(double(pos)/sourceFrames);
 }
 if(ok)drain();
 // Offline output must be complete. Only extend deliberately beyond the mapped source end.
 if(ok&&written<std::min<int64_t>(outputFrames,int64_t(previousOut))-1){juce::Logger::writeToLog("Warp incomplete: "+juce::String(written)+" / "+juce::String(outputFrames)+" / mapped "+juce::String(int64_t(previousOut)));ok=false;}
 if(ok&&written<outputFrames){output.clear();while(written<outputFrames&&ok){int n=int(std::min<int64_t>(block,outputFrames-written));ok=!cancelled()&&writer->writeFromAudioSampleBuffer(output,0,n);written+=n;}}
 writer.reset();if(!ok){destination.deleteFile();fail("processing or cancellation");}return ok;
}
}
