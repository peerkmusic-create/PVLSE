#pragma once
static void runWarpDSPTests(const File& dir,std::function<void(bool,String)> check){
 for(int rate:{44100,48000,96000}){
  AudioBuffer<float> input(2,rate*2);input.clear();double sourceTimes[]{.5,1.,1.5},targetTimes[]{.3,1.4,1.7};
  for(int event=0;event<3;++event)for(int i=0;i<input.getNumSamples();++i){double x=(i/double(rate)-sourceTimes[event])/.005;float sample=float(.6*std::exp(-x*x)*std::cos(2*MathConstants<double>::pi*800*i/rate));input.addSample(0,i,sample);input.addSample(1,i,-sample*.5f);}
  auto source=dir.getChildFile("Warp_Anchors_"+String(rate)+".wav"),destination=dir.getChildFile("Warp_Anchors_"+String(rate)+"_out.wav");editing::write(source,input,rate);
  std::map<size_t,size_t> map{{0,0},{size_t(rate/2),size_t(std::llround(rate*.3))},{size_t(rate),size_t(std::llround(rate*1.4))},{size_t(rate*3/2),size_t(std::llround(rate*1.7))},{size_t(rate*2),size_t(std::llround(rate*2.5))}};std::atomic<float> progress{0};
  bool ok=pvlse::renderWarpAudio(source,destination,map,int64_t(rate*2.5),0,[]{return false;},progress);AudioBuffer<float> output;double sr=0;String error;bool read=ok&&editing::read(destination,output,sr,error);
  check(read&&output.getNumSamples()==int(rate*2.5)&&output.getNumChannels()==2,"Warp percusivo conserva duracion exacta y canales a "+String(rate)+" Hz");
  bool aligned=read,stereo=read;double worst=0;
  if(read)for(double target:targetTimes){int centre=roundToInt(target*rate),at=centre;float peak=0;for(int n=centre-int(rate*.1);n<centre+int(rate*.1);++n)if(std::abs(output.getSample(0,n))>peak){peak=std::abs(output.getSample(0,n));at=n;}
   worst=jmax(worst,std::abs(at/double(rate)-target));aligned&=peak>.45f&&std::abs(at-centre)<=1;
   for(int n=centre-20;n<=centre+20;++n)stereo&=std::abs(output.getSample(1,n)+output.getSample(0,n)*.5f)<1.e-6f;
  }
  Logger::writeToLog("Warp anchor matrix "+String(rate)+" Hz / max error "+String(worst*1000,6)+" ms");
  check(aligned,"Tres ataques Warp quedan anclados con error maximo de una muestra a "+String(rate)+" Hz");check(stereo,"Warp conserva la relacion de fase y amplitud estereo de los ataques a "+String(rate)+" Hz");
  if(rate==48000){for(int mode:{1,2}){auto dest=dir.getChildFile("Warp_Mode_"+String(mode)+".wav");ok=pvlse::renderWarpAudio(source,dest,map,120000,mode,[]{return false;},progress);read=ok&&editing::read(dest,output,sr,error);bool finite=read;
    if(read)for(int ch=0;ch<output.getNumChannels();++ch)for(int n=0;n<output.getNumSamples();++n)finite&=std::isfinite(output.getSample(ch,n));check(finite&&output.getNumSamples()==120000&&output.getMagnitude(0,output.getNumSamples())>.1f,"Modo Warp "+String(mode)+" produce audio finito con la duracion solicitada");}
   auto bad=map;bad[size_t(rate)]=1;check(!pvlse::renderWarpAudio(source,dir.getChildFile("Warp_Invalid.wav"),bad,120000,0,[]{return false;},progress),"Warp rechaza mapas no monotonos");
   auto cancelled=dir.getChildFile("Warp_Cancelled.wav");check(!pvlse::renderWarpAudio(source,cancelled,map,120000,0,[]{return true;},progress)&&!cancelled.existsAsFile(),"Cancelar Warp no publica un archivo incompleto");
   auto bytes=source.getSize();check(!pvlse::renderWarpAudio(source,source,map,120000,0,[]{return false;},progress)&&source.getSize()==bytes,"Warp impide sobrescribir su archivo de origen");
  }
 }
}
