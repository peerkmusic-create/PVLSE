#include "../Plugin.cpp"
#include <cstdio>
#undef NDEBUG
#include <cassert>
int main(int argc, char**) {
 ScopedJuceInitialiser_GUI init;
 auto plugin=std::make_unique<Rave>();
 if (argc == 1) {
 for(double rate:{44100.,48000.,96000.,192000.}) {
  plugin->setRateAndBufferSizeDetails(rate,256);plugin->prepareToPlay(rate,256);
  for(int preset=0;preset<20;++preset) {
   plugin->setCurrentProgram(preset);AudioBuffer<float> buffer(2,256);MidiBuffer midi;
   double energy=0;
   for(int block=0;block<80;++block) {
    midi.clear();if(block==0)midi.addEvent(MidiMessage::noteOn(1,60,.8f),17);
    if(block==50)midi.addEvent(MidiMessage::noteOff(1,60),103);
    plugin->processBlock(buffer,midi);
    for(int channel=0;channel<2;++channel)for(int i=0;i<256;++i) {
     float sample=buffer.getSample(channel,i);assert(std::isfinite(sample)&&std::abs(sample)<=1);energy+=sample*sample;
    }
   }
   assert(energy>0.01);
  }
  printf("PASS processed bank at %.0f Hz\n",rate);
 }
 plugin->setRateAndBufferSizeDetails(48000,256);plugin->prepareToPlay(48000,256);plugin->setCurrentProgram(0);plugin->set("sequence",1);
 AudioBuffer<float> buffer(2,256);MidiBuffer midi;
 for(int i=0;i<900;++i) {
  midi.clear();if(i==0)midi.addEvent(MidiMessage::noteOn(1,60,.8f),0);plugin->processBlock(buffer,midi);
 }
 assert(plugin->displayStep>=0);
 plugin->set("l3_gain",.5);plugin->set("l3_reverse",1);plugin->set("s7_pitch",12);
 auto audioFile=File::getCurrentWorkingDirectory().getChildFile("rave/20_Presets_preview.wav");
 assert(plugin->importFile(3,audioFile).isEmpty());
 MemoryBlock state;plugin->getStateInformation(state);
 auto restored=std::make_unique<Rave>();restored->setStateInformation(state.getData(),int(state.getSize()));
 assert(restored->value("l3_gain")==.5f&&restored->value("l3_reverse")==1&&restored->value("s7_pitch")==12);
 assert(restored->engine.imported[3].left==plugin->engine.imported[3].left);
 assert(restored->engine.imported[3].right==plugin->engine.imported[3].right);
 puts("PASS sequence, import and state roundtrip including audio");
 }
 plugin->set("sequence",0);plugin->setCurrentProgram(0);
 std::unique_ptr<AudioProcessorEditor> editor(plugin->createEditor());
 auto image=editor->createComponentSnapshot(editor->getLocalBounds());
 FileOutputStream output(File::getCurrentWorkingDirectory().getChildFile("rave/interface.png"));PNGImageFormat png;output.setPosition(0);output.truncate();
 assert(png.writeImageToStream(image,output));
 for(int i=0;i<editor->getNumChildComponents();++i) {
  auto* button=dynamic_cast<TextButton*>(editor->getChildComponent(i));
  if(button&&button->getButtonText()=="SEQUENCE")button->onClick();
 }
 auto second=editor->createComponentSnapshot(editor->getLocalBounds());
 FileOutputStream output2(File::getCurrentWorkingDirectory().getChildFile("rave/sequence.png"));output2.setPosition(0);output2.truncate();assert(png.writeImageToStream(second,output2));
 puts("PASS editor snapshots");
}
