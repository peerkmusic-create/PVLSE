#pragma once
// The Live layout shares the same Piano, MidiList and undo manager as Playlist.
struct LivePiano final : Component {
 Main& a; Piano& p;
 explicit LivePiano(Main& owner) : a(owner),p(owner.piano) {}
 const Colour base{palette::panel},rowA{palette::lane},rowB{palette::bg},band{palette::selectedLane},edge{0xff1e1134},ink{palette::text},aqua{palette::aqua},lime{palette::accent};
 using R=Rectangle<int>;
 enum Control {clipHeader=1,startSet,endSet,start,end,duplicate,loop,positionSet,lengthSet,position,length,signature,unit,groove,root,scale,snap,launch,pitchTime,transpose,invert,fit,interval,addInterval,stretch,twice,half,grid,setLen,humanAmount,human,reverse,legato,transform,generate,extract,applyGroove,tonalMode,arpStyle,arpSteps,arpDist,arpRate,arpGate,arpRun,arpMenu};
 struct Field{R box;int id;};
 std::vector<Field> fields;
 std::unique_ptr<Component> popup;
 Range<double> loopRange;
 int loopDrag=0;
 void frame(te::MidiClip& c){
    p.fitClipWidth(c);
    int h=jmax(1,a.visibleDetailHeight()-115-Piano::overviewHeight);
    p.preferredPitchHeight=24.;p.previousGridHeight=h;
    p.rows=jlimit(1,128,roundToInt(h/p.preferredPitchHeight));
    int centreNote=60;
    if(!c.getSequence().getNotes().isEmpty()){
       int lo=127,hi=0;for(auto* n:c.getSequence().getNotes()){lo=jmin(lo,n->getNoteNumber());hi=jmax(hi,n->getNoteNumber());}
       centreNote=(lo+hi+1)/2;
       p.rows=jmin(128,jmax(p.rows,jmin(hi-lo+3,h/12)));
       p.preferredPitchHeight=double(h)/p.rows;
    }
    p.baseNote=jlimit(0,128-p.rows,centreNote-p.rows/2);
    p.updatePitches();
 }
 void moveLoop(te::MidiClip& c,const MouseEvent& e){
    double left=loopRange.getStart(),right=loopRange.getEnd(),delta=(e.position.x-p.down.x)/p.pixels();
    double q=a.noteGrid.snap!=e.mods.isAltDown()?a.noteGrid.quantum(p.pixels()):GridSettings::minimum;
    auto snapBeat=[&](double v){return a.noteGrid.quantize(v+delta,p.pixels(),e.mods.isAltDown());};
    if(loopDrag==1)left=jmax(0.,jmin(right-q,snapBeat(left)));
    if(loopDrag==2)right=jmax(left+q,snapBeat(right));
    if(loopDrag==3){left=jmax(0.,snapBeat(left));right=left+loopRange.getLength();}
    if(right-left>=GridSettings::minimum)c.setLoopRangeBeats({BP(left),BD(right-left)});
    redraw();
 }
 bool arpOpen=true;int styleIndex=0,octaves=2,distance=12,rate=32,gate=100;
 int scroll=0,limit=0,amount=10,steps=0,tab=0,cc=1,expression=0,hover=0;
 bool open=true,expanded=true,editing=false,erase=false;
 double prevBeat=0; float prevLevel=0;
 ValueTree target;
 static String name(int n){return MidiMessage::getMidiNoteName(n,true,true,3);}
 int numerator(te::MidiClip& c)const{return jlimit(1,32,int(c.state.getProperty("pvMeter",int(a.edit->tempoSequence.getTimeSigAt(c.getPosition().getStart()).numerator))));}
 int denominator(te::MidiClip& c)const{return jlimit(1,32,int(c.state.getProperty("pvUnit",int(a.edit->tempoSequence.getTimeSigAt(c.getPosition().getStart()).denominator))));}
 String format(te::MidiClip& c,double value,bool duration=false){
    int n=numerator(c),ticks=roundToInt(jmax(0.,value)*denominator(c)),off=duration?0:1;
    return String(ticks/(n*4)+off)+" . "+String(ticks/4%n+off)+" . "+String(ticks%4+off);
 }
 void paint(Graphics& g) override {
    auto* c=a.midiClip();fields.clear();g.fillAll(base);if(!c)return;
    auto r=p.clipViewRange(*c);auto pos=c->getPosition();
    const double b=p.sourceBeatAt(*c,pos.getStart()),e=b+a.beats(pos.getEnd())-a.beats(pos.getStart());
    const int gap=open?0:188;
    int total=490-gap-(expanded?0:186)+(arpOpen?190:0);
    limit=jmax(0,total-getHeight()+2);scroll=jmin(scroll,limit);g.setFont(Font(11.9f,Font::bold));
    auto text=[&](String s,int x,int y,int w){g.setColour(ink);g.drawText(s,x,y,w,15,Justification::centredLeft);};
    auto arrow=[&](int x,int y, bool down){Path t;if(down)t.addTriangle(x-4,y-2,x+4,y-2,x,y+3);else t.addTriangle(x+2,y-4,x+2,y+4,x-2,y);g.fillPath(t);};
    auto section=[&](int id,int y,String s,bool down){
        R box(5,y,170,17);fields.push_back({box,id});
        g.setColour(id==hover?band.brighter(.15f):band);g.fillRect(box);
        g.setColour(ink);arrow(161,y+8,down);g.drawText(s,10,y,146,17,Justification::centredLeft);
    };
    auto button=[&](int id,String s,int x,int y,int w,int type=0,bool lit=false,int h=14){
        R box(x,y,w,h);fields.push_back({box,id});g.setColour(lit?lime:hover==id?band:type==2?rowA:Colour(0xff25163c));
        g.fillRoundedRectangle(box.toFloat(),type==1?6.f:0.f);g.setColour(Colour(0xff130c21));g.drawRoundedRectangle(box.toFloat().reduced(.5f),type==1?6.f:0.f,1.f);
        g.setColour(lit?edge:ink);if(type==3)arrow(x+w-7,y+7,true);
        g.drawFittedText(s,box.reduced(2,0).withTrimmedRight(type==3?10:0),type==3?Justification::centredLeft:Justification::centred,1,.75f);
    };
    {Graphics::ScopedSaveState guard(g);g.reduceClipRegion(0,21,176,getHeight()-21);g.setOrigin(0,-scroll);
    section(clipHeader,21,"[ ]  Clip",open);
    if(open){
        text("Start",16,40,52);text("End",93,40,47);button(startSet,"Set",65,41,24,1);button(endSet,"Set",142,41,24,1);
        button(start,format(*c,b),16,58,73);button(end,format(*c,e),93,58,73);
        button(duplicate,"Duplicate",16,76,150,1);button(loop,"Loop",16,98,150,0,c->isLooping());
        text("Position",16,114,50);text("Length",93,114,48);button(positionSet,"Set",65,115,24,1);button(lengthSet,"Set",142,115,24,1);
        button(position,format(*c,r.getStart()),16,132,73);button(length,format(*c,r.getLength(),true),93,132,73);
        text("Signature",16,153,70);text("Groove",93,153,47);button(extract,"+",151,153,15,1);button(applyGroove,">",135,153,15,1);
        button(signature,String(numerator(*c)),16,171,33);text("/",50,170,8);button(unit,String(denominator(*c)),56,171,33);
        button(groove,c->state.getProperty("pvGroove","Swing 16ths").toString(),93,171,73,3);
        text("Scale",16,192,52);button(tonalMode,p.setting("pvGuideOnly")?"Solo guía":"Transportar",77,190,89,2,!p.setting("pvGuideOnly"));button(snap,"#",16,210,14,2,p.setting("pvlseSnapScale"));
        button(root,MidiMessage::getMidiNoteName(60+p.scaleKey(),true,false,3),32,210,43,3);
        button(scale,String::fromUTF8(music_tables::scales[p.scaleType()].name),79,210,87,3);
    }
    int y=228-gap;
    section(launch,y,"|>  Launch",false);section(pitchTime,y+18,"<>  Pitch & Time",expanded);y+=39;
    if(expanded){
        String label="---";int lo=128,hi=-1;for(auto v:p.selection)if(auto* n=c->getSequence().getNoteFor(v)){lo=jmin(lo,n->getNoteNumber());hi=jmax(hi,n->getNoteNumber());}
        if(hi>=0)label=name(lo)+(hi==lo?String():" - "+name(hi));
        button(transpose,label,16,y,73,0,false,33);button(fit,"Fit to Scale",93,y+1,73,1);button(invert,"Invert",93,y+18,73,1);
        button(interval,String(steps)+" st",16,y+42,73,2);button(addInterval,"Add Interval",93,y+42,73,1);
        text("Stretch",31,y+63,55);button(stretch,String::fromUTF8("× 1.0"),16,y+80,73,2,false,29);
        button(twice,String::fromUTF8("×2"),93,y+75,73,1);button(half,"/2",93,y+92,73,1);
        button(grid,"Grid",16,y+124,73,3);button(setLen,"Set Length",93,y+124,73,1);
        button(humanAmount,String(amount)+" %",16,y+146,73,2);button(human,"Humanize",93,y+146,73,1);
        button(reverse,"Reverse",16,y+168,73,1);button(legato,"Legato",93,y+168,73,1);
        y+=186;
    }
    section(transform,y,"<>  Transform",arpOpen);y+=18;
    if(arpOpen){
        button(arpMenu,"Arpeggiate",16,y+4,150,3);
        text("Style",16,y+23,73);text("Distance",93,y+23,73);
        button(arpStyle,styleIndex==0?"Up":styleIndex==1?"Down":"Up / Down",16,y+40,73,3);
        text("Steps",16,y+57,73);button(arpSteps,String(octaves),16,y+73,73,2);
        auto dial=[&](int id,int cx,int cy,double val,String caption){
            fields.push_back({R(cx-32,cy-16,64,46),id});
            auto arc=[&](float f,Colour col){Path shape;shape.addCentredArc(cx,cy,12,12,0,-2.4f,-2.4f+4.8f*f,true);g.setColour(col);g.strokePath(shape,PathStrokeType(2.f));};
            arc(1.f,edge);arc(float(val),id==hover?lime:ink);
            float angle=float(val)*4.8f-2.4f;g.setColour(ink);g.drawLine(cx,cy,cx+10*std::sin(angle),cy-10*std::cos(angle),1.6f);
            g.drawText(caption,cx-31,cy+13,62,14,Justification::centred);
        };
        dial(arpDist,129,y+58,(distance+24)/48.,(distance>0?String("+"):String())+String(distance)+" st");
        text("Rate",34,y+96,50);text("Gate",113,y+96,50);
        dial(arpRate,51,y+129,std::log2(double(rate))/6.,"1/"+String(rate));
        dial(arpGate,129,y+129,gate*.01,String(gate)+" %");
        button(arpRun,"Transform",16,y+165,150,1);y+=190;
    }
    section(generate,y,"+   Generate",false);
    }
    g.setColour(Colour(0xffbf80c1));g.fillRect(5,2,170,18);g.setColour(edge);g.drawRect(10,6,9,10);g.drawText("Clip",24,2,145,18,Justification::centredLeft);g.fillRect(175,0,1,getHeight());
    if(limit){g.setColour(ink.withAlpha(.6f));g.fillRect(1,21+scroll*(getHeight()-21)/total,2,jmax(5,(getHeight()-21)*getHeight()/total));}
 }
 int which(Point<int> xy){if(xy.y>=21)for(auto f:fields)if(f.box.contains(xy.translated(0,scroll)))return f.id;return 0;}
 void mouseMove(const MouseEvent& e) override{int id=which(e.getPosition());if(hover!=id){hover=id;setMouseCursor(id?MouseCursor::PointingHandCursor:MouseCursor::NormalCursor);repaint();}}
 void mouseExit(const MouseEvent&)override{hover=0;repaint();}
 void mouseWheelMove(const MouseEvent&,const MouseWheelDetails& w) override{scroll=jlimit(0,limit,scroll-roundToInt(180*w.deltaY));repaint();}
 void mouseDown(const MouseEvent& e)override{invoke(which(e.getPosition()));}
 void redraw(){p.updatePitches();p.repaint();a.timeline.repaint();repaint();}
 static std::optional<double> number(String title,double value,String guide={}){
    AlertWindow d(title,guide,AlertWindow::NoIcon);d.addTextEditor("v",String(value,4).trimCharactersAtEnd("0").trimCharactersAtEnd("."));
    d.addButton("Aceptar",1,KeyPress(KeyPress::returnKey));d.addButton("Cancelar",0,KeyPress(KeyPress::escapeKey));
    if(!d.runModalLoop())return {};auto s=d.getTextEditorContents("v").trim().replaceCharacter(',','.');
    if(s.isEmpty()||!s.containsOnly("0123456789.-+"))return {};return s.getDoubleValue();
 }
 void marker(int id,double v){
    auto* c=a.midiClip();if(!c || !a.clipsEditable())return;
    auto r=p.clipViewRange(*c);auto pos=c->getPosition();double at=a.beats(pos.getStart()),first=p.sourceBeatAt(*c,pos.getStart());
    v=jlimit(0.,1000000.,v);
    a.transaction("Marcadores MIDI");
    if(id==start){double beat=at+v-first;if(beat<0||beat>=a.beats(pos.getEnd())-.0001)return;c->setStart(TP(a.seconds(beat)),true,false);}
    if(id==end&&v>first+.0001)c->setEnd(TP(a.seconds(at+v-first)),true);
    if(id==position||id==length){
        double b=id==position?v:r.getStart(),len=id==length?v:r.getLength();
        if(len>=GridSettings::minimum)c->setLoopRangeBeats({BP(b),BD(len)});
    }
    redraw();
 }
 void setLoop(){
    auto* c=a.midiClip();if(!c||!a.clipsEditable())return;
    auto r=p.clipViewRange(*c);double b=0,e=0;
    a.transaction("Loop MIDI");
    if(p.timeSelection(*c,b,e)&&e>b)c->setLoopRangeBeats({BP(jmax(0.,b)),BD(e-b)});
    else if(c->isLooping())c->setLoopRangeBeats({});
    else if(!r.isEmpty())c->setLoopRangeBeats({BP(jmax(0.,r.getStart())),BD(r.getLength())});
    redraw();
 }
 void doubleLoop(te::MidiClip& c){
    a.transaction("Duplicar loop MIDI");
    p.duplicateNotes(c,true);
 }
 void invoke(int id);
 void header(Graphics&);void keys(Graphics&);void footer(Graphics&);
 int centre()const{return jmax(p.getWidth()>=850?580: (p.getWidth()>=700?468:(p.getWidth()>=555?350:186)),(p.getWidth()-183)/2);}
 bool hitHeader(const MouseEvent&);
 void curves(Graphics&,te::MidiClip&);
 void writeCurve(te::MidiClip&,const MouseEvent&,bool);
 void menu();void command(int);
};
#include "LivePianoActions.h"
#include "LivePianoLanes.h"
