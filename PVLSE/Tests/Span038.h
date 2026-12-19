{
  juce::PluginDescription real;
  real.name="SPAN";real.manufacturerName="Voxengo";real.pluginFormatName="VST3";
  bool correct=voxSpan::matches(real);
  real.name="SPAN Plus";correct&=!voxSpan::matches(real);
  real.name="SpanK";correct&=!voxSpan::matches(real);
  real.name="SPAN";real.manufacturerName="Other";correct&=!voxSpan::matches(real);
  check(correct,"Selector de Voxengo SPAN VST3");
  bool removed=true;
  for(auto& q:browser.shown)removed&=!q.name.startsWith("SC ");
  check(removed,"Efectos de audio sin prefijo SC");
 #if JUCE_WINDOWS
  int spans=0,schall=0;
  for(auto& q:browser.shown){if(q.type==voxSpan::type)++spans;if(q.name=="SCHALL&RAUM")++schall;}
  check(spans==1&&schall==1,"SPAN y SCHALL&RAUM en Efectos de audio");
 #endif
  auto source=std::make_unique<voxSpan::Tap>();source->rate=48000;
  SpanDock dock(*source,[]{},[]{return String();});
  juce::AudioBuffer<float> tone(2,8192);
  for(int i=0;i<8192;++i){
    const float s=.5f*std::sin(juce::MathConstants<double>::twoPi*171*i/8192.);
    tone.setSample(0,i,s);tone.setSample(1,i,-s);
  }
  for(int j=0;j<8192;j+=256)source->push(tone,j,256);
  auto db=dock.analyseForTest(171);
  check(std::abs(db+6.0206f)<.03f,"Panel SPAN / tono en contrafase a -6.02 dBFS");
  source->push(sig,0,8192);dock.analyseForTest(10);photo(dock,"SPAN_Dock");
}
