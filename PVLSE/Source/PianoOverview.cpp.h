void PianoOverview::detach(){
    if(source.isValid())source.removeListener(this);
    source={};thumbnail={};changed=true;dragging=0;playbackPixel=-1;
}

void PianoOverview::observe(te::MidiClip& clip){
    auto& sequence=clip.getSequence();
    if(source!=sequence.state){
        detach();source=sequence.state;source.addListener(this);
    }
    if(!changed)return;
    const auto& notes=sequence.getNotes();
    double from=0,to=0;
    if(!notes.isEmpty()){
        from=notes.getFirst()->getStartBeat().inBeats();
        for(auto* note:notes)to=jmax(to,note->getEndBeat().inBeats());
    }
    noteSpan={from,to};thumbnail={};changed=false;
}

Range<double> PianoOverview::extent(te::MidiClip& clip) const {
    if(dragging)return dragSpan;
    const auto clipArea=piano.clipViewRange(clip);
    auto a=jmin(piano.viewStart,clipArea.getStart()), b=jmax(piano.viewStart+piano.viewBeats,clipArea.getEnd());
    if(!noteSpan.isEmpty()){a=jmin(a,noteSpan.getStart());b=jmax(b,noteSpan.getEnd());}
    return {a,jmax(a+Piano::minimumWidth,b)};
}

void PianoOverview::paint(Graphics& g){
    auto* clip=piano.app.midiClip();if(!clip||getWidth()<=0||getHeight()<=0)return;
    observe(*clip);
    const auto span=extent(*clip);
    const auto xAt=[&](double beat){return float((beat-span.getStart())/span.getLength()*getWidth());};
    if(thumbnail.isNull()||thumbnail.getWidth()!=getWidth()||thumbnail.getHeight()!=getHeight()||span!=renderedSpan){
        thumbnail=Image(Image::RGB,getWidth(),getHeight(),true);
        Graphics notes(thumbnail);notes.fillAll(palette::bg);
        const auto& events=clip->getSequence().getNotes();
        int low=127,high=0;
        for(auto* note:events){low=jmin(low,note->getNoteNumber());high=jmax(high,note->getNoteNumber());}
        notes.setColour(palette::dim);
        for(auto* note:events){
            const auto x=xAt(note->getStartBeat().inBeats());
            const float y=high>low?2.f+float(high-note->getNoteNumber())*(getHeight()-5)/(high-low):getHeight()*.5f;
            notes.drawHorizontalLine(roundToInt(y),x,jmax(x+1.f,xAt(note->getEndBeat().inBeats())));
        }
        renderedSpan=span;
    }
    g.drawImageAt(thumbnail,0,0);
    const float x=xAt(piano.viewStart), right=xAt(piano.viewStart+piano.viewBeats);
    Rectangle<float> window(x,1,jmax(1.f,right-x),float(getHeight()-2));
    g.setColour(palette::clipHighlight.withAlpha(.17f));g.fillRect(window);
    g.setColour(palette::clipHighlight);g.drawRect(window,1.f);
    if(right-x>10.f){g.fillRect(x+1,3.f,2.f,float(getHeight()-6));g.fillRect(right-3,3.f,2.f,float(getHeight()-6));}
    if(playbackPixel>=0){g.setColour(palette::text);g.drawVerticalLine(playbackPixel,1.f,float(getHeight()-1));}
}

void PianoOverview::updatePlayback(double beat){
    if(renderedSpan.isEmpty())return;
    const int next=beat<renderedSpan.getStart()||beat>=renderedSpan.getEnd()?-1:
        roundToInt((beat-renderedSpan.getStart())/renderedSpan.getLength()*getWidth());
    if(next==playbackPixel)return;
    if(playbackPixel>=0)repaint(playbackPixel-1,0,3,getHeight());
    if(next>=0)repaint(next-1,0,3,getHeight());
    playbackPixel=next;
}

int PianoOverview::handleAt(double x,Range<double> world) const {
    const double scale=getWidth()/world.getLength();
    const double left=(piano.viewStart-world.getStart())*scale,right=left+piano.viewBeats*scale;
    const double edge=jlimit(1.,5.,(right-left)*.3);
    if(std::abs(x-left)<=edge)return -1;
    if(std::abs(x-right)<=edge)return 1;
    return 2;
}

void PianoOverview::mouseMove(const MouseEvent& e){
    if(auto* clip=piano.app.midiClip()){
        observe(*clip);
        setMouseCursor(handleAt(e.position.x,extent(*clip))==2?MouseCursor::DraggingHandCursor:MouseCursor::LeftRightResizeCursor);
    }
}

void PianoOverview::mouseDown(const MouseEvent& e){
    auto* clip=piano.app.midiClip();if(!clip||!e.mods.isLeftButtonDown()||getWidth()<2)return;
    observe(*clip);dragSpan=extent(*clip);
    dragging=handleAt(e.position.x,dragSpan);
    piano.grabKeyboardFocus();piano.app.focus=Main::notes;
    piano.pauseFollowForEdit();
    piano.rememberZoom();
    initialWidth=jmin(dragSpan.getLength(),piano.viewBeats);
    const auto at=dragSpan.getStart()+e.position.x/getWidth()*dragSpan.getLength();
    if(dragging==2&&(at<piano.viewStart||at>piano.viewStart+initialWidth))
        piano.viewStart=jlimit(dragSpan.getStart(),dragSpan.getEnd()-initialWidth,at-initialWidth*.5);
    initialStart=piano.viewStart;piano.repaint();
}

void PianoOverview::mouseDrag(const MouseEvent& e){
    if(!dragging||getWidth()<2)return;
    const double delta=e.getDistanceFromDragStartX()*dragSpan.getLength()/getWidth();
    const double first=dragSpan.getStart(),last=dragSpan.getEnd(),minWidth=jmin(Piano::minimumWidth,dragSpan.getLength());
    if(dragging<0){
        const double fixed=initialStart+initialWidth;
        piano.viewStart=jlimit(first,jmax(first,fixed-minWidth),initialStart+delta);
        piano.viewBeats=fixed-piano.viewStart;
    }else if(dragging==1){
        piano.viewStart=initialStart;
        piano.viewBeats=jlimit(minWidth,jmax(minWidth,last-initialStart),initialWidth+delta);
    }else{
        const double width=jlimit(minWidth,dragSpan.getLength(),initialWidth*std::exp2(-e.getDistanceFromDragStartY()/90.));
        const double at=dragSpan.getStart()+e.getMouseDownX()*dragSpan.getLength()/getWidth();
        const double relative=jlimit(0.,1.,(at-initialStart)/initialWidth);
        piano.viewBeats=width;
        piano.viewStart=jlimit(first,jmax(first,last-width),at+delta-relative*width);
    }
    piano.repaint();
}

void PianoOverview::mouseUp(const MouseEvent&){dragging=0;piano.repaint();}

void PianoOverview::mouseDoubleClick(const MouseEvent& e){
    if(!e.mods.isPopupMenu())if(auto* clip=piano.app.midiClip()){
        dragging=0;piano.fitClipWidth(*clip);piano.repaint();
    }
}
