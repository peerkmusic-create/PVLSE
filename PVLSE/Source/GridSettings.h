#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <cmath>
#include "SoundCraftAdapted.h"
struct GridSettings {
 double step=.25;bool snap=true,triplet=false,adaptive=false;int density=2;
 static constexpr double minimum=4.0/16384.0,maximum=32.0;
 static juce::Array<double> sizes(){juce::Array<double> v;for(double n=maximum;n>=minimum;n*=.5)v.add(n);return v;}
 double quantum(double pixelsPerBeat)const{
  double q=step;if(adaptive){static const double px[]{6,12,24,48,96};q=minimum;while(q*pixelsPerBeat<px[juce::jlimit(0,4,density)]&&q<maximum)q*=2;}
  return q*(triplet?2.0/3.0:1.0);
 }
 double quantize(double beat,double pixelsPerBeat,bool invert=false)const{if(snap==invert)return beat;double q=quantum(pixelsPerBeat);return std::round(beat/q)*q;}
 void narrower(){if(adaptive)density=juce::jmax(0,density-1);else step=juce::jmax(minimum,step*.5);}
 void wider(){if(adaptive)density=juce::jmin(4,density+1);else step=juce::jmin(maximum,step*2);}
 static juce::String name(double q){return q>=4?juce::String(int(q/4))+" compases":"1/"+juce::String(int(std::round(4/q)));}
 juce::String label(double pp)const{return (snap?"":juce::String::fromUTF8("OFF · "))+name(quantum(pp)/(triplet?2.0/3.0:1.0))+(triplet?" T":"")+(adaptive?juce::String::fromUTF8(" · AUTO"):"");}
 void addMenu(juce::PopupMenu& m,int base=1000)const{juce::PopupMenu fixed;auto v=sizes();for(int i=0;i<v.size();i++)fixed.addItem(base+i,name(v[i]),true,!adaptive&&std::abs(step-v[i])<1e-10);m.addSubMenu("Rejilla fija",fixed);juce::PopupMenu automatic;const char* names[]{"Muy estrecha","Estrecha","Media","Ancha","Muy ancha"};for(int i=0;i<5;i++)automatic.addItem(base+40+i,names[i],true,adaptive&&density==i);m.addSubMenu("Rejilla adaptable",automatic);m.addItem(base+50,"Tresillos   Ctrl+3",true,triplet);m.addItem(base+51,"Ajustar a rejilla   Ctrl+4",true,snap);m.addItem(base+52,"Fija / adaptable   Ctrl+5",true,adaptive);}
 bool apply(int id,int base=1000){auto v=sizes();if(id>=base&&id<base+v.size()){step=v[id-base];adaptive=false;snap=true;return true;}if(id>=base+40&&id<base+45){density=id-base-40;adaptive=true;snap=true;return true;}if(id==base+50)triplet=!triplet;else if(id==base+51)snap=!snap;else if(id==base+52)adaptive=!adaptive;else return false;return true;}
};
struct NoteQuantization {
 bool starts=true,ends=false,currentGrid=true;double step=.25,amount=1,swing=0;
 std::pair<double,double> apply(double start,double length,double current)const{double q=currentGrid?current:step;double a=starts?start+(soundcraft::nearestSwing(start,q,swing)-start)*amount:start;double oldEnd=start+length;double b=ends?oldEnd+(soundcraft::nearestSwing(oldEnd,q,swing)-oldEnd)*amount:a+length;a=juce::jmax(0.0,a);return {a,juce::jmax(GridSettings::minimum,b-a)};}
};
