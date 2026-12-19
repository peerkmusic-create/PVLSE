namespace linkedPrint {
static const Identifier link{"PVLSE_LINKED_PRINT"};
struct Segment{te::WaveAudioClip::Ptr clip;te::ClipPosition position;};
}
void Main::linkedPrintAction(){
    auto tx=[&](const char* es,const char* en){return String::fromUTF8(voiceEnglish()?en:es);};
    auto* row=track();
    if(!row||masterSelected||isFrozen(row)||edit->getTransport().isRecording())return;
    if(edit->tempoSequence.getNumTempos()!=1){setStatus(tx("La regeneración musical requiere un tempo constante","Musical regeneration requires constant tempo"));return;}
    auto link=row->state.getChildWithName(linkedPrint::link);
    auto* source=link.isValid()?te::findAudioTrackForID(*edit,te::EditItemID::fromString(link["sourceTrack"].toString())):row;
    if(!source || isFrozen(source) || source==row&&link.isValid()){setStatus(tx("Origen no disponible","Source unavailable"));return;}
    const double currentBpm=bpm();
    std::vector<te::WaveAudioClip::Ptr> parts;
    double previousLength=0,ratio=1;
    if(link.isValid()){
        File approved=te::SourceFileReference::findFileFromString(*edit,link["file"].toString());
        te::AudioFile file(engine,approved);previousLength=file.getLength();
        double oldBpm=link["bpm"];if(!file.isValid()||previousLength<=0||oldBpm<=0||currentBpm<=0){setStatus(tx("Falta la impresión aprobada","Approved print unavailable"));return;}
        ratio=oldBpm/currentBpm;
        for(auto* c:row->getClips()){
            auto* wave=dynamic_cast<te::WaveAudioClip*>(c);
            if(!wave||wave->getSourceFileReference().getFile()!=approved||wave->getAutoTempo()||wave->getWarpTime()||wave->isLooping()
               ||std::abs(wave->getSpeedRatio()-1)>1.e-8||wave->getSyncType()!=te::Clip::syncAbsolute){
                setStatus(tx("Hay un fragmento con otra fuente o transformación temporal. La impresión anterior sigue disponible","Different source or time transform in a segment. Previous print retained"));return;}
            parts.push_back(wave);
        }
        if(parts.empty())return;
    }
    File rendered=renderTrackAudio(*source,true,"_Linked");
    if(rendered==File())return;
    te::AudioFile audio(engine,rendered);double length=audio.getLength();
    if(!audio.isValid()||length<=0){setStatus(tx("Render no válido","Invalid render"));return;}
    std::vector<linkedPrint::Segment> next;
    for(auto c:parts){
        auto pos=c->getPosition();double offset=pos.getOffset().inSeconds(), duration=pos.getLength().inSeconds(), at=pos.getStart().inSeconds()*ratio;
        // The source is addressed in the direction of playback. Map reverse clips
        // via their forward-file endpoint, then back into the reversed new file.
        auto mapPoint=[&](double forwardTime){
            // A clip reaching EOF follows the new tail even when the synth's
            // release or delay ends at a different sample after regeneration.
            return std::abs(previousLength-forwardTime)<.0001?length:forwardTime*ratio;
        };
        bool reverse=c->getIsReversed();
        double begin=reverse?previousLength-offset-duration:offset;
        double end=reverse?previousLength-offset:offset+duration;
        double newBegin=mapPoint(begin),newEnd=mapPoint(end);
        double newLength=newEnd-newBegin;
        double newOffset=reverse?length-newEnd:newBegin;
        if(newOffset<-.0001||newOffset+newLength>length+.0001||newLength<=0||at+newLength>te::Edit::getMaximumLength().inSeconds()){
            rendered.deleteFile();setStatus(tx("El fragmento queda fuera del nuevo render. Se conserva el anterior","Segment exceeds the new render. Previous print retained"));return;}
        newOffset=std::max(0.,newOffset);newLength=std::min(length-newOffset,newLength);
        next.push_back({c,{{TP(at),TP(at+newLength)},TD(newOffset)}});
    }
    auto& undo=edit->getUndoManager();transaction(tx("Impresión vinculada","Linked print"));
    if(!link.isValid()){
        auto added=edit->insertNewAudioTrack(te::TrackInsertPoint::getEndOfTracks(*edit),nullptr);
        if(!added){rendered.deleteFile();return;}
        row=added.get();row->setName(source->getName()+" / PRINT");row->setMute(true);
        auto wave=row->insertWaveClip(source->getName(),rendered,{{TP(0),TP(length)},TD(0)},false);
        if(!wave){undo.undoCurrentTransactionOnly();rendered.deleteFile();return;}
        wave->setAutoTempo(false);wave->setSyncType(te::Clip::syncAbsolute);wave->setAutoCrossfade(false);
        link=ValueTree(linkedPrint::link);link.setProperty("sourceTrack",source->itemID.toString(),nullptr);
        row->state.addChild(link,-1,&undo);
    }else{
        for(auto& s:next){s.clip->getSourceFileReference().setToDirectFileReference(rendered,everSaved);s.clip->setPosition(s.position);}
    }
    link.setProperty("file",te::SourceFileReference::findPathFromFile(*edit,rendered,everSaved),&undo);
    link.setProperty("bpm",currentBpm,&undo);selectTrack(tracksList().indexOf(row));refreshEditing();
    setStatus(tx("Impresión vinculada actualizada","Linked print updated"));
}
