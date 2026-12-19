#pragma once

// The timeline and the detail view use the same playback segments. Times passed
// to the renderer are absolute edit seconds. Thumbnail coordinates are seconds
// in the active source (including any reverse/warp render made by the engine).
namespace clipwave
{
// Both views sample the same gain law the playback and export nodes apply.
template<class TimeToX>
float drawFade(juce::Graphics& g, te::WaveAudioClip& clip, bool outgoing,
               float top, float bottom, TimeToX xAtTime)
{
    const auto position = clip.getPosition();
    const double edge = (outgoing ? position.getEnd() : position.getStart()).inSeconds();
    const double seconds = (outgoing ? clip.getFadeOut() : clip.getFadeIn()).inSeconds();
    const double span = outgoing ? -seconds : seconds;
    const float handle = static_cast<float>(xAtTime(edge + span));
    if (seconds <= 0.0 || bottom <= top) return handle;

    const auto shape = outgoing ? clip.getFadeOutType() : clip.getFadeInType();
    juce::Path curve;
    curve.startNewSubPath(static_cast<float>(xAtTime(edge)), bottom);
    for (int i=1; i<=32; ++i) {
        const float fraction = i / 32.f;
        const float gain = te::AudioFadeCurve::alphaToGainForType(shape, fraction);
        curve.lineTo(static_cast<float>(xAtTime(edge + span*fraction)), bottom - gain*(bottom-top));
    }
    g.setColour(palette::text.withAlpha(.82f));
    g.strokePath(curve, juce::PathStrokeType(1.4f));
    return handle;
}

template<class Emit>
void visibleSpans(te::WaveAudioClip& clip, double from, double to, Emit emit)
{
    const auto position = clip.getPosition();
    const auto clipStart = position.getStart().inSeconds();
    from = std::max(from, clipStart);
    to = std::min(to, position.getEnd().inSeconds());
    if (to <= from) return;

    if (!clip.getAutoTempo() && !clip.isLooping())
    {
        const auto offset = position.getOffset().inSeconds();
        const auto rate = clip.getSpeedRatio();
        emit(from, to, (from - clipStart + offset) * rate, (to - clipStart + offset) * rate);
        return;
    }

    const auto sampleRate = clip.getWaveInfo().sampleRate;
    if (sampleRate <= 0) return;
    const auto& segments = clip.getAudioSegmentList().getSegments();
    if (segments.isEmpty()) return;
    const auto* it = std::lower_bound(segments.begin(), segments.end(), from,
        [](const auto& segment, double time) { return segment.getRange().getEnd().inSeconds() <= time; });

    for (; it != segments.end() && it->start.inSeconds() < to; ++it)
    {
        const auto start = it->start.inSeconds();
        const auto length = it->length.inSeconds();
        const auto left = std::max(from, start);
        const auto right = std::min(to, start + length);
        if (right <= left || length <= 0) continue;
        const auto sourceStart = double(it->startSample) / sampleRate;
        const auto scale = double(it->lengthSample) / (length * sampleRate);
        emit(left, right, sourceStart + (left - start) * scale, sourceStart + (right - start) * scale);
    }
}

// JUCE's high-resolution thumbnail cache is sized to the rectangle it receives.
// Restrict it before drawing so a long clip at high zoom never requests a
// thumbnail millions of pixels wide. Share cached raster tiles between paints.
class RasterCache
{
public:
    void draw(juce::Graphics& g, juce::AudioThumbnail& thumbnail, juce::Rectangle<int> area,
              double from, double to, float gain)
    {
        if (area.isEmpty() || to <= from || !g.clipRegionIntersects(area)) return;
        Key key{thumbnail.getHashCode(), thumbnail.getNumSamplesFinished(), area.getWidth(),
                area.getHeight(), from, to, gain};
        for (auto& entry : entries)
        {
            if (entry.key == key)
            {
                entry.use = ++clock;
                g.drawImageAt(entry.image, area.getX(), area.getY(), true);
                return;
            }
        }
        juce::Image tile(juce::Image::SingleChannel, area.getWidth(), area.getHeight(), true);
        {
            juce::Graphics painter(tile);
            painter.setColour(juce::Colours::white);
            thumbnail.drawChannels(painter, tile.getBounds(), from, to, gain);
        }
        g.drawImageAt(tile, area.getX(), area.getY(), true);
        const auto bytes = size_t(area.getWidth() + 4) * size_t(area.getHeight());
        if (bytes > maxBytes) return;
        while (!entries.empty() && (allocated + bytes > maxBytes || entries.size() >= 192))
        {
            auto old = std::min_element(entries.begin(), entries.end(),
                [](const auto& a, const auto& b) { return a.use < b.use; });
            allocated -= old->bytes;
            entries.erase(old);
        }
        entries.push_back({key, tile, ++clock, bytes});
        allocated += bytes;
    }
private:
    struct Key
    {
        juce::int64 file, samples;
        int width, height;
        double from, to;
        float gain;
        bool operator==(const Key& o) const
        {
            return file == o.file && samples == o.samples && width == o.width && height == o.height
                && from == o.from && to == o.to && gain == o.gain;
        }
    };
    struct Entry { Key key; juce::Image image; uint64_t use; size_t bytes; };
    static constexpr size_t maxBytes = 12u * 1024u * 1024u;
    std::vector<Entry> entries;
    size_t allocated = 0;
    uint64_t clock = 0;
};

inline RasterCache& rasters()
{
    static RasterCache cache;
    return cache;
}

template<class TimeAtX, class XAtTime>
void draw(juce::Graphics& g, te::WaveAudioClip& clip, juce::AudioThumbnail* thumbnail,
          juce::Rectangle<int> viewport, TimeAtX timeAtX, XAtTime xAtTime)
{
    if (!thumbnail || thumbnail->getTotalLength() <= 0) return;
    auto dirty = viewport.getIntersection(g.getClipBounds());
    if (dirty.isEmpty()) return;
    // A GUI-thread-only cache. Images own their pixels and never retain references
    // to an Edit, a Clip or a thumbnail. Source hashes include the file revision.
    auto& cache = rasters();
    constexpr int tileWidth = 256;
    const auto firstTile = viewport.getX() + (dirty.getX() - viewport.getX()) / tileWidth * tileWidth;
    for (int x = firstTile; x < dirty.getRight(); x += tileWidth)
    {
        auto tileRight = std::min(x + tileWidth, viewport.getRight());
        visibleSpans(clip, timeAtX(x), timeAtX(tileRight), [&](double from, double to, double srcA, double srcB)
        {
            auto left = juce::jlimit(x, tileRight, juce::roundToInt(xAtTime(from)));
            auto right = juce::jlimit(x, tileRight, juce::roundToInt(xAtTime(to)));
            if (right <= left) return;
            cache.draw(g, *thumbnail, {left, viewport.getY(), right-left, viewport.getHeight()},
                       srcA, srcB, std::min(4.f, clip.getGain()));
        });
    }
}
}
