Range<double> Piano::clipViewRange(const te::MidiClip& clip) const {
    if(clip.isLooping()){
        const auto start=clip.getLoopStartBeats().inBeats();
        return {start,start+clip.getLoopLengthBeats().inBeats()};
    }
    const auto position=clip.getPosition();
    return {clip.getContentBeatAtTime(position.getStart()).inBeats(),
            clip.getContentBeatAtTime(position.getEnd()).inBeats()};
}

double Piano::sourceBeatAt(const te::MidiClip& clip, te::TimePosition time){
    const double beat=clip.getContentBeatAtTime(time).inBeats();
    if(!clip.isLooping())return beat;
    const double length=clip.getLoopLengthBeats().inBeats(), start=clip.getLoopStartBeats().inBeats();
    if(length<=0)return beat;
    // The engine renders source notes at (note - loopStart) + repetition * length.
    double phase=beat-std::floor(beat/length)*length;
    if(phase<1.e-9||length-phase<1.e-9)
        phase=time==clip.getPosition().getEnd()?length:0.;
    return start+phase;
}

te::TimePosition Piano::timeAtSourceBeat(const te::MidiClip& clip,double source,te::TimePosition reference){
    const auto position=clip.getPosition();
    const double first=clip.getContentBeatAtTime(position.getStart()).inBeats();
    const double last=clip.getContentBeatAtTime(position.getEnd()).inBeats();
    double content=source;
    if(clip.isLooping()){
        const double length=clip.getLoopLengthBeats().inBeats();
        if(length>0){
            const double phase=jlimit(0.,length,source-clip.getLoopStartBeats().inBeats());
            const double now=jlimit(first,last,clip.getContentBeatAtTime(reference).inBeats());
            // Only choose among repetitions that intersect the trimmed Arrangement clip.
            const double earliest=std::ceil((first-phase)/length-1.e-9);
            const double latest=std::floor((last-phase)/length+1.e-9);
            auto cycle=std::round((now-phase)/length);
            if(earliest<=latest)cycle=jlimit(earliest,latest,cycle);
            content=phase+length*cycle;
        }
    }
    return clip.getTimeOfContentBeat(BP(jlimit(first,last,content)));
}

void Piano::resetNavigation(){
    overview.detach();
    zoomHistory.clear();widthFit.reset();heightFit.reset();
    rangeAnchor.reset();timeRangeFocused=false;
    noteFollowPaused=false;pitchWheelRemainder=0;pitchZoomRemainder=0;lastPlayheadPixel=-1;
}

void Piano::pauseFollowForEdit(){
    if(app.edit&&app.edit->getTransport().isPlaying())noteFollowPaused=true;
}

void Piano::toggleFollow(){
    if(noteFollowPaused)followPlayback=true;
    else followPlayback=!followPlayback;
    noteFollowPaused=false;updatePlayback();
}

void Piano::zoomTimeAt(double width,double anchor,double fraction){
    auto* clip=app.midiClip();
    const double maximum=clip?jmax(1024.,clipViewRange(*clip).getLength()):1024.;
    viewBeats=jlimit(minimumWidth,maximum,width);
    viewStart=jmax(minimumViewStart(),anchor-fraction*viewBeats);
}

void Piano::zoomPitchAt(int initialBase,int initialRows,int targetRows,double oldFraction,double newFraction){
    const auto choices=candidatePitches();
    if(choices.isEmpty())return;
    initialRows=jlimit(1,choices.size(),initialRows);
    targetRows=jlimit(1,choices.size(),targetRows);
    const int first=int(std::lower_bound(choices.begin(),choices.end(),initialBase)-choices.begin());
    const double anchor=jlimit(0,choices.size()-initialRows,first)+oldFraction*initialRows;
    const int next=jlimit(0,choices.size()-targetRows,roundToInt(anchor-newFraction*targetRows));
    if(targetRows!=initialRows&&!app.flLayout)preferredPitchHeight=double(jmax(1,velocityTop()-51))/targetRows;
    baseNote=choices[next];rows=targetRows;
    updatePitches();
}

void Piano::dragNavigation(const MouseEvent& e){
    if(e.getDistanceFromDragStart()<=3)return;
    stopAudition();
    const auto dx=e.position.x-down.x,dy=e.position.y-down.y;
    const double width=jmax(1,getWidth()-56),height=jmax(1,velocityTop()-51);
    const double firstY=1.-(down.y-51.)/height,nextY=1.-(e.position.y-51.)/height;
    if(navigationDrag==1){
        const auto anchor=navStart+(down.x-56.)/width*navBeats;
        zoomTimeAt(navBeats*std::exp2(-dy/100.),anchor,(e.position.x-56.)/width);
    }else if(navigationDrag==2){
        const double count=jlimit(1.,128.,navRows*std::exp2(-dx/100.));
        zoomPitchAt(navBase,navRows,roundToInt(count),firstY,nextY);
    }else{
        viewStart=jmax(minimumViewStart(),navStart-dx*navBeats/width);
        zoomPitchAt(navBase,navRows,navRows,firstY,nextY);
    }
    repaint();
}

void Piano::mouseWheelMove(const MouseEvent& e,const MouseWheelDetails& wheel){
    if(!app.midiClip())return;
    const double x=jlimit(0.,1.,(e.position.x-56.)/jmax(1,getWidth()-56));
    const double y=jlimit(0.,1.,1.-(e.position.y-51.)/jmax(1,velocityTop()-51));
    if(e.mods.isCtrlDown()){
        zoomTimeAt(viewBeats*std::exp2(-2.*wheel.deltaY),viewStart+x*viewBeats,x);
    }else if(e.mods.isAltDown()){
        const int visible=jmax(1,pitches.size());
        const double exact=jlimit(1.,128.,(visible+pitchZoomRemainder)*std::exp2(-2.*wheel.deltaY));
        const int target=roundToInt(exact);
        zoomPitchAt(baseNote,visible,target,y,y);
        pitchZoomRemainder=(rows==target)?exact-target:0.;
    }else{
        const bool horizontal=e.mods.isShiftDown();
        const double pan=horizontal&&wheel.deltaX==0?wheel.deltaY:wheel.deltaX;
        viewStart=jmax(minimumViewStart(),viewStart-pan*viewBeats*.6);
        if(!horizontal&&wheel.deltaY!=0){
            pitchWheelRemainder+=wheel.deltaY*20.;
            const int count=int(std::trunc(pitchWheelRemainder));
            if(count){
                const int visible=jmax(1,pitches.size());
                zoomPitchAt(baseNote,visible,visible,double(count)/visible,0.);
                pitchWheelRemainder-=count;
            }
        }
    }
    repaint();
}

void Piano::mouseMagnify(const MouseEvent& e,float factor){
    if(!app.midiClip()||!(factor>0))return;
    const double x=jlimit(0.,1.,(e.position.x-56.)/jmax(1,getWidth()-56));
    zoomTimeAt(viewBeats/factor,viewStart+x*viewBeats,x);repaint();
}

Range<double> Piano::noteTimeRange(bool selectedOnly) const {
    auto* clip=app.midiClip();if(!clip)return {};
    if(timeRangeFocused&&rangeAnchor&&rangeClipID==clip->itemID){
        const double beat=insertBeat(*clip);
        if(std::abs(beat-*rangeAnchor)>1.e-9)
            return {jmin(beat,*rangeAnchor),jmax(beat,*rangeAnchor)};
    }
    double from=std::numeric_limits<double>::max(),to=0.;
    for(auto* note:clip->getSequence().getNotes()){
        if((selectedOnly||!selection.isEmpty())&&!selection.contains(note->state))continue;
        from=jmin(from,note->getStartBeat().inBeats());to=jmax(to,note->getEndBeat().inBeats());
    }
    return to>from?Range<double>(from,to):Range<double>();
}

void Piano::rememberZoom(){
    const ZoomState state{viewStart,viewBeats,baseNote,rows};
    if(!zoomHistory.empty()){
        const auto& last=zoomHistory.back();
        if(last.start==state.start&&last.beats==state.beats&&last.base==state.base&&last.rows==state.rows)return;
    }
    if(zoomHistory.size()>=64)zoomHistory.erase(zoomHistory.begin());
    zoomHistory.push_back(state);
}

void Piano::zoomBy(double factor){
    if(!(factor>0))return;
    const auto selected=noteTimeRange(true);
    double anchor=viewStart+viewBeats*.5;
    if(!selected.isEmpty())anchor=(selected.getStart()+selected.getEnd())*.5;
    else if(auto* clip=app.midiClip()){
        const auto cursor=insertBeat(*clip);
        if(cursor>=viewStart&&cursor<=viewStart+viewBeats)anchor=cursor;
    }
    zoomTimeAt(viewBeats/factor,anchor,jlimit(0.,1.,(anchor-viewStart)/viewBeats));repaint();
}

void Piano::fitClipWidth(const te::MidiClip& clip){
    const auto range=clipViewRange(clip);
    viewStart=jmax(0.,range.getStart());viewBeats=jmax(minimumWidth,range.getLength());
}

void Piano::zoomTimeSelection(){
    auto* clip=app.midiClip();if(!clip)return;
    rememberZoom();
    auto range=noteTimeRange(false);
    if(range.isEmpty())fitClipWidth(*clip);
    else{viewStart=jmax(0.,range.getStart());viewBeats=jmax(minimumWidth,range.getLength());}
    repaint();
}

void Piano::zoomPitchSelection(){
    auto* clip=app.midiClip();if(!clip)return;
    const bool rangeOnly=timeRangeFocused&&rangeAnchor&&rangeClipID==clip->itemID;
    const auto range=rangeOnly?noteTimeRange(true):Range<double>();
    int low=128,high=-1;
    for(auto* note:clip->getSequence().getNotes()){
        if(!range.isEmpty()){
            if(note->getEndBeat().inBeats()<=range.getStart()||note->getStartBeat().inBeats()>=range.getEnd())continue;
        }else if(!selection.isEmpty()&&!selection.contains(note->state))continue;
        low=jmin(low,note->getNoteNumber());high=jmax(high,note->getNoteNumber());
    }
    if(high<low)return;
    rememberZoom();
    const auto choices=candidatePitches();
    const int first=choices.indexOf(low),last=choices.indexOf(high);
    if(first<0||last<first)return;
    rows=jmin(choices.size(),jmax(3,last-first+1));
    baseNote=choices[jlimit(0,choices.size()-rows,first-(rows-(last-first+1))/2)];
    updatePitches();repaint();
}

void Piano::zoomSelection(){zoomTimeSelection();}

void Piano::zoomBack(){
    if(zoomHistory.empty()){
        if(auto* clip=app.midiClip())fitClipWidth(*clip);
    }else{
        const auto previous=zoomHistory.back();zoomHistory.pop_back();
        viewStart=previous.start;viewBeats=previous.beats;baseNote=previous.base;rows=previous.rows;
    }
    updatePitches();repaint();
}

void Piano::zoomFit(bool vertical){
    auto* clip=app.midiClip();if(!clip)return;
    auto& previous=vertical?heightFit:widthFit;
    if(previous){
        if(vertical){baseNote=previous->base;rows=previous->rows;}
        else{viewStart=previous->start;viewBeats=previous->beats;}
        previous.reset();
    }else{
        previous=ZoomState{viewStart,viewBeats,baseNote,rows};
        if(!vertical)fitClipWidth(*clip);
        else{
            int low=128,high=-1;
            for(auto* n:clip->getSequence().getNotes()){low=jmin(low,n->getNoteNumber());high=jmax(high,n->getNoteNumber());}
            if(high>=low){
                const auto choices=candidatePitches();
                const int first=choices.indexOf(low),last=choices.indexOf(high);
                if(first>=0&&last>=first){
                    rows=jmin(choices.size(),jmax(3,last-first+3));
                    baseNote=choices[jlimit(0,choices.size()-rows,first-1)];
                }
            }
        }
    }
    updatePitches();repaint();
}

double Piano::playbackBeat() const {
    auto* clip=app.midiClip();if(!clip||!app.edit->getTransport().isPlaying())return -1.;
    const auto time=app.edit->getTransport().getPosition(),start=clip->getPosition().getStart(),end=clip->getPosition().getEnd();
    return time>=start&&time<end?sourceBeatAt(*clip,time):-1.;
}

#include "PianoOverview.cpp.h"
