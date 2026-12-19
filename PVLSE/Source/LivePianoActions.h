#pragma once
void LivePiano::invoke(int id){
 auto* c=a.midiClip();if(!id||!c)return;
 p.grabKeyboardFocus();a.focus=Main::notes;
 if(id==clipHeader){open=!open;repaint();return;}if(id==pitchTime){expanded=!expanded;repaint();return;}
 if(!a.clipsEditable())return;
 auto r=p.clipViewRange(*c);auto pos=c->getPosition();auto& s=c->getSequence();auto& u=a.edit->getUndoManager();
 double at=p.insertBeat(*c),b=p.sourceBeatAt(*c,pos.getStart()),e=b+a.beats(pos.getEnd())-a.beats(pos.getStart());
 if(id==startSet||id==endSet||id==positionSet||id==lengthSet){marker(id==startSet?start:id==endSet?end:id==positionSet?position:length,id==lengthSet?at-r.getStart():at);return;}
 if(id==start||id==end||id==position||id==length){
    double t=id==start?b:id==end?e:id==position?r.getStart():r.getLength();
    if(auto v=number(id==start?"Start":id==end?"End":id==position?"Position":"Length",t,"En negras. El origen del clip es 0."))marker(id,*v);
    return;
 }
 if(id==duplicate){doubleLoop(*c);redraw();return;}
 if(id==loop){setLoop();return;}
 if(id==launch){
    PopupMenu m;auto* q=c->getLaunchQuantisation();if(!q)return;
    auto names=te::getLaunchQTypeChoices();m.addItem(1,"Global",true,c->usesGlobalLaunchQuatisation());
    for(int i=0;i<names.size();++i)m.addItem(2+i,names[i],true,!c->usesGlobalLaunchQuatisation()&&int(q->type.get())==i);
    if(auto n=pvlseui::showMenu(m)){a.transaction();c->setUsesGlobalLaunchQuatisation(n==1);if(n>1)q->type=te::LaunchQType(n-2);}return;
 }
 if(id==tonalMode){p.setSetting("pvGuideOnly",!p.setting("pvGuideOnly"));redraw();return;}
 if(id==signature||id==unit||id==root||id==scale){
    PopupMenu m;
    for(int i=0;i<(id==root?12:id==scale?music_tables::scaleCount:id==unit?6:32);++i){
       int v=id==unit?1<<i:id==signature?i+1:i;
       String label=id==root?MidiMessage::getMidiNoteName(60+i,true,false,3):id==scale?String::fromUTF8(music_tables::scales[i].name):String(v);
       m.addItem(i+1,label,true,v==(id==root?p.scaleKey():id==scale?p.scaleType():id==unit?denominator(*c):numerator(*c)));
    }
    if(int n=pvlseui::showMenu(m))p.setSetting(id==signature?"pvMeter":id==unit?"pvUnit":id==root?"pvlseScaleKey":"pvlseScaleType",id==unit?1<<(n-1):id==signature?n:n-1);
    redraw();return;
 }
 if(id==snap){p.setSetting("pvlseSnapScale",!p.setting("pvlseSnapScale"));redraw();return;}
 if(id==grid){a.gridMenu(true);return;}if(id==fit){p.harmonicTool(1);return;}if(id==transform){arpOpen=!arpOpen;repaint();return;}
 if(id==arpMenu){a.advancedMidiTools();return;}
 if(id==arpStyle||id==arpRate){
    PopupMenu choices;
    for(int i=0;i<(id==arpStyle?3:7);++i){
        String title=id==arpStyle?String(i==0?"Up":i==1?"Down":"Up / Down"):("1/"+String(1<<i));
        choices.addItem(i+1,title,true,id==arpStyle?styleIndex==i:rate==(1<<i));
    }
    if(int choice=pvlseui::showMenu(choices)){if(id==arpStyle)styleIndex=choice-1;else rate=1<<(choice-1);}
    repaint();return;
 }
 if(id==arpDist||id==arpGate||id==arpSteps){
    if(auto v=number(id==arpDist?"Distance":id==arpGate?"Gate":"Steps",id==arpDist?distance:id==arpGate?gate:octaves)){
        if(id==arpDist)distance=roundToInt(jlimit(-24.,24.,*v));
        if(id==arpGate)gate=roundToInt(jlimit(1.,100.,*v));
        if(id==arpSteps)octaves=roundToInt(jlimit(1.,8.,*v));
    }
    repaint();return;
 }
 if(id==humanAmount||id==interval){if(auto value=number(id==interval?"Intervalo en semitonos":"Humanize (%)",id==interval?steps:amount)){
    if(id==interval)steps=roundToInt(jlimit(-48.,48.,*value));else amount=roundToInt(jlimit(0.,100.,*value));}repaint();return;}
 double q=a.noteGrid.quantum(p.pixels());
 if(id==legato){
    a.transaction("Legato");p.active=nullptr;
    std::vector<double> onsets;for(auto* note:s.getNotes())onsets.push_back(note->getStartBeat().inBeats());
    std::sort(onsets.begin(),onsets.end());
    int changed=0;auto all=s.getNotes();
    for(auto* note:all)if(p.selection.isEmpty()||p.selection.contains(note->state)){
        double startAt=note->getStartBeat().inBeats();auto it=std::upper_bound(onsets.begin(),onsets.end(),startAt+1.e-7);
        double until=it==onsets.end()?r.getEnd():*it;
        if(until>startAt+1.e-7){note->setStartAndLength(BP(startAt),BD(until-startAt),&u);++changed;}
    }
    a.setStatus("Legato   /   "+String(changed)+" notas");redraw();return;
 }
 if(id==reverse||id==human){a.applyMidiTool(id==reverse?7:id==legato?3:1,id==human?q*amount/200.:0.,amount,0,Random::getSystemRandom().nextInt64());return;}
 if(id==generate){
    PopupMenu m;m.addItem(1,"Ritmo a negras");m.addItem(2,"Bajo sincopado");m.addItem(3,String::fromUTF8("Melodía en la escala"));m.addItem(4,"Acorde a partir de las notas...");
    int n=pvlseui::showMenu(m);if(!n)return;
    if(n==4){p.scaleMenu();return;}
    a.transaction("Generar notas");double left=r.getStart(),right=r.getEnd(),f=0,t=0;
    if(p.timeSelection(*c,f,t)){left=f;right=t;}
    p.selection.clear();double d=n==1?1.:n==2?.25:jmax(.125,q);
    for(int i=0;i<4096&&left+i*d<right-.00001;++i){
       if(n==2&&((0x4924>>(i%16))&1)==0)continue;
       int pitch=music_tables::snapToScale((n==3?60+Random::getSystemRandom().nextInt(12):36)+p.scaleKey(),p.scaleKey(),p.scaleType());
       double atBeat=left+i*d;bool exists=false;for(auto* note:s.getNotes())if(note->getNoteNumber()==pitch&&atBeat>=note->getStartBeat().inBeats()&&atBeat<note->getEndBeat().inBeats()){exists=true;break;}
       if(!exists)if(auto* note=s.addNote(pitch,BP(atBeat),BD(jmin(d*.76,right-atBeat)),i%4?91:112,0,&u))p.selection.add(note->state);
    }
    p.zoomPitchSelection();redraw();return;
 }
 Array<te::MidiNote*> notes;double first=1.e10,last=0;int hi=-1,lo=128;
 for(auto* n:s.getNotes())if(p.selection.isEmpty()||p.selection.contains(n->state)){
    notes.add(n);first=jmin(first,n->getStartBeat().inBeats());last=jmax(last,n->getEndBeat().inBeats());lo=jmin(lo,n->getNoteNumber());hi=jmax(hi,n->getNoteNumber());
 }
 if(id==extract){
    if(notes.isEmpty())return;
    a.transaction("Extraer groove");Array<var> values;
    for(int i=0;i<16;++i){
        double sum=0;int count=0;for(auto* n:notes){double z=n->getStartBeat().inBeats()*4.;if((roundToInt(z)%16)==i){sum+=(z-std::round(z))*.25;++count;}}
        values.add(count?sum/count:0.);
    }
    c->state.setProperty("pvGrooveOffsets",var(values),&u);c->state.setProperty("pvGroove","Clip 16ths",&u);redraw();return;
 }
 if(id==groove){
    PopupMenu m;m.addItem(1,"Straight");m.addItem(2,"Swing 16ths");m.addItem(3,"Swing 8ths");m.addItem(4,"Clip 16ths",c->state.hasProperty("pvGrooveOffsets"));
    int n=pvlseui::showMenu(m);if(!n)return;p.setSetting("pvGroove",n==1?"Straight":n==2?"Swing 16ths":n==3?"Swing 8ths":"Clip 16ths");repaint();return;
 }
 if(notes.isEmpty())return;
 if(id==arpRun){
    double step=4./rate;
    if(last<=first||(last-first)/step>16384)return;
    std::vector<std::pair<int,int>> pitches;
    for(int k=0;k<octaves;++k)for(auto* n:notes){
        int pitch=n->getNoteNumber()+k*distance;
        if(pitch>=0&&pitch<=127)pitches.emplace_back(pitch,n->getVelocity());
    }
    std::sort(pitches.begin(),pitches.end());
    pitches.erase(std::unique(pitches.begin(),pitches.end(),[](auto x,auto y){return x.first==y.first;}),pitches.end());
    if(pitches.empty())return;
    a.transaction("Arpeggiate");p.selection.clear();p.active=nullptr;
    for(auto* n:notes)s.removeNote(*n,&u);
    int count=int(pitches.size());
    for(int i=0;first+i*step<last-1.e-8;++i){
        int idx=i%count;if(styleIndex==1)idx=count-1-idx;
        if(styleIndex==2&&count>1){int phase=i%(2*count-2);idx=phase<count?phase:2*count-2-phase;}
        double when=first+i*step;
        if(auto* added=s.addNote(pitches[idx].first,BP(when),BD(jmin(last-when,step*gate*.01)),pitches[idx].second,0,&u))p.selection.add(added->state);
    }
    p.finishOverlaps(*c);p.zoomPitchSelection();redraw();return;
 }
 double ratio=id==twice?2.:id==half?.5:1.;int delta=steps;
 if(id==stretch){auto v=number(String::fromUTF8("Factor de duración"),1.);if(!v)return;ratio=jlimit(.0625,16.,*v);}
 if(id==transpose||(id==addInterval&&!steps)){auto v=number("Semitonos",id==addInterval?7:0);if(!v)return;delta=roundToInt(jlimit(-127.,127.,*v));if(!delta)return;if(id==addInterval)steps=delta;}
 a.transaction("Editar notas MIDI");p.active=nullptr;
 if(id==addInterval)p.selection.clear();
 for(auto* n:notes){
    double time=n->getStartBeat().inBeats(),dur=n->getLengthBeats().inBeats();
    if(id==applyGroove){
        String pattern=c->state.getProperty("pvGroove","Swing 16ths").toString();
        double cell=pattern=="Swing 8ths"?.5:.25;int tick=roundToInt(time/cell);
        double offset=pattern=="Straight"?0.:tick%2?cell*.16:0.;
        auto grooveData=c->state["pvGrooveOffsets"];
        if(pattern=="Clip 16ths"&&grooveData.isArray())offset=double(grooveData[tick%16]);
        n->setStartAndLength(BP(jmax(0.,cell*tick+offset)),BD(dur),&u);
    }
    if(id==invert)n->setNoteNumber(lo+hi-n->getNoteNumber(),&u);
    if(id==transpose)n->setNoteNumber(n->getNoteNumber()+jlimit(-lo,127-hi,delta),&u);
    if(id==addInterval&&isPositiveAndBelow(n->getNoteNumber()+delta,128)){
        auto* copy=s.addNote(*n,&u);copy->setNoteNumber(n->getNoteNumber()+delta,&u);p.selection.add(copy->state);
    }
    if(id==setLen||ratio!=1.){
        double factor=id==setLen?q/jmax(GridSettings::minimum,dur):ratio;
        for(auto point:n->state)if(te::MidiExpression::isExpression(point.getType()))point.setProperty(te::IDs::b,double(point[te::IDs::b])*factor,&u);
        n->setStartAndLength(BP(first+(time-first)*ratio),BD(jmax(GridSettings::minimum,dur*factor)),&u);
    }
 }
 if(ratio>1.&&first+(last-first)*ratio>r.getEnd()){
    double endBeat=first+(last-first)*ratio;
    if(c->isLooping())c->setLoopRangeBeats({BP(r.getStart()),BD(endBeat-r.getStart())});
    c->setEnd(TP(a.seconds(jmax(a.beats(pos.getEnd()),a.beats(pos.getStart())+endBeat-b))),true);p.fitClipWidth(*c);
 }
 redraw();
}
#include "LivePianoPopup.h"
void LivePiano::command(int id){
 auto* c=a.midiClip();if(!c||!id)return;
 auto key=[&](int code,int mods){a.keyPressed(KeyPress(code,mods,0),&p);};constexpr int ctrl=ModifierKeys::ctrlModifier;
 if(id==1)a.quantizeNotes();if(id==2)a.quantizeSettings();if(id==3)key('0',0);if(id==4)invoke(extract);
 if(id==5)key('E',ctrl);if(id==6)a.consolidate();if(id==7)key('J',ctrl|ModifierKeys::altModifier);
 if(id==8&&a.clipsEditable()){
    double left=0,right=0;if(!p.timeSelection(*c,left,right)){if(p.selection.isEmpty())return;auto r=p.noteTimeRange(true);left=r.getStart();right=r.getEnd();}
    if(right<=left)return;
    auto pos=c->getPosition();double b=a.beats(pos.getStart()),s=p.sourceBeatAt(*c,pos.getStart());
    auto begin=TP(a.seconds(b+left-s)),finish=TP(a.seconds(b+right-s));
    if(begin<pos.getEnd()&&finish>pos.getStart()){
       a.transaction("Recortar clip MIDI");if(begin>pos.getStart())c->setStart(begin,true,false);if(finish<pos.getEnd())c->setEnd(finish,true);
       if(c->isLooping()){c->setLoopRangeBeats({BP(left),BD(right-left)});c->setOffset(TD(0));}
       p.fitClipWidth(*c);a.refreshEditing();
    }
 }
 if(id==9)key('E',ctrl|ModifierKeys::shiftModifier);
 if(id==10)p.setSetting("pvBarOrigin",p.insertBeat(*c));
 if(id==11)setLoop();if(id==12)invoke(startSet);if(id==13)invoke(positionSet);
 if(id==14)p.zoomSelection();if(id==15){p.rememberZoom();p.fitClipWidth(*c);p.baseNote=0;p.rows=128;}
 if(id==16||id==17)p.zoomFit(id==17);
 if(id==18||id==19){if(id==18)a.noteGrid.narrower();else a.noteGrid.wider();a.saveUI();}
 if(id==20){a.draw=!a.draw;if(p.setting("pvlseLockDrawPitch"))p.setSetting("pvlseLockDrawPitch",false);}
 if(id==21)p.setSetting("pvlseHideScaleHighlight",!p.setting("pvlseHideScaleHighlight"));
 if(id==22)a.pianoMenu();
 redraw();
}
