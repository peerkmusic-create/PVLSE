#include <juce_audio_processors/juce_audio_processors.h>
#include "ClipEngine.h"
#include "Interaction.h"
#include <atomic>
#include "EmbeddedAssets.h"
class Processor;
class Editor : public juce::AudioProcessorEditor,private juce::Timer {
public:
 explicit Editor(Processor&);~Editor()override;
 void paint(juce::Graphics&)override;
 void mouseDown(const juce::MouseEvent&)override;void mouseDrag(const juce::MouseEvent&)override;void mouseUp(const juce::MouseEvent&)override;
 void mouseMove(const juce::MouseEvent&)override;void mouseWheelMove(const juce::MouseEvent&,const juce::MouseWheelDetails&)override;
 void mouseDoubleClick(const juce::MouseEvent&)override;
 bool keyPressed(const juce::KeyPress&)override;
private:
 Processor& p;juce::Image background,faces;float time=0,visualDrive=6,gr=0,pk=-100,startValue=0;juce::String dragID;
 juce::Point<float> point(const juce::MouseEvent& e) const {return {e.position.x*1448.f/getWidth(),e.position.y*1086.f/getHeight()};}
 juce::String target(juce::Point<float>)const;
 void toggle(const char*);void timerCallback()override;void flame(juce::Graphics&);void drawFace(juce::Graphics&);void pointer(juce::Graphics&,float,float,float);
 void lever(juce::Graphics&,float,float,bool);void text(juce::Graphics&,juce::String,float,float,float,int=24);
};
#include "Processor.inc"
Editor::Editor(Processor& proc):AudioProcessorEditor(proc),p(proc){
 background=juce::ImageFileFormat::loadFrom(background_png,size_t(background_png_end-background_png));
 faces=juce::ImageFileFormat::loadFrom(faces_png,size_t(faces_png_end-faces_png));
 setSize(1000,750);setWantsKeyboardFocus(true);visualDrive=p.value("drive");startTimerHz(30);
}
Editor::~Editor(){if(dragID.isNotEmpty())p.state.getParameter(dragID)->endChangeGesture();}
void Editor::timerCallback(){time+=1.f/30;visualDrive+=.35f*(p.value("drive")-visualDrive);gr=std::max(p.reduction.exchange(0),gr-.22f);pk=std::max(juce::Decibels::gainToDecibels(p.peak.exchange(0),-100.f),pk-.7f);repaint();}
void Editor::text(juce::Graphics& g,juce::String s,float x,float y,float w,int size){g.setColour(juce::Colour(0xff2a2218));g.setFont(juce::Font("Georgia",float(size),juce::Font::bold));g.drawText(s,int(x),int(y),int(w),34,juce::Justification::centred);}
void Editor::pointer(juce::Graphics& g,float x,float y,float proportion){
 float a=(-135+270*proportion)*juce::MathConstants<float>::pi/180;float dx=std::sin(a),dy=-std::cos(a);
 juce::Path line;line.startNewSubPath(x+dx*26,y+dy*26);line.quadraticTo(x+dx*43+1.2f,y+dy*43-1,x+dx*60,y+dy*60);
 g.setColour(juce::Colour(0xff282014));g.strokePath(line,juce::PathStrokeType(12,juce::PathStrokeType::curved,juce::PathStrokeType::rounded));
}
void Editor::lever(juce::Graphics& g,float x,float y,bool on){
 float dx=on?22.f:-21.f,dy=on?-74.f:-29.f;
 juce::Path handle;handle.startNewSubPath(x-11,y);handle.quadraticTo(x-13+dx,y+dy+10,x+dx-10,y+dy);handle.quadraticTo(x+dx+4,y+dy-15,x+dx+16,y+dy-1);handle.quadraticTo(x+dx+20,y+dy+6,x+dx+13,y+dy+19);handle.lineTo(x+12,y+2);handle.quadraticTo(x+1,y+9,x-11,y);handle.closeSubPath();
 g.setColour(juce::Colour(on?0xffffce64:0xffe7cc96));g.fillPath(handle);g.setColour(juce::Colour(0xff2b241a));g.strokePath(handle,juce::PathStrokeType(5.5f,juce::PathStrokeType::curved,juce::PathStrokeType::rounded));
}
void Editor::flame(juce::Graphics& g){
 if(p.value("fire")<.5f)return;
 float d=visualDrive/24.f,h=75+205*d,w=26+42*d,x=660,y=309,sway=std::sin(time*11)*3*(.5f+d);
 juce::Path f;f.startNewSubPath(x,y);f.cubicTo(x-w,y-h*.3f,x-w*.8f,y-h*.52f,x+w*.03f+sway,y-h*.72f);f.quadraticTo(x+w*.09f,y-h*.53f,x+w*.22f,y-h*.58f);f.cubicTo(x+w*.65f,y-h*.8f,x+w*.85f+sway,y-h*.9f,x+w*.52f+sway,y-h);f.cubicTo(x+w*1.5f,y-h*.85f,x+w*1.65f,y-h*.58f,x+w*1.2f,y-h*.4f);f.quadraticTo(x+w*.8f,y-h*.17f,x,y);f.closeSubPath();
 g.setColour(juce::Colour(0xfff16b0a));g.fillPath(f);g.setColour(juce::Colour(0xff292016));g.strokePath(f,juce::PathStrokeType(5.2f,juce::PathStrokeType::curved,juce::PathStrokeType::rounded));
 juce::Path inner;inner.startNewSubPath(x,y-5);inner.cubicTo(x-w*.45f,y-h*.23f,x+w*.42f,y-h*.42f,x+w*.58f,y-h*.68f);inner.quadraticTo(x+w*.85f,y-h*.4f,x+w*.7f,y-h*.32f);inner.quadraticTo(x+w*.33f,y-h*.17f,x,y-5);inner.closeSubPath();g.setColour(juce::Colour(0xffffc323));g.fillPath(inner);
 juce::Path core;core.startNewSubPath(x,y-5);core.quadraticTo(x-w*.15f,y-h*.17f,x+w*.52f,y-h*.35f);core.quadraticTo(x+w*.33f,y-h*.1f,x,y-5);core.closeSubPath();g.setColour(juce::Colour(0xffffe4a3));g.fillPath(core);
}
void Editor::drawFace(juce::Graphics& g){
 int index=myclipper::faceIndex(p.value("fire")>.5f,visualDrive);
 // Each image is one 512x512 cell in a 3x2 alpha sprite atlas.
 // The transparent gutters keep the features within the red body.
 g.setOpacity(1);g.drawImage(faces,557,505,333,355,(index%3)*512,(index/3)*512,512,512);
}
void Editor::paint(juce::Graphics& g){
 g.fillAll(juce::Colour(0xfff5dfb0));g.addTransform(juce::AffineTransform::scale(getWidth()/1448.f,getHeight()/1086.f));
 g.drawImage(background,0,0,1448,1086,0,0,background.getWidth(),background.getHeight());
 flame(g);drawFace(g);
 pointer(g,292,594,p.value("drive")/24.f);pointer(g,1159,595,(p.value("output")+24)/30.f);pointer(g,290,928,p.value("knee")/100.f);
 lever(g,1040,946,p.value("delta")>.5f);lever(g,1274,946,p.value("comp")>.5f);
 text(g,juce::String(p.value("drive"),1)+" dB",210,705,170);text(g,juce::String(p.value("output"),1)+" dB",1075,705,170);
 text(g,juce::String(p.value("knee"),0)+" %",210,1021,170,22);
 text(g,p.value("delta")>.5f?"ON":"OFF",990,1002,100,20);text(g,p.value("comp")>.5f?"ON":"OFF",1224,1002,100,20);
 text(g,p.value("fire")>.5f?"ON":"OFF",925,270,180,26);
 text(g,"RECORTE  "+juce::String(gr,1)+" dB",920,340,350,21);
 text(g,"PICO  "+(pk<-90?juce::String("--"):juce::String(pk,1))+" dBFS",920,372,350,20);
 if(p.value("delta")>.5f)text(g,"ESCUCHA DELTA",580,919,280,21);
}
juce::String Editor::target(juce::Point<float> v)const{
 if(juce::Rectangle<float>(699,260,187,125).contains(v)||juce::Rectangle<float>(920,180,260,125).contains(v))return "fire";
 if(juce::Rectangle<float>(588,12,220,249).contains(v)||juce::Rectangle<float>(200,515,185,190).contains(v)||juce::Rectangle<float>(584,480,280,530).contains(v))return "drive";
 if(juce::Rectangle<float>(1070,515,190,190).contains(v))return "output";
 if(juce::Rectangle<float>(201,847,185,172).contains(v))return "knee";
 if(juce::Rectangle<float>(980,854,127,146).contains(v))return "delta";
 if(juce::Rectangle<float>(1210,854,128,146).contains(v))return "comp";
 return {};
}
void Editor::toggle(const char* id){auto* a=p.state.getParameter(id);a->beginChangeGesture();a->setValueNotifyingHost(p.value(id)>.5f?0.f:1.f);a->endChangeGesture();repaint();}
void Editor::mouseDown(const juce::MouseEvent& e){
 grabKeyboardFocus();auto id=target(point(e));
 if(id=="fire"||id=="delta"||id=="comp"){toggle(id.toRawUTF8());return;}
 if(id.isNotEmpty()){dragID=id;auto* a=p.state.getParameter(id);startValue=a->getValue();a->beginChangeGesture();}
}
void Editor::mouseDrag(const juce::MouseEvent& e){if(dragID.isNotEmpty()){auto* a=p.state.getParameter(dragID);a->setValueNotifyingHost(myclipper::dragValue(startValue,e.getDistanceFromDragStartY()*1086.f/getHeight(),1,e.mods.isShiftDown()));repaint();}}
void Editor::mouseUp(const juce::MouseEvent&){if(dragID.isNotEmpty()){p.state.getParameter(dragID)->endChangeGesture();dragID.clear();}}
void Editor::mouseMove(const juce::MouseEvent& e){setMouseCursor(target(point(e)).isNotEmpty()?juce::MouseCursor::PointingHandCursor:juce::MouseCursor::NormalCursor);}
void Editor::mouseWheelMove(const juce::MouseEvent& e,const juce::MouseWheelDetails& wheel){auto id=target(point(e));if(id=="drive"||id=="output"||id=="knee"){auto* a=p.state.getParameter(id);a->beginChangeGesture();a->setValueNotifyingHost(juce::jlimit(0.f,1.f,a->getValue()+wheel.deltaY*(e.mods.isShiftDown()?.03f:.15f)));a->endChangeGesture();repaint();}}
void Editor::mouseDoubleClick(const juce::MouseEvent& e){auto id=target(point(e));if(id=="drive"||id=="output"||id=="knee"){auto* a=p.state.getParameter(id);a->beginChangeGesture();a->setValueNotifyingHost(a->getDefaultValue());a->endChangeGesture();}}
bool Editor::keyPressed(const juce::KeyPress& k){if(k==juce::KeyPress::spaceKey){toggle("fire");return true;}return false;}
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new Processor();}
