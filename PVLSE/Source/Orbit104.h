#pragma once
class Orbit104 final:public Component,private Timer{
 #include "OrbitMesh.h"
 int model;float phase=0,proximity=0;
 static File pref(){return File::getSpecialLocation(File::userApplicationDataDirectory).getChildFile("PVLSE/Motion.off");}
 void timerCallback()override{
  if(!isShowing())return;
  if(!enabled()){if(phase!=0){phase=0;repaint();}return;}
  if(!Process::isForegroundProcess())return;
  proximity+=.15f*((getLocalBounds().contains(getMouseXYRelative())?1.f:0.f)-proximity);
  phase+=.028f;repaint();
 }
public:
 static bool& enabled(){static bool on=!pref().existsAsFile();return on;}
 static void toggle(){auto f=pref();enabled()=!enabled();if(enabled())f.deleteFile();else{f.getParentDirectory().createDirectory();f.replaceWithText("off");}}
 explicit Orbit104(int m=-1):model(m){setInterceptsMouseClicks(false,false);startTimerHz(15);}
 void paint(Graphics& g)override{
  if(!enabled())return;
  float w=float(getWidth()),h=float(getHeight()),a=.32f*std::sin(phase)+.36f*proximity;
  for(int i=0;i<(model<0?24:96);++i){
   const auto& v=shapes[model<0?0:model][i];
   float x,y;
   if(model<0){
    x=w*((i%2?.91f:.09f)+.067f*std::sin(i*1.77f+phase));
    y=h*(.5f+.42f*std::cos(i*2.7f+phase*.6f));
   }else{
    x=w*.5f+h*.29f*(v[0]*std::cos(a)-v[1]*std::sin(a))+(1.f+proximity*6)*std::sin(i*3.1f+phase);
    y=h*(.5f-.29f*v[2])+(1.f+proximity*6)*std::cos(i*1.67f+phase);
   }
   g.setColour(Colour(i%5?0xffbeadff:0xff9efad9).withAlpha((model<0?.29f:.66f)+.11f*std::sin(phase+i)));
   g.fillRect(x,y,1.3f+float(i%3)*.65f,1.45f);
  }
 }
};
