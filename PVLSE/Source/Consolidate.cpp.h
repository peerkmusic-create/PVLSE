#include "ConsolidatedAudio.h"
// Prepare every track before changing the arrangement. Audio is rendered without
// channel/master effects; MIDI remains MIDI. Region deletion preserves the tails.
void Main::consolidateArrangement() {
    if (!edit || edit->getTransport().isRecording()) {
        setStatus("Deten la grabacion antes de consolidar"); return;
    }
    if (focus!=arrangement && focus!=tracks) {
        setStatus("Selecciona clips o un tramo en el arrangement para consolidar"); return;
    }
    double rangeA=0,rangeB=0;
    if (!arrangementSelection(rangeA,rangeB)) {
        setStatus("Selecciona clips o un tramo para consolidar"); return;
    }
    const bool ranged=selectionIsRange;
    struct Plan {
        te::AudioTrack::Ptr track;
        Array<te::Clip::Ptr> clips;
        double a=0,b=0,sourceBeats=0;
        bool midi=true;
        te::MidiChannel channel{1};
        Array<ValueTree> events;
        File audio;
    };
    std::vector<Plan> plans;
    auto rows=tracksList();
    for (int row=0;row<rows.size();++row) {
        if (ranged && (row<rangeFirst || row>rangeLast)) continue;
        Plan p;p.track=rows[row];p.a=ranged?seconds(rangeA):std::numeric_limits<double>::max();p.b=ranged?seconds(rangeB):0;
        bool anyMidi=false,anyAudio=false;
        for (auto* c:rows[row]->getClips()) {
            const double a=c->getPosition().getStart().inSeconds(), b=c->getPosition().getEnd().inSeconds();
            if (ranged ? (jmin(b,p.b)-jmax(a,p.a)<.5/editSampleRate()) : !selected.contains(c)) continue;
            if (!dynamic_cast<te::MidiClip*>(c) && !dynamic_cast<te::WaveAudioClip*>(c)) {
                setStatus("Consolidar: tipo de clip no admitido");return;
            }
            p.clips.add(c);anyMidi|=dynamic_cast<te::MidiClip*>(c)!=nullptr;
            anyAudio|=dynamic_cast<te::WaveAudioClip*>(c)!=nullptr;
            if (!ranged) {p.a=jmin(p.a,a);p.b=jmax(p.b,b);}
        }
        if (p.clips.isEmpty()) continue;
        if (anyMidi&&anyAudio) {setStatus("Consolidar: separa audio y MIDI en cada pista");return;}
        if (isFrozen(p.track.get())) {setStatus("Descongela la pista antes de consolidar");return;}
        p.midi=anyMidi;plans.push_back(std::move(p));
    }
    if (plans.empty()) {setStatus("El tramo seleccionado no contiene clips");return;}
    auto dir=project.getParentDirectory().getChildFile(project.getFileNameWithoutExtension()+"_Media");
    if (std::any_of(plans.begin(),plans.end(),[](const Plan& p){return !p.midi;}) && dir.createDirectory().failed()) {
        setStatus("No se pudo crear la carpeta de audio consolidado");return;
    }
    // Hold references and create output first. A failed render must not remove any source.
    auto cleanup=[&]{for(auto& p:plans)if(p.audio!=File())p.audio.deleteFile();};
    for (auto& p:plans) {
        if (p.midi) {
            bool first=true;
            for(auto c:p.clips) {
                auto* mc=dynamic_cast<te::MidiClip*>(c.get());
                if(first){p.channel=mc->getMidiChannel();first=false;}
                else if(mc->getMidiChannel()!=p.channel){cleanup();setStatus("Consolidar: los clips MIDI deben usar el mismo canal");return;}
                if(mc->isMuted())continue;
                auto& sequence=mc->isLooping()?mc->getSequenceLooped():mc->getSequence();
                const double from=jmax(beats(TP(p.a)),beats(mc->getPosition().getStart()));
                const double to=jmin(beats(TP(p.b)),beats(mc->getPosition().getEnd()));
                for(auto event:sequence.state) {
                    if(!event.hasProperty(te::IDs::b))continue;
                    const double absolute=beats(mc->getTimeOfContentBeat(BP(double(event[te::IDs::b]))));
                    auto copy=event.createCopy();
                    if(event.hasType(te::IDs::NOTE)) {
                        const double stop=absolute+double(event[te::IDs::l]);
                        if(stop<=from||absolute>=to)continue;
                        const double start=jmax(absolute,from);
                        copy.setProperty(te::IDs::b,start-beats(TP(p.a)),nullptr);
                        copy.setProperty(te::IDs::l,jmin(stop,to)-start,nullptr);
                    }else{
                        if(absolute<from||absolute>=to)continue;
                        copy.setProperty(te::IDs::b,absolute-beats(TP(p.a)),nullptr);
                    }
                    p.events.add(copy);
                }
            }
        }else{
            p.audio=dir.getNonexistentChildFile("Consolidado",".wav");
            BigInteger bits;bits.setBit(te::getAllTracks(*edit).indexOf(p.track.get()));
            Array<te::Clip*> clips;for(auto c:p.clips)clips.add(c.get());
            p.sourceBeats = beats(TP(p.b)) - beats(TP(p.a));
            const te::TimeRange renderRange{TP(p.a), TP(p.b)};
            if(!consolidateDetached(p.audio,*edit,renderRange,bits,clips)
               || !prepareConsolidatedAudio(p.audio, edit->tempoSequence, renderRange, p.sourceBeats)) {
                cleanup();setStatus("No se pudo consolidar el audio; originales conservados");return;
            }
        }
    }
    transaction();cancelClipInteraction();selected.clear();
    Array<te::Clip::Ptr> results;
    for(auto& p:plans){
        // Create before deleting; remove this new clip temporarily from the region
        // operation by preserving only the original clip list at the boundaries.
        te::Clip::Ptr result;
        if(p.midi){
            auto dest=p.track->insertMIDIClip("MIDI consolidado",{TP(p.a),TP(p.b)},nullptr);
            if(dest){dest->setMidiChannel(p.channel);
                auto& seq=dest->getSequence();auto& um=edit->getUndoManager();
                for(int j=seq.state.getNumChildren();--j>=0;)if(seq.state.getChild(j).hasProperty(te::IDs::b))seq.state.removeChild(j,&um);
                for(auto event:p.events)seq.state.addChild(event,-1,&um);
                dest->setLoopRangeBeats({BP(0),BD(0)});
                dest->setEnd(TP(p.b),true);
                result=dest;}
        }else {
            auto wave = p.track->insertWaveClip("Consolidado",p.audio,{{TP(p.a),TP(p.b)},TD(0)},false);
            if (wave) {
                auto& info = wave->getLoopInfo();
                // LoopInfo derives source BPM directly from measured pulses/second.
                // Its reference grid therefore uses quarter-note units even in 6/8.
                info.setNumerator(4);
                info.setDenominator(4);
                info.setNumBeats(p.sourceBeats);
                wave->setSyncType(te::Clip::syncBarsBeats);
                wave->setUsesProxy(false);
                wave->setTimeStretchMode(te::TimeStretcher::soundtouchBetter);
                wave->setAutoTempo(true);
                wave->setLoopRangeBeats({BP(0),BD(p.sourceBeats)});
                wave->setEnd(TP(p.b),true);
                wave->setOffset(TD(0));
                result = wave;
            }
        }
        if(!result){
            // Roll back only this transaction, including prior tracks, on insertion failure.
            results.clear();edit->getUndoManager().undoCurrentTransactionOnly();cleanup();
            refreshEditing();setStatus("No se pudo insertar el resultado; operacion revertida");return;
        }
        for(auto c:p.clips){
            if(ranged){
                if(c->getPosition().getEnd().inSeconds()-p.b>=.5/editSampleRate() && !p.track->splitClip(*c,TP(p.b))){
                    results.clear();result=nullptr;edit->getUndoManager().undoCurrentTransactionOnly();cleanup();
                    refreshEditing();setStatus("No se pudo conservar el extremo final; operacion revertida");return;
                }
                if(p.a-c->getPosition().getStart().inSeconds()>=.5/editSampleRate()){
                    auto right=p.track->splitClip(*c,TP(p.a));
                    if(!right){
                        results.clear();result=nullptr;edit->getUndoManager().undoCurrentTransactionOnly();cleanup();
                        refreshEditing();setStatus("No se pudo conservar el extremo inicial; operacion revertida");return;
                    }
                    right->removeFromParent();
                }else c->removeFromParent();
            }else c->removeFromParent();
        }
        results.add(result);
    }
    selected=results;selectionIsRange=false;focus=arrangement;
    refreshEditing();timeline.repaint();piano.repaint();
    setStatus("Seleccion consolidada; Ctrl+Z deshace la operacion");
}
