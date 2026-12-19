/*
    ,--.                     ,--.     ,--.  ,--.
  ,-'  '-.,--.--.,--,--.,---.|  |,-.,-'  '-.`--' ,---. ,--,--,      Copyright 2024
  '-.  .-'|  .--' ,-.  | .--'|     /'-.  .-',--.| .-. ||      \   Tracktion Software
    |  |  |  |  \ '-'  \ `--.|  \  \  |  |  |  |' '-' '|  ||  |       Corporation
    `---' `--'   `--`--'`---'`--'`--' `---' `--' `---' `--''--'    www.tracktion.com

    Tracktion Engine uses a GPL/commercial licence - see LICENCE.md for details.
*/

#include "WarpRender.h"

namespace tracktion { inline namespace engine
{

//==============================================================================
/**
*/
class WarpTimeRenderJob :   public RenderManager::Job
{
public:
    static Ptr getOrCreateRenderJob (AudioClipBase& clip,
                                     const juce::File& source,
                                     const juce::File& destination)
    {
        AudioFile targetFile (clip.edit.engine, destination);

        if (auto ptr = clip.edit.engine.getRenderManager().getRenderJobWithoutCreating (targetFile))
            return ptr;

        return *new WarpTimeRenderJob (clip, source, targetFile);
    }

protected:
    bool setUpRender() override
    {
        return true;
    }

    bool renderNextBlock() override
    {
        CRASH_TRACER

        success = pvlse::renderWarpAudio(source.getFile(), proxy.getFile(), anchors,
            outputFrames, mode, [this] { return shouldExit(); }, progress);

        return true;
    }

    bool completeRender() override                  { return success; }

private:
    WarpTimeRenderJob (AudioClipBase& clip, const juce::File& sourceFile, const AudioFile& destination)
        : Job (clip.edit.engine, destination), source (clip.edit.engine, sourceFile)
    {
        const auto rate = source.getSampleRate();
        auto& manager = clip.getWarpTimeManager();
        for (auto* marker : manager.getMarkers())
            anchors[size_t(std::max<int64_t>(0, llround(marker->sourceTime.inSeconds() * rate)))]
                = size_t(std::max<int64_t>(0, llround(marker->warpTime.inSeconds() * rate)));
        auto length = source.getInfo().lengthInSamples;
        anchors[size_t(length)] = size_t(std::max<int64_t>(1, llround(manager.sourceTimeToWarpTime(TimePosition::fromSeconds(length / rate)).inSeconds() * rate)));
        outputFrames = llround(manager.getWarpEndMarkerTime().inSeconds() * rate);
        mode = int(clip.state.getProperty("pvlseWarpMode", 0));
    }

    AudioFile source;
    bool success = false;
    std::map<size_t,size_t> anchors;
    int64_t outputFrames = 0;
    int mode = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (WarpTimeRenderJob)
};

}} // namespace tracktion { inline namespace engine
