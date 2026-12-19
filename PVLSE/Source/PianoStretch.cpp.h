bool Piano::stretchBounds(te::MidiClip& clip, double& first, double& last) const {
    first = std::numeric_limits<double>::max(); last = 0;
    if (timeRangeFocused && rangeAnchor && rangeClipID == clip.itemID) {
        double end = insertBeat(clip);
        first = jmin(*rangeAnchor,end); last = jmax(*rangeAnchor,end);
        return last - first >= GridSettings::minimum;
    }
    if (selection.size() < 2) return false;
    int count = 0;
    for (const auto& state : selection) if (state.getParent() == clip.getSequence().state) {
        te::MidiNote note(state);
        first = jmin(first, note.getStartBeat().inBeats());
        last = jmax(last, note.getEndBeat().inBeats());
        ++count;
    }
    return count >= 2 && last-first >= GridSettings::minimum;
}

Piano::StretchHandle Piano::stretchAt(te::MidiClip& clip, Point<float> point) const {
    if (point.y < 42 || point.y >= 50 || point.x < 56) return StretchHandle::none;
    double first, last;
    if (!stretchBounds(clip,first,last)) return StretchHandle::none;
    double left=56+(first-viewStart)*pixels(), right=56+(last-viewStart)*pixels();
    double dl=std::abs(point.x-left), dr=std::abs(point.x-right);
    if (jmin(dl,dr)<=5.) return dl<=dr ? StretchHandle::left : StretchHandle::right;
    if (point.x>left && point.x<right && last-first>2*GridSettings::minimum) return StretchHandle::interior;
    return StretchHandle::none;
}

void Piano::paintStretch(Graphics& g,te::MidiClip& clip) {
    if (!g.getClipBounds().intersects(Rectangle<int>(56,42,jmax(0,getWidth()-56),8))) return;
    double first, last;
    bool activeStretch = stretching != StretchHandle::none;
    if (activeStretch) {
        first = stretching == StretchHandle::left ? stretchTarget : stretchStart;
        last = stretching == StretchHandle::right ? stretchTarget : stretchEnd;
    } else if (!stretchBounds(clip,first,last)) return;
    Graphics::ScopedSaveState guard(g);
    g.reduceClipRegion(56,42,jmax(0,getWidth()-56),8);
    auto marker = [&](float x,bool hollow) {
        Path p; p.addTriangle(x-4.f,42.5f,x+4.f,42.5f,x,49.f);
        if (hollow) g.strokePath(p,PathStrokeType(1.f)); else g.fillPath(p);
    };
    float left=float(56+(first-viewStart)*pixels()),right=float(56+(last-viewStart)*pixels());
    g.setColour(palette::clipHighlight.withAlpha(.65f));g.drawHorizontalLine(42,jmin(left,right),jmax(left,right));
    g.setColour(palette::clipHighlight);marker(left,false);marker(right,false);
    if (stretching == StretchHandle::interior) marker(float(56+(stretchTarget-viewStart)*pixels()),true);
    else if (!activeStretch && stretchHover>left+5 && stretchHover<right-5) marker(float(stretchHover),true);
}

bool Piano::beginStretch(te::MidiClip& clip,Point<float> point) {
    auto handle=stretchAt(clip,point);
    if (handle==StretchHandle::none) return false;
    if (!app.clipsEditable()) return true;
    if (!stretchBounds(clip,stretchStart,stretchEnd)) return false;
    stretchTime=timeRangeFocused && rangeAnchor && rangeClipID==clip.itemID;
    stretchForward=stretchTime && *rangeAnchor <= insertBeat(clip);
    stretchPivot = handle==StretchHandle::left ? stretchStart :
                   handle==StretchHandle::right ? stretchEnd : viewStart+(point.x-56.)/pixels();
    stretchTarget=stretchPivot;
    auto& seq=clip.getSequence();
    dragOrigins.clear(); stretchPoints.clear();
    for (auto* note : seq.getNotes()) {
        const double start=note->getStartBeat().inBeats(),end=note->getEndBeat().inBeats();
        bool use = stretchTime ? start>=stretchStart-1.e-8 && start<stretchEnd-1.e-8 : selection.contains(note->state);
        if (!use) continue;
        dragOrigins.push_back({note->state,start,end-start,note->getNoteNumber(),note->getVelocity()});
        for (auto child : note->state) if (te::MidiExpression::isExpression(child.getType()))
            stretchPoints.push_back({child,start+double(child[te::IDs::b]),start,end,true});
    }
    // Clip MIDI controllers are linked to clip time. Track-level automation has
    // its own timeline. Events outside the selected interval retain their times.
    for (auto* controller : seq.getControllerEvents()) {
        double beat=controller->getBeatPosition().inBeats();
        if (beat>=stretchStart && beat<=stretchEnd)
            stretchPoints.push_back({controller->state,beat,0.,0.,false});
    }
    if (dragOrigins.empty() && stretchPoints.empty()) return true;
    stretching=handle;
    rangeClipID=clip.itemID;
    snapEngaged=false;
    app.transaction("Estirar notas MIDI");pauseFollowForEdit();
    return true;
}

void Piano::moveStretch(te::MidiClip& clip,Point<float> point,bool invertSnap) {
    double target=jmax(0.,gesturePosition(stretchPivot,(point.x-down.x)/pixels(),invertSnap));
    if (stretching==StretchHandle::interior)
        target=jlimit(stretchStart+GridSettings::minimum,stretchEnd-GridSettings::minimum,target);
    if (std::abs(target-stretchTarget)<1.e-9) return;
    stretchTarget=target;
    auto mapBeat = [&](double beat) {
        if (stretching==StretchHandle::left)
            return stretchEnd+(beat-stretchEnd)*(target-stretchEnd)/(stretchStart-stretchEnd);
        if (stretching==StretchHandle::right)
            return stretchStart+(beat-stretchStart)*(target-stretchStart)/(stretchEnd-stretchStart);
        if (beat<=stretchStart || beat>=stretchEnd) return beat;
        if (beat<stretchPivot) return stretchStart+(beat-stretchStart)*(target-stretchStart)/(stretchPivot-stretchStart);
        return stretchEnd+(beat-stretchEnd)*(target-stretchEnd)/(stretchPivot-stretchEnd);
    };
    auto* undo=&app.edit->getUndoManager();
    for (const auto& origin:dragOrigins) if (auto* n=clip.getSequence().getNoteFor(origin.state)) {
        double a=mapBeat(origin.beat), b=mapBeat(origin.beat+origin.duration);
        double start=jmax(0.,jmin(a,b));
        n->setStartAndLength(BP(start),BD(jmax(GridSettings::minimum,jmax(a,b)-start)),undo);
    }
    for (auto& item:stretchPoints) if (item.state.getParent().isValid()) {
        double at=mapBeat(item.beat);
        if (item.noteExpression) at-=jmax(0.,jmin(mapBeat(item.first),mapBeat(item.last)));
        item.state.setProperty(te::IDs::b,jmax(0.,at),undo);
    }
    repaint();app.timeline.repaint();
}
