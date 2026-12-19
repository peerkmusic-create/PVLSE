// Clip content uses source beats even when the Arrangement clip is offset or looped.
namespace pianoTime {
const Identifier& stamp(const ValueTree& state) {
    return state.hasType(te::IDs::SYSEX) ? te::IDs::time : te::IDs::b;
}
bool isPoint(const ValueTree& state) {
    return state.hasType(te::IDs::CONTROL) || state.hasType(te::IDs::SYSEX);
}
Piano::TimeBuffer collect(te::MidiList& sequence, double first, double last) {
    Piano::TimeBuffer result;
    result.duration = last - first;
    for (auto state : sequence.state) {
        ValueTree fragment;
        if (state.hasType(te::IDs::NOTE)) {
            te::MidiNote note(state);
            const double start = note.getStartBeat().inBeats();
            const double end = note.getEndBeat().inBeats();
            if (start >= last || end <= first) continue;
            fragment = pianoNoteEdits::slice(note, jmax(0., first-start), jmin(end,last)-start);
        } else if (isPoint(state)) {
            const double at = state[stamp(state)];
            if (at < first || at >= last) continue;
            fragment = state.createCopy();
        } else continue;
        const auto& id = stamp(fragment);
        fragment.setProperty(id, double(fragment[id])-first, nullptr);
        result.events.add(fragment);
    }
    return result;
}
// Replace [first,last) with the requested duration. Events exactly at last
// belong to the following region. All offsets are computed from the old tree.
void splice(te::MidiList& sequence, double first, double last, double inserted, UndoManager& undo) {
    const double delta = inserted - (last-first);
    auto root = sequence.state;
    const auto originalCount = root.getNumChildren();
    for (int i=originalCount; --i>=0;) {
        auto state = root.getChild(i);
        if (!state.hasType(te::IDs::NOTE) && !isPoint(state)) continue;
        const auto& id = stamp(state);
        const double start = state[id];
        if (start >= last) {
            state.setProperty(id, start + delta, &undo);
            continue;
        }
        if (!state.hasType(te::IDs::NOTE)) {
            if (start >= first) root.removeChild(i, &undo);
            continue;
        }
        te::MidiNote note(state);
        const double end = note.getEndBeat().inBeats();
        if (end <= first) continue;
        const bool left = start < first, right = end > last;
        ValueTree head, tail;
        if (left) head = pianoNoteEdits::slice(note, 0, first-start);
        if (right) {
            tail = pianoNoteEdits::slice(note, last-start, end-start);
            tail.setProperty(te::IDs::b, first+inserted, nullptr);
        }
        root.removeChild(i, &undo);
        if (left && right && inserted==0) {
            head.setProperty(te::IDs::l, (first-start)+(end-last), nullptr);
            if (state.getNumChildren()>0)
                pianoNoteEdits::appendExpression(head,te::MidiNote(tail),first-start,undo);
            root.addChild(head,-1,&undo);
        } else {
            if (left) root.addChild(head,-1,&undo);
            if (right) root.addChild(tail,-1,&undo);
        }
    }
}
}
bool Piano::timeSelection(const te::MidiClip& clip, double& first, double& last) const {
    if (timeRangeFocused && rangeAnchor && rangeClipID==clip.itemID) {
        const double cursor=insertBeat(clip);
        first=jmin(*rangeAnchor,cursor); last=jmax(*rangeAnchor,cursor);
    } else {
        first=std::numeric_limits<double>::max(); last=0;
        for (auto state : selection) if (auto* note=clip.getSequence().getNoteFor(state)) {
            first=jmin(first,note->getStartBeat().inBeats()); last=jmax(last,note->getEndBeat().inBeats());
        }
    }
    return last-first>1.e-9;
}
bool Piano::handleTimeKey(const KeyPress& key) {
    const auto mods=key.getModifiers();
    if (!(mods.isCtrlDown()||mods.isCommandDown()) || mods.isAltDown()) return false;
    const int code=key.getKeyCode();
    const auto ch=CharacterFunctions::toLowerCase(juce_wchar(code));
    if (!mods.isShiftDown()) {
        if (ch!='i') return false;
        editClipTime(TimeAction::insert);
        return true;
    }
    if (ch=='c') editClipTime(TimeAction::copy);
    else if (ch=='x') editClipTime(TimeAction::cut);
    else if (ch=='v') editClipTime(TimeAction::paste);
    else if (ch=='d') editClipTime(TimeAction::duplicate);
    else if (code==KeyPress::deleteKey || code==KeyPress::backspaceKey) editClipTime(TimeAction::erase);
    else return false;
    return true;
}
void Piano::editClipTime(TimeAction action) {
    auto* clip=app.midiClip();
    if (!clip) return;
    auto& seq=clip->getSequence();
    double first=0,last=0;
    const bool range=timeSelection(*clip,first,last);
    if (action!=TimeAction::paste && !range) return;
    if (action==TimeAction::copy) { timeBuffer=pianoTime::collect(seq, first,last); return; }
    if (!app.clipsEditable() || (action==TimeAction::paste && timeBuffer.duration<=0)) return;
    TimeBuffer source;
    if (action==TimeAction::cut) timeBuffer=pianoTime::collect(seq, first,last);
    if (action==TimeAction::duplicate) { source=pianoTime::collect(seq, first,last); first=last; }
    if (action==TimeAction::paste) { source=timeBuffer; if (!range) first=insertBeat(*clip); last=first; }
    if (action==TimeAction::insert) { source.duration=last-first; last=first; }
    auto& undo=app.edit->getUndoManager();
    app.transaction();
    const double extended=clipViewRange(*clip).getEnd()+source.duration-(last-first);
    pianoTime::splice(seq,first,last,source.duration,undo);
    if(source.duration>last-first)ensureMidiEnd(*clip,extended);
    selection.clear();
    for (auto fragment : source.events) {
        auto state=fragment.createCopy();
        const auto& id=pianoTime::stamp(state);
        state.setProperty(id, first+double(state[id]), nullptr);
        seq.state.addChild(state,-1,&undo);
        if (state.hasType(te::IDs::NOTE)) selection.add(state);
    }
    rangeAnchor.reset(); rangeClipID=clip->itemID; timeRangeFocused=source.duration>0;
    if (timeRangeFocused) rangeAnchor=first;
    moveInsertMarker(*clip,first+source.duration);
    app.timeline.repaint();
    repaint();
}

void Piano::ensureMidiEnd(te::MidiClip& clip,double end) {
    auto range=clipViewRange(clip);
    if(end<=range.getEnd()+1.e-8)return;
    const auto pos=clip.getPosition();
    const double origin=app.beats(pos.getStart());
    const double length=end-range.getStart();
    if(clip.isLooping())clip.setLoopRangeBeats({BP(range.getStart()),BD(length)});
    const double target=origin+length;
    if(target>app.beats(pos.getEnd())+1.e-8)
        clip.setEnd(TP(app.seconds(target)),true);
}
void Piano::duplicateNotes(te::MidiClip& clip,bool whole) {
    auto& seq=clip.getSequence(); auto& undo=app.edit->getUndoManager();
    const auto bounds=clipViewRange(clip);
    const bool interval=whole||(timeRangeFocused && rangeAnchor && rangeClipID==clip.itemID);
    double start=bounds.getStart(),end=bounds.getEnd();
    if(!whole&&!timeSelection(clip,start,end))return;
    bool pad=false;
    if(!interval&&rangeAnchor&&rangeClipID==clip.itemID){
        const double cursor=insertBeat(clip);
        const double l=jmin(*rangeAnchor,cursor),r=jmax(*rangeAnchor,cursor);
        if(l<=start+1.e-8&&r>=end-1.e-8&&r>l){start=l;end=r;pad=true;}
    }
    const double len=end-start;if(len<1.e-8)return;
    TimeBuffer source;
    if(interval) source=pianoTime::collect(seq,start,end);
    else for(auto saved:selection)if(auto* n=seq.getNoteFor(saved)){
        auto fragment=n->state.createCopy();
        fragment.setProperty(te::IDs::b,n->getStartBeat().inBeats()-start,nullptr);
        source.events.add(fragment);
    }
    pauseFollowForEdit();stopAudition();active=nullptr;selection.clear();
    if(interval)pianoTime::splice(seq,end,end+len,len,undo);
    for(auto fragment:source.events){
        auto id=pianoTime::stamp(fragment);
        fragment.setProperty(id,end+double(fragment[id]),nullptr);
        seq.state.addChild(fragment,-1,&undo);
        if(fragment.hasType(te::IDs::NOTE))selection.add(fragment);
    }
    if(!interval)finishOverlaps(clip);
    ensureMidiEnd(clip,end+len);
    rangeClipID=clip.itemID;rangeAnchor.reset();timeRangeFocused=interval;
    if(interval||pad)rangeAnchor=end;
    moveInsertMarker(clip,end+len);
    if(whole)fitClipWidth(clip);
    else if(len>viewBeats){viewBeats=len*1.1;viewStart=jmax(0.,end-len*.05);}
    else if(end<viewStart)viewStart=end;
    updatePitches();app.timeline.repaint();repaint();
}
