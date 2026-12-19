#pragma once
namespace pianoLayers {
static double sourceOrigin(Piano& piano,const te::MidiClip& clip) {
    return piano.app.beats(clip.getTimeOfContentBeat(BP(0)));
}

static double originAt(const Piano& piano,const te::MidiClip& clip,double referenceBeat) {
    const auto position=clip.getPosition();
    const double contentStart=clip.getContentBeatAtTime(position.getStart()).inBeats();
    const double start=piano.app.beats(position.getStart());
    const double length=clip.getLoopLengthBeats().inBeats();
    if(!clip.isLooping() || length<=0) return start-contentStart;
    const double end=piano.app.beats(position.getEnd());
    const double reference=jlimit(start,jmax(start,end-1.e-9),referenceBeat);
    const double cycle=std::floor((contentStart+reference-start)/length);
    return start-contentStart+cycle*length-clip.getLoopStartBeats().inBeats();
}

static double activeOrigin(const Piano& piano,const te::MidiClip& clip) {
    const auto reference=piano.layerReferenceClip==clip.itemID
        ? piano.layerReferenceBeat : piano.app.beats(clip.getPosition().getStart());
    return originAt(piano,clip,reference);
}

struct ProjectedNote {
    te::MidiClip& clip;
    te::MidiNote& note;
    Rectangle<float> bounds;
    double projectOrigin;
};

// Only walk loop iterations that intersect the dirty area or the hit-test point.
template<typename Visitor>
static void visit(Piano& piano,Rectangle<int> dirty,Visitor visitor) {
    auto* active=piano.app.midiClip();
    if(!active || piano.app.selected.size()<2 || dirty.isEmpty())return;
    const auto origin=activeOrigin(piano,*active);
    const auto px=piano.pixels();
    const double left=origin+piano.viewStart+(dirty.getX()-59.)/px;
    const double right=origin+piano.viewStart+(dirty.getRight()-53.)/px;
    for(const auto& item:piano.app.selected) {
        auto* clip=dynamic_cast<te::MidiClip*>(item.get());
        if(!clip||clip==active)continue;
        const double clipStart=piano.app.beats(clip->getPosition().getStart());
        const double clipEnd=piano.app.beats(clip->getPosition().getEnd());
        const double first=jmax(clipStart,left),last=jmin(clipEnd,right);
        if(first>=last)continue;
        const auto sourceZero=sourceOrigin(piano,*clip);
        const double loop=clip->isLooping()?clip->getLoopLengthBeats().inBeats():0.;
        const double loopStart=clip->getLoopStartBeats().inBeats();
        const double firstCycle=loop>0?jmax(0.,std::floor((first-sourceZero)/loop)):0.;
        const double lastCycle=loop>0?std::ceil((last-sourceZero)/loop)-1.:0.;
        const double cycleStep=loop>0?jmax(1.,std::floor(1./(px*loop))):1.;
        for(double cycle=firstCycle;cycle<=lastCycle;cycle+=cycleStep) {
            const double cycleOrigin=sourceZero+(loop>0?cycle*loop-loopStart:0.);
            const double visibleBegin=loop>0?jmax(clipStart,cycleOrigin+loopStart):clipStart;
            const double visibleEnd=loop>0?jmin(clipEnd,cycleOrigin+loopStart+loop):clipEnd;
            for(auto* note:clip->getSequence().getNotes()) {
                const double begin=jmax(visibleBegin,cycleOrigin+note->getStartBeat().inBeats());
                if(begin>=last||begin>=visibleEnd)break;
                const double end=jmin(visibleEnd,cycleOrigin+note->getEndBeat().inBeats());
                const int row=piano.pitchRow(note->getNoteNumber());
                if(row<0||end<=begin||end<first)continue;
                Rectangle<float> bounds(56.f+float((begin-origin-piano.viewStart)*px),
                                        51.f+row*piano.noteHeight(),
                                        jmax(3.f,float((end-begin)*px)),jmax(1.f,piano.noteHeight()-1));
                if(bounds.getSmallestIntegerContainer().intersects(dirty))
                    visitor(ProjectedNote{*clip,*note,bounds,cycleOrigin});
            }
        }
    }
}
}
Range<double> Piano::layerRange() const {
    auto* clip=app.midiClip();
    if(!clip)return {};
    const double origin=pianoLayers::activeOrigin(*this,*clip);
    auto range=clipViewRange(*clip);
    for(const auto& item:app.selected) {
        auto* other=dynamic_cast<te::MidiClip*>(item.get());
        if(!other||other==clip)continue;
        const auto pos=other->getPosition();
        range=range.getUnionWith({app.beats(pos.getStart())-origin,app.beats(pos.getEnd())-origin});
    }
    return range;
}
double Piano::minimumViewStart() const {
    return app.selected.size()>1?jmin(0.,layerRange().getStart()):0.;
}
String Piano::pianoLayerTitle(const te::MidiClip& clip) const {
    int count=0;
    for(const auto& item:app.selected)if(dynamic_cast<te::MidiClip*>(item.get()))++count;
    if(count<2)return clip.getName()+" / NOTAS";
    const auto* track=clip.getTrack();
    return (track?track->getName()+" / ":String())+clip.getName()+"  ("+String(count)+String::fromUTF8(" clips MIDI)  ▾");
}
void Piano::paintLayers(Graphics& g) {
    pianoLayers::visit(*this,g.getClipBounds(),[&](const pianoLayers::ProjectedNote& event){
        auto colour=event.clip.getColour();
        if(colour.isTransparent()&&event.clip.getTrack())colour=event.clip.getTrack()->getColour();
        if(colour.isTransparent())colour=palette::dim;
        g.setColour(colour.interpolatedWith(palette::dim,.4f).withAlpha(.35f));
        g.fillRect(event.bounds);
        g.setColour(colour.brighter(.22f).withAlpha(.75f));g.drawRect(event.bounds,1.f);
    });
}
bool Piano::focusLayerAt(Point<float> point) {
    if(point.x<56||point.y<51||point.y>=velocityTop()||app.selected.size()<2)return false;
    te::MidiClip* target=nullptr;
    te::MidiNote* note=nullptr;
    double newOrigin=0;
    pianoLayers::visit(*this,Rectangle<int>(int(point.x),int(point.y),1,1),[&](const pianoLayers::ProjectedNote& candidate){
        if(candidate.bounds.contains(point)){target=&candidate.clip;note=&candidate.note;newOrigin=candidate.projectOrigin;}
    });
    if(!target)return false;
    const auto oldOrigin=pianoLayers::activeOrigin(*this,*app.midiClip());
    const double offset=(point.x-56.)/pixels();
    const double projectBeat=oldOrigin+viewStart+offset;
    setLayerFocus(*target,projectBeat,newOrigin,note);
    return true;
}
void Piano::setLayerFocus(te::MidiClip& target,double projectBeat,double targetOrigin,te::MidiNote* note){
    if(!app.midiClip()||!app.selected.contains(&target))return;
    const auto previousOrigin=pianoLayers::activeOrigin(*this,*app.midiClip());
    stopAudition();
    app.selected.move(app.selected.indexOf(&target),0);
    app.selectTrack(app.tracksList().indexOf(dynamic_cast<te::AudioTrack*>(target.getTrack())));
    resetNavigation();
    layerReferenceClip=target.itemID;layerReferenceBeat=projectBeat;
    viewStart=jmax(minimumViewStart(),viewStart+previousOrigin-targetOrigin);
    selection.clear();
    if(note)selection.add(note->state);
    velocityLaneFocused=false;
    app.refreshEditing();updatePitches();
    if(note)auditionSelection(target);
    repaint();app.timeline.repaint();
}
void Piano::showLayerMenu(){
    auto* current=app.midiClip();
    if(!current||app.selected.size()<2)return;
    PopupMenu menu;
    Array<te::EditItemID> choices;
    for(const auto& item:app.selected)if(auto* clip=dynamic_cast<te::MidiClip*>(item.get())){
        choices.add(clip->itemID);
        auto* track=clip->getTrack();
        menu.addItem(choices.size(),(track?track->getName()+" / ":String())+clip->getName(),true,clip==current);
    }
    if(choices.size()<2)return;
    const int choice=pvlseui::showMenu(menu)-1;
    if(!isPositiveAndBelow(choice,choices.size())||!app.midiClip())return;
    const auto viewportCentre=pianoLayers::activeOrigin(*this,*app.midiClip())+viewStart+viewBeats*.5;
    for(const auto& item:app.selected){
        auto* target=dynamic_cast<te::MidiClip*>(item.get());
        if(!target||target->itemID!=choices[choice]||target==app.midiClip())continue;
        auto projectBeat=jlimit(app.beats(target->getPosition().getStart()),app.beats(target->getPosition().getEnd()),viewportCentre);
        setLayerFocus(*target,projectBeat,pianoLayers::originAt(*this,*target,projectBeat),nullptr);
        return;
    }
}
