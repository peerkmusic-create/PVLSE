#pragma once

// Tracktion reads a single source tempo for an audio clip. If the selection
// crosses tempo changes, store its media on a uniform beat grid first.
static bool prepareConsolidatedAudio(const juce::File& wav, tracktion::TempoSequence& timeline,
                                     tracktion::TimeRange range, double beatCount) {
    if (!(beatCount > 0) || !std::isfinite(beatCount)) return false;
    juce::WavAudioFormat format;
    std::unique_ptr<juce::AudioFormatReader> reader(format.createReaderFor(wav.createInputStream().release(), true));
    if (!reader || reader->lengthInSamples <= 0 || reader->sampleRate <= 0) return false;
    const auto frames = size_t(reader->lengthInSamples);
    const auto sampleRate = reader->sampleRate;
    reader.reset();
    if (std::abs(double(frames) - range.getLength().inSeconds() * sampleRate) > 2.0) return false;
    if (timeline.getNumTempos() == 1 && timeline.getNumTimeSigs() == 1) return true;

    const auto firstBeat = timeline.toBeats(range.getStart()).inBeats();
    std::map<size_t, size_t> anchors{{0, 0}, {frames, frames}};
    bool needsWarp = false;
    auto mark = [&](double beat) {
        const double fraction = (beat - firstBeat) / beatCount;
        if (!(fraction > 0 && fraction < 1)) return;
        const double seconds = (timeline.toTime(tracktion::BeatPosition::fromBeats(beat))
                              - range.getStart()).inSeconds();
        auto src = size_t(std::llround(seconds * sampleRate));
        auto dst = size_t(std::llround(fraction * double(frames)));
        if (src == 0 || src >= frames || dst == 0 || dst >= frames) return;
        anchors[src] = dst;
        needsWarp |= std::abs(double(src) - double(dst)) > 1.0;
    };
    tracktion::tempo::Sequence::Position position(timeline.getInternalSequence());
    position.set(range.getStart());
    while (position.next() && position.getTime() < range.getEnd())
        mark(position.getBeats().inBeats());
    if (!needsWarp) return true;
    for (auto it = std::next(anchors.begin()); it != anchors.end();) {
        if (it->second <= std::prev(it)->second) it = anchors.erase(it);
        else ++it;
    }
    juce::TemporaryFile prepared(wav);
    std::atomic<float> progress{0};
    return pvlse::renderWarpAudio(wav, prepared.getFile(), anchors, int64_t(frames), 2,
                                  [] { return false; }, progress)
        && prepared.overwriteTargetFileWithTemporary();
}
