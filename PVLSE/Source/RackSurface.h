#pragma once
#include "BinaryData.h"
namespace rackSurface {
inline const Colour paper(0xffdddacf),ink(0xff151617),panel(0xff27282a),edge(0xff44464a),orange(0xffff6d2d),white(0xfff0efe7),muted(0xffacadb0);
inline Font industrial(float h){static auto face=Typeface::createSystemTypefaceFor(BinaryData::IndustrialSans_ttf,BinaryData::IndustrialSans_ttfSize);return Font(face).withHeight(h);}
inline Font brand(float h){static auto face=Typeface::createSystemTypefaceFor(BinaryData::BrandSans_otf,BinaryData::BrandSans_otfSize);return Font(face).withHeight(h);}
inline Font mono(float h){return Font(Font::getDefaultMonospacedFontName(),h,Font::plain);}
class Look final:public LookAndFeel_V4{
public:
    Look(){setColour(ComboBox::textColourId,white);setColour(ComboBox::backgroundColourId,ink);setColour(ComboBox::outlineColourId,edge);
        setColour(TextEditor::textColourId,white);setColour(TextEditor::backgroundColourId,ink);setColour(TextEditor::outlineColourId,edge);setColour(TextEditor::focusedOutlineColourId,orange);
        setColour(Slider::trackColourId,orange);setColour(Slider::thumbColourId,paper);}
    Font getComboBoxFont(ComboBox&)override{return industrial(14);}
    Font getTextButtonFont(TextButton&,int h)override{return industrial(jlimit(12.f,16.f,h*.66f));}
    void drawButtonBackground(Graphics& g,Button& b,const Colour&,bool hover,bool down)override{
        auto r=b.getLocalBounds().toFloat().reduced(.5f);bool selected=b.getToggleState();g.setColour(selected?orange:down?edge:hover?Colour(0xff3f4143):panel);g.fillRect(r);
        g.setColour(selected?orange:edge);g.drawRect(r,1.f);}
    void drawButtonText(Graphics& g,TextButton& b,bool,bool)override{g.setColour(b.getToggleState()?ink:white);g.setFont(getTextButtonFont(b,b.getHeight()));g.drawFittedText(b.getButtonText(),b.getLocalBounds().reduced(3),Justification::centred,1);}
    void drawComboBox(Graphics& g,int w,int h,bool,int,int,int,int,ComboBox&)override{g.fillAll(ink);g.setColour(edge);g.drawRect(0,0,w,h);g.setColour(orange);Path p;p.startNewSubPath(w-16.f,h*.44f);p.lineTo(w-9.f,h*.44f);p.lineTo(w-12.5f,h*.63f);p.closeSubPath();g.fillPath(p);}
};
class Dial final:public Slider{
    int slot=0;
public:
    void setup(int index){slot=index;setSliderStyle(Slider::RotaryHorizontalVerticalDrag);setRotaryParameters(MathConstants<float>::pi*1.22f,MathConstants<float>::pi*2.78f,true);
        setTextBoxStyle(NoTextBox,false,0,0);setScrollWheelEnabled(true);setWantsKeyboardFocus(true);setMouseCursor(MouseCursor::DraggingHandCursor);}
    void mouseDown(const MouseEvent& e)override{setMouseDragSensitivity(e.mods.isShiftDown()?1400:220);Slider::mouseDown(e);}
    void paint(Graphics& g)override{
        const auto bounds=getLocalBounds().toFloat();float w=bounds.getWidth(),h=bounds.getHeight();
        const bool compact=h<78;const float numberH=compact?13:19;
        float r=jmax(5.f,jmin((w-10)*.41f,(h-numberH-3)*.48f)),cx=w*.5f,cy=(h-numberH)*.50f+1;
        auto params=getRotaryParameters();float start=params.startAngleRadians,end=params.endAngleRadians;
        float val=float(valueToProportionOfLength(getValue())),angle=start+val*(end-start);
        auto point=[&](float a,float length){return Point<float>{cx+length*std::sin(a),cy-length*std::cos(a)};};
        auto disc=[&](float size){return Rectangle<float>(cx-size,cy-size,2*size,2*size);};
        g.setColour(Colour(0xff111214));g.fillEllipse(disc(r*.83f).translated(0,2));
        for(int i=0;i<17;++i){float a=start+(end-start)*i/16;g.setColour(i<=val*16?orange:Colour(0xff66696b));g.drawLine(Line<float>(point(a,r*(i%4==0?.86f:.90f)),point(a,r)),i%4==0?1.5f:1.f);}
        Path groove;groove.addCentredArc(cx,cy,r*.79f,r*.79f,0,start,end,true);g.setColour(Colour(0xff121315));g.strokePath(groove,PathStrokeType(2.4f));
        if(val>0){Path active;active.addCentredArc(cx,cy,r*.79f,r*.79f,0,start,angle,true);g.setColour(orange);g.strokePath(active,PathStrokeType(2.5f));}
        g.setGradientFill(ColourGradient(Colour(0xffb3b0a7),cx-r,cy-r,Colour(0xff3a3b3c),cx+r,cy+r,false));g.fillEllipse(disc(r*.72f));
        for(int i=0;i<36;++i){float a=i*MathConstants<float>::twoPi/36;g.setColour(i<17?Colour(0xff585958):Colour(0xff918f89));g.drawLine(Line<float>(point(a,r*.62f),point(a,r*.70f)),1);}
        g.setGradientFill(ColourGradient(Colour(0xffd9d5c9),cx-r*.5f,cy-r*.6f,Colour(0xff99978f),cx+r*.6f,cy+r*.8f,false));g.fillEllipse(disc(r*.60f));
        g.setColour(Colour(0xff252526));g.drawLine(Line<float>(point(angle,r*.22f),point(angle,r*.61f)),jmax(2.f,r*.09f));
        const int tw=compact?37:48;Rectangle<int> readout(roundToInt(cx)-tw/2,getHeight()-int(numberH),tw,int(numberH)-1);
        g.setColour(ink);g.fillRect(readout);g.setColour(hasKeyboardFocus(false)?orange:paper);g.setFont(mono(compact?11:14));g.drawText(String(getValue(),1),readout,Justification::centred);
        if(hasKeyboardFocus(false)){g.setColour(orange);g.drawRect(getLocalBounds().reduced(1));}
    }
};
}
