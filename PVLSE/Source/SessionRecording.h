    // Direct slot recording targets a ClipSlot rather than the timeline. Track
    // arm and monitoring remain attached to the track, including internal prints.
    using Device=te::InputDeviceInstance;
    std::map<String,te::EditItemID> takes;
    std::map<String,te::MonotonicBeat> stopAt;
    std::map<String,double> phases;
    bool recording(Slot* s)const{
        if(!s)return false;
        for(auto& pair:takes)if(pair.second==s->itemID)return true;
        return false;
    }
    void stopTake(String id){
        auto it=takes.find(id);if(it==takes.end())return;
        auto slotID=it->second;takes.erase(it);
        auto* ctx=transport().getCurrentPlaybackContext();if(!ctx)return;
        for(auto* d:ed().getAllInputDevices())if(d->isRecording(slotID)){
            Device::StopRecordingParameters p;
            p.targetsToStop={slotID};p.unloopedTimeToEndRecording=ctx->getUnloopedPosition();
            p.markedRange=transport().getLoopRange();
            d->prepareToStopRecording(p.targetsToStop);
            auto result=d->stopRecording(p);if(!result)a.setStatus(result.error());
            break;
        }
        if(auto* s=te::findClipSlotForID(ed(),slotID))if(auto* c=s->getClip()){
            c->setStart(TP(0),false,true);prepareWave(c);loopClip(c);
            a.setStatus("Grabado en Live   /   "+c->getName());
        }
    }
    void stopTakes(){
        while(!takes.empty())stopTake(takes.begin()->first);
    }
    bool take(Track* t,int i){
        auto* s=slot(t,i);if(!s||s->getClip()||transport().isRecording()||a.isFrozen(t))return false;
        auto id=tid(t);
        if(takes.count(id)){stopTake(id);return false;}
        if(!bool(t->state["pvlseArmed"]))return false;
        Device* inputDevice=nullptr;
        for(auto* in:ed().getAllInputDevices())if(in->isRecordingEnabled(t->itemID)){inputDevice=in;break;}
        if(!inputDevice){a.setStatus("Selecciona y arma una entrada de la pista");return false;}
        auto* ctx=transport().getCurrentPlaybackContext();if(!ctx)return false;
        auto begin=transport().isPlaying()?ctx->getUnloopedPosition():TP(a.seconds(a.marker));
        auto prepared=inputDevice->prepareToRecord({{begin,te::Edit::getMaximumEditEnd()},{s->itemID}});
        std::vector<std::unique_ptr<Device::RecordingContext>> contexts;
        for(auto& p:prepared){if(!p){a.setStatus(p.error());return false;}contexts.push_back(std::move(p.value()));}
        if(contexts.empty())return false;
        change(t,-1,{{},a.beats(begin)});
        if(!transport().isPlaying())a.togglePlay();
        auto rest=inputDevice->startRecording(std::move(contexts));
        if(!rest.empty()||!inputDevice->isRecording(s->itemID))return false;
        takes[id]=s->itemID;a.setStatus("REC   /   "+t->getName()+"   /   "+String(i+1));return true;
    }
    void checkTransport(){
        if(!transport().isPlaying()){
            stopTakes();stopAt.clear();phases.clear();return;
        }
        if(!stopAt.empty())if(auto* ctx=transport().getCurrentPlaybackContext())if(auto now=ctx->getSyncPoint()){
            for(auto i=stopAt.begin();i!=stopAt.end();)if(i->second.v<=now->monotonicBeat.v){
                if(auto* t=track(i->first))t->playSlotClips=true;
                i=stopAt.erase(i);
            }else ++i;
        }
    }
