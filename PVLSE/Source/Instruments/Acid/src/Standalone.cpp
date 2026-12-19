#include "Processor.h"
#include <juce_audio_utils/juce_audio_utils.h>
#include <iostream>
using namespace juce;

class PeerkStandaloneContent final:public Component,private Timer{
public:
 PeerkProcessor processor;AudioDeviceManager devices;AudioProcessorPlayer player;
 std::unique_ptr<AudioProcessorEditor>editor;TextButton audioSettings{"AUDIO / MIDI"};Label status;Component::SafePointer<DialogWindow>settingsWindow;bool liveAudio=false;
 explicit PeerkStandaloneContent(bool useDevice):liveAudio(useDevice){
  editor.reset(processor.createEditor());addAndMakeVisible(*editor);addAndMakeVisible(audioSettings);addAndMakeVisible(status);status.setColour(Label::textColourId,Colour(0xffebe8de));
  audioSettings.onClick=[this]{if(settingsWindow){settingsWindow->toFront(true);return;}auto*panel=new AudioDeviceSelectorComponent(devices,0,0,2,2,true,false,true,false);panel->setSize(620,470);DialogWindow::LaunchOptions o;o.content.setOwned(panel);o.dialogTitle="Peerk Acid Engine / Audio y MIDI";o.dialogBackgroundColour=Colour(0xff1a1c1d);o.useNativeTitleBar=false;o.componentToCentreAround=this;settingsWindow=o.launchAsync();};
  player.setProcessor(&processor);
  if(liveAudio){devices.initialise(0,2,nullptr,true);devices.addAudioCallback(&player);devices.addMidiInputDeviceCallback({},&player);timerCallback();startTimerHz(2);}else status.setText("STANDALONE / Prueba de integracion",dontSendNotification);
  setSize(1120,942);
 }
 ~PeerkStandaloneContent()override{stopTimer();if(settingsWindow)delete settingsWindow.getComponent();if(liveAudio){devices.removeMidiInputDeviceCallback({},&player);devices.removeAudioCallback(&player);}player.setProcessor(nullptr);editor.reset();devices.closeAudioDevice();}
 void resized()override{if(!editor)return;status.setBounds(18,5,getWidth()-195,34);audioSettings.setBounds(getWidth()-170,7,151,31);int w=std::min(getWidth(),int((getHeight()-46)*1.25));int h=int(w/1.25);editor->setBounds((getWidth()-w)/2,46+(getHeight()-46-h)/2,w,h);}
 void paint(Graphics&g)override{g.fillAll(Colour(0xff15191e));g.setColour(Colour(0xffff633d));g.fillRect(0,43,getWidth(),2);}
private:void timerCallback()override{if(auto*d=devices.getCurrentAudioDevice())status.setText("STANDALONE / "+d->getName()+" / "+String(d->getCurrentSampleRate()/1000,1)+" kHz / "+String(d->getCurrentBufferSizeSamples())+" samples",dontSendNotification);else status.setText("Sin salida de audio: selecciona tu dispositivo en AUDIO / MIDI",dontSendNotification);}
};
class OfflineDevice final:public AudioIODevice{
public:OfflineDevice():AudioIODevice("Integration test","Offline"){}
 StringArray getOutputChannelNames()override{return{"Left","Right"};}StringArray getInputChannelNames()override{return{};}
 Array<double>getAvailableSampleRates()override{return{48000};}Array<int>getAvailableBufferSizes()override{return{256};}int getDefaultBufferSize()override{return 256;}
 String open(const BigInteger&,const BigInteger&,double,int)override{return{};}void close()override{}bool isOpen()override{return true;}void start(AudioIODeviceCallback*c)override{c->audioDeviceAboutToStart(this);}void stop()override{}bool isPlaying()override{return true;}String getLastError()override{return{};}
 int getCurrentBufferSizeSamples()override{return 256;}double getCurrentSampleRate()override{return 48000;}int getCurrentBitDepth()override{return 32;}BigInteger getActiveOutputChannels()const override{return BigInteger(3);}BigInteger getActiveInputChannels()const override{return{};}int getOutputLatencyInSamples()override{return 0;}int getInputLatencyInSamples()override{return 0;}
};
static Component* findControl(Component&c,const String&name){if(c.getName()==name)return &c;for(int i=0;i<c.getNumChildComponents();++i)if(auto*r=findControl(*c.getChildComponent(i),name))return r;return nullptr;}
static Button* findButton(Component&c,const String&name){if(auto*b=dynamic_cast<Button*>(&c))if(b->getButtonText()==name)return b;for(int i=0;i<c.getNumChildComponents();++i)if(auto*r=findButton(*c.getChildComponent(i),name))return r;return nullptr;}
static bool snapshot(Component&c,const File&f){Image image(Image::ARGB,c.getWidth(),c.getHeight(),true);Graphics g(image);for(int i=0;i<40;++i)c.paintEntireComponent(g,true);auto out=f.createOutputStream();if(!out)return false;out->setPosition(0);out->truncate();return PNGImageFormat().writeImageToStream(image,*out);}
static int selfTest(const File&folder){folder.createDirectory();File log=folder.getChildFile("standalone-test.txt");log.replaceWithText("Peerk Acid Engine 0.4.2 / standalone integration\n");auto write=[&](String s){log.appendText(s+"\n");std::cout<<s<<std::endl;};
 PeerkStandaloneContent app(false);OfflineDevice device;app.player.audioDeviceAboutToStart(&device);auto*play=findButton(*app.editor,"PLAY");auto*intensity=dynamic_cast<Slider*>(findControl(*app.editor,"intensity"));if(!play||!intensity){write("FAIL: controls not found");return 2;}play->onClick();if(!app.processor.preview){write("FAIL: PLAY not connected");return 3;}write("PLAY control -> processor transport: PASS");
 double energy[2]={};for(int take=0;take<2;++take){intensity->setValue(take?.9:0.,sendNotificationSync);if(std::abs(app.processor.get("intensity")-(take?.9f:0.f))>.01f){write("FAIL: macro binding");return 4;}auto out=folder.getChildFile(take?"standalone_intensity_90.wav":"standalone_intensity_0.wav").createOutputStream();out->setPosition(0);out->truncate();WavAudioFormat fmt;std::unique_ptr<AudioFormatWriter>w(fmt.createWriterFor(out.release(),48000,2,24,{},0));AudioBuffer<float>b(2,256);float peak=0;for(int block=0;block<750;++block){b.clear();app.player.audioDeviceIOCallbackWithContext(nullptr,0,b.getArrayOfWritePointers(),2,256,{});for(int c=0;c<2;++c)for(int n=0;n<256;++n){float v=b.getSample(c,n);if(!std::isfinite(v)||std::abs(v)>1.001){write("FAIL: invalid output");return 5;}energy[take]+=v*v;peak=std::max(peak,std::abs(v));}w->writeFromAudioSampleBuffer(b,0,256);}write("AudioProcessorPlayer take "+String(take)+" energy="+String(energy[take],3)+" peak="+String(peak,4));if(energy[take]<.001)return 6;snapshot(app,folder.getChildFile(take?"Standalone_Angry.png":"Standalone_Calm.png"));}
 for(auto name:{"DIST","MOD","ECHO","REVERB","EVOLVE","SYNTH"}){auto*tab=findButton(*app.editor,name);if(!tab)return 7;tab->onClick();snapshot(app,folder.getChildFile("Panel_"+String(name).replace(" / ","_")+".png"));write(String(name)+" page: PASS");}
 // Exercise the new distortion controls through their actual editor callbacks.
 // A state restore must preserve the macro and pattern while recovering all bands.
 findButton(*app.editor,"DIST")->onClick();
 auto*generateDist=findButton(*app.editor,"GENERATE DISTORTION");
 auto*undo=findButton(*app.editor,"UNDO");auto*redo=findButton(*app.editor,"REDO");
 if(!generateDist||!undo||!redo){write("FAIL: distortion history controls missing");return 9;}
 for(auto*button:{generateDist,undo,redo}){
  auto point=app.editor->getLocalPoint(button,button->getLocalBounds().getCentre());
  auto*hit=app.editor->getComponentAt(point);
  if(hit!=button&&!button->isParentOf(hit)){write("FAIL: overlapping control "+button->getButtonText());return 10;}
 }
 MemoryBlock beforeDist,generatedDist,restoredDist;
 app.processor.getStateInformation(beforeDist);generateDist->onClick();
 app.processor.getStateInformation(generatedDist);
 if(beforeDist==generatedDist){write("FAIL: distortion generation unchanged");return 11;}
 undo->onClick();app.processor.getStateInformation(restoredDist);
 if(beforeDist!=restoredDist){write("FAIL: distortion undo state differs");return 12;}
 redo->onClick();app.processor.getStateInformation(restoredDist);
 if(generatedDist!=restoredDist){write("FAIL: distortion redo state differs");return 13;}
 undo->onClick();write("Distortion generate / undo / redo and button hit regions: PASS");
 findButton(*app.editor,"SYNTH")->onClick();
 auto*length=dynamic_cast<ComboBox*>(findControl(*app.editor,"length"));auto*root=dynamic_cast<ComboBox*>(findControl(*app.editor,"scaleRoot"));auto*scaleLock=dynamic_cast<Button*>(findControl(*app.editor,"scaleLock"));auto*roll=findControl(*app.editor,"pianoRoll");if(!length||!root||!scaleLock||!roll){write("FAIL: sequencer controls missing");return 14;}
 length->setSelectedId(5,sendNotificationSync);root->setSelectedId(6,sendNotificationSync);app.processor.set("scaleEnabled",1);findButton(*app.editor,"GENERATE")->onClick();if(app.processor.get("length")!=5||app.processor.get("genRoot")!=5){write("FAIL: length/root bindings");return 15;}auto generated=app.processor.pattern(0);for(int i=0;i<5;++i)if(!pae::inScale(generated[i].note,5,pae::legacyScaleMask(0))){write("FAIL: scale-constrained UI generation");return 16;}scaleLock->onClick();if(app.processor.get("scaleEnabled")!=0){write("FAIL: scale toggle");return 17;}
 auto event=[&](float x,float y,bool dragged){Point<float>pos(x*roll->getWidth()/1218.f,y*roll->getHeight()/400.f);return MouseEvent(Desktop::getInstance().getMainMouseSource(),pos,ModifierKeys(ModifierKeys::leftButtonModifier),1,0,0,0,0,roll,roll,Time::getCurrentTime(),pos,Time::getCurrentTime(),1,dragged);};
 roll->mouseDown(event(90,130,false));int note=app.processor.bank[0][0].note;roll->mouseDrag(event(330,110,true));roll->mouseUp(event(330,110,true));if(app.processor.bank[0][0].gate!=0||app.processor.bank[0][1].note!=note+2){write("FAIL: piano note move");return 18;}
 write("Length 5 / tonic F / scale toggle / Generate / piano drag: PASS");snapshot(app,folder.getChildFile("Piano_5_steps.png"));
 app.setSize(960,814);snapshot(app,folder.getChildFile("Standalone_Compact.png"));app.setSize(1120,942);
 MemoryBlock a,b;app.processor.getStateInformation(a);app.processor.set("cutoff",980);app.processor.setStateInformation(a.getData(),int(a.getSize()));app.processor.getStateInformation(b);if(a!=b){write("FAIL: state roundtrip");return 8;}
 findButton(*app.editor,"EVOLVE")->onClick();app.processor.set("engineMode",1);findButton(*app.editor,"CAPTURE A")->onClick();app.processor.set("cutoff",1800);findButton(*app.editor,"CAPTURE B")->onClick();findButton(*app.editor,"A")->onClick();app.processor.set("morphAmount",.5f);
 if(!app.processor.sceneValid[0]||!app.processor.sceneValid[1]||app.processor.get("morphEnabled")<.5f){write("FAIL: evolve capture callbacks");return 19;}
 {AudioBuffer<float> modern(2,256);double energy=0;for(int block=0;block<100;++block){app.player.audioDeviceIOCallbackWithContext(nullptr,0,modern.getArrayOfWritePointers(),2,256,{});for(int c=0;c<2;++c)for(int n=0;n<256;++n){float x=modern.getSample(c,n);if(!std::isfinite(x)||std::abs(x)>1.001)return 20;energy+=x*x;}}if(energy<.001)return 21;}
 snapshot(app,folder.getChildFile("Standalone_Evolve.png"));findButton(*app.editor,"BAKE TO PATTERN")->onClick();if(app.processor.get("morphEnabled")>.5f)return 22;write("EVOLVE capture A/B, morph, bake and audio pipeline: PASS");
 auto*stop=findButton(*app.editor,"PLAY");if(stop)stop->onClick();app.player.audioDeviceStopped();write("Preset/state restore: PASS");write("PASS: standalone UI + AudioProcessorPlayer pipeline. Offline audio device; no physical output device tested.");return 0;}
class PeerkApplication final:public JUCEApplication{
 class Window final:public DocumentWindow{public:Window():DocumentWindow("Peerk Acid Engine / Standalone",Colour(0xff131516),DocumentWindow::allButtons){setUsingNativeTitleBar(true);setContentOwned(new PeerkStandaloneContent(true),true);setResizable(true,true);setResizeLimits(960,814,1920,1582);centreWithSize(getWidth(),getHeight());setVisible(true);}void closeButtonPressed()override{JUCEApplication::getInstance()->systemRequestedQuit();}};
 std::unique_ptr<Window>window;
public:const String getApplicationName()override{return "Peerk Acid Engine";}const String getApplicationVersion()override{return "0.4.2";}bool moreThanOneInstanceAllowed()override{return true;}
 void initialise(const String&command)override{AudioProcessor::setTypeOfNextNewPlugin(AudioProcessor::wrapperType_Standalone);if(command.startsWith("--self-test")){auto args=StringArray::fromTokens(command,true);auto folder=args.size()>1?File(args[1].unquoted()):File::getCurrentWorkingDirectory().getChildFile("standalone-test");setApplicationReturnValue(selfTest(folder));quit();return;}window=std::make_unique<Window>();}
 void shutdown()override{window.reset();}void systemRequestedQuit()override{quit();}void anotherInstanceStarted(const String&)override{}
};
START_JUCE_APPLICATION(PeerkApplication)
