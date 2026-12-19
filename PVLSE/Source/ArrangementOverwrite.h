#pragma once
namespace arrangementClips {
inline bool isMedia(te::Clip* c){return dynamic_cast<te::MidiClip*>(c)||dynamic_cast<te::WaveAudioClip*>(c);}

// Apply only at the destination, once the placement has committed. Tracktion's
// deleteRegion splits or trims the underlying clip and preserves its source phase.
inline void overwrite(const juce::Array<te::Clip::Ptr>& placed){
    for(int i=0;i<placed.size();++i){
        auto top=placed[i];if(!isMedia(top.get()))continue;
        auto* track=dynamic_cast<te::ClipTrack*>(top->getTrack());if(!track)continue;
        auto range=top->getPosition().time;juce::Array<te::Clip::Ptr> below;
        for(auto* candidate:track->getClips()){
            if(!isMedia(candidate)||!candidate->getPosition().time.overlaps(range))continue;
            bool pending=false;for(int j=i;j<placed.size();++j)if(placed[j].get()==candidate){pending=true;break;}
            if(!pending)below.add(candidate);
        }
        for(auto old:below)te::deleteRegion(*old,range);
    }
}
}
