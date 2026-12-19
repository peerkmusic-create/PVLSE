namespace pianoGrid { static void bands(Graphics&,Piano&,const te::MidiClip&,int,int,bool); static void draw(Graphics&,Piano&,const te::MidiClip&,bool,bool); }
#pragma once
void Piano::resized(){
 bool live=!app.flLayout,notes=!live||!app.livePiano||app.livePiano->tab==0;
 previewButton.setButtonText(live?"":"PREESCUCHA");
 int width=getWidth();
 const int gridHeight=velocityTop()-51;
 if(live&&notes&&app.detailMidi&&app.midiClip()&&gridHeight>0&&!active&&gridHeight!=previousGridHeight){
    if(previousGridHeight>0){
       // A splitter drag changes the number of visible keys, not the pitch zoom.
       int middle=baseNote+rows/2;
       rows=jlimit(1,128,roundToInt(gridHeight/preferredPitchHeight));
       baseNote=jlimit(0,128-rows,middle-rows/2);
    }
    previousGridHeight=gridHeight;updatePitches();
 }
 previewButton.setVisible(!live&&width>=485);previewButton.setBounds(5,3,101,23);
 int left=live?(width>=700?246:width>=555?120:2):(width>=485?112:2);
 int y=live?1:3,h=live?19:23;
 keySelector.setVisible(!live||!app.livePiano||!app.livePiano->isVisible());keySelector.setBounds(left,y,55,h);
 scaleSelector.setVisible(keySelector.isVisible());scaleSelector.setBounds(left+57,y,jmin(live&&width<555?121:158,jmax(55,width-left-60)),h);
 guideMode.setVisible(keySelector.isVisible()&&(live?width>=850:width>=600));guideMode.setBounds(left+218,y,105,h);
 laneButton.setVisible(notes&&velocityTop()>51&&getWidth()>56);laneButton.setBounds(2,velocityTop()+4,live?31:50,live?17:21);
 int x=live&&notes&&getWidth()>640?411:56;
 overview.setBounds(x,velocityBottom(),jmax(0,getWidth()-x),overviewHeight);
}
void LivePiano::header(Graphics& g){
 int w=p.getWidth(),x=centre();g.setColour(base);g.fillRect(0,0,w,51);g.setColour(edge);g.drawHorizontalLine(20,0,w);
 auto btn=[&](int left,int width,String s,bool on=false){
    g.setColour(on?band:Colour(0xff201533));g.fillRect(left,3,width,15);g.setColour(ink);g.setFont(Font(11.9f,Font::bold));g.drawText(s,left,3,width,15,Justification::centred);
 };
 if(w>=555){
    btn(3,22,"");g.drawEllipse(9.f,6.f,6.f,6.f,1.f);g.drawLine(14,11,18,15);
    btn(34,36,"Fold",p.setting("pvlseFold"));btn(74,38,"Scale",p.setting("pvlseScaleOnly"));
 }
 if(w>=700){
    btn(119,13,"");if(!p.setting("pvlseHideScaleHighlight")){g.setColour(lime);g.fillRect(122,7,7,7);}
    g.setColour(ink);g.drawText("Highlight Scale",136,2,108,17,Justification::centredLeft);
 }
 for(int i=0;i<3;i++){
    int left=x+i*61;g.setColour(tab==i?band:base);g.fillRect(left,2,61,18);g.setColour(edge);g.drawVerticalLine(left,2.f,20.f);
    g.setColour(ink);g.drawText(i==0?"Notes":i==1?"Envelopes":"MPE",left,2,61,18,Justification::centred);
 }
 if(tab){
    String title=tab==1?("CC "+String(cc)+"  "+te::MidiControllerEvent::getControllerTypeName(cc)):expression==0?"Pressure":expression==1?"Slide / Timbre":"Pitch Bend";
    int left=x+192;
    g.setColour(aqua);g.drawText(title+String::fromUTF8(" ▾"),left,2,jmax(0,w-90-left),18,Justification::centredLeft);
 }
 if(w>x+213){int left=jmax(w-91,x+185);g.setColour(ink);g.drawFittedText(a.noteGrid.label(p.pixels()),left,2,w-left-3,17,Justification::centredRight,1,.75f);}
 g.setColour(band);g.fillRect(0,21,56,17);g.setColour(edge);g.fillRect(30,38,25,13);
 g.setColour(p.previewEnabled?aqua:ink);Path phones;phones.addCentredArc(42,45,4,4,0,-1.7f,1.7f,true);g.strokePath(phones,PathStrokeType(1.f));g.fillRect(37,44,2,4);g.fillRect(45,44,2,4);
}
void LivePiano::keys(Graphics& g){
 float h=p.noteHeight();int w=p.getWidth(),key=p.scaleKey(),mode=p.scaleType();
 const auto hoverY=p.isMouseOver()?p.getMouseXYRelative().getY():-1;
 bool highlight=!p.setting("pvlseHideScaleHighlight");
 g.setColour(base);g.fillRect(0,51,56,p.velocityTop()-51);
 for(int i=0;i<p.pitches.size();++i){
    int n=p.pitches[p.pitches.size()-1-i],y=51+roundToInt(i*h),dy=roundToInt((i+1)*h)-roundToInt(i*h);
    bool black=MidiMessage::isMidiNoteBlack(n);if(dy<=0)continue;
    bool active=p.auditionPitch==n||p.soundingPitches.contains(n);
    const bool guide=highlight&&music_tables::inScale(n,key,mode);
    if(active||guide){
        g.setColour(active?aqua.withAlpha(.18f):ink.withAlpha(n%12==key?.060f:.022f));
        g.fillRect(56,y,w-56,dy);
    }
    if(n%12==0&&dy>=6){g.setColour(edge.withAlpha(.34f));g.drawHorizontalLine(y+dy-1,56,w);}
    if(guide){g.setColour(n%12==key?aqua:ink);g.fillRect(0,y,n%12==key?3:1,dy);}
    g.setColour(active?aqua:Colour(0xffcfced5));g.fillRect(30,y,26,dy);g.setColour(Colour(0xffb494fb));if(!active)g.fillRect(48,y,8,dy);
    if(black){g.setColour(active?lime:Colour(0xff584681));g.fillRect(30,y,26,dy);g.setColour(edge.withAlpha(.66f));g.drawHorizontalLine(y,30,48);}
    if(!black&&dy>4){g.setColour(edge.withAlpha(.55f));g.drawHorizontalLine(y+dy-1,30,56);}
    if(((n%12==0||(highlight&&n%12==key&&dy>=11))&&h*12.f>11.f)||active||(hoverY>=y&&hoverY<y+dy)){
        g.setColour(active||n%12==key?aqua:ink);g.setFont(Font(11.8f,Font::bold));g.drawText(name(n),2,y+(dy-13)/2,27,13,Justification::centredLeft);
    }
 }
 g.setColour(edge);g.drawVerticalLine(29,51,p.velocityTop());g.drawVerticalLine(55,51,p.velocityTop());
}
void LivePiano::footer(Graphics& g){
 int w=p.getWidth(),y=p.velocityTop();g.setColour(Colour(0xff412e65));g.fillRect(0,y,w,64);if(auto* cl=a.midiClip()){Graphics::ScopedSaveState save(g);g.reduceClipRegion(56,y,w-56,64);pianoGrid::bands(g,p,*cl,y,y+64,false);pianoGrid::draw(g,p,*cl,false,false);}g.setColour(edge);g.drawHorizontalLine(y,0,w);
 g.setFont(Font(10.9f,Font::bold));g.setColour(ink);
 for(int i=0;i<3;++i){int top=y+9+24*i;g.drawText(String(i==0?p.laneMax():i==1?(p.laneMax()+1)/2:p.laneMin()),31,top-6,20,12,Justification::centredRight);g.drawHorizontalLine(top,51,56);}
 if(w<=640)return;
 g.setColour(base);g.fillRect(0,y+64,411,14);
 const char* labels[]{"Velocity","Randomize","Ramp","Deviation"};for(int i=0;i<4;i++){g.setColour(i==0?band:edge);g.fillRect(3+i*101,y+64,98,14);g.setColour(ink);g.drawText(i==0&&p.chanceLane?"Probability":labels[i],3+i*101,y+64,98,14,Justification::centred);}
}
bool LivePiano::hitHeader(const MouseEvent& e){
 auto* c=a.midiClip();if(!c)return false;int x=e.x,w=p.getWidth(),mid=centre();
 loopDrag=0;
 if(e.y>=p.velocityBottom()&&!tab&&w>640&&x<411){
    if(x<104)p.setChanceLane(!p.chanceLane);
    else if(a.clipsEditable()){
        if(x<205)a.applyMidiTool(1,0.,32,0,Random::getSystemRandom().nextInt64());
        else if(x<306)a.advancedMidiTools(2);
        else if(auto v=number(String::fromUTF8("Desviación de velocidad"),10,"De -127 a 127")){
            a.transaction();for(auto* n:c->getSequence().getNotes())if(p.selection.isEmpty()||p.selection.contains(n->state))n->state.setProperty("pvlseVelocityDeviation",roundToInt(jlimit(-127.,127.,*v)),&a.edit->getUndoManager());
        }
    }
    redraw();return true;
 }
 if(e.y>=21){
    if(e.y<51&&x<56){if(x>=29)p.togglePreview();else p.scaleMenu();p.repaint();return true;}
    if(!e.mods.isPopupMenu()&&e.y>=39&&e.y<50&&p.selection.isEmpty()&&!p.timeRangeFocused&&c->isLooping()&&a.clipsEditable()&&!e.mods.isCtrlDown()){
       loopRange=p.clipViewRange(*c);double left=56+(loopRange.getStart()-p.viewStart)*p.pixels(),right=left+loopRange.getLength()*p.pixels();
       loopDrag=std::abs(x-left)<=7?1:std::abs(x-right)<=7?2:(x>=left&&x<=right?3:0);
       if(loopDrag){a.transaction("Mover loop MIDI");return true;}
    }
    if(e.y>=50&&tab){writeCurve(*c,e,true);return true;}
    return false;
 }
 if(x<30){p.rememberZoom();frame(*c);}
 else if(x<72)p.setSetting("pvlseFold",!p.setting("pvlseFold"));
 else if(x<116)p.setSetting("pvlseScaleOnly",!p.setting("pvlseScaleOnly"));
 else if(w>=700&&x>=116&&x<244)p.setSetting("pvlseHideScaleHighlight",!p.setting("pvlseHideScaleHighlight"));
 else if(x>=mid&&x<mid+183){tab=(x-mid)/61;editing=false;target={};p.resized();}
 else if(x>w-90)a.gridMenu(true);
 else if(tab&&x>=mid+183){
    PopupMenu m;
    if(tab==2){m.addItem(1,"Pressure",true,expression==0);m.addItem(2,"Slide / Timbre",true,expression==1);m.addItem(3,"Pitch Bend",true,expression==2);}
    else for(int i=0;i<120;i+=10){PopupMenu list;for(int j=i;j<i+10;++j)list.addItem(j+1,"CC "+String(j)+"  "+te::MidiControllerEvent::getControllerTypeName(j),true,j==cc);m.addSubMenu("CC "+String(i)+" - "+String(i+9),list);}
    if(int n=pvlseui::showMenu(m)){if(tab==1)cc=n-1;else expression=n-1;}
 }else if(x>=309)p.showLayerMenu();else p.scaleMenu();
 redraw();return true;
}
void LivePiano::curves(Graphics& g,te::MidiClip& c){
 int w=p.getWidth(),h=p.velocityBottom()-51;g.setColour(rowB);g.fillRect(0,51,w,h);
 auto X=[&](double beat){return float(56+(beat-p.viewStart)*p.pixels());};
 auto Y=[&](double v){return 56.f+(h-10)*(1.f-float(jlimit(0.,1.,v)));};
 g.setFont(Font(11.8f,Font::bold));
 for(int i=0;i<=4;++i){double value=.25*i;float y=Y(value);g.setColour(band);g.drawHorizontalLine(roundToInt(y),56,w);g.setColour(ink);g.drawText(String(roundToInt(tab==1?value*127:expression==2?(value-.5)*96:value*100)),0,roundToInt(y)-7,50,14,Justification::centredRight);}
 Graphics::ScopedSaveState save(g);g.reduceClipRegion(56,51,w-56,h);double grid=a.noteGrid.quantum(p.pixels());while(grid*p.pixels()<8)grid*=2;
 g.setColour(edge);for(double b=std::ceil(p.viewStart/grid)*grid;b<=p.viewStart+p.viewBeats;b+=grid)g.drawVerticalLine(roundToInt(X(b)),51,51+h);
 auto draw=[&](std::vector<std::pair<double,double>>& pts,double last,Colour col,bool stepped){
    std::sort(pts.begin(),pts.end());Path path;float prev=0;bool first=true;
    for(auto pt:pts){float x=X(pt.first),y=Y(pt.second);if(first)path.startNewSubPath(x,y);else{if(stepped)path.lineTo(x,prev);path.lineTo(x,y);}first=false;prev=y;g.setColour(col);g.fillEllipse(x-3,y-3,6,6);}
    if(!first){path.lineTo(X(last),prev);g.setColour(col);g.strokePath(path,PathStrokeType(1.7f));}
 };
 auto& seq=c.getSequence();
 if(tab==1){
    std::vector<std::pair<double,double>> pts;for(auto* ev:seq.getControllerEvents())if(ev->getType()==cc)pts.emplace_back(ev->getBeatPosition().inBeats(),(ev->getControllerValue()>>7)/127.);
    draw(pts,p.viewStart+p.viewBeats,aqua,true);if(pts.empty()){g.setColour(ink);g.drawText("Dibuja la envolvente MIDI",65,60,w-72,20,Justification::centredLeft);}
 }else{
    auto type=expression==2?te::IDs::PITCHBEND:expression?te::IDs::TIMBRE:te::IDs::PRESSURE;
    auto init=expression==2?te::IDs::bend:expression?te::IDs::timb:te::IDs::pres;
    auto normal=[&](double v){return expression==2?.5+v/96.:v;};
    for(auto* n:seq.getNotes()){
       bool active=p.selection.contains(n->state);double b=n->getStartBeat().inBeats(),e=n->getEndBeat().inBeats();
       if(e<p.viewStart||b>p.viewStart+p.viewBeats)continue;
       g.setColour(active?band:base);g.fillRect(Rectangle<float>(X(b),51,X(e)-X(b),h));g.setColour(ink);
       g.drawText(name(n->getNoteNumber()),int(X(b))+3,54,jmax(0,int(X(e)-X(b))-4),15,Justification::centredLeft);
       std::vector<std::pair<double,double>> pts{{b,normal(double(n->state.getProperty(init,expression==1?.5:0.)))}};
       for(auto point:n->state)if(point.hasType(type))pts.emplace_back(b+double(point[te::IDs::b]),normal(double(point[te::IDs::v])));
       draw(pts,e,active?lime:aqua,true);
    }
    if(seq.getNotes().isEmpty()){g.setColour(ink);g.drawText(String::fromUTF8("Crea una nota en Notes para editar su expresión"),65,60,w-72,20,Justification::centredLeft);}
 }
}
void LivePiano::writeCurve(te::MidiClip& c,const MouseEvent& e,bool begin){
 if(!a.clipsEditable()||p.velocityBottom()<=61||e.x<56)return;
 auto& seq=c.getSequence();auto& u=a.edit->getUndoManager();
 auto r=p.clipViewRange(c);if(r.getLength()<=.00001)return;
 double raw=jlimit(r.getStart(),r.getEnd()-.00001,p.viewStart+(e.x-56)/p.pixels());
 if(begin){editing=false;erase=e.mods.isPopupMenu();target={};if(tab==2){
    for(auto* n:seq.getNotes())if(raw>=n->getStartBeat().inBeats()&&raw<n->getEndBeat().inBeats()){target=n->state;if(p.selection.contains(target))break;}
    if(!target.isValid())return;
    p.selection.clear();p.selection.add(target);
 }
 a.transaction(tab==1?"Editar CC MIDI":String::fromUTF8("Editar expresión MPE"));editing=true;
 }
 if(!editing)return;
 double x0=r.getStart(),x1=r.getEnd();
 if(tab==2){auto* n=seq.getNoteFor(target);if(!n)return;x0=n->getStartBeat().inBeats();x1=n->getEndBeat().inBeats();c.setMPEMode(true);}
 double beat=jlimit(x0,jmax(x0,x1-.00001),a.noteGrid.quantize(raw,p.pixels(),e.mods.isAltDown()));
 float level=jlimit(0.f,1.f,1.f-(e.y-56.f)/(p.velocityBottom()-61.f));
 if(begin){prevBeat=beat;prevLevel=level;}
 double step=jmax(.000001,2./p.pixels());if(a.noteGrid.snap!=e.mods.isAltDown())step=jmax(step,a.noteGrid.quantum(p.pixels()));
 int count=jlimit(1,1024,roundToInt(std::abs(beat-prevBeat)/step));
 double left=jmin(beat,prevBeat)-.0000001,right=jmax(beat,prevBeat)+.0000001;
 if(erase){left-=4./p.pixels();right+=4./p.pixels();}
 auto type=expression==2?te::IDs::PITCHBEND:expression?te::IDs::TIMBRE:te::IDs::PRESSURE;
 auto init=expression==2?te::IDs::bend:expression?te::IDs::timb:te::IDs::pres;
 if(tab==1)seq.removeControllersBetween(cc,BP(left),BP(right),&u);
 else{
    if(erase&&left<=x0)target.removeProperty(init,&u);
    for(int i=target.getNumChildren();--i>=0;){auto v=target.getChild(i);double b=x0+double(v[te::IDs::b]);if(v.hasType(type)&&b>=left&&b<right)target.removeChild(i,&u);}
 }
 if(!erase)for(int i=prevBeat==beat?count:0;i<=count;++i){
    double f=double(i)/count,b=prevBeat+f*(beat-prevBeat),v=prevLevel+f*(level-prevLevel);
    if(tab==1)seq.addControllerEvent(BP(b),cc,roundToInt(v*127)<<7,&u);
    else{if(expression==2)v=(v-.5)*96.;if(b-x0<.000001)target.setProperty(init,v,&u);
       else{ValueTree item(type);item.setProperty(te::IDs::b,b-x0,nullptr);item.setProperty(te::IDs::v,v,nullptr);target.addChild(item,-1,&u);}}
 }
 prevBeat=beat;prevLevel=level;p.repaint();a.timeline.repaint();
}
