#include <tracktion_graph/tracktion_graph.h>
#include <tracktion_engine/tracktion_engine.h>
#include <3rd_party/crill/seqlock_object.h>
#include <tracktion_engine/playback/graph/tracktion_TracktionEngineNode.h>
#include <tracktion_engine/playback/graph/tracktion_WaveNode.h>

// Start with a genuinely absent proxy. Only create its WAV after the node is prepared.
float pvlseTestLateWaveReader(tracktion::Edit& edit,const juce::File& original,const juce::File& folder,bool speedRamp)
{
    namespace te=tracktion;
    juce::TemporaryFile temp(folder.getNonexistentChildFile("proxy-diferido",".wav",true));
    auto path=temp.getFile();
    te::AudioFile media(edit.engine,path);
    te::PlayHead head;te::PlayHeadState hs(head);te::ProcessState state(hs,edit.tempoSequence);
    const auto stereo=juce::AudioChannelSet::stereo();
    const te::TimeRange range(te::TimePosition{},te::TimeDuration::fromSeconds(1));
    const auto id=te::EditItemID::fromRawID(40001);
    te::NodeGraph graph;
    if(speedRamp){
        te::SpeedFadeDescription fade{{te::TimePosition{},te::TimeDuration::fromSeconds(.001)},
            {te::TimePosition::fromSeconds(.999),te::TimeDuration::fromSeconds(.001)},te::AudioFadeCurve::linear,te::AudioFadeCurve::linear};
        graph.rootNode=std::make_unique<te::SpeedRampWaveNode>(media,range,te::TimeDuration{},te::TimeRange{},te::LiveClipLevel{},1.,stereo,stereo,state,id,true,fade);
    }else graph.rootNode=std::make_unique<te::WaveNode>(media,range,te::TimeDuration{},te::TimeRange{},te::LiveClipLevel{},1.,stereo,stereo,state,id,true);
    auto& node=*graph.rootNode;node.initialise({48000,256,graph});
    if(node.isReadyToProcess()||!original.copyFileTo(path))return -1;
    edit.engine.getAudioFileManager().forceFileUpdate(media);
    for(int n=0;n<100&&!node.isReadyToProcess();++n)juce::Thread::sleep(5);
    if(!node.isReadyToProcess())return -2;
    head.playSyncedToRange({0,48000});
    juce::AudioBuffer<float> audio(2,256);float peak=0;
    te::MidiMessageArray midi;
    for(int i=4;i<12;++i){
        const juce::Range<int64_t> refs{i*256,(i+1)*256};
        state.update(48000.,refs,te::ProcessState::UpdateContinuityFlags::yes);audio.clear();
        auto view=choc::buffer::createChannelArrayView(audio.getArrayOfWritePointers(),2,256);
        te::Node::ProcessContext context{256,refs,{view,midi}};
        if(speedRamp)static_cast<te::SpeedRampWaveNode&>(node).process(context);
        else static_cast<te::WaveNode&>(node).process(context);
        peak=std::max(peak,audio.getMagnitude(0,256));
    }
    return peak;
}
