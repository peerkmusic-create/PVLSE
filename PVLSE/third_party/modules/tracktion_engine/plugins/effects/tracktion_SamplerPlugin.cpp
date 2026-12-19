/*
    ,--.                     ,--.     ,--.  ,--.
  ,-'  '-.,--.--.,--,--.,---.|  |,-.,-'  '-.`--' ,---. ,--,--,      Copyright 2024
  '-.  .-'|  .--' ,-.  | .--'|     /'-.  .-',--.| .-. ||      \   Tracktion Software
    |  |  |  |  \ '-'  \ `--.|  \  \  |  |  |  |' '-' '|  ||  |       Corporation
    `---' `--'   `--`--'`---'`--'`--' `---' `--' `---' `--''--'    www.tracktion.com

    Tracktion Engine uses a GPL/commercial licence - see LICENCE.md for details.
*/

namespace tracktion { inline namespace engine
{

// this must be high enough for low freq sounds not to click
static constexpr int minimumSamplesToPlayWhenStopping = 8;
static constexpr int maximumSimultaneousNotes = 32;


struct SamplerPlugin::SampledNote   : public ReferenceCountedObject
{
public:
    SampledNote (int midiNote, int keyNote,
                 float velocity,
                 const AudioFile& file,
                 double sampleRate,
                 int sampleDelayFromBufferStart,
                 const juce::AudioBuffer<float>& data,
                 int lengthInSamples,
                 float gainDb,
                 float pan,
                 bool openEnded_, double originalTempo)
       : note (midiNote),
         offset (-sampleDelayFromBufferStart),
         audioData (data),
         openEnded (openEnded_), loopTempo (originalTempo),
         mediaStep (file.getSampleRate() / sampleRate), mediaFrames (lengthInSamples),
         hop (std::max (32, int (sampleRate * 0.016)))
    {
        resampler[0].reset();
        resampler[1].reset();

        const float volumeSliderPos = decibelsToVolumeFaderPosition (gainDb - (20.0f * (1.0f - velocity)));
        getGainsFromVolumeFaderPositionAndPan (volumeSliderPos, pan, getDefaultPanLaw(), gains[0], gains[1]);

        const double hz = juce::MidiMessage::getMidiNoteInHertz (midiNote);
        playbackRatio = hz / juce::MidiMessage::getMidiNoteInHertz (keyNote);
        playbackRatio *= file.getSampleRate() / sampleRate;
        samplesLeftToPlay = loopTempo > 0 ? std::numeric_limits<int>::max()/2 : playbackRatio > 0 ? (1 + (int) (lengthInSamples / playbackRatio)) : 0;
    }

    // Two overlapping grains follow two independent clocks. The MIDI pitch
    // controls reads within each grain, while the transport controls its position.
    float readLoop (int ch, double pos) const noexcept
    {
        if (pos < 0 || pos >= mediaFrames - 1) return 0.f;
        const int i = int (pos);
        const auto* d = audioData.getReadPointer (std::min (ch, audioData.getNumChannels() - 1));
        return d[i] + float (pos - i) * (d[i + 1] - d[i]);
    }

    double alignGrain (double desired, double previous) const noexcept
    {
        if (std::abs (desired - previous) < .5) return previous;
        const int radius = std::min (int (hop * mediaStep * .42), 384);
        double best = desired, bestScore = -1.;
        for (int delta = -radius; delta <= radius; delta += 3)
        {
            double dot = 0, a2 = 0, b2 = 0;
            const double start = desired + delta;
            if (start < 0 || start >= mediaFrames) continue;
            for (int j = 0; j < hop / 2; j += 12)
            {
                double a = readLoop (0, previous + j * playbackRatio);
                double b = readLoop (0, start + j * playbackRatio);
                dot += a*b; a2 += a*a; b2 += b*b;
            }
            if (a2*b2 < 1.e-10) continue;
            const double score = dot / std::sqrt (a2*b2) - .025 * std::abs (delta) / (radius + 1.);
            if (score > bestScore) { bestScore = score; best = start; }
        }
        return best;
    }

    void addSyncedBlock (juce::AudioBuffer<float>& out, int start, int count, double bpm)
    {
        const double advance = mediaStep * bpm / loopTempo;
        for (int i = 0; i < count; ++i)
        {
            if (offset < 0) { ++offset; continue; }
            if (cursor >= mediaFrames || samplesLeftToPlay <= 0) { isFinished = true; break; }
            if (grainAge == hop)
            {
                previousGrain = currentGrain + hop * playbackRatio;
                currentGrain = alignGrain (cursor, previousGrain);
                grainAge = 0;
            }
            const double mix = double (grainAge) / hop;
            const double w = mix * mix * (3. - 2. * mix);
            const double within = grainAge * playbackRatio;
            const float tail = float (std::min ({1., (mediaFrames - cursor) / (48. * advance), samplesLeftToPlay / 8.}));
            for (int ch = 0; ch < std::min (2, out.getNumChannels()); ++ch)
            {
                const double a = readLoop (ch, previousGrain + within);
                const double b = readLoop (ch, currentGrain + within);
                out.addSample (ch, start + i, gains[ch] * tail * float (a + w * (b-a)));
            }
            ++grainAge; cursor += advance; --samplesLeftToPlay;
        }
    }

    void addNextBlock (juce::AudioBuffer<float>& outBuffer, int startSamp, int numSamples)
    {
        jassert (! isFinished);

        if (offset < 0)
        {
            const int num = std::min (-offset, numSamples);
            startSamp += num;
            numSamples -= num;
            offset += num;
        }

        auto numSamps = std::min (numSamples, samplesLeftToPlay);

        if (numSamps > 0)
        {
            int numUsed = 0;

            for (int i = std::min (2, outBuffer.getNumChannels()); --i >= 0;)
            {
                numUsed = resampler[i]
                            .processAdding (playbackRatio,
                                            audioData.getReadPointer (std::min (i, audioData.getNumChannels() - 1), offset),
                                            outBuffer.getWritePointer (i, startSamp),
                                            numSamps,
                                            audioData.getNumSamples() - offset, 0,
                                            gains[i]);
            }

            offset += numUsed;
            samplesLeftToPlay -= numSamps;

            jassert (offset <= audioData.getNumSamples());
        }

        if (numSamples > numSamps && startFade > 0.0f)
        {
            startSamp += numSamps;
            numSamps = numSamples - numSamps;
            float endFade;

            if (numSamps > 100)
            {
                endFade = 0.0f;
                numSamps = 100;
            }
            else
            {
                endFade = std::max (0.0f, startFade - numSamps * 0.01f);
            }

            const int numSampsNeeded = 2 + juce::roundToInt ((numSamps + 2) * playbackRatio);
            AudioScratchBuffer scratch (audioData.getNumChannels(), numSampsNeeded + 8);

            if (offset + numSampsNeeded < audioData.getNumSamples())
            {
                for (int i = scratch.buffer.getNumChannels(); --i >= 0;)
                    scratch.buffer.copyFrom (i, 0, audioData, i, offset, numSampsNeeded);
            }
            else
            {
                scratch.buffer.clear();
            }

            if (numSampsNeeded > 2)
                AudioFadeCurve::applyCrossfadeSection (scratch.buffer, 0, numSampsNeeded - 2,
                                                       AudioFadeCurve::linear, startFade, endFade);

            startFade = endFade;

            int numUsed = 0;

            for (int i = std::min (2, outBuffer.getNumChannels()); --i >= 0;)
                numUsed = resampler[i].processAdding (playbackRatio,
                                                      scratch.buffer.getReadPointer (std::min (i, scratch.buffer.getNumChannels() - 1)),
                                                      outBuffer.getWritePointer (i, startSamp),
                                                      numSamps, gains[i]);

            offset += numUsed;

            if (startFade <= 0.0f)
                isFinished = true;
        }
    }

    juce::LagrangeInterpolator resampler[2];
    int age = 0, releaseIn = -1, released = 0;
    float releaseStart = 0;
    void releaseAt (int offsetInBlock) noexcept
    {
        if (releaseIn < 0 || releaseIn > offsetInBlock) releaseIn = offsetInBlock;
    }
    float levelAt (int a, int d, float sustain, int release) noexcept
    {
        const float envelope = age < a ? float(age) / a : age < a+d ? 1.f + (sustain-1.f)*float(age-a)/d : sustain;
        ++age;
        if (releaseIn > 0) { --releaseIn; return envelope; }
        if (releaseIn != 0) return envelope;
        if (released == 0) releaseStart = envelope;
        if (released >= release) { isFinished = true; return 0; }
        return releaseStart * (1.f - float(released++)/release);
    }
    int note;
    int offset, samplesLeftToPlay = 0;
    float gains[2];
    double playbackRatio = 1.0;
    const juce::AudioBuffer<float>& audioData;
    float lastVals[4] = { 0, 0, 0, 0 };
    float startFade = 1.0f;
    bool openEnded, isFinished = false;
    double loopTempo, mediaStep;
    int mediaFrames, hop, grainAge = 0;
    double cursor = 0, previousGrain = 0, currentGrain = 0;

private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SampledNote)
};

//==============================================================================
SamplerPlugin::SamplerPlugin (PluginCreationInfo info)  : Plugin (info)
{
    triggerAsyncUpdate();
}

SamplerPlugin::~SamplerPlugin()
{
    notifyListenersOfDeletion();
}

const char* SamplerPlugin::xmlTypeName = "sampler";

void SamplerPlugin::valueTreeChanged()
{
    triggerAsyncUpdate();
    Plugin::valueTreeChanged();
}

namespace
{
using SamplerZone = SamplerPlugin::SamplerSound;

std::pair<double, double> samplerExcerpt (const AudioFile& file, double start, double length)
{
    const double duration = file.getLength();
    const double rate = file.getSampleRate();
    if (duration <= 0.0 || rate <= 0.0)
        return { 0.0, 0.0 };

    const double minimumLength = std::min (duration, 32.0 / rate);
    start = juce::jlimit (0.0, duration - minimumLength, start);
    const double remaining = duration - start;
    length = length > 0.0 ? juce::jlimit (std::min (minimumLength, remaining), remaining, length) : remaining;
    return { start, length };
}

// Only the message thread changes zone ownership. The audio callback reads the
// published list while this thread prepares replacement audio outside its lock.
void updateSamplerZones (SamplerPlugin& sampler, juce::OwnedArray<SamplerZone>& sounds,
                         juce::CriticalSection& audioLock, bool reloadMedia)
{
    TRACKTION_ASSERT_MESSAGE_THREAD
    struct ZoneUpdate
    {
        juce::ValueTree state;
        SamplerZone* existing = nullptr;
        std::unique_ptr<SamplerZone> replacement;
    };

    std::vector<ZoneUpdate> updates;
    juce::Array<SamplerZone*> reusable;
    if (! reloadMedia)
        for (auto* sound : sounds)
            reusable.add (sound);

    for (auto zone : sampler.state)
    {
        if (! zone.hasType (IDs::SOUND))
            continue;

        const auto source = zone[IDs::source].toString();
        const double start = zone[IDs::startTime], length = zone[IDs::length];
        ZoneUpdate update { zone, nullptr, {} };

        for (auto* existing : reusable)
        {
            if (existing->source != source || existing->fileLengthSamples <= 0)
                continue;

            // Include legacy zero-length (rest-of-file) and clamped excerpts.
            const bool exact = existing->startTime == start && existing->length == length;
            if (exact || samplerExcerpt (existing->audioFile, start, length)
                           == std::make_pair (existing->startTime, existing->length))
            {
                update.existing = existing;
                break;
            }
        }

        if (update.existing != nullptr)
            reusable.removeFirstMatchingValue (update.existing);
        else
            update.replacement = std::make_unique<SamplerZone> (sampler, source, zone[IDs::name].toString(),
                                                               start, length, float (zone[IDs::gainDb]));

        updates.push_back (std::move (update));
    }

    juce::OwnedArray<SamplerZone> next;
    next.ensureStorageAllocated (static_cast<int> (updates.size()));
    {
        const juce::ScopedLock guard (audioLock);
        // Voices reference zone buffers. Stop them before retiring a buffer,
        // but let held notes finish during gain, pan, key and name changes.
        if (reloadMedia || ! reusable.isEmpty()
            || std::any_of (updates.begin(), updates.end(), [] (const auto& u) { return u.replacement != nullptr; }))
            sampler.allNotesOff();

        for (auto& update : updates)
        {
            auto* sound = update.existing;
            if (sound != nullptr)
                sounds.removeObject (sound, false);
            else
                sound = update.replacement.release();

            const auto& zone = update.state;
            sound->name      = zone[IDs::name].toString();
            sound->keyNote   = juce::jlimit (0, 127, int (zone[IDs::keyNote]));
            sound->minNote   = juce::jlimit (0, 127, int (zone[IDs::minNote]));
            sound->maxNote   = juce::jlimit (0, 127, int (zone[IDs::maxNote]));
            sound->gainDb    = juce::jlimit (-48.0f, 48.0f, float (zone[IDs::gainDb]));
            sound->pan       = juce::jlimit (-1.0f, 1.0f, float (zone[IDs::pan]));
            sound->openEnded = bool (zone[IDs::openEnded]);
            sound->sourceTempo = double (zone.getProperty ("pvlseLoopTempo", 0.0));
            next.add (sound);
        }
        sounds.swapWith (next);
    }
    // Retired buffers are freed after releasing the callback lock.
}
}

void SamplerPlugin::handleAsyncUpdate()
{
    updateSamplerZones (*this, soundList, lock, false);
    changed();
}

bool SamplerPlugin::applyPreparedSample (const juce::File& file, int startFrame, int frames,
                                         juce::AudioBuffer<float>& pcm)
{
    TRACKTION_ASSERT_MESSAGE_THREAD
    PreparedSample prepared { file, startFrame, frames, pcm };
    const juce::ScopedValueSetter<PreparedSample*> scope (preparedSample, &prepared);
    cancelPendingUpdate();
    handleAsyncUpdate();
    return prepared.consumed;
}

void SamplerPlugin::initialise (const PluginInitialisationInfo&)
{
    const juce::ScopedLock sl (lock);
    flUsesPan = bool (state["flPanInput"]);
    flPan = 0.0f;
    allNotesOff();
}

void SamplerPlugin::deinitialise()
{
    allNotesOff();
}

//==============================================================================
void SamplerPlugin::playNotes (const juce::BigInteger& keysDown)
{
    const juce::ScopedLock sl (lock);

    if (highlightedNotes != keysDown)
    {
        for (int i = playingNotes.size(); --i >= 0;)
            if ((! keysDown [playingNotes.getUnchecked(i)->note])
                 && highlightedNotes [playingNotes.getUnchecked(i)->note]
                 && ! playingNotes.getUnchecked(i)->openEnded)
                playingNotes.getUnchecked(i)->releaseAt (0);

        for (int note = 128; --note >= 0;)
        {
            if (keysDown [note] && ! highlightedNotes [note])
            {
                for (auto ss : soundList)
                {
                    if (ss->minNote <= note
                         && ss->maxNote >= note
                         && ss->fileLengthSamples > 0
                         && (! ss->audioFile.isNull())
                         && playingNotes.size() < maximumSimultaneousNotes)
                    {
                        playingNotes.add (new SampledNote (note,
                                                           ss->keyNote,
                                                           0.75f,
                                                           ss->audioFile,
                                                           sampleRate,
                                                           0,
                                                           ss->audioData,
                                                           ss->fileLengthSamples,
                                                           ss->gainDb,
                                                           ss->pan,
                                                           ss->openEnded, ss->sourceTempo));
                    }
                }
            }
        }

        highlightedNotes = keysDown;
    }
}

void SamplerPlugin::allNotesOff()
{
    const juce::ScopedLock sl (lock);
    playingNotes.clear();
    highlightedNotes.clear();
}

void SamplerPlugin::applyToBuffer (const PluginRenderContext& fc)
{
    if (fc.destBuffer != nullptr)
    {
        SCOPED_REALTIME_CHECK

        const juce::ScopedLock sl (lock);

        clearChannels (*fc.destBuffer, 2, -1, fc.bufferStartSample, fc.bufferNumSamples);

        if (fc.bufferForMidiMessages != nullptr)
        {
            if (fc.bufferForMidiMessages->isAllNotesOff)
            {
                playingNotes.clear();
                highlightedNotes.clear();
            }

            for (auto& m : *fc.bufferForMidiMessages)
            {
                if (flUsesPan && m.isController() && m.getControllerNumber() == 10)
                    flPan = juce::jlimit (-1.0f, 1.0f, (m.getControllerValue() - 64) / 63.0f);
                if (m.isNoteOn())
                {
                    const int note = m.getNoteNumber();
                    const int noteTimeSample = juce::roundToInt (m.getTimeStamp() * sampleRate);

                    for (auto playingNote : playingNotes)
                    {
                        if (playingNote->note == note && ! playingNote->openEnded)
                        {
                            playingNote->releaseAt (std::max (0, noteTimeSample));
                            highlightedNotes.clearBit (note);
                        }
                    }

                    for (auto ss : soundList)
                    {
                        if (ss->minNote <= note
                            && ss->maxNote >= note
                            && ss->fileLengthSamples > 0
                            && playingNotes.size() < maximumSimultaneousNotes)
                        {
                            highlightedNotes.setBit (note);

                            playingNotes.add (new SampledNote (note,
                                                               ss->keyNote,
                                                               m.getVelocity() / 127.0f,
                                                               ss->audioFile,
                                                               sampleRate,
                                                               noteTimeSample,
                                                               ss->audioData,
                                                               ss->fileLengthSamples,
                                                               ss->gainDb,
                                                               juce::jlimit (-1.0f, 1.0f, ss->pan + flPan),
                                                               ss->openEnded, ss->sourceTempo));
                        }
                    }
                }
                else if (m.isNoteOff())
                {
                    const int note = m.getNoteNumber();
                    const int noteTimeSample = juce::roundToInt (m.getTimeStamp() * sampleRate);

                    for (auto playingNote : playingNotes)
                    {
                        if (playingNote->note == note && ! playingNote->openEnded)
                        {
                            playingNote->releaseAt (std::max (0, noteTimeSample));

                            highlightedNotes.clearBit (note);
                        }
                    }
                }
                else if (m.isAllNotesOff() || m.isAllSoundOff())
                {
                    playingNotes.clear();
                    highlightedNotes.clear();
                }
            }
        }

        if (playingNotes.isEmpty()) return;
        const auto read = [this](int j, float fallback)
        {
            if (auto p = getAutomatableParameter (j)) return p->getCurrentValue();
            return fallback;
        };
        auto samples = [this](float ms){return int (ms * .001 * sampleRate);};
        const int attack = samples (read (0, 0));
        const int decay = std::max (1, samples (read (1, 200)));
        const float sustain = read (2, 100)*.01f;
        const int release = std::max (8, samples (read (3, 3)));
        const int channels = std::min (2, fc.destBuffer->getNumChannels());
        AudioScratchBuffer work (channels, fc.bufferNumSamples);
        for (int i = playingNotes.size(); --i >= 0;)
        {
            auto sn = playingNotes.getUnchecked (i);
            work.buffer.clear();
            const int skip = std::max (0, -sn->offset);
            if (sn->loopTempo > 0)
                sn->addSyncedBlock (work.buffer, 0, fc.bufferNumSamples,
                                    60. * edit.tempoSequence.getBeatsPerSecondAt (fc.editTime.getStart()));
            else
                sn->addNextBlock (work.buffer, 0, fc.bufferNumSamples);
            if (sn->releaseIn > 0) sn->releaseIn = std::max (0, sn->releaseIn - skip);
            for (int j=skip; j<fc.bufferNumSamples; ++j)
            {
                const float amplitude = sn->levelAt (attack, decay, sustain, release);
                for (int ch=0;ch<channels;++ch)
                    fc.destBuffer->addSample (ch, fc.bufferStartSample+j, work.buffer.getSample(ch,j)*amplitude);
            }
            if (sn->isFinished)
                playingNotes.remove (i);
        }
    }
}

//==============================================================================
int SamplerPlugin::getNumSounds() const
{
    return std::accumulate (state.begin(), state.end(), 0,
                            [] (int total, auto v) { return total + (v.hasType (IDs::SOUND) ? 1 : 0); });
}

juce::String SamplerPlugin::getSoundName (int index) const
{
    return getSound (index)[IDs::name];
}

void SamplerPlugin::setSoundName (int index, const juce::String& n)
{
    getSound (index).setProperty (IDs::name, n, getUndoManager());
}

bool SamplerPlugin::hasNameForMidiNoteNumber (int note, int, juce::String& noteName)
{
    juce::String s;

    {
        const juce::ScopedLock sl (lock);

        for (auto ss : soundList)
        {
            if (ss->minNote <= note && ss->maxNote >= note)
            {
                if (s.isNotEmpty())
                    s << " + " << ss->name;
                else
                    s = ss->name;
            }
        }
    }

    noteName = s;
    return true;
}

AudioFile SamplerPlugin::getSoundFile (int index) const
{
    const juce::ScopedLock sl (lock);

    if (auto s = soundList[index])
        return s->audioFile;

    return AudioFile (edit.engine);
}

juce::String SamplerPlugin::getSoundMedia (int index) const
{
    const juce::ScopedLock sl (lock);

    if (auto s = soundList[index])
        return s->source;

    return {};
}

int SamplerPlugin::getKeyNote (int index) const             { return getSound (index)[IDs::keyNote]; }
int SamplerPlugin::getMinKey (int index) const              { return getSound (index)[IDs::minNote]; }
int SamplerPlugin::getMaxKey (int index) const              { return getSound (index)[IDs::maxNote]; }
float SamplerPlugin::getSoundGainDb (int index) const       { return getSound (index)[IDs::gainDb]; }
float SamplerPlugin::getSoundPan (int index) const          { return getSound (index)[IDs::pan]; }
double SamplerPlugin::getSoundStartTime (int index) const   { return getSound (index)[IDs::startTime]; }
bool SamplerPlugin::isSoundOpenEnded (int index) const      { return getSound (index)[IDs::openEnded]; }

double SamplerPlugin::getSoundLength (int index) const
{
    const double l = getSound (index)[IDs::length];

    if (l == 0.0)
    {
        const juce::ScopedLock sl (lock);

        if (auto s = soundList[index])
            return s->length;
    }

    return l;
}

juce::String SamplerPlugin::addSound (const juce::String& source, const juce::String& name,
                                      double startTime, double length, float gainDb)
{
    const int maxNumSamples = 64;

    if (getNumSounds() >= maxNumSamples)
        return TRANS("Can't load any more samples");

    auto v = createValueTree (IDs::SOUND,
                              IDs::source, source,
                              IDs::name, name,
                              IDs::startTime, startTime,
                              IDs::length, length,
                              IDs::keyNote, 72,
                              IDs::minNote, 72 - 24,
                              IDs::maxNote, 72 + 24,
                              IDs::gainDb, gainDb,
                              IDs::pan, (double) 0);

    state.addChild (v, -1, getUndoManager());
    return {};
}

void SamplerPlugin::removeSound (int index)
{
    state.removeChild (getSound (index), getUndoManager());

    const juce::ScopedLock sl (lock);
    playingNotes.clear();
    highlightedNotes.clear();
}

void SamplerPlugin::setSoundParams (int index, int keyNote, int minNote, int maxNote)
{
    auto um = getUndoManager();

    auto v = getSound (index);
    v.setProperty (IDs::keyNote, juce::jlimit (0, 127, keyNote), um);
    v.setProperty (IDs::minNote, juce::jlimit (0, 127, std::min (minNote, maxNote)), um);
    v.setProperty (IDs::maxNote, juce::jlimit (0, 127, std::max (minNote, maxNote)), um);
}

void SamplerPlugin::setSoundGains (int index, float gainDb, float pan)
{
    auto um = getUndoManager();

    auto v = getSound (index);
    v.setProperty (IDs::gainDb, juce::jlimit (-48.0f, 48.0f, gainDb), um);
    v.setProperty (IDs::pan,    juce::jlimit (-1.0f,  1.0f,  pan), um);
}

void SamplerPlugin::setSoundExcerpt (int index, double start, double length)
{
    auto um = getUndoManager();

    auto v = getSound (index);
    v.setProperty (IDs::startTime, start, um);
    v.setProperty (IDs::length, length, um);
}

void SamplerPlugin::setSoundOpenEnded (int index, bool b)
{
    auto um = getUndoManager();

    auto v = getSound (index);
    v.setProperty (IDs::openEnded, b, um);
}

void SamplerPlugin::setSoundMedia (int index, const juce::String& source)
{
    auto v = getSound (index);
    v.setProperty (IDs::source, source, getUndoManager());
    triggerAsyncUpdate();
}

juce::ValueTree SamplerPlugin::getSound (int soundIndex) const
{
    int index = 0;

    for (auto v : state)
        if (v.hasType (IDs::SOUND))
            if (index++ == soundIndex)
                return v;

    return {};
}

//==============================================================================
juce::Array<Exportable::ReferencedItem> SamplerPlugin::getReferencedItems()
{
    juce::Array<ReferencedItem> results;

    // must be careful to generate this list in the right order..
    for (int i = 0; i < getNumSounds(); ++i)
    {
        auto v = getSound (i);

        Exportable::ReferencedItem ref;
        ref.itemID = ProjectItemID::fromProperty (v, IDs::source);
        ref.firstTimeUsed = v[IDs::startTime];
        ref.lengthUsed = v[IDs::length];
        results.add (ref);
    }

    return results;
}

void SamplerPlugin::reassignReferencedItem (const ReferencedItem& item, ProjectItemID newID, double newStartTime)
{
    auto index = getReferencedItems().indexOf (item);

    if (index >= 0)
    {
        auto um = getUndoManager();

        auto v = getSound (index);
        v.setProperty (IDs::source, newID.toString(), um);
        v.setProperty (IDs::startTime, static_cast<double> (v[IDs::startTime]) - newStartTime, um);
    }
    else
    {
        jassertfalse;
    }
}

void SamplerPlugin::sourceMediaChanged()
{
    callBlocking ([this] { updateSamplerZones (*this, soundList, lock, true); });
}

void SamplerPlugin::restorePluginStateFromValueTree (const juce::ValueTree& v)
{
    copyValueTree (state, v, getUndoManager());
}

//==============================================================================
SamplerPlugin::SamplerSound::SamplerSound (SamplerPlugin& sf,
                                           const juce::String& source_,
                                           const juce::String& name_,
                                           const double startTime_,
                                           const double length_,
                                           const float gainDb_)
    : owner (sf),
      source (source_),
      name (name_),
      gainDb (juce::jlimit (-48.0f, 48.0f, gainDb_)),
      startTime (startTime_),
      length (length_),
      audioFile (owner.edit.engine, SourceFileReference::findFileFromString (owner.edit, source))
{
    setExcerpt (startTime_, length_);

    keyNote = audioFile.getInfo().loopInfo.getRootNote();

    if (keyNote < 0)
        keyNote = 72;

    maxNote = keyNote + 24;
    minNote = keyNote - 24;
}

void SamplerPlugin::SamplerSound::setExcerpt (double startTime_, double length_)
{
    CRASH_TRACER

    if (! audioFile.isValid())
    {
        audioFile = AudioFile (owner.edit.engine, SourceFileReference::findFileFromString (owner.edit, source));

       #if JUCE_DEBUG
        if (! audioFile.isValid() && ProjectItemID (source).isValid())
            DBG ("Failed to find media: " << source);
       #endif
    }

    if (audioFile.isValid())
    {
        std::tie (startTime, length) = samplerExcerpt (audioFile, startTime_, length_);

        fileStartSample   = juce::roundToInt (startTime * audioFile.getSampleRate());
        fileLengthSamples = juce::roundToInt (length * audioFile.getSampleRate());

        auto* prepared = owner.preparedSample;
        if (prepared != nullptr && ! prepared->consumed
            && prepared->file == audioFile.getFile()
            && prepared->startFrame == fileStartSample && prepared->frames == fileLengthSamples
            && fileLengthSamples > 0 && fileLengthSamples <= std::numeric_limits<int>::max() - 32
            && prepared->pcm.getNumSamples() == fileLengthSamples + 32
            && prepared->pcm.getNumChannels() == audioFile.getNumChannels())
        {
            audioData = std::move (prepared->pcm);
            audioData.clear (fileLengthSamples, 32);
            prepared->consumed = true;
        }
        else if (auto reader = owner.engine.getAudioFileManager().cache.createReader (audioFile))
        {
            audioData.setSize (audioFile.getNumChannels(), fileLengthSamples + 32);
            audioData.clear();

            auto audioDataChannelSet = juce::AudioChannelSet::canonicalChannelSet (audioFile.getNumChannels());
            auto channelsToUse = juce::AudioChannelSet::stereo();

            int total = fileLengthSamples;
            int offset = 0;

            while (total > 0)
            {
                const int numThisTime = std::min (8192, total);
                reader->setReadPosition (fileStartSample + offset);

                if (! reader->readSamples (numThisTime, audioData, audioDataChannelSet, offset, channelsToUse, 2000))
                {
                    fileLengthSamples = 0;
                    audioData.setSize (0, 0);
                    return;
                }

                offset += numThisTime;
                total -= numThisTime;
            }
        }
        else
        {
            fileLengthSamples = 0;
            audioData.setSize (0, 0);
            return;
        }

        // add a quick fade-in if needed..
        int fadeLen = 0;
        for (int i = audioData.getNumChannels(); --i >= 0;)
        {
            const float* d = audioData.getReadPointer (i);

            if (std::abs (*d) > 0.01f)
                fadeLen = 30;
        }

        if (fadeLen > 0)
            AudioFadeCurve::applyCrossfadeSection (audioData, 0, fadeLen, AudioFadeCurve::concave, 0.0f, 1.0f);
    }
    else
    {
        audioFile = AudioFile (owner.edit.engine);
    }
}

void SamplerPlugin::SamplerSound::refreshFile()
{
    audioFile = AudioFile (owner.edit.engine);
    setExcerpt (startTime, length);
}

}} // namespace tracktion { inline namespace engine
